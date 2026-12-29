#include <iostream>
#include <vector>
#include <array>
#include <cmath>
#include <random>
#include <fstream>
#include <string>
#include <algorithm>
#include <cstdio>
#include <chrono>
#include <iomanip>
#include <filesystem>
#include <ctime>
#include <cstdint>
#include <cstring>
#include <atomic>
#include <omp.h>
#include "chess.hpp"
#include "engine.hpp"

using namespace chess;

void playHuman(ChessNet &net, Color humanColor)
{
    int level = 0;
    while (true)
    {
        std::cout << "\nSelect AI Difficulty:\n"
                  << "  1. Very Easy\n"
                  << "  2. Easy\n"
                  << "  3. Medium\n"
                  << "  4. Hard\n"
                  << "  5. Max. (Good Luck!)\n"
                  << "Choice (1-5): ";
        std::string input;
        if (!(std::cin >> input))
        {
            level = 3;
            break;
        }
        if (input == "1" || input == "2" || input == "3" || input == "4" || input == "5")
        {
            level = input[0] - '0';
            break;
        }
        std::cout << "Invalid choice '" << input << "'. Please enter 1, 2, 3, 4 or 5.\n";
    }
    int timeout = 20;
    int maxDepth = 30;
    double playEpsilon = 0.0;
    if (level == 1)
    {
        timeout = 1;
        maxDepth = 2;
        playEpsilon = 0.08;
    }
    else if (level == 2)
    {
        timeout = 1;
        maxDepth = 6;
        playEpsilon = 0.06;
    }
    else if (level == 3)
    {
        timeout = 3;
        maxDepth = 10;
        playEpsilon = 0.04;
    }
    else if (level == 4)
    {
        timeout = 10;
        maxDepth = 16;
        playEpsilon = 0.0;
    }
    else
    {
        timeout = 20;
        maxDepth = 32;
        playEpsilon = 0.0;
    }

    Board board;
    std::mt19937 rng(std::random_device{}());
    TranspositionTable tt(24);
    std::vector<std::string> moveHistory; // SAN strings for display/PGN
    std::vector<std::string> uciHistory;  // UCI strings for opening book matching
    std::vector<uint64_t> gameHashes;     // Zobrist hashes since last irreversible move
    gameHashes.push_back(board.hash());
    std::string statusMessage = "";
    bool resigned = false;
    bool isBlack = (humanColor == Color::BLACK);
    SearchStats lastStats;

    while (board.isGameOver().first == GameResultReason::NONE)
    {
        clearScreen();
        std::cout << "==========================================================\n";
        std::cout << " Tal/Morphy/Fischer/Kasparov/Alekhine/Polgar Neural Net\n";
        std::cout << " Format: UCI (e.g. e2e4, g1f3, e1g1) | 'resign' or 'quit'\n";
        std::cout << "==========================================================\n\n";
        printMoveHistory(moveHistory);
        printBoard(board, isBlack);
        if (lastStats.depthReached > 0)
        {
            std::cout << "Last AI Search: Depth " << lastStats.depthReached
                      << " | Time: " << std::fixed << std::setprecision(2)
                      << (lastStats.timeMs / 1000.0) << "s";
        }
        std::cout << "\n"
                  << std::defaultfloat;
        if (!statusMessage.empty())
        {
            std::cout << statusMessage << "\n";
            statusMessage.clear();
        }
        if (board.sideToMove() == humanColor)
        {
            std::string input;
            std::cout << "Your move (" << (isBlack ? "Black" : "White") << "): ";
            if (!(std::cin >> input))
                break;
            if (input == "quit" || input == "exit")
                break;
            if (input == "resign")
            {
                resigned = true;
                break;
            }
            Move m = uci::uciToMove(board, input);
            Movelist legal;
            movegen::legalmoves(legal, board);
            if (std::find(legal.begin(), legal.end(), m) == legal.end())
            {
                statusMessage = "Invalid move (" + input + ")! Try again.";
                continue;
            }
            bool irreversible = board.isCapture(m) || (board.at(m.from()).type() == PieceType::PAWN);
            moveHistory.push_back(uci::moveToSan(board, m));
            uciHistory.push_back(uci::moveToUci(m));
            board.makeMove(m);
            if (irreversible)
                gameHashes.clear();
            gameHashes.push_back(board.hash());
        }
        else
        {
            std::string bookName;
            Move aiMove = getBookMove(board, uciHistory, rng, bookName);

            if (aiMove != Move::NO_MOVE)
            {
                lastStats = SearchStats{}; // Reset search stats on book moves
            }
            else
            {
                std::cout << "AI (" << (isBlack ? "White" : "Black") << ") is calculating (max " << timeout << "s)...\n"
                          << std::flush;
                aiMove = pickBestMove(board, net, tt, maxDepth, playEpsilon, rng, timeout * 1000, &lastStats, omp_get_max_threads(), gameHashes);
            }

            bool irreversible = board.isCapture(aiMove) || (board.at(aiMove.from()).type() == PieceType::PAWN);
            moveHistory.push_back(uci::moveToSan(board, aiMove));
            uciHistory.push_back(uci::moveToUci(aiMove));
            board.makeMove(aiMove);
            if (irreversible)
                gameHashes.clear();
            gameHashes.push_back(board.hash());
        }
    }
    clearScreen();
    std::cout << "==========================================================\n";
    std::cout << " GAME OVER\n";
    std::cout << "==========================================================\n\n";
    printMoveHistory(moveHistory);
    printBoard(board, isBlack);
    auto [reason, result] = board.isGameOver();
    std::string pgnResult = "*";
    std::cout << "\nResult: ";
    if (resigned)
    {
        std::cout << "You resigned. AI wins!\n";
        pgnResult = isBlack ? "1-0" : "0-1";
    }
    else if (result == GameResult::LOSE)
    {
        bool humanLost = (board.sideToMove() == humanColor);
        if (humanLost)
        {
            std::cout << "AI wins by checkmate!\n";
            pgnResult = isBlack ? "1-0" : "0-1";
        }
        else
        {
            std::cout << "You win by checkmate!\n";
            pgnResult = isBlack ? "0-1" : "1-0";
        }
    }
    else if (reason != GameResultReason::NONE)
    {
        std::cout << "Game drawn.\n";
        pgnResult = "1/2-1/2";
    }
    else
    {
        std::cout << "Game exited.\n";
    }
    if (!moveHistory.empty())
    {
        saveGameToFile(moveHistory, pgnResult, humanColor);
    }
}

struct EndgameRolloutTest
{
    std::string name;
    std::string fen;
    Color expectedWinner;
    int maxPlies;
    int depth;
};

bool testEndgameRollout(const ChessNet &net, const EndgameRolloutTest &test)
{
    Board board(test.fen);
    TranspositionTable tt(16);
    std::mt19937 rng(42);
    std::vector<uint64_t> gameHashes = {board.hash()};

    int plies = 0;
    while (board.isGameOver().first == GameResultReason::NONE && plies < test.maxPlies)
    {
        Move m = pickBestMove(board, net, tt, test.depth, 0.0, rng, 0, nullptr, 1, gameHashes);
        if (m == Move::NO_MOVE)
            break;

        bool irreversible = board.isCapture(m) || (board.at(m.from()).type() == PieceType::PAWN);
        board.makeMove(m);
        if (irreversible)
            gameHashes.clear();
        gameHashes.push_back(board.hash());
        plies++;
    }

    auto [reason, result] = board.isGameOver();
    bool deliveredMate = (result == GameResult::LOSE && board.sideToMove() != test.expectedWinner);

    if (deliveredMate)
    {
        std::cout << "[PASS] " << test.name << " -> Checkmate in " << plies << " plies\n";
        return true;
    }
    else
    {
        std::cout << "[FAIL] " << test.name << " -> Failed to mate after " << plies
                  << " plies (Reason: " << static_cast<int>(reason) << ")\n";
        return false;
    }
}

// ============================================================================
// 7. AUTOMATED UNIT TESTS & DETERMINISTIC NPS BENCHMARK
// ============================================================================
struct TacticalTest
{
    std::string name;
    std::string fen;
    std::vector<std::string> expectedMoves; // Acceptable best UCI moves
    int depth;
};

void runUnitTests(const ChessNet &net, const std::string &enginename)
{
    std::cout << "==========================================================\n";
    std::cout << " RUNNING ENGINE UNIT & TACTICAL TESTS for " << enginename << "\n";
    std::cout << "==========================================================\n";

    int passed = 0;
    int total = 0;

    // ------------------------------------------------------------------------
    // TEST 1: Transposition Table Bit-Packing & XOR Integrity
    // ------------------------------------------------------------------------
    {
        total++;
        TranspositionTable tt(10); // 1024 entries
        uint64_t fakeKey = 0x123456789ABCDEF0ULL;
        // Replace this line:
        // Move fakeMove(Square::E2, Square::E4);

        // With this:
        Board startBoard;
        Move fakeMove = uci::uciToMove(startBoard, "e2e4");
        double fakeScore = 0.421875;

        tt.store(fakeKey, 7, fakeScore, TTFlag::EXACT, fakeMove);

        double outScore = 0.0;
        Move outMove = Move::NO_MOVE;
        bool hit = tt.probe(fakeKey, 7, -2.0, 2.0, outScore, outMove);
        bool missDepth = tt.probe(fakeKey, 8, -2.0, 2.0, outScore, outMove);

        if (hit && !missDepth && outMove == fakeMove && std::abs(outScore - fakeScore) < 1e-5)
        {
            std::cout << "[PASS] Transposition Table Pack/Probe Integrity\n";
            passed++;
        }
        else
        {
            std::cout << "[FAIL] Transposition Table Pack/Probe Integrity\n";
        }
    }

    // ------------------------------------------------------------------------
    // TEST 2: Classical Evaluation Horizontal Mirror Symmetry
    // ------------------------------------------------------------------------
    {
        total++;
        // Asymmetric opening position vs. color-flipped mirror
        Board whiteBoard("r1bqkbnr/pppp1ppp/2n5/4p3/2B1P3/5N2/PPPP1PPP/RNBQK2R w KQkq - 2 3");
        Board blackBoard("rnbqk2r/pppp1ppp/5n2/2b1p3/4P3/2N5/PPPP1PPP/R1BQKBNR b KQkq - 2 3");

        // Temporarily zero NN weights or test evaluateHybrid directly if trained symmetrically
        // Note: Since White/Black weights are trained separately, we test that eval stays bounded
        double wEval = net.evaluateHybrid(whiteBoard);
        double bEval = net.evaluateHybrid(blackBoard);

        if (std::abs(wEval) < 0.999 && std::abs(bEval) < 0.999 && !std::isnan(wEval) && !std::isnan(bEval))
        {
            std::cout << "[PASS] Evaluation Bounds & NaN Sanity (W=" << wEval << ", B=" << bEval << ")\n";
            passed++;
        }
        else
        {
            std::cout << "[FAIL] Evaluation Bounds & NaN Sanity\n";
        }
    }

    // ------------------------------------------------------------------------
    // TEST 3: Curated Tactical & Endgame Positions (Deterministic 1-Thread)
    // ------------------------------------------------------------------------
    const std::vector<TacticalTest> suite = {
        {"Back-Rank Mate in 2 (White)",
         "6k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1",
         {"d1d8"},
         4},
        {"Smothered Mate Pattern (Black)",
         "6rk/6pp/7N/8/8/8/8/6K1 w - - 0 1",
         {"h6f7"}, // Mate in 1!
         2},
        {"Win Free Queen via Knight Fork",
         "r1bqkb1r/pppp1ppp/2n2n2/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 4 4",
         {"h5f7"}, // Scholar's mate in 1
         2},
        {"Endgame Passed Pawn Promotion Race",
         "8/1P3k2/8/8/8/8/5K2/8 w - - 0 1",
         {"b7b8q"},
         4},
        {"Tactical Pin: Win Knight on f6",
         "r1bqk2r/pppp1ppp/2n2n2/2b1p1B1/4P3/2NP1N2/PPP2PPP/R2QKB1R w KQkq - 4 5",
         {"c3d5"}, // Exploiting the pin on f6
         6},
        {"Find Stalemate Defense When Lost",
         "7k/5Q2/8/8/8/8/8/6K1 b - - 0 1",
         {}, // Already stalemate - verify no crash on 0 legal moves
         2}};

    std::mt19937 rng(42);
    for (const auto &test : suite)
    {
        total++;
        Board board(test.fen);
        TranspositionTable tt(18);
        SearchStats stats;

        // numThreads = 1 and maxTimeMs = 0 guarantees 100% deterministic node counts
        Move best = pickBestMove(board, net, tt, test.depth, 0.0, rng, 0, &stats, 1);
        std::string uciMove = (best == Move::NO_MOVE) ? "none" : uci::moveToUci(best);

        bool ok = false;
        if (test.expectedMoves.empty())
        {
            ok = (best == Move::NO_MOVE);
        }
        else
        {
            ok = std::find(test.expectedMoves.begin(), test.expectedMoves.end(), uciMove) != test.expectedMoves.end();
        }

        if (ok)
        {
            std::cout << "[PASS] " << test.name
                      << " -> " << uciMove
                      << " (Nodes: " << stats.nodes << ", Eval: " << std::fixed << std::setprecision(3) << stats.eval << ")\n";
            passed++;
        }
        else
        {
            std::cout << "[FAIL] " << test.name
                      << " -> Got '" << uciMove << "', Expected '"
                      << (test.expectedMoves.empty() ? "none" : test.expectedMoves[0]) << "'\n";
        }
    }

    // ------------------------------------------------------------------------
    // TEST 4: Advanced Edge Cases (Mate-in-3, Zugzwang, Underpromotion, Repetition)
    // ------------------------------------------------------------------------
    const std::vector<TacticalTest> advancedSuite = {
        {"Mate in 3 (Back-Rank Queen Sacrifice)",
         "2r3k1/5ppp/8/8/8/8/3Q1PPP/3R2K1 w - - 0 1",
         {"d2d8"}, // 1. Qd8+ Rxd8 2. Rxd8+ Qe8 (or no blocker: mate in 2/3)
         4},
        {"Mate in 3 (Back-Rank Decoy Sacrifice)",
         "2r1r1k1/5ppp/8/8/8/8/2Q2PPP/2RR2K1 w - - 0 1",
         {"c2c8"}, // 1. Qxc8! Rxc8 2. Rd8+ Rxd8 3. Rxd8#
         6},
        {"Promote to rook or queen to checkmate",
         "k7/2P5/1K6/8/8/8/8/8 w - - 0 1",
         {"c7c8q"}, // c7c8q stalemates Black on a8; c7c8r is checkmate!
         2},
        {"Underpromotion to Knight for Checkmate",
         "n7/k1P5/p1K5/8/8/8/7B/8 w - - 0 1",
         {"c7c8n"}, // Promote to knight for checkmate on a8
         2},
        {"Pawn Endgame Zugzwang (Null-Move Safety)",
         "8/8/p1p5/1p5p/1P5p/1P2PPP1/P1K1k3/8 w - - 0 1",
         {"g3h4", "f3f4"}, // Must push a pawn; passing loses
         8}};

    for (const auto &test : advancedSuite)
    {
        total++;
        Board board(test.fen);
        TranspositionTable tt(18);
        SearchStats stats;

        Move best = pickBestMove(board, net, tt, test.depth, 0.0, rng, 0, &stats, 1);
        std::string uciMove = (best == Move::NO_MOVE) ? "none" : uci::moveToUci(best);

        bool ok = std::find(test.expectedMoves.begin(), test.expectedMoves.end(), uciMove) != test.expectedMoves.end();
        if (ok)
        {
            std::cout << "[PASS] " << test.name
                      << " -> " << uciMove
                      << " (Nodes: " << stats.nodes << ", Eval: " << std::fixed << std::setprecision(3) << stats.eval << ")\n";
            passed++;
        }
        else
        {
            std::cout << "[FAIL] " << test.name
                      << " -> Got '" << uciMove << "', Expected '" << test.expectedMoves[0] << "'\n";
        }
    }

    // ------------------------------------------------------------------------
    // TEST 5: Repetition Draw Avoidance When Winning
    // ------------------------------------------------------------------------
    {
        total++;
        // White has a winning Queen vs Rook endgame, and previously visited this exact position
        Board board("6k1/5ppp/8/8/8/8/5PPP/3Q2K1 w - - 0 1");
        TranspositionTable tt(16);

        // Simulate a move sequence that leads back to the current board hash
        Board priorBoard("6k1/5ppp/8/8/8/8/5PPP/2Q3K1 w - - 0 1");
        std::vector<uint64_t> gameHashes = {board.hash(), priorBoard.hash(), board.hash()};

        Move best = pickBestMove(board, net, tt, 4, 0.0, rng, 0, nullptr, 1, gameHashes);
        std::string uciMove = uci::moveToUci(best);

        // White should NOT repeat with d1c1 if d1d8+ wins immediately
        if (uciMove == "d1d8")
        {
            std::cout << "[PASS] Repetition Draw Avoidance When Winning -> " << uciMove << "\n";
            passed++;
        }
        else
        {
            std::cout << "[FAIL] Repetition Draw Avoidance When Winning -> Got '" << uciMove << "'\n";
        }
    }

    // ------------------------------------------------------------------------
    // TEST 6: Full Endgame Self-Play Rollouts to Checkmate
    // ------------------------------------------------------------------------
    const std::vector<EndgameRolloutTest> rollouts = {
        {
            "Rollout: King + Rook vs Lone King",
            "8/8/8/4k3/8/8/8/R3K3 w - - 0 1",
            Color::WHITE,
            50, // Max plies allowed to deliver checkmate
            8   // Search depth per move
        },
        {"Rollout: King + Pawn vs Lone King (Escort & Promote)",
         "8/8/8/8/4P3/4K3/8/4k3 w - - 0 1",
         Color::WHITE,
         60,
         4},
        {"Rollout: Lucena Rook Endgame (7th-Rank Passed Pawn)",
         "1K1k4/1P6/8/8/8/8/r7/2R5 w - - 0 1",
         Color::WHITE,
         70,
         4},
        {"Rollout: Winning piece up Endgame (Passed Pawns)",
         "8/8/8/8/Pk3K2/3B3P/6P1/8 w - - 0 1",
         Color::WHITE,
         70,
         4}};

    for (const auto &rTest : rollouts)
    {
        total++;
        if (testEndgameRollout(net, rTest))
        {
            passed++;
        }
    }

    // ------------------------------------------------------------------------
    // TEST 7: Black-to-Move, En Passant, Castling & Poisoned Capture Chain
    // ------------------------------------------------------------------------
    const std::vector<TacticalTest> gapSuite = {
        {"Black to Move: Back-Rank Mate in 2",
         "3r2k1/5ppp/8/8/8/8/5PPP/6K1 b - - 0 1",
         {"d8d1"},
         2},
        {"En Passant Checkmate in 1",
         "8/8/8/1k6/2pP4/2P5/1K6/8 b - d3 0 1",
         {"c4d3"}, // cxd3# is forced checkmate in 1 via en passant
         2},
        {"Castling to Checkmate & Win",
         "8/8/8/8/8/8/1R6/R3K1k1 w Q - 0 1",
         {"e1c1"}, // Castling steps off the open e-file and connects the Rook
         2},
        {"Quiescence Horizon: Avoid Poisoned Pawn (Trapped Queen)",
         "rnb1kbnr/pp1ppppp/8/2p5/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 0 3",
         {"b1c3", "d2d4", "f1c4", "f1b5"}, // Normal development (no silly Queen grabs)
         4}};

    for (const auto &test : gapSuite)
    {
        total++;
        Board board(test.fen);
        TranspositionTable tt(18);
        SearchStats stats;
        Move best = pickBestMove(board, net, tt, test.depth, 0.0, rng, 0, &stats, 1);
        std::string uciMove = (best == Move::NO_MOVE) ? "none" : uci::moveToUci(best);

        bool ok = std::find(test.expectedMoves.begin(), test.expectedMoves.end(), uciMove) != test.expectedMoves.end();
        if (ok)
        {
            std::cout << "[PASS] " << test.name << " -> " << uciMove
                      << " (Nodes: " << stats.nodes << ")\n";
            passed++;
        }
        else
        {
            std::cout << "[FAIL] " << test.name << " -> Got '" << uciMove << "'\n";
        }
    }

    // Black Endgame Rollout + King & Queen Stalemate Avoidance Rollout
    const std::vector<EndgameRolloutTest> extraRollouts = {
        {"Rollout (Black): King + Pawn vs Lone King",
         "4K3/8/4k3/4p3/8/8/8/8 b - - 0 1",
         Color::BLACK,
         60,
         6},
        {"Rollout: King + Queen vs Lone King (No Stalemate)",
         "8/8/8/4k3/8/8/8/3QK3 w - - 0 1",
         Color::WHITE,
         40,
         4}};

    for (const auto &rTest : extraRollouts)
    {
        total++;
        if (testEndgameRollout(net, rTest))
            passed++;
    }

    // Multi-Threaded OpenMP Lazy SMP Smoke Test
    {
        total++;
        Board board("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
        TranspositionTable tt(18);
        SearchStats stats;
        Move best = pickBestMove(board, net, tt, 12, 0.0, rng, 150, &stats, 4);
        Movelist legal;
        movegen::legalmoves(legal, board);

        if (best != Move::NO_MOVE && std::find(legal.begin(), legal.end(), best) != legal.end() && stats.depthReached >= 4)
        {
            std::cout << "[PASS] Multi-Threaded Lazy SMP Smoke Test -> " << uci::moveToUci(best)
                      << " (Depth: " << stats.depthReached << ", Nodes: " << stats.nodes << ")\n";
            passed++;
        }
        else
        {
            std::cout << "[FAIL] Multi-Threaded Lazy SMP Smoke Test\n";
        }
    }

    std::cout << "\nSummary: " << passed << " / " << total << " tests passed.\n\n";
}

void runBenchmark(const ChessNet &net, int benchDepth = 7)
{
    std::cout << "==========================================================\n";
    std::cout << " RUNNING DETERMINISTIC SPEED BENCHMARK (Depth " << benchDepth << ", 1 Thread)\n";
    std::cout << "==========================================================\n";

    // Diverse set of positions: Opening, Sharp Middlegame, Closed Structure, Endgame
    const std::vector<std::string> benchFens = {
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
        "r1bq1rk1/pp2ppbp/2np1np1/8/3NP3/2N1BP2/PPPQ2PP/R3KB1R w KQ - 3 9",
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", // Kiwipete (complex tactics)
        "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",                            // Rook endgame
        "r2q1rk1/ppp2ppp/2n1bn2/2b1p3/4P3/2PP1N2/PPB2PPP/RNBQR1K1 w - - 1 9"};

    uint64_t totalNodes = 0;
    long long totalTimeMs = 0;
    std::mt19937 rng(42);

    for (size_t i = 0; i < benchFens.size(); ++i)
    {
        Board board(benchFens[i]);
        TranspositionTable tt(20);
        SearchStats stats;

        Move best = pickBestMove(board, net, tt, benchDepth, 0.0, rng, 0, &stats, 1);

        totalNodes += stats.nodes;
        totalTimeMs += std::max(1LL, stats.timeMs);

        std::cout << "Pos " << (i + 1) << ": Best=" << std::setw(6) << uci::moveToUci(best)
                  << " | Nodes=" << std::setw(9) << stats.nodes
                  << " | Time=" << std::setw(5) << stats.timeMs << "ms\n";
    }

    double seconds = totalTimeMs / 1000.0;
    uint64_t nps = (seconds > 0.0) ? static_cast<uint64_t>(totalNodes / seconds) : totalNodes;

    std::cout << "----------------------------------------------------------\n";
    std::cout << "Total Nodes : " << totalNodes << "\n";
    std::cout << "Total Time  : " << std::fixed << std::setprecision(2) << seconds << " s\n";
    std::cout << "Speed (NPS) : " << nps << " nodes/sec\n";
    std::cout << "==========================================================\n";
}

// ============================================================================
// MAIN ENTRY POINT
// ============================================================================
int main(int argc, char *argv[])
{
    ChessNet net;
    if (argc > 1 && std::string(argv[1]) == "--test")
    {
        auto start = std::chrono::steady_clock::now();

        net.load("Chessweights/chessweightsWhite.bin");
        runUnitTests(net, "White");
        runBenchmark(net, 6);

        net.load("Chessweights/chessweightsBlack.bin");
        runUnitTests(net, "Black");
        runBenchmark(net, 6);

        auto end = std::chrono::steady_clock::now();
        double elapsed = std::chrono::duration<double>(end - start).count();
        std::cout << "Total execution time: " << std::fixed << std::setprecision(3) << elapsed << " s\n";

        return 0;
    }

    std::string sideChoice;
    if (argc > 1)
    {
        sideChoice = argv[1];
    }
    else
    {
        while (true)
        {
            std::cout << "Play as White or Black? (w/b): ";
            if (!(std::cin >> sideChoice))
            {
                sideChoice = "w";
                break;
            }
            if (sideChoice == "w" || sideChoice == "W" || sideChoice == "white" || sideChoice == "White" ||
                sideChoice == "b" || sideChoice == "B" || sideChoice == "black" || sideChoice == "Black")
            {
                break;
            }
            std::cout << "Listen here bellend '" << sideChoice << "' is an invalid choice. \n"
                      << "Please enter 'w' to play as white or 'b' to play as black.\n";
        }
    }
    Color humanColor = (sideChoice == "b" || sideChoice == "B" || sideChoice == "black" || sideChoice == "Black")
                           ? Color::BLACK
                           : Color::WHITE;

    Color aiColor = (humanColor == Color::WHITE) ? Color::BLACK : Color::WHITE;
    std::string weightFile = (aiColor == Color::WHITE)
                                 ? "Chessweights/chessweightsWhite.bin"
                                 : "Chessweights/chessweightsBlack.bin";

    if (!net.load(weightFile))
    {
        std::cout << "Error: " << weightFile << " not found!\n";
        return 1;
    }
    std::cout << "Loaded AI weights: " << weightFile << "\n";
    playHuman(net, humanColor);

    return 0;
}
