#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include "engine.hpp" // Your extracted shared code (includes chess.hpp)
#include <random>
#include <vector>
#include <string>
#include <algorithm>
#include <cmath>

// Helper to run the exact same suite against both White and Black weight sets
struct EngineFixture
{
    ChessNet net;
    std::string sideName;

    void loadSide(const std::string &side, const std::string &path)
    {
        sideName = side;
        // Fallback to default random/zeroed weights if .bin isn't present in CI,
        // or enforce loading with REQUIRE(net.load(path)) if weights are committed.
        if (!net.load(path))
        {
            MESSAGE("Warning: Could not load " << path << ", running with default initialized weights.");
        }
    }
};

// Helper for Test 6 (Endgame Rollouts)
static bool runEndgameRollout(const ChessNet &net, const std::string &fen,
                              chess::Color expectedWinner, int maxPlies, int depth)
{
    chess::Board board(fen);
    TranspositionTable tt(16);
    std::mt19937 rng(42);
    std::vector<uint64_t> gameHashes = {board.hash()};

    int plies = 0;
    while (board.isGameOver().first == chess::GameResultReason::NONE && plies < maxPlies)
    {
        chess::Move m = pickBestMove(board, net, tt, depth, 0.0, rng, 0, nullptr, 1, gameHashes);
        if (m == chess::Move::NO_MOVE)
            break;

        bool irreversible = board.isCapture(m) || (board.at(m.from()).type() == chess::PieceType::PAWN);
        board.makeMove(m);
        if (irreversible)
            gameHashes.clear();
        gameHashes.push_back(board.hash());
        plies++;
    }

    auto [reason, result] = board.isGameOver();
    return (result == chess::GameResult::LOSE && board.sideToMove() != expectedWinner);
}

// ============================================================================
// TEST 1: Transposition Table Bit-Packing & XOR Integrity (Weight-Independent)
// ============================================================================
TEST_CASE("Transposition Table Pack and Probe Integrity")
{
    TranspositionTable tt(10); // 1024 entries
    uint64_t fakeKey = 0x123456789ABCDEF0ULL;

    chess::Board startBoard;
    chess::Move fakeMove = chess::uci::uciToMove(startBoard, "e2e4");
    double fakeScore = 0.421875;

    tt.store(fakeKey, 7, fakeScore, TTFlag::EXACT, fakeMove);

    double outScore = 0.0;
    chess::Move outMove = chess::Move::NO_MOVE;

    SUBCASE("Exact depth hit returns stored move and score")
    {
        bool hit = tt.probe(fakeKey, 7, -2.0, 2.0, outScore, outMove);
        CHECK(hit);
        CHECK(outMove == fakeMove);
        CHECK(outScore == doctest::Approx(fakeScore).epsilon(1e-5));
    }

    SUBCASE("Insufficient depth returns miss")
    {
        bool missDepth = tt.probe(fakeKey, 8, -2.0, 2.0, outScore, outMove);
        CHECK_FALSE(missDepth);
    }
}

// ============================================================================
// PARAMETERIZED ENGINE SUITE (Runs for both White and Black weights)
// ============================================================================
TEST_CASE_FIXTURE(EngineFixture, "Full Engine Tactical, Endgame, and SMP Suite")
{
    std::vector<std::pair<std::string, std::string>> configs = {
        {"White", "Chessweights/chessweightsWhite.bin"},
        {"Black", "Chessweights/chessweightsBlack.bin"}};

    for (const auto &[side, weightPath] : configs)
    {
        SUBCASE(("Weight Profile: " + side).c_str())
        {
            loadSide(side, weightPath);
            std::mt19937 rng(42);

            // ----------------------------------------------------------------
            // TEST 2: Evaluation Bounds & NaN Sanity
            // ----------------------------------------------------------------
            SUBCASE("Evaluation Bounds & NaN Sanity")
            {
                chess::Board whiteBoard("r1bqkbnr/pppp1ppp/2n5/4p3/2B1P3/5N2/PPPP1PPP/RNBQK2R w KQkq - 2 3");
                chess::Board blackBoard("rnbqk2r/pppp1ppp/5n2/2b1p3/4P3/2N5/PPPP1PPP/R1BQKBNR b KQkq - 2 3");

                double wEval = net.evaluateHybrid(whiteBoard);
                double bEval = net.evaluateHybrid(blackBoard);

                CHECK_FALSE(std::isnan(wEval));
                CHECK_FALSE(std::isnan(bEval));
                CHECK(std::abs(wEval) < 0.999);
                CHECK(std::abs(bEval) < 0.999);
            }

            // ----------------------------------------------------------------
            // TEST 3: Curated Tactical & Endgame Positions
            // ----------------------------------------------------------------
            SUBCASE("Curated Tactical & Endgame Positions")
            {
                struct TacticalCase
                {
                    std::string name;
                    std::string fen;
                    std::vector<std::string> expectedMoves;
                    int depth;
                };

                const std::vector<TacticalCase> suite = {
                    {"Back-Rank Mate in 2 (White)", "6k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1", {"d1d8"}, 4},
                    {"Smothered Mate Pattern (Black)", "6rk/6pp/7N/8/8/8/8/6K1 w - - 0 1", {"h6f7"}, 2},
                    {"Win Free Queen via Knight Fork", "r1bqkb1r/pppp1ppp/2n2n2/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 4 4", {"h5f7"}, 2},
                    {"Endgame Passed Pawn Promotion Race", "8/1P3k2/8/8/8/8/5K2/8 w - - 0 1", {"b7b8q"}, 4},
                    {"Tactical Pin: Win Knight on f6", "r1bqk2r/pppp1ppp/2n2n2/2b1p1B1/4P3/2NP1N2/PPP2PPP/R2QKB1R w KQkq - 4 5", {"c3d5"}, 6},
                    {"Find Stalemate Defense When Lost", "7k/5Q2/8/8/8/8/8/6K1 b - - 0 1", {}, 2}};

                for (const auto &tc : suite)
                {
                    CAPTURE(tc.name);
                    CAPTURE(tc.fen);

                    chess::Board board(tc.fen);
                    TranspositionTable tt(18);
                    SearchStats stats;

                    chess::Move best = pickBestMove(board, net, tt, tc.depth, 0.0, rng, 0, &stats, 1);
                    std::string uciMove = (best == chess::Move::NO_MOVE) ? "none" : chess::uci::moveToUci(best);

                    if (tc.expectedMoves.empty())
                    {
                        CHECK(best == chess::Move::NO_MOVE);
                    }
                    else
                    {
                        bool found = std::find(tc.expectedMoves.begin(), tc.expectedMoves.end(), uciMove) != tc.expectedMoves.end();
                        CHECK_MESSAGE(found, "Got '" << uciMove << "', expected one of the target moves");
                    }
                }
            }

            // ----------------------------------------------------------------
            // TEST 4: Advanced Edge Cases (Mate-in-3, Zugzwang, Underpromotion)
            // ----------------------------------------------------------------
            SUBCASE("Advanced Edge Cases")
            {
                struct TacticalCase
                {
                    std::string name;
                    std::string fen;
                    std::vector<std::string> expectedMoves;
                    int depth;
                };

                const std::vector<TacticalCase> advancedSuite = {
                    {"Mate in 3 (Back-Rank Queen Sacrifice)", "2r3k1/5ppp/8/8/8/8/3Q1PPP/3R2K1 w - - 0 1", {"d2d8"}, 4},
                    {"Mate in 3 (Back-Rank Decoy Sacrifice)", "2r1r1k1/5ppp/8/8/8/8/2Q2PPP/2RR2K1 w - - 0 1", {"c2c8"}, 6},
                    {"Promote to rook or queen to checkmate", "k7/2P5/1K6/8/8/8/8/8 w - - 0 1", {"c7c8q"}, 2},
                    {"Underpromotion to Knight for Checkmate", "n7/k1P5/p1K5/8/8/8/7B/8 w - - 0 1", {"c7c8n"}, 2},
                    {"Pawn Endgame Zugzwang (Null-Move Safety)", "8/8/p1p5/1p5p/1P5p/1P2PPP1/P1K1k3/8 w - - 0 1", {"g3h4", "f3f4"}, 8}};

                for (const auto &tc : advancedSuite)
                {
                    CAPTURE(tc.name);
                    chess::Board board(tc.fen);
                    TranspositionTable tt(18);
                    SearchStats stats;

                    chess::Move best = pickBestMove(board, net, tt, tc.depth, 0.0, rng, 0, &stats, 1);
                    std::string uciMove = (best == chess::Move::NO_MOVE) ? "none" : chess::uci::moveToUci(best);

                    bool found = std::find(tc.expectedMoves.begin(), tc.expectedMoves.end(), uciMove) != tc.expectedMoves.end();
                    CHECK_MESSAGE(found, "Got '" << uciMove << "', expected '" << tc.expectedMoves[0] << "'");
                }
            }

            // ----------------------------------------------------------------
            // TEST 5: Repetition Draw Avoidance When Winning
            // ----------------------------------------------------------------
            SUBCASE("Repetition Draw Avoidance When Winning")
            {
                chess::Board board("6k1/5ppp/8/8/8/8/5PPP/3Q2K1 w - - 0 1");
                TranspositionTable tt(16);

                chess::Board priorBoard("6k1/5ppp/8/8/8/8/5PPP/2Q3K1 w - - 0 1");
                std::vector<uint64_t> gameHashes = {board.hash(), priorBoard.hash(), board.hash()};

                chess::Move best = pickBestMove(board, net, tt, 4, 0.0, rng, 0, nullptr, 1, gameHashes);
                CHECK(chess::uci::moveToUci(best) == "d1d8");
            }

            // ----------------------------------------------------------------
            // TEST 6: Full Endgame Self-Play Rollouts to Checkmate
            // ----------------------------------------------------------------
            SUBCASE("Full Endgame Self-Play Rollouts")
            {
                CHECK_MESSAGE(runEndgameRollout(net, "8/8/8/4k3/8/8/8/R3K3 w - - 0 1", chess::Color::WHITE, 50, 8),
                              "Failed: King + Rook vs Lone King");
                CHECK_MESSAGE(runEndgameRollout(net, "8/8/8/8/4P3/4K3/8/4k3 w - - 0 1", chess::Color::WHITE, 60, 4),
                              "Failed: King + Pawn vs Lone King");
                CHECK_MESSAGE(runEndgameRollout(net, "1K1k4/1P6/8/8/8/8/r7/2R5 w - - 0 1", chess::Color::WHITE, 70, 4),
                              "Failed: Lucena Rook Endgame");
                CHECK_MESSAGE(runEndgameRollout(net, "8/8/8/8/Pk3K2/3B3P/6P1/8 w - - 0 1", chess::Color::WHITE, 70, 4),
                              "Failed: Winning piece up Endgame");
                CHECK_MESSAGE(runEndgameRollout(net, "4K3/8/4k3/4p3/8/8/8/8 b - - 0 1", chess::Color::BLACK, 60, 6),
                              "Failed (Black): King + Pawn vs Lone King");
                CHECK_MESSAGE(runEndgameRollout(net, "8/8/8/4k3/8/8/8/3QK3 w - - 0 1", chess::Color::WHITE, 40, 4),
                              "Failed: King + Queen vs Lone King (No Stalemate)");
            }
            // ----------------------------------------------------------------
            // TEST 7: Black-to-Move, En Passant, Castling & Poisoned Capture
            // ----------------------------------------------------------------
            SUBCASE("Special Rules & Horizon Edge Cases")
            {
                struct TacticalCase
                {
                    std::string name;
                    std::string fen;
                    std::vector<std::string> expectedMoves;
                    int depth;
                };
                const std::vector<TacticalCase> gapSuite = {
                    {"Black to Move: Back-Rank Mate in 2", "3r2k1/5ppp/8/8/8/8/5PPP/6K1 b - - 0 1", {"d8d1"}, 2},
                    {"En Passant Checkmate in 1", "8/8/8/1k6/2pP4/2P5/1K6/8 b - d3 0 1", {"c4d3"}, 2},
                    {"Castling to Checkmate & Win", "8/8/8/8/8/8/1R6/R3K1k1 w Q - 0 1", {"e1c1"}, 2},
                    {"Quiescence Horizon: Avoid Poisoned Pawn", "rnb1kbnr/pp1ppppp/8/2p5/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 0 3", {"b1c3", "d2d4", "f1c4", "f1b5"}, 4}};
                for (const auto &tc : gapSuite)
                {
                    CAPTURE(tc.name);
                    chess::Board board(tc.fen);
                    TranspositionTable tt(18);
                    SearchStats stats;
                    chess::Move best = pickBestMove(board, net, tt, tc.depth, 0.0, rng, 0, &stats, 1);
                    std::string uciMove = chess::uci::moveToUci(best);
                    bool found = std::find(tc.expectedMoves.begin(), tc.expectedMoves.end(), uciMove) != tc.expectedMoves.end();
                    CHECK_MESSAGE(found, "Got '" << uciMove << "'");
                }
            }
            // ----------------------------------------------------------------
            // TEST 8: Multi-Threaded OpenMP Lazy SMP Smoke Test
            // ----------------------------------------------------------------
            SUBCASE("Multi-Threaded Lazy SMP Smoke Test")
            {
                chess::Board board("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
                TranspositionTable tt(18);
                SearchStats stats;
                chess::Move best = pickBestMove(board, net, tt, 12, 0.0, rng, 150, &stats, 4);
                chess::Movelist legal;
                chess::movegen::legalmoves(legal, board);
                CHECK(best != chess::Move::NO_MOVE);
                CHECK(std::find(legal.begin(), legal.end(), best) != legal.end());
                CHECK(stats.depthReached >= 4);
            }
        }
    }
}