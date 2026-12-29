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

struct SelfPlayGameResult
{
    std::vector<Board> history;
    std::vector<bool> wasRandomMove;
    double outcome = 0.0;
    int winner = 0;
};
void runSelfPlay(ChessNet &net, int numGames)
{
    int whiteWins = 0, blackWins = 0, draws = 0;
    const int batchSize = omp_get_max_threads() * 5;
    const int depth = 8;
    uint32_t baseSeed = std::random_device{}();
    net.syncFloatWeights();
    std::filesystem::create_directories("Chessweights");

    std::cout << "Running parallel self-play across " << omp_get_max_threads() << " CPU threads...\n";
    auto startTime = std::chrono::steady_clock::now();
    for (int batchStart = 1; batchStart <= numGames; batchStart += batchSize)
    {
        int currentBatch = std::min(batchSize, numGames - batchStart + 1);
        std::vector<SelfPlayGameResult> batchResults(currentBatch);
        double batchEps = std::max(0.01, 0.04 * (1.0 - static_cast<double>(batchStart) / numGames));
#pragma omp parallel for schedule(dynamic, 1)
        for (int b = 0; b < currentBatch; ++b)
        {
            int gameIdx = batchStart + b;
            std::mt19937 rng(baseSeed + gameIdx * 7919);
            TranspositionTable tt(17);
            Board board;
            SelfPlayGameResult res;
            std::vector<uint64_t> gameHashes;

            res.history.reserve(220);
            res.wasRandomMove.reserve(220);
            gameHashes.push_back(board.hash());

            // Seed 80% of training games with one of the curated openings
            if (gameIdx % 5 != 0)
            {
                const auto &line = OPENINGS[gameIdx % OPENINGS.size()];
                for (const auto &uciStr : line.moves)
                {
                    Move m = uci::uciToMove(board, uciStr);
                    if (m != Move::NO_MOVE)
                    {
                        bool irreversible = board.isCapture(m) || (board.at(m.from()).type() == PieceType::PAWN);
                        board.makeMove(m);
                        res.history.push_back(board);
                        res.wasRandomMove.push_back(true); // Don't backpropagate forced book moves
                        if (irreversible)
                            gameHashes.clear();
                        gameHashes.push_back(board.hash());
                    }
                }
            }

            double eps = std::max(0.01, 0.04 * (1.0 - static_cast<double>(gameIdx) / numGames));
            std::uniform_real_distribution<double> prob(0.0, 1.0);
            while (board.isGameOver().first == GameResultReason::NONE && res.history.size() < 220)
            {
                bool isRandom = (prob(rng) < eps);
                Move m;
                if (isRandom)
                {
                    Movelist moves;
                    movegen::legalmoves(moves, board);
                    std::uniform_int_distribution<size_t> idx(0, moves.size() - 1);
                    m = moves[idx(rng)];
                }
                else
                {
                    m = pickBestMove(board, net, tt, depth, 0.0, rng, 0, nullptr, 1, gameHashes);
                }
                bool irreversible = board.isCapture(m) || (board.at(m.from()).type() == PieceType::PAWN);
                board.makeMove(m);
                res.history.push_back(board);
                res.wasRandomMove.push_back(isRandom);
                if (irreversible)
                    gameHashes.clear();
                gameHashes.push_back(board.hash());
            }
            auto [reason, result] = board.isGameOver();
            if (result == GameResult::LOSE)
            {
                bool whiteWon = (board.sideToMove() == Color::BLACK);
                double speedBonus = (res.history.size() < 80) ? 1.0 : 0.92;
                res.outcome = (whiteWon ? 1.0 : -1.0) * speedBonus;
                res.winner = whiteWon ? 1 : -1;
            }
            else if (reason == GameResultReason::NONE)
            {
                double eval = net.evaluateHybrid(board);
                if (eval > 0.65)
                {
                    res.outcome = 0.85;
                    res.winner = 1;
                }
                else if (eval < -0.65)
                {
                    res.outcome = -0.85;
                    res.winner = -1;
                }
                else
                {
                    res.outcome = 0.0;
                    res.winner = 0;
                }
            }
            else
            {
                res.outcome = 0.0;
                res.winner = 0;
            }
            batchResults[b] = std::move(res);
        }
        for (int b = 0; b < currentBatch; ++b)
        {
            const auto &res = batchResults[b];
            if (res.winner == 1)
                whiteWins++;
            else if (res.winner == -1)
                blackWins++;
            else
                draws++;
            for (size_t i = 0; i < res.history.size(); ++i)
            {
                if (res.wasRandomMove[i])
                    continue;
                double discount = std::pow(0.99, res.history.size() - 1 - i);
                net.trainPosition(res.history[i], res.outcome * discount, 0.0005);
            }
        }
        // Sync updated double weights into fast float inference arrays for the next batch
        net.syncFloatWeights();
        int completed = batchStart + currentBatch - 1;
        auto now = std::chrono::steady_clock::now();
        long long totalSecs = std::chrono::duration_cast<std::chrono::seconds>(now - startTime).count();
        long long hrs = totalSecs / 3600;
        long long mins = (totalSecs % 3600) / 60;
        long long secs = totalSecs % 60;

        std::cout << "[Stage 2 - Self-Play] Game " << completed << "/" << numGames
                  << " | W: " << whiteWins << " B: " << blackWins << " D: " << draws
                  << " | Eps: " << std::fixed << std::setprecision(3) << batchEps
                  << " | Time: "
                  << std::setfill('0') << std::setw(2) << hrs << ":"
                  << std::setfill('0') << std::setw(2) << mins << ":"
                  << std::setfill('0') << std::setw(2) << secs << "\n";

        // Save both the rolling latest file and the game-count snapshot
        net.save("chess_weights.bin");
        if (completed == batchSize*5 || completed == batchSize*10 || completed == batchSize*15 || completed == numGames)
        {
            net.save("Chessweights/chessweightsDepth" + std::to_string(depth) + "_" + std::to_string(completed) + "-new_games.bin");
        }
    }
}
// ============================================================================
// MAIN ENTRY POINT
// ============================================================================
int main(int argc, char *argv[])
{
    ChessNet net;
    if (!net.load("chess_weights.bin"))
    {
        std::cout << "No chess_weights.bin found. Starting fresh from Stage 1...\n";
        std::ifstream pgnFile("games.pgn");
        if (pgnFile)
        {
            std::cout << "Training on Tal, Morphy, Fischer, Kasparov, Alekhine & Polgar winning games...\n";
            PGNTrainer trainer(net, 50000);
            pgn::StreamParser parser(pgnFile);
            parser.readGames(trainer);
            net.syncFloatWeights();
            std::cout << "Stage 1 complete (" << trainer.gamesProcessed << " legend wins processed).\n";
            net.save("chess_weights.bin");
        }
        else
        {
            std::cout << "games.pgn not found—starting Stage 2 with random weights.\n";
        }
    }
    else
    {
        std::cout << "Loaded existing chess_weights.bin! Skipping Stage 1 and resuming self-play...\n";
    }
    std::cout << "Starting Stage 2: Self-Play Reinforcement Learning...\n";
    runSelfPlay(net, omp_get_max_threads() * 100);
    net.save("chess_weights.bin");
    std::cout << "All training complete!\n";

    return 0;
}
