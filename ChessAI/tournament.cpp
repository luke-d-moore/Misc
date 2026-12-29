#include <iostream>
#include <vector>
#include <array>
#include <cmath>
#include <random>
#include <fstream>
#include <string>
#include <algorithm>
#include <chrono>
#include <iomanip>
#include <filesystem>
#include <cstdint>
#include <cstring>
#include <atomic>
#include <omp.h>
#include "chess.hpp"
#include "engine.hpp"

using namespace chess;
namespace fs = std::filesystem;

// ============================================================================
// 3. TOURNAMENT RUNNER
// ============================================================================
struct OpeningRecord
{
    int wWins = 0, wDraws = 0, wLosses = 0;
    int bWins = 0, bDraws = 0, bLosses = 0;
};

struct Participant
{
    std::string name;
    ChessNet net;
    int wins = 0;
    int draws = 0;
    int losses = 0;
    double points = 0.0;
    std::vector<OpeningRecord> openingStats; // <-- Add this
};

const std::vector<OpeningLine> TOURNAMENT_OPENINGS = {
    {"King's Gambit Accepted", {"e2e4", "e7e5", "f2f4", "e5f4"}},
    {"King's Gambit Declined", {"e2e4", "e7e5", "f2f4", "b8c6"}},
    {"Smith-Morra Gambit Accepted", {"e2e4", "c7c5", "d2d4", "c5d4", "c2c3", "d4c3", "b1c3"}},
    {"Queen's Gambit Accepted", {"d2d4", "d7d5", "c2c4", "d5c4"}},
    {"Queen's Gambit Declined", {"d2d4", "d7d5", "c2c4", "e7e6"}},
    {"Italian Game: Two Knights", {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "g8f6"}},
    {"Open Sicilian", {"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "f3d4"}},
    {"French Defense: Classical", {"e2e4", "e7e6", "d2d4", "d7d5", "b1c3", "g8f6"}},
    {"King's Indian Defense", {"d2d4", "g8f6", "c2c4", "g7g6", "b1c3", "f8g7"}},
    {"Caro-Kann: Classical", {"e2e4", "c7c6", "d2d4", "d7d5", "b1c3", "d5e4", "c3e4"}},
    {"English Opening", {"c2c4", "e7e5", "b1c3", "g8f6"}},
    {"Ruy Lopez: Closed", {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "g8f6", "e1g1"}},
    {"Nimzo-Indian Defense", {"d2d4", "g8f6", "c2c4", "e7e6", "b1c3", "f8b4"}},
    {"Standard position", {}}};

struct ScheduledGame
{
    int whiteIdx;
    int blackIdx;
    int openingIdx;
    int roundIdx;
};

int playSingleGame(const ChessNet &whiteNet, const ChessNet &blackNet, int openingIdx,
                   int roundIdx, int searchDepth, std::vector<std::string> &sanMoves,
                   GameResultReason &outReason)
{
    Board board;
    sanMoves.clear();
    std::vector<uint64_t> gameHashes;

    for (const auto &uciStr : TOURNAMENT_OPENINGS[openingIdx].moves)
    {
        Move m = uci::uciToMove(board, uciStr);
        if (m != Move::NO_MOVE)
        {
            gameHashes.push_back(board.hash());
            sanMoves.push_back(uci::moveToSan(board, m));
            board.makeMove(m);
        }
    }

    TranspositionTable whiteTT(17);
    TranspositionTable blackTT(17);
    std::mt19937 rng(12345 + roundIdx * 9973 + openingIdx * 101);

    int ply = 0;
    const int maxPlies = 400;

    while (board.isGameOver().first == GameResultReason::NONE && ply < maxPlies)
    {
        bool whiteTurn = (board.sideToMove() == Color::WHITE);
        double epsilon = (roundIdx > 0 && ply < 6) ? 0.05 : 0.0;

        Move m = whiteTurn
                     ? pickBestMove(board, whiteNet, whiteTT, searchDepth, epsilon, rng, 0, nullptr, 1, gameHashes)
                     : pickBestMove(board, blackNet, blackTT, searchDepth, epsilon, rng, 0, nullptr, 1, gameHashes);

        if (m == Move::NO_MOVE)
            break;

        gameHashes.push_back(board.hash());
        sanMoves.push_back(uci::moveToSan(board, m));
        board.makeMove(m);
        ++ply;
    }

    auto [reason, result] = board.isGameOver();
    outReason = reason;

    if (result == GameResult::LOSE)
    {
        return (board.sideToMove() == Color::BLACK) ? 1 : -1;
    }
    return 0;
}

// Returns: +1 if White won, -1 if Black won, 0 if Draw, and populates sanMoves

void saveTournamentGamePGN(int gameNum, const std::string &whiteName, const std::string &blackName,
                           const std::string &openingName, int searchDepth, int outcome,
                           const std::vector<std::string> &sanMoves)
{
    fs::create_directories("Tournament_Games");
    std::string resultStr = (outcome == 1) ? "1-0" : (outcome == -1) ? "0-1"
                                                                     : "1/2-1/2";

    // Clean filenames for readability (strip .bin)
    std::string wClean = fs::path(whiteName).stem().string();
    std::string bClean = fs::path(blackName).stem().string();

    char filename[256];
    std::snprintf(filename, sizeof(filename), "Tournament_Games/game_%03d_%s_vs_%s.pgn",
                  gameNum, wClean.c_str(), bClean.c_str());

    std::ofstream out(filename);
    if (!out)
        return;

    out << "[Event \"ChessNet Depth-" << searchDepth << " Round-Robin\"]\n";
    out << "[Round \"" << gameNum << "\"]\n";
    out << "[White \"" << wClean << "\"]\n";
    out << "[Black \"" << bClean << "\"]\n";
    out << "[Opening \"" << openingName << "\"]\n";
    out << "[Result \"" << resultStr << "\"]\n\n";

    for (size_t i = 0; i < sanMoves.size(); i += 2)
    {
        int moveNum = static_cast<int>(i / 2) + 1;
        out << moveNum << ". " << sanMoves[i];
        if (i + 1 < sanMoves.size())
        {
            out << " " << sanMoves[i + 1];
        }
        out << ((moveNum % 8 == 0) ? "\n" : " ");
    }
    out << "\n"
        << resultStr << "\n";
}

int main(int argc, char *argv[])
{
    int searchDepth = 10;
    std::vector<std::string> files;
    // Parse optional depth flag and filenames
    for (int i = 1; i < argc; ++i)
    {
        std::string arg = argv[i];
        if (arg.rfind("--depth=", 0) == 0)
        {
            searchDepth = std::stoi(arg.substr(8));
        }
        else
        {
            files.push_back(arg);
        }
    }
    // Auto-discover all chessweights*.bin files in current directory if none specified
    if (files.empty())
    {
        for (const auto &entry : fs::directory_iterator("."))
        {
            if (!entry.is_regular_file())
                continue;
            std::string fname = entry.path().filename().string();
            if (fname.rfind("chessweightsDepth", 0) == 0 && entry.path().extension() == ".bin")
            {
                files.push_back(fname);
            }
        }
        std::sort(files.begin(), files.end());
    }
    if (files.size() < 2)
    {
        std::cerr << "Error: Found fewer than 2 weight files. Place chessweights*.bin files in this directory or pass them as arguments.\n";
        return 1;
    }
    std::vector<Participant> players;

    for (const auto &f : files)
    {
        Participant p;
        p.name = f;
        if (!p.net.load(f))
        {
            std::cerr << "Warning: Failed to load " << f << ", skipping.\n";
            continue;
        }
        p.openingStats.resize(TOURNAMENT_OPENINGS.size()); // <-- Add this
        players.push_back(std::move(p));
    }

    int N = static_cast<int>(players.size());
    std::cout << "Loaded " << N << " models for Round-Robin Tournament (Search Depth: " << searchDepth << ")\n";
    std::cout << "Using " << omp_get_max_threads() << " CPU threads.\n\n";
    // Schedule 10 games per pair (5 openings x 2 colors)

    const int numRounds = 5; // 5 White + 5 Black per opening (10 games per opening)
    std::vector<ScheduledGame> schedule;
    for (int r = 0; r < numRounds; ++r)
    {
        for (int i = 0; i < N; ++i)
        {
            for (int j = i + 1; j < N; ++j)
            {
                for (int op = 0; op < static_cast<int>(OPENINGS.size()); ++op)
                {
                    schedule.push_back({i, j, op, r}); // i as White, j as Black
                    schedule.push_back({j, i, op, r}); // j as White, i as Black
                }
            }
        }
    }
    int totalGames = static_cast<int>(schedule.size());
    int gamesPerPair = static_cast<int>(TOURNAMENT_OPENINGS.size()) * 2 * numRounds;
    int gamesPerPlayer = (N - 1) * gamesPerPair;
    std::cout << "Total games scheduled: " << totalGames
              << " (" << gamesPerPlayer << " games per model)\n\n";

    std::vector<std::vector<double>> h2hPoints(N, std::vector<double>(N, 0.0));
    std::atomic<int> completed{0};
    auto startTime = std::chrono::steady_clock::now();

    int drawMaxPlies = 0;
    int drawFiftyMove = 0;
    int drawRepetition = 0;
    int drawStalemate = 0;
    int drawInsufficient = 0;

#pragma omp parallel for schedule(dynamic, 1)
    for (int g = 0; g < totalGames; ++g)
    {
        const auto &game = schedule[g];
        std::vector<std::string> sanMoves;
        GameResultReason reason = GameResultReason::NONE;
        int outcome = playSingleGame(players[game.whiteIdx].net, players[game.blackIdx].net,
                                     game.openingIdx, game.roundIdx, searchDepth, sanMoves, reason);

#pragma omp critical
        {
            if (outcome == 0)
            {
                if (reason == GameResultReason::NONE)
                    drawMaxPlies++;
                else if (reason == GameResultReason::FIFTY_MOVE_RULE)
                    drawFiftyMove++;
                else if (reason == GameResultReason::THREEFOLD_REPETITION)
                    drawRepetition++;
                else if (reason == GameResultReason::STALEMATE)
                    drawStalemate++;
                else if (reason == GameResultReason::INSUFFICIENT_MATERIAL)
                    drawInsufficient++;
            }

            saveTournamentGamePGN(g + 1,
                                  players[game.whiteIdx].name,
                                  players[game.blackIdx].name,
                                  TOURNAMENT_OPENINGS[game.openingIdx].name,
                                  searchDepth,
                                  outcome,
                                  sanMoves);

            if (outcome == 1)
            {
                players[game.whiteIdx].wins++;
                players[game.whiteIdx].points += 1.0;
                players[game.whiteIdx].openingStats[game.openingIdx].wWins++; // <-- Add

                players[game.blackIdx].losses++;
                players[game.blackIdx].openingStats[game.openingIdx].bLosses++; // <-- Add

                h2hPoints[game.whiteIdx][game.blackIdx] += 1.0;
            }
            else if (outcome == -1)
            {
                players[game.blackIdx].wins++;
                players[game.blackIdx].points += 1.0;
                players[game.blackIdx].openingStats[game.openingIdx].bWins++; // <-- Add

                players[game.whiteIdx].losses++;
                players[game.whiteIdx].openingStats[game.openingIdx].wLosses++; // <-- Add

                h2hPoints[game.blackIdx][game.whiteIdx] += 1.0;
            }
            else
            {
                players[game.whiteIdx].draws++;
                players[game.whiteIdx].points += 0.5;
                players[game.whiteIdx].openingStats[game.openingIdx].wDraws++; // <-- Add

                players[game.blackIdx].draws++;
                players[game.blackIdx].points += 0.5;
                players[game.blackIdx].openingStats[game.openingIdx].bDraws++; // <-- Add

                h2hPoints[game.whiteIdx][game.blackIdx] += 0.5;
                h2hPoints[game.blackIdx][game.whiteIdx] += 0.5;
            }

            int done = ++completed;
            if (done % 10 == 0 || done == totalGames)
            {
                auto now = std::chrono::steady_clock::now();
                long long secs = std::chrono::duration_cast<std::chrono::seconds>(now - startTime).count();
                std::cout << "\rProgress: " << done << " / " << totalGames
                          << " games completed (" << secs << "s)..." << std::flush;
            }
        }
    }

    // Sort standings by points descending
    std::vector<int> order(N);
    for (int i = 0; i < N; ++i)
        order[i] = i;
    std::sort(order.begin(), order.end(), [&](int a, int b)
              {
if (players[a].points != players[b].points) return players[a].points > players[b].points;
return players[a].wins > players[b].wins; });
    std::cout << "\n\n=========================================================================================\n";
    std::cout << "                                FINAL TOURNAMENT STANDINGS                               \n";
    std::cout << "=========================================================================================\n";
    std::cout << std::left << std::setw(5) << "Rank"
              << std::setw(36) << "Model File"
              << std::right << std::setw(8) << "Points"
              << std::setw(8) << "Win%"
              << std::setw(7) << "W"
              << std::setw(7) << "D"
              << std::setw(7) << "L"
              << std::setw(10) << "Rel Elo" << "\n";
    std::cout << "-----------------------------------------------------------------------------------------\n";
    for (int rank = 0; rank < N; ++rank)
    {
        int idx = order[rank];
        const auto &p = players[idx];
        double pct = (100.0 * p.points) / gamesPerPlayer;
        double scoreFrac = std::clamp(p.points / gamesPerPlayer, 0.001, 0.999);
        double relElo = -400.0 * std::log10((1.0 / scoreFrac) - 1.0);
        std::cout << std::left << std::setw(5) << (rank + 1)
                  << std::setw(36) << p.name
                  << std::right << std::fixed << std::setprecision(1) << std::setw(8) << p.points
                  << std::setprecision(1) << std::setw(7) << pct << "%"
                  << std::setw(7) << p.wins
                  << std::setw(7) << p.draws
                  << std::setw(7) << p.losses
                  << std::showpos << std::setprecision(0) << std::setw(10) << relElo << std::noshowpos << "\n";
    }
    std::cout << "=========================================================================================\n";

    // <--- PASTE OVERALL DRAW BREAKDOWN HERE --->
    std::cout << "\nOVERALL DRAW BREAKDOWN:\n"
              << "  Max Plies Hit:        " << drawMaxPlies << "\n"
              << "  Threefold Repetition: " << drawRepetition << "\n"
              << "  50-Move Rule:         " << drawFiftyMove << "\n"
              << "  Stalemate:            " << drawStalemate << "\n"
              << "  Insufficient Mat.:    " << drawInsufficient << "\n";

    // Print Head-to-Head Cross-Table (out of 10 points per pairing)
    std::cout << "\nHEAD-TO-HEAD MATRIX (Points out of " << gamesPerPair << ".0 per opponent; row vs column):\n";
    std::cout << std::setw(36) << " ";
    for (int c = 0; c < N; ++c)
    {
        std::cout << std::setw(6) << ("#" + std::to_string(c + 1));
    }
    std::cout << "\n";
    for (int r = 0; r < N; ++r)
    {
        int rIdx = order[r];
        std::cout << std::left << std::setw(4) << ("#" + std::to_string(r + 1))
                  << std::setw(32) << players[rIdx].name;
        for (int c = 0; c < N; ++c)
        {
            int cIdx = order[c];
            if (rIdx == cIdx)
            {
                std::cout << std::right << std::setw(6) << "-";
            }
            else
            {
                std::cout << std::right << std::fixed << std::setprecision(1) << std::setw(6) << h2hPoints[rIdx][cIdx];
            }
        }
        std::cout << "\n";
    }

    std::cout << "\n=========================================================================================\n";
    std::cout << "                          OPENING PERFORMANCE BREAKDOWN BY MODEL                         \n";
    std::cout << "=========================================================================================\n";

    for (int rank = 0; rank < N; ++rank)
    {
        int idx = order[rank];
        const auto &p = players[idx];
        std::cout << "\n#" << (rank + 1) << " " << p.name
                  << " (Total: " << std::fixed << std::setprecision(1) << p.points << " pts)\n";

        for (size_t op = 0; op < OPENINGS.size(); ++op)
        {
            const auto &rec = p.openingStats[op];
            double wPts = rec.wWins + 0.5 * rec.wDraws;
            double bPts = rec.bWins + 0.5 * rec.bDraws;
            double opTotal = wPts + bPts;

            std::cout << "    " << std::left << std::setw(30) << TOURNAMENT_OPENINGS[op].name
                      << " | Total: " << std::right << std::setw(4) << opTotal << " pts\n";
            std::cout << "        White: W " << std::setw(2) << rec.wWins
                      << "  D " << std::setw(2) << rec.wDraws
                      << "  L " << std::setw(2) << rec.wLosses
                      << "  (" << std::setw(4) << wPts << " pts)\n";
            std::cout << "        Black: W " << std::setw(2) << rec.bWins
                      << "  D " << std::setw(2) << rec.bDraws
                      << "  L " << std::setw(2) << rec.bLosses
                      << "  (" << std::setw(4) << bPts << " pts)\n";
        }
    }
    std::cout << "=========================================================================================\n";

    return 0;
}
