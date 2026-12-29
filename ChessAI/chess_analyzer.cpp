#include <iostream>
#include <vector>
#include <array>
#include <cmath>
#include <random>
#include <fstream>
#include <string>
#include <sstream>
#include <algorithm>
#include <cstdio>
#include <chrono>
#include <iomanip>
#include <cstdint>
#include <cstring>
#include <atomic>
#include <omp.h>
#include "chess.hpp"
#include "engine.hpp"

using namespace chess;

// ============================================================================
// 4. MULTI-PV LAZY SMP ANALYSIS ENGINE WITH ASPIRATION WINDOWS
// ============================================================================
struct AnalyzedLine
{
    Move move = Move::NO_MOVE;
    std::string san;
    double score = 0.0;
    std::vector<std::string> pv;
};

std::string formatEvalScore(double score)
{
    if (std::abs(score) > 1.0)
    {
        return (score > 0) ? "+MATE" : "-MATE";
    }
    double clamped = std::clamp(score, -0.995, 0.995);
    double pawnUnits = 5.0 * std::atanh(clamped);
    std::ostringstream oss;
    oss << std::showpos << std::fixed << std::setprecision(2) << pawnUnits
        << " (" << std::setprecision(3) << score << ")";
    return oss.str();
}

// Reconstructs the Principal Variation by walking TT best-moves from the root
std::vector<std::string> extractPVFromTT(const Board &rootBoard, Move rootMove, const TranspositionTable &tt, int maxLen = 16)
{
    std::vector<std::string> pv;
    if (rootMove == Move::NO_MOVE)
        return pv;

    Board b = rootBoard;
    std::vector<uint64_t> seenHashes;
    Move currMove = rootMove;

    for (int i = 0; i < maxLen; ++i)
    {
        Movelist legal;
        movegen::legalmoves(legal, b);
        if (std::find(legal.begin(), legal.end(), currMove) == legal.end())
            break;

        pv.push_back(uci::moveToSan(b, currMove));
        b.makeMove(currMove);

        uint64_t h = b.hash();
        if (std::find(seenHashes.begin(), seenHashes.end(), h) != seenHashes.end())
            break;
        seenHashes.push_back(h);

        double dummyScore = 0.0;
        Move nextMove = Move::NO_MOVE;
        tt.probe(h, 0, -2.0, 2.0, dummyScore, nextMove);
        if (nextMove == Move::NO_MOVE)
            break;
        currMove = nextMove;
    }

    return pv;
}

void analyzePosition(const Board &board, const ChessNet &net, TranspositionTable &tt,
                     int maxDepth, int maxTimeMs, int multiPV)
{
    initLMR();

    Movelist rootMoves;
    movegen::legalmoves(rootMoves, board);
    if (rootMoves.empty())
    {
        std::cout << "No legal moves in this position (Game Over).\n";
        return;
    }

    int numLines = std::min(multiPV, static_cast<int>(rootMoves.size()));
    bool isWhite = (board.sideToMove() == Color::WHITE);
    int numThreads = std::max(1, omp_get_max_threads());

    std::vector<AnalyzedLine> sharedBestLines;
    for (const auto &m : rootMoves)
    {
        sharedBestLines.push_back({m, uci::moveToSan(board, m), isWhite ? -2.0 : 2.0, {}});
    }

    auto startTime = std::chrono::steady_clock::now();
    auto deadline = startTime + std::chrono::milliseconds(maxTimeMs);
    std::atomic<bool> globalStop{false};
    std::atomic<uint64_t> globalNodes{0};
    int highestPrintedDepth = 0;

    std::cout << "Analyzing on " << numThreads << " CPU threads...\n"
              << std::flush;

#pragma omp parallel num_threads(numThreads)
    {
        int tid = omp_get_thread_num();
        SearchControl sc;
        uint64_t lastSyncedNodes = 0;

        auto syncNodes = [&]()
        {
            uint64_t delta = sc.nodes - lastSyncedNodes;
            if (delta > 0)
            {
                globalNodes.fetch_add(delta, std::memory_order_relaxed);
                lastSyncedNodes = sc.nodes;
            }
        };

        if (maxTimeMs > 0)
        {
            sc.useTimeLimit = true;
            sc.deadline = deadline;
        }

        std::vector<AnalyzedLine> localBestLines = sharedBestLines;
        if (tid > 0 && localBestLines.size() > 2)
        {
            std::mt19937 rng(1337 + tid * 97);
            std::shuffle(localBestLines.begin() + 1, localBestLines.end(), rng);
        }

        int startDepth = (tid == 0) ? 1 : 1 + (tid % 4);
        double prevBestScore = 0.0;
        std::vector<uint64_t> hashPath;

        for (int d = startDepth; d <= maxDepth; ++d)
        {
            if (globalStop.load(std::memory_order_relaxed))
                break;

            std::vector<AnalyzedLine> iterLines;
            std::vector<Move> excludedMoves;

            for (int pvIdx = 0; pvIdx < numLines; ++pvIdx)
            {
                double delta = 0.04;
                double aspAlpha = -2.0;
                double aspBeta = 2.0;
                if (numLines == 1 && d >= 5 && std::abs(prevBestScore) < 0.9)
                {
                    aspAlpha = std::max(-2.0, prevBestScore - delta);
                    aspBeta = std::min(2.0, prevBestScore + delta);
                }

                double bestScore = isWhite ? -2.0 : 2.0;
                Move bestMove = Move::NO_MOVE;

                while (true)
                {
                    double alpha = aspAlpha;
                    double beta = aspBeta;
                    bestScore = isWhite ? -2.0 : 2.0;
                    bestMove = Move::NO_MOVE;
                    bool searchedFirst = false;

                    for (const auto &candidate : localBestLines)
                    {
                        Move m = candidate.move;
                        if (std::find(excludedMoves.begin(), excludedMoves.end(), m) != excludedMoves.end())
                        {
                            continue;
                        }

                        Board bCopy = board;
                        bCopy.makeMove(m);
                        hashPath.clear();
                        hashPath.push_back(board.hash());
                        double score;

                        if (!searchedFirst)
                        {
                            score = alphaBeta(bCopy, net, tt, sc, hashPath, d - 1, 1, alpha, beta, true);
                            searchedFirst = true;
                        }
                        else if (isWhite)
                        {
                            score = alphaBeta(bCopy, net, tt, sc, hashPath, d - 1, 1, alpha, alpha + 1e-5, true);
                            if (!sc.stop && score > alpha)
                            {
                                score = alphaBeta(bCopy, net, tt, sc, hashPath, d - 1, 1, alpha, beta, true);
                            }
                        }
                        else
                        {
                            score = alphaBeta(bCopy, net, tt, sc, hashPath, d - 1, 1, beta - 1e-5, beta, true);
                            if (!sc.stop && score < beta)
                            {
                                score = alphaBeta(bCopy, net, tt, sc, hashPath, d - 1, 1, alpha, beta, true);
                            }
                        }

                        syncNodes();

                        if (sc.stop || globalStop.load(std::memory_order_relaxed))
                            break;

                        if (bestMove == Move::NO_MOVE || (isWhite ? (score > bestScore) : (score < bestScore)))
                        {
                            bestScore = score;
                            bestMove = m;
                        }

                        if (isWhite)
                            alpha = std::max(alpha, bestScore);
                        else
                            beta = std::min(beta, bestScore);
                    }

                    if (sc.stop || globalStop.load(std::memory_order_relaxed) || bestMove == Move::NO_MOVE)
                        break;

                    if (bestScore <= aspAlpha && aspAlpha > -2.0)
                    {
                        delta *= 3.0;
                        aspAlpha = (delta > 0.5) ? -2.0 : std::max(-2.0, prevBestScore - delta);
                    }
                    else if (bestScore >= aspBeta && aspBeta < 2.0)
                    {
                        delta *= 3.0;
                        aspBeta = (delta > 0.5) ? 2.0 : std::min(2.0, prevBestScore + delta);
                    }
                    else
                    {
                        break;
                    }
                }

                if (sc.stop || globalStop.load(std::memory_order_relaxed) || bestMove == Move::NO_MOVE)
                    break;

                excludedMoves.push_back(bestMove);
                AnalyzedLine line;
                line.move = bestMove;
                line.san = uci::moveToSan(board, bestMove);
                line.score = bestScore;
                line.pv = extractPVFromTT(board, bestMove, tt, 16);
                iterLines.push_back(line);
            }

            if (sc.stop || globalStop.load(std::memory_order_relaxed))
                break;

            std::sort(iterLines.begin(), iterLines.end(), [isWhite](const AnalyzedLine &a, const AnalyzedLine &b)
                      { return isWhite ? (a.score > b.score) : (a.score < b.score); });

            if (!iterLines.empty())
                prevBestScore = iterLines[0].score;

            std::vector<AnalyzedLine> nextOrder = iterLines;
            for (const auto &oldLine : localBestLines)
            {
                if (std::find(excludedMoves.begin(), excludedMoves.end(), oldLine.move) == excludedMoves.end())
                {
                    nextOrder.push_back(oldLine);
                }
            }
            localBestLines = nextOrder;

#pragma omp critical
            {
                if (d > highestPrintedDepth)
                {
                    highestPrintedDepth = d;
                    if (d >= 12)
                    {
                        auto elapsedMs = std::max<long long>(1, std::chrono::duration_cast<std::chrono::milliseconds>(
                                                                    std::chrono::steady_clock::now() - startTime)
                                                                    .count());
                        uint64_t nodesNow = globalNodes.load(std::memory_order_relaxed);
                        double mnps = (nodesNow / 1000.0) / elapsedMs;
                        std::cout << "\n--- Depth " << d << " (" << nodesNow << " nodes, "
                                  << std::fixed << std::setprecision(2) << mnps << " Mn/s, "
                                  << elapsedMs << " ms) ---\n";
                        for (size_t i = 0; i < iterLines.size(); ++i)
                        {
                            std::cout << "  #" << (i + 1) << " [" << formatEvalScore(iterLines[i].score) << "] : ";
                            for (size_t k = 0; k < iterLines[i].pv.size(); ++k)
                            {
                                std::cout << iterLines[i].pv[k] << (k + 1 < iterLines[i].pv.size() ? " " : "");
                            }
                            std::cout << "\n";
                        }
                        std::cout << std::flush;
                    }
                }
            }
            if (!iterLines.empty() && std::abs(iterLines[0].score) > 1.0)
            {
                globalStop.store(true, std::memory_order_relaxed);
                break;
            }
        }
        syncNodes();
    }
}
// ============================================================================
// 5. INTERACTIVE ANALYSIS CLI
// ============================================================================
int main()
{
    ChessNet net;
    if (!net.load("chess_weights.bin"))
    {
        std::cout << "Warning: chess_weights.bin not found. Using zero-initialized NN weights.\n";
    }
    else
    {
        std::cout << "Loaded chess_weights.bin successfully!\n";
    }
    TranspositionTable tt(24);
    std::vector<Board> history;
    history.emplace_back(); // Starting position
    int maxDepth = 30;
    int timeSec = 20;
    int multiPV = 3;
    std::cout << "\n======================================================\n";
    std::cout << " ChessNet Local Analysis Board\n";
    std::cout << "======================================================\n";
    std::cout << "Commands:\n";
    std::cout << "  go                - Analyze current position\n";
    std::cout << "  fen <FEN_STRING>  - Load a custom FEN position\n";
    std::cout << "  move <SAN/UCI>    - Play a move (e.g., 'move Nf3' or 'move e2e4')\n";
    std::cout << "  undo              - Undo last move\n";
    std::cout << "  reset             - Reset to starting position\n";
    std::cout << "  lines <N>         - Set number of top candidate lines (default 3)\n";
    std::cout << "  time <SECONDS>    - Set max search time in seconds (default 20)\n";
    std::cout << "  depth <D>         - Set max search depth (default 30)\n";
    std::cout << "  quit              - Exit analyzer\n";
    std::string line;
    while (true)
    {
        Board &current = history.back();
        printBoard(current);
        std::cout << "FEN: " << current.getFen() << "\n";
        std::cout << "Turn: " << (current.sideToMove() == Color::WHITE ? "White" : "Black");
        std::cout << "\n[Lines=" << multiPV << " | Depth=" << maxDepth << " | Time=" << timeSec << "s] > ";
        if (!std::getline(std::cin, line))
            break;
        if (line.empty())
            continue;
        std::istringstream iss(line);
        std::string cmd;
        iss >> cmd;
        if (cmd == "quit" || cmd == "exit")
        {
            break;
        }
        else if (cmd == "go" || cmd == "analyze")
        {
            analyzePosition(current, net, tt, maxDepth, timeSec * 1000, multiPV);
        }
        else if (cmd == "fen")
        {
            std::string fenStr;
            std::getline(iss >> std::ws, fenStr);
            if (!fenStr.empty())
            {
                Board b(fenStr);
                history.clear();
                history.push_back(b);
                tt.clear();
            }
        }
        else if (cmd == "reset")
        {
            history.clear();
            history.emplace_back();
            tt.clear();
        }
        else if (cmd == "undo")
        {
            if (history.size() > 1)
                history.pop_back();
            else
                std::cout << "Already at root position.\n";
        }
        else if (cmd == "lines")
        {
            int n;
            if (iss >> n && n >= 1 && n <= 10)
                multiPV = n;
        }
        else if (cmd == "time")
        {
            int t;
            if (iss >> t && t >= 1 && t <= 120)
                timeSec = t;
        }
        else if (cmd == "depth")
        {
            int d;
            if (iss >> d && d >= 1 && d <= 40)
                maxDepth = d;
        }
        else if (cmd == "move")
        {
            std::string moveStr;
            iss >> moveStr;
            Move m = uci::uciToMove(current, moveStr);
            if (m == Move::NO_MOVE)
                m = uci::parseSan(current, moveStr);
            Movelist legal;
            movegen::legalmoves(legal, current);
            if (std::find(legal.begin(), legal.end(), m) != legal.end())
            {
                Board next = current;
                next.makeMove(m);
                history.push_back(next);
            }
            else
            {
                std::cout << "Illegal move: " << moveStr << "\n";
            }
        }
        else
        {
            Move m = uci::uciToMove(current, cmd);
            if (m == Move::NO_MOVE)
                m = uci::parseSan(current, cmd);
            Movelist legal;
            movegen::legalmoves(legal, current);
            if (std::find(legal.begin(), legal.end(), m) != legal.end())
            {
                Board next = current;
                next.makeMove(m);
                history.push_back(next);
            }
            else
            {
                std::cout << "Unknown command or illegal move: " << cmd << "\n";
            }
        }
    }
    return 0;
}