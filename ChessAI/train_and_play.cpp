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

using namespace chess;

// ============================================================================
// HELPER: SAFE PIECE MAPPING (0..11) & MATERIAL VALUES
// ============================================================================
inline int pieceToIndex(Piece p)
{
    if (p == Piece::WHITEPAWN)
        return 0;
    if (p == Piece::WHITEKNIGHT)
        return 1;
    if (p == Piece::WHITEBISHOP)
        return 2;
    if (p == Piece::WHITEROOK)
        return 3;
    if (p == Piece::WHITEQUEEN)
        return 4;
    if (p == Piece::WHITEKING)
        return 5;
    if (p == Piece::BLACKPAWN)
        return 6;
    if (p == Piece::BLACKKNIGHT)
        return 7;
    if (p == Piece::BLACKBISHOP)
        return 8;
    if (p == Piece::BLACKROOK)
        return 9;
    if (p == Piece::BLACKQUEEN)
        return 10;
    if (p == Piece::BLACKKING)
        return 11;
    return -1;
}

constexpr double PIECE_VAL_BY_IDX[12] = {
    1.0, 3.3, 3.5, 5.0, 9.0, 0.0,
    -1.0, -3.3, -3.5, -5.0, -9.0, 0.0};

inline double getPieceValue(Piece p)
{
    int idx = pieceToIndex(p);
    return (idx >= 0) ? PIECE_VAL_BY_IDX[idx] : 0.0;
}

// ============================================================================
// PIECE-SQUARE TABLES (in pawn units, from White's perspective: rank 1 -> 8)
// ============================================================================
constexpr double PAWN_PST[64] = {
    0.00, 0.00, 0.00, 0.00, 0.00, 0.00, 0.00, 0.00,
    0.05, 0.10, 0.10, -0.20, -0.20, 0.10, 0.10, 0.05,
    -0.05, -0.05, -0.10, 0.00, 0.00, -0.10, -0.05, -0.05,
    0.00, 0.00, 0.00, 0.25, 0.25, 0.00, 0.00, 0.00,
    0.05, 0.05, 0.10, 0.30, 0.30, 0.10, 0.05, 0.05,
    0.10, 0.10, 0.20, 0.35, 0.35, 0.20, 0.10, 0.10,
    0.50, 0.50, 0.50, 0.50, 0.50, 0.50, 0.50, 0.50,
    0.00, 0.00, 0.00, 0.00, 0.00, 0.00, 0.00, 0.00};

constexpr double KNIGHT_PST[64] = {
    -0.50, -0.40, -0.30, -0.30, -0.30, -0.30, -0.40, -0.50,
    -0.40, -0.20, 0.00, 0.05, 0.05, 0.00, -0.20, -0.40,
    -0.30, 0.05, 0.15, 0.20, 0.20, 0.15, 0.05, -0.30,
    -0.30, 0.00, 0.20, 0.25, 0.25, 0.20, 0.00, -0.30,
    -0.30, 0.05, 0.20, 0.25, 0.25, 0.20, 0.05, -0.30,
    -0.30, 0.00, 0.15, 0.20, 0.20, 0.15, 0.00, -0.30,
    -0.40, -0.20, 0.00, 0.00, 0.00, 0.00, -0.20, -0.40,
    -0.50, -0.40, -0.30, -0.30, -0.30, -0.30, -0.40, -0.50};

constexpr double BISHOP_PST[64] = {
    -0.20, -0.10, -0.10, -0.10, -0.10, -0.10, -0.10, -0.20,
    -0.10, 0.05, 0.00, 0.00, 0.00, 0.00, 0.05, -0.10,
    -0.10, 0.10, 0.10, 0.10, 0.10, 0.10, 0.10, -0.10,
    -0.10, 0.00, 0.10, 0.15, 0.15, 0.10, 0.00, -0.10,
    -0.10, 0.05, 0.05, 0.15, 0.15, 0.05, 0.05, -0.10,
    -0.10, 0.00, 0.05, 0.10, 0.10, 0.05, 0.00, -0.10,
    -0.10, 0.00, 0.00, 0.00, 0.00, 0.00, 0.00, -0.10,
    -0.20, -0.10, -0.10, -0.10, -0.10, -0.10, -0.10, -0.20};

constexpr double ROOK_PST[64] = {
    0.00, 0.00, 0.05, 0.10, 0.10, 0.05, 0.00, 0.00,
    -0.05, 0.00, 0.00, 0.00, 0.00, 0.00, 0.00, -0.05,
    -0.05, 0.00, 0.00, 0.00, 0.00, 0.00, 0.00, -0.05,
    -0.05, 0.00, 0.00, 0.00, 0.00, 0.00, 0.00, -0.05,
    -0.05, 0.00, 0.00, 0.00, 0.00, 0.00, 0.00, -0.05,
    -0.05, 0.00, 0.00, 0.00, 0.00, 0.00, 0.00, -0.05,
    0.15, 0.20, 0.20, 0.20, 0.20, 0.20, 0.20, 0.15,
    0.00, 0.00, 0.00, 0.00, 0.00, 0.00, 0.00, 0.00};

constexpr double QUEEN_PST[64] = {
    -0.20, -0.10, -0.10, -0.05, -0.05, -0.10, -0.10, -0.20,
    -0.10, 0.00, 0.05, 0.00, 0.00, 0.00, 0.00, -0.10,
    -0.10, 0.05, 0.05, 0.05, 0.05, 0.05, 0.00, -0.10,
    0.00, 0.00, 0.05, 0.05, 0.05, 0.05, 0.00, -0.05,
    -0.05, 0.00, 0.05, 0.05, 0.05, 0.05, 0.00, -0.05,
    -0.10, 0.00, 0.05, 0.05, 0.05, 0.05, 0.00, -0.10,
    -0.10, 0.00, 0.00, 0.00, 0.00, 0.00, 0.00, -0.10,
    -0.20, -0.10, -0.10, -0.05, -0.05, -0.10, -0.10, -0.20};

constexpr double PASSED_PAWN_BONUS[8] = {0.0, 0.08, 0.14, 0.22, 0.35, 0.55, 0.80, 0.0};

inline double getPieceSquareBonusByIdx(int idx, int sq)
{
    bool isWhite = (idx < 6);
    int tableSq = isWhite ? sq : (sq ^ 56);
    int type = idx % 6;

    double bonus = 0.0;
    if (type == 0)
        bonus = PAWN_PST[tableSq];
    else if (type == 1)
        bonus = KNIGHT_PST[tableSq];
    else if (type == 2)
        bonus = BISHOP_PST[tableSq];
    else if (type == 3)
        bonus = ROOK_PST[tableSq];
    else if (type == 4)
        bonus = QUEEN_PST[tableSq];

    return isWhite ? bonus : -bonus;
}

// ============================================================================
// 1. SPARSE NEURAL NETWORK (773 -> 64 -> 1) WITH FLOAT SIMD INFERENCE
// ============================================================================
class ChessNet
{
public:
    static constexpr int INPUT_SIZE = 773;
    static constexpr int HIDDEN_SIZE = 64;

    // Double-precision weights for gradient stability during training
    std::vector<std::array<double, HIDDEN_SIZE>> w1;
    std::array<double, HIDDEN_SIZE> b1{};
    std::array<double, HIDDEN_SIZE> w2{};
    double b2 = 0.0;

    // Contiguous float weights for ultra-fast AVX2/SIMD search evaluation
    std::vector<std::array<float, HIDDEN_SIZE>> fw1;
    std::array<float, HIDDEN_SIZE> fb1{};
    std::array<float, HIDDEN_SIZE> fw2{};
    float fb2 = 0.0f;

    ChessNet()
    {
        std::mt19937 rng(42);
        std::normal_distribution<double> dist(0.0, 0.05);
        w1.resize(INPUT_SIZE);
        fw1.resize(INPUT_SIZE);

        for (int i = 0; i < INPUT_SIZE; ++i)
        {
            for (int j = 0; j < HIDDEN_SIZE; ++j)
            {
                w1[i][j] = dist(rng);
            }
        }
        syncFloatWeights();
    }

    void syncFloatWeights()
    {
        for (int i = 0; i < INPUT_SIZE; ++i)
        {
            for (int j = 0; j < HIDDEN_SIZE; ++j)
            {
                fw1[i][j] = static_cast<float>(w1[i][j]);
            }
        }
        for (int j = 0; j < HIDDEN_SIZE; ++j)
        {
            fb1[j] = static_cast<float>(b1[j]);
            fw2[j] = static_cast<float>(w2[j]);
        }
        fb2 = static_cast<float>(b2);
    }

    static int extractActiveFeatures(const Board &board, int active[40])
    {
        int count = 0;
        Bitboard occ = board.occ();
        while (occ)
        {
            int sq = occ.pop();
            int pIdx = pieceToIndex(board.at(Square(sq)));
            if (pIdx >= 0)
            {
                active[count++] = pIdx * 64 + sq;
            }
        }

        if (board.sideToMove() == Color::WHITE)
            active[count++] = 768;

        auto cr = board.castlingRights();
        if (cr.has(Color::WHITE, Board::CastlingRights::Side::KING_SIDE))
            active[count++] = 769;
        if (cr.has(Color::WHITE, Board::CastlingRights::Side::QUEEN_SIDE))
            active[count++] = 770;
        if (cr.has(Color::BLACK, Board::CastlingRights::Side::KING_SIDE))
            active[count++] = 771;
        if (cr.has(Color::BLACK, Board::CastlingRights::Side::QUEEN_SIDE))
            active[count++] = 772;

        return count;
    }

    // Fast SIMD-friendly float inference used during search
    double evaluateFromActiveFast(const int active[40], int activeCount) const
    {
        float outSum = fb2;
        for (int j = 0; j < HIDDEN_SIZE; ++j)
        {
            float sum = fb1[j];
            for (int k = 0; k < activeCount; ++k)
            {
                sum += fw1[active[k]][j];
            }
            float h = (sum > 0.0f) ? sum : 0.01f * sum;
            outSum += h * fw2[j];
        }
        return std::tanh(static_cast<double>(outSum));
    }

    // Double-precision forward pass used during backpropagation
    double evaluateFromActiveTrain(const int active[40], int activeCount, double *preActOut) const
    {
        double outSum = b2;
        for (int j = 0; j < HIDDEN_SIZE; ++j)
        {
            double sum = b1[j];
            for (int k = 0; k < activeCount; ++k)
            {
                sum += w1[active[k]][j];
            }
            if (preActOut)
                preActOut[j] = sum;
            double h = (sum > 0.0) ? sum : 0.01 * sum;
            outSum += h * w2[j];
        }
        return std::tanh(outSum);
    }

    // Fused 1-pass evaluation: NN + Material + PSTs + Pawn Structure + Scaled King Safety + Space
    // Fused 1-pass evaluation: NN + Material + PSTs + Pawn Structure + Scaled King Safety + Space + Endgame Mop-Up
    // Fused 1-pass evaluation: NN + Material + PSTs + Pawn Structure + Scaled King Safety + Space + Endgame Mop-Up
    double evaluateHybrid(const Board &board) const
    {
        int active[40];
        int count = 0;
        double classicalDiff = 0.0;
        int whiteAttackPieces = 0;
        int blackAttackPieces = 0;
        int wkSq = 4, bkSq = 60;
        int whiteBishops = 0;
        int blackBishops = 0;

        int whiteAttackers[16];
        int blackAttackers[16];
        int numWAtt = 0, numBAtt = 0;

        int whitePawnsOnFile[8] = {0};
        int blackPawnsOnFile[8] = {0};
        int whitePawnSqs[8];
        int blackPawnSqs[8];
        int numWP = 0, numBP = 0;

        int whiteDeveloped = 0, blackDeveloped = 0;
        int whiteCenterCtrl = 0, blackCenterCtrl = 0;
        bool hasWhiteQueen = false, hasBlackQueen = false;
        int whiteRookFiles[8] = {0}, blackRookFiles[8] = {0};

        Bitboard occ = board.occ();
        while (occ)
        {
            int sq = occ.pop();
            int pIdx = pieceToIndex(board.at(Square(sq)));
            if (pIdx < 0)
                continue;

            active[count++] = pIdx * 64 + sq;
            classicalDiff += PIECE_VAL_BY_IDX[pIdx] + getPieceSquareBonusByIdx(pIdx, sq);

            int file = sq & 7;
            int rank = sq >> 3;

            if (pIdx == 0)
            {
                whitePawnsOnFile[file]++;
                if (numWP < 8)
                    whitePawnSqs[numWP++] = sq;
                if (rank >= 3 && file >= 2 && file <= 5)
                    whiteCenterCtrl++;
            }
            else if (pIdx == 6)
            {
                blackPawnsOnFile[file]++;
                if (numBP < 8)
                    blackPawnSqs[numBP++] = sq;
                if (rank <= 4 && file >= 2 && file <= 5)
                    blackCenterCtrl++;
            }
            else if (pIdx == 1 || pIdx == 2)
            {
                whiteAttackPieces += 1;
                if (numWAtt < 16)
                    whiteAttackers[numWAtt++] = sq;
                if (pIdx == 2)
                    whiteBishops++;
                if (rank > 0)
                    whiteDeveloped++;
                if (rank >= 2 && rank <= 5 && file >= 2 && file <= 5)
                    whiteCenterCtrl++;
            }
            else if (pIdx == 3)
            {
                whiteAttackPieces += 1;
                if (numWAtt < 16)
                    whiteAttackers[numWAtt++] = sq;
                whiteRookFiles[file]++;
            }
            else if (pIdx == 4)
            {
                whiteAttackPieces += 3;
                if (numWAtt < 16)
                    whiteAttackers[numWAtt++] = sq;
                hasWhiteQueen = true;
            }
            else if (pIdx == 5)
            {
                wkSq = sq;
            }
            else if (pIdx == 7 || pIdx == 8)
            {
                blackAttackPieces += 1;
                if (numBAtt < 16)
                    blackAttackers[numBAtt++] = sq;
                if (pIdx == 8)
                    blackBishops++;
                if (rank < 7)
                    blackDeveloped++;
                if (rank >= 2 && rank <= 5 && file >= 2 && file <= 5)
                    blackCenterCtrl++;
            }
            else if (pIdx == 9)
            {
                blackAttackPieces += 1;
                if (numBAtt < 16)
                    blackAttackers[numBAtt++] = sq;
                blackRookFiles[file]++;
            }
            else if (pIdx == 10)
            {
                blackAttackPieces += 3;
                if (numBAtt < 16)
                    blackAttackers[numBAtt++] = sq;
                hasBlackQueen = true;
            }
            else if (pIdx == 11)
            {
                bkSq = sq;
            }
        }

        if (board.sideToMove() == Color::WHITE)
            active[count++] = 768;
        auto cr = board.castlingRights();
        if (cr.has(Color::WHITE, Board::CastlingRights::Side::KING_SIDE))
            active[count++] = 769;
        if (cr.has(Color::WHITE, Board::CastlingRights::Side::QUEEN_SIDE))
            active[count++] = 770;
        if (cr.has(Color::BLACK, Board::CastlingRights::Side::KING_SIDE))
            active[count++] = 771;
        if (cr.has(Color::BLACK, Board::CastlingRights::Side::QUEEN_SIDE))
            active[count++] = 772;

        // 1. Pawn Structure: Doubled, Isolated, and Passed Pawns
        double pawnStructureScore = 0.0;
        for (int f = 0; f < 8; ++f)
        {
            if (whitePawnsOnFile[f] > 1)
                pawnStructureScore -= 0.18 * (whitePawnsOnFile[f] - 1);
            if (blackPawnsOnFile[f] > 1)
                pawnStructureScore += 0.18 * (blackPawnsOnFile[f] - 1);
            if (whitePawnsOnFile[f] > 0)
            {
                bool hasNeighbor = (f > 0 && whitePawnsOnFile[f - 1] > 0) || (f < 7 && whitePawnsOnFile[f + 1] > 0);
                if (!hasNeighbor)
                    pawnStructureScore -= 0.14 * whitePawnsOnFile[f];
            }
            if (blackPawnsOnFile[f] > 0)
            {
                bool hasNeighbor = (f > 0 && blackPawnsOnFile[f - 1] > 0) || (f < 7 && blackPawnsOnFile[f + 1] > 0);
                if (!hasNeighbor)
                    pawnStructureScore += 0.14 * blackPawnsOnFile[f];
            }
        }
        for (int i = 0; i < numWP; ++i)
        {
            int sq = whitePawnSqs[i], f = sq & 7, r = sq >> 3;
            bool passed = true;
            for (int j = 0; j < numBP; ++j)
            {
                int bSq = blackPawnSqs[j], bf = bSq & 7, br = bSq >> 3;
                if (br > r && std::abs(bf - f) <= 1)
                {
                    passed = false;
                    break;
                }
            }
            if (passed)
            {
                pawnStructureScore += PASSED_PAWN_BONUS[r];
                bool connected = (f > 0 && (board.at(Square(r * 8 + f - 1)) == Piece::WHITEPAWN || (r > 1 && board.at(Square((r - 1) * 8 + f - 1)) == Piece::WHITEPAWN))) ||
                                 (f < 7 && (board.at(Square(r * 8 + f + 1)) == Piece::WHITEPAWN || (r > 1 && board.at(Square((r - 1) * 8 + f + 1)) == Piece::WHITEPAWN)));
                if (connected)
                    pawnStructureScore += 0.25 + 0.10 * r;
            }
        }
        for (int i = 0; i < numBP; ++i)
        {
            int sq = blackPawnSqs[i], f = sq & 7, r = sq >> 3;
            bool passed = true;
            for (int j = 0; j < numWP; ++j)
            {
                int wSq = whitePawnSqs[j], wf = wSq & 7, wr = wSq >> 3;
                if (wr < r && std::abs(wf - f) <= 1)
                {
                    passed = false;
                    break;
                }
            }
            if (passed)
            {
                pawnStructureScore -= PASSED_PAWN_BONUS[7 - r];
                bool connected = (f > 0 && (board.at(Square(r * 8 + f - 1)) == Piece::BLACKPAWN || (r < 6 && board.at(Square((r + 1) * 8 + f - 1)) == Piece::BLACKPAWN))) ||
                                 (f < 7 && (board.at(Square(r * 8 + f + 1)) == Piece::BLACKPAWN || (r < 6 && board.at(Square((r + 1) * 8 + f + 1)) == Piece::BLACKPAWN)));
                if (connected)
                    pawnStructureScore -= 0.25 + 0.10 * (7 - r);
            }
        }

        // 2. Boosted Development Lead (0.16 per piece) + Center Control
        double spaceScore = 0.16 * (whiteDeveloped - blackDeveloped) + 0.05 * (whiteCenterCtrl - blackCenterCtrl);

        // 3. Open-file (+0.25) & Semi-open file (+0.12) Compensation for Rooks Only
        for (int f = 0; f < 8; ++f)
        {
            if (whiteRookFiles[f] > 0)
            {
                if (whitePawnsOnFile[f] == 0 && blackPawnsOnFile[f] == 0)
                    spaceScore += 0.25 * whiteRookFiles[f];
                else if (whitePawnsOnFile[f] == 0)
                    spaceScore += 0.12 * whiteRookFiles[f];
            }
            if (blackRookFiles[f] > 0)
            {
                if (whitePawnsOnFile[f] == 0 && blackPawnsOnFile[f] == 0)
                    spaceScore -= 0.25 * blackRookFiles[f];
                else if (blackPawnsOnFile[f] == 0)
                    spaceScore -= 0.12 * blackRookFiles[f];
            }
        }

        // 4. King Safety
        double safetyScore = 0.0;
        if (blackAttackPieces >= 2)
        {
            int file = wkSq & 7, rank = wkSq >> 3;
            double attackScale = 0.5 + 0.25 * blackAttackPieces;
            if (rank <= 1 && (file >= 6 || file <= 2))
            {
                safetyScore += 0.35;
                for (int f = std::max(0, file - 1); f <= std::min(7, file + 1); ++f)
                {
                    if (board.at(Square(8 + f)) == Piece::WHITEPAWN)
                        safetyScore += 0.14;
                    else if (board.at(Square(16 + f)) == Piece::WHITEPAWN)
                        safetyScore += 0.04;
                    else if (whitePawnsOnFile[f] == 0)
                        safetyScore -= 0.35 * attackScale;
                    else
                        safetyScore -= 0.18 * attackScale;
                }
            }
            else if (!cr.has(Color::WHITE))
            {
                safetyScore -= 0.45 * attackScale;
            }
            int zoneAttackers = 0;
            for (int i = 0; i < numBAtt; ++i)
            {
                if (std::abs((blackAttackers[i] & 7) - file) <= 3 && std::abs((blackAttackers[i] >> 3) - rank) <= 3)
                    zoneAttackers++;
            }
            if (zoneAttackers >= 2)
            {
                double qBonus = (blackAttackPieces >= 3) ? 0.25 : 0.0;
                safetyScore -= 0.42 * (zoneAttackers - 1) * zoneAttackers + qBonus;
            }
        }
        if (whiteAttackPieces >= 2)
        {
            int file = bkSq & 7, rank = bkSq >> 3;
            double attackScale = 0.5 + 0.25 * whiteAttackPieces;
            if (rank >= 6 && (file >= 6 || file <= 2))
            {
                safetyScore -= 0.35;
                for (int f = std::max(0, file - 1); f <= std::min(7, file + 1); ++f)
                {
                    if (board.at(Square(48 + f)) == Piece::BLACKPAWN)
                        safetyScore -= 0.14;
                    else if (board.at(Square(40 + f)) == Piece::BLACKPAWN)
                        safetyScore -= 0.04;
                    else if (blackPawnsOnFile[f] == 0)
                        safetyScore += 0.35 * attackScale;
                    else
                        safetyScore += 0.18 * attackScale;
                }
            }
            else if (!cr.has(Color::BLACK))
            {
                safetyScore += 0.45 * attackScale;
            }
            int zoneAttackers = 0;
            for (int i = 0; i < numWAtt; ++i)
            {
                if (std::abs((whiteAttackers[i] & 7) - file) <= 3 && std::abs((whiteAttackers[i] >> 3) - rank) <= 3)
                    zoneAttackers++;
            }
            if (zoneAttackers >= 2)
            {
                double qBonus = (whiteAttackPieces >= 3) ? 0.25 : 0.0;
                safetyScore += 0.42 * (zoneAttackers - 1) * zoneAttackers + qBonus;
            }
        }
        if (numWAtt > numBAtt)
            classicalDiff += 0.25 * (numWAtt - numBAtt);
        else if (numBAtt > numWAtt)
            classicalDiff -= 0.25 * (numBAtt - numWAtt);
        if (whiteBishops >= 2)
            classicalDiff += 0.35;
        if (blackBishops >= 2)
            classicalDiff -= 0.35;
        // Penalize blocking unmoved central pawns
        if (board.at(Square(11)) == Piece::WHITEPAWN && board.at(Square(19)) != Piece::NONE)
            pawnStructureScore -= 0.28;
        if (board.at(Square(12)) == Piece::WHITEPAWN && board.at(Square(20)) != Piece::NONE)
            pawnStructureScore -= 0.28;
        if (board.at(Square(51)) == Piece::BLACKPAWN && board.at(Square(43)) != Piece::NONE)
            pawnStructureScore += 0.28;
        if (board.at(Square(52)) == Piece::BLACKPAWN && board.at(Square(44)) != Piece::NONE)
            pawnStructureScore += 0.28;
        // 5. Penalize Queen trades when down material (keep attacking chances alive)
        if (!hasWhiteQueen && !hasBlackQueen)
        {
            if (classicalDiff < -0.5)
                classicalDiff -= 0.35;
            else if (classicalDiff > 0.5)
                classicalDiff += 0.35;
        }
        // 6. Endgame Mop-Up & Passed-Pawn Escort (when ahead against a lone/stripped enemy army)
        if (std::abs(classicalDiff) >= 1.5)
        {
            int wkFile = wkSq & 7, wkRank = wkSq >> 3;
            int bkFile = bkSq & 7, bkRank = bkSq >> 3;
            int kingDist = std::abs(wkFile - bkFile) + std::abs(wkRank - bkRank);
            if (classicalDiff >= 1.5 && blackAttackPieces <= 1)
            {
                double bkCenterDist = std::abs(bkFile - 3.5) + std::abs(bkRank - 3.5);
                classicalDiff += 0.15 * bkCenterDist + 0.08 * (14 - kingDist);
                for (int i = 0; i < numWP; ++i)
                {
                    int pFile = whitePawnSqs[i] & 7, pRank = whitePawnSqs[i] >> 3;
                    int wkToPawn = std::abs(wkFile - pFile) + std::abs(wkRank - pRank);
                    classicalDiff += 0.20 * pRank + 0.05 * (14 - wkToPawn);
                }
            }
            else if (classicalDiff <= -1.5 && whiteAttackPieces <= 1)
            {
                double wkCenterDist = std::abs(wkFile - 3.5) + std::abs(wkRank - 3.5);
                classicalDiff -= 0.15 * wkCenterDist + 0.08 * (14 - kingDist);
                for (int i = 0; i < numBP; ++i)
                {
                    int pFile = blackPawnSqs[i] & 7, pRank = blackPawnSqs[i] >> 3;
                    int bkToPawn = std::abs(bkFile - pFile) + std::abs(bkRank - pRank);
                    classicalDiff -= 0.20 * (7 - pRank) + 0.05 * (14 - bkToPawn);
                }
            }
        }
        double totalClassical = classicalDiff + pawnStructureScore + spaceScore + safetyScore;
        double classicalScore = std::tanh(totalClassical / 5.0);
        double nnScore = evaluateFromActiveFast(active, count);
        double tieBreaker = 0.002 * totalClassical;
        return std::clamp(0.45 * classicalScore + 0.55 * nnScore + tieBreaker, -0.999, 0.999);
    }

    void trainPosition(const Board &board, double target, double lr)
    {
        double preAct[HIDDEN_SIZE];
        int active[40];
        int activeCount = extractActiveFeatures(board, active);
        double pred = evaluateFromActiveTrain(active, activeCount, preAct);
        double error = pred - target;
        double dOut = error * (1.0 - pred * pred);
        double dHidden[HIDDEN_SIZE];
        for (int j = 0; j < HIDDEN_SIZE; ++j)
        {
            double act = (preAct[j] > 0.0) ? preAct[j] : 0.01 * preAct[j];
            double grad = (preAct[j] > 0.0) ? 1.0 : 0.01;
            dHidden[j] = dOut * w2[j] * grad;
            w2[j] -= lr * dOut * act;
        }
        b2 -= lr * dOut;
        for (int k = 0; k < activeCount; ++k)
        {
            int idx = active[k];
            for (int j = 0; j < HIDDEN_SIZE; ++j)
            {
                w1[idx][j] -= lr * dHidden[j];
            }
        }
        for (int j = 0; j < HIDDEN_SIZE; ++j)
            b1[j] -= lr * dHidden[j];
    }
    void save(const std::string &path) const
    {
        std::string tmpPath = path + ".tmp";
        std::ofstream out(tmpPath, std::ios::binary);
        for (const auto &row : w1)
            out.write(reinterpret_cast<const char *>(row.data()), HIDDEN_SIZE * sizeof(double));
        out.write(reinterpret_cast<const char *>(b1.data()), HIDDEN_SIZE * sizeof(double));
        out.write(reinterpret_cast<const char *>(w2.data()), HIDDEN_SIZE * sizeof(double));
        out.write(reinterpret_cast<const char *>(&b2), sizeof(double));
        out.close();
        std::rename(tmpPath.c_str(), path.c_str());
    }
    bool load(const std::string &path)
    {
        std::ifstream in(path, std::ios::binary);
        if (!in)
            return false;
        for (auto &row : w1)
            in.read(reinterpret_cast<char *>(row.data()), HIDDEN_SIZE * sizeof(double));
        in.read(reinterpret_cast<char *>(b1.data()), HIDDEN_SIZE * sizeof(double));
        in.read(reinterpret_cast<char *>(w2.data()), HIDDEN_SIZE * sizeof(double));
        in.read(reinterpret_cast<char *>(&b2), sizeof(double));
        syncFloatWeights();
        return true;
    }
};
// ============================================================================
// 2. ZOBRIST TRANSPOSITION TABLE & SEARCH CONTROL (PVS + HISTORY + LMR)
// ============================================================================
enum class TTFlag : uint8_t
{
    NONE = 0,
    EXACT = 1,
    LOWER = 2,
    UPPER = 3
};
struct TTEntry
{
    uint64_t key = 0;
    double score = 0.0;
    int16_t depth = -1;
    TTFlag flag = TTFlag::NONE;
    Move bestMove = Move::NO_MOVE;
};
class TranspositionTable
{
public:
    std::vector<TTEntry> table;
    size_t mask;
    explicit TranspositionTable(size_t powerOfTwo = 18)
    {
        size_t size = size_t(1) << powerOfTwo;
        table.resize(size);
        mask = size - 1;
    }
    void clear()
    {
        std::fill(table.begin(), table.end(), TTEntry{});
    }
    static inline uint64_t computeSignature(uint64_t key, int depth, double score, TTFlag flag, Move bestMove)
    {
        uint64_t scoreBits = 0;
        std::memcpy(&scoreBits, &score, sizeof(double));
        return key ^ scoreBits ^ (static_cast<uint64_t>(bestMove.move()) << 16) ^ (static_cast<uint64_t>(static_cast<uint16_t>(depth)) << 32) ^ (static_cast<uint64_t>(flag) << 48);
    }
    bool probe(uint64_t key, int depth, double alpha, double beta, double &outScore, Move &outBestMove) const
    {
        TTEntry entry = table[key & mask];
        if (entry.flag != TTFlag::NONE &&
            entry.key == computeSignature(key, entry.depth, entry.score, entry.flag, entry.bestMove))
        {
            outBestMove = entry.bestMove;
            if (entry.depth >= depth)
            {
                if (entry.flag == TTFlag::EXACT)
                {
                    outScore = entry.score;
                    return true;
                }
                if (entry.flag == TTFlag::LOWER && entry.score >= beta)
                {
                    outScore = entry.score;
                    return true;
                }
                if (entry.flag == TTFlag::UPPER && entry.score <= alpha)
                {
                    outScore = entry.score;
                    return true;
                }
            }
        }
        return false;
    }
    void store(uint64_t key, int depth, double score, TTFlag flag, Move bestMove)
    {
        TTEntry &slot = table[key & mask];
        uint64_t sig = computeSignature(key, depth, score, flag, bestMove);
        if (slot.flag == TTFlag::NONE || depth >= slot.depth || slot.key != sig)
        {
            TTEntry newEntry;
            newEntry.score = score;
            newEntry.depth = static_cast<int16_t>(depth);
            newEntry.flag = flag;
            newEntry.bestMove = (bestMove != Move::NO_MOVE) ? bestMove : slot.bestMove;
            newEntry.key = computeSignature(key, newEntry.depth, newEntry.score, newEntry.flag, newEntry.bestMove);
            slot = newEntry;
        }
    }
};
constexpr int MAX_PLY = 64;
int LMR_TABLE[64][64];
bool lmrInitialized = false;
void initLMR()
{
    if (lmrInitialized)
        return;
    for (int d = 1; d < 64; ++d)
    {
        for (int m = 1; m < 64; ++m)
        {
            LMR_TABLE[d][m] = static_cast<int>(0.75 + std::log(d) * std::log(m) / 2.25);
        }
    }
    lmrInitialized = true;
}
struct SearchControl
{
    std::chrono::steady_clock::time_point deadline;
    bool useTimeLimit = false;
    bool stop = false;
    uint64_t nodes = 0;
    Move killers[MAX_PLY][2];
    int history[2][64][64]; // Butterfly history heuristic [side][from][to]
    Movelist moveStack[MAX_PLY + 12];
    Movelist qFilterStack[MAX_PLY + 12];
    SearchControl()
    {
        for (int i = 0; i < MAX_PLY; ++i)
        {
            killers[i][0] = Move::NO_MOVE;
            killers[i][1] = Move::NO_MOVE;
        }
        std::memset(history, 0, sizeof(history));
    }
    void addKiller(int ply, Move m)
    {
        if (ply >= 0 && ply < MAX_PLY && killers[ply][0] != m)
        {
            killers[ply][1] = killers[ply][0];
            killers[ply][0] = m;
        }
    }
    void addHistory(bool isWhite, Move m, int depth)
    {
        int side = isWhite ? 0 : 1;
        int bonus = depth * depth;
        int &h = history[side][m.from().index()][m.to().index()];
        h += bonus - (h * bonus) / 16384; // Gravity-bounded history update
    }
    bool timeExpired()
    {
        ++nodes;
        if (!useTimeLimit)
            return false;
        if ((nodes & 2047) == 0)
        {
            if (std::chrono::steady_clock::now() >= deadline)
            {
                stop = true;
            }
        }
        return stop;
    }
};
struct SearchStats
{
    int depthReached = 0;
    uint64_t nodes = 0;
    double eval = 0.0;
    long long timeMs = 0;
};
inline void sortMoves(Movelist &moves, const Board &board, Move ttMove, Move k1, Move k2,
                      const int history[2][64][64])
{
    const int n = static_cast<int>(moves.size());
    if (n <= 1)
        return;
    int side = (board.sideToMove() == Color::WHITE) ? 0 : 1;
    int scores[256];
    for (int i = 0; i < n; ++i)
    {
        const Move m = moves[i];
        if (m == ttMove)
        {
            scores[i] = 1000000;
        }
        else if (board.isCapture(m))
        {
            int victim = static_cast<int>(std::abs(getPieceValue(board.at(m.to()))) * 100);
            int attacker = static_cast<int>(std::abs(getPieceValue(board.at(m.from()))) * 10);

            scores[i] = 100000 + victim - attacker;
        }
        else if (m.typeOf() == Move::PROMOTION)
        {
            scores[i] = (m.promotionType() == PieceType::QUEEN) ? 95000 : 90000;
        }
        else if (m == k1)
        {
            scores[i] = 80000;
        }
        else if (m == k2)
        {
            scores[i] = 70000;
        }
        else
        {
            scores[i] = history[side][m.from().index()][m.to().index()];
        }
    }
    for (int i = 1; i < n; ++i)
    {
        Move keyMove = moves[i];
        int keyScore = scores[i];
        int j = i - 1;
        while (j >= 0 && scores[j] < keyScore)
        {
            moves[j + 1] = moves[j];
            scores[j + 1] = scores[j];
            --j;
        }
        moves[j + 1] = keyMove;
        scores[j + 1] = keyScore;
    }
}
// ============================================================================
// 3. QUIESCENCE & HIGH-PRUNING PVS ALPHA-BETA SEARCH ENGINE
// ============================================================================
double quiesce(Board &board, const ChessNet &net, SearchControl &sc, double alpha, double beta, int ply, int qDepth = 4)
{
    if (sc.timeExpired())
        return 0.0;
    double standPat = net.evaluateHybrid(board);
    int stackIdx = std::min(ply, MAX_PLY + 11);
    if (board.sideToMove() == Color::WHITE)
    {
        if (standPat >= beta)
            return beta;
        if (qDepth <= 0)
            return standPat;
        if (standPat > alpha)
            alpha = standPat;
        Movelist &allMoves = sc.qFilterStack[stackIdx];
        Movelist &moves = sc.moveStack[stackIdx];
        allMoves.clear();
        moves.clear();
        movegen::legalmoves(allMoves, board);

        for (const auto &m : allMoves)
        {
            if (board.isCapture(m) || m.typeOf() == Move::PROMOTION || (qDepth == 4 && board.givesCheck(m) != CheckType::NO_CHECK))
            {
                moves.add(m);
            }
        }

        sortMoves(moves, board, Move::NO_MOVE, Move::NO_MOVE, Move::NO_MOVE, sc.history);
        for (const auto &move : moves)
        {
            double victimVal = std::abs(getPieceValue(board.at(move.to())));
            if (standPat + (victimVal / 5.0) + 0.25 < alpha && move.typeOf() != Move::PROMOTION)
                continue;
            board.makeMove(move);
            double score = quiesce(board, net, sc, alpha, beta, ply + 1, qDepth - 1);
            board.unmakeMove(move);
            if (sc.stop)
                return 0.0;
            if (score >= beta)
                return beta;
            if (score > alpha)
                alpha = score;
        }
        return alpha;
    }
    else
    {
        if (standPat <= alpha)
            return alpha;
        if (qDepth <= 0)
            return standPat;
        if (standPat < beta)
            beta = standPat;
        Movelist &allMoves = sc.qFilterStack[stackIdx];
        Movelist &moves = sc.moveStack[stackIdx];
        allMoves.clear();
        moves.clear();
        movegen::legalmoves(allMoves, board);

        for (const auto &m : allMoves)
        {
            if (board.isCapture(m) || m.typeOf() == Move::PROMOTION || (qDepth == 4 && board.givesCheck(m) != CheckType::NO_CHECK))
            {
                moves.add(m);
            }
        }

        sortMoves(moves, board, Move::NO_MOVE, Move::NO_MOVE, Move::NO_MOVE, sc.history);
        for (const auto &move : moves)
        {
            double victimVal = std::abs(getPieceValue(board.at(move.to())));
            if (standPat - (victimVal / 5.0) - 0.25 > beta && move.typeOf() != Move::PROMOTION)
                continue;
            board.makeMove(move);
            double score = quiesce(board, net, sc, alpha, beta, ply + 1, qDepth - 1);
            board.unmakeMove(move);
            if (sc.stop)
                return 0.0;
            if (score <= alpha)
                return alpha;
            if (score < beta)
                beta = score;
        }
        return beta;
    }
}

struct HashPathGuard
{
    std::vector<uint64_t> &path;
    HashPathGuard(std::vector<uint64_t> &p, uint64_t h) : path(p) { path.push_back(h); }
    ~HashPathGuard() { path.pop_back(); }
};

double alphaBeta(Board &board, const ChessNet &net, TranspositionTable &tt, SearchControl &sc,
                 std::vector<uint64_t> &hashPath, int depth, int ply, double alpha, double beta, bool allowNull = true)
{
    if (sc.timeExpired())
        return 0.0;

    uint64_t hash = board.hash();

    // Detect 2-fold repetition inside the search tree (skip root ply == 0)
    if (ply > 0)
    {
        for (int i = static_cast<int>(hashPath.size()) - 2; i >= 0; i -= 2)
        {
            if (hashPath[i] == hash)
            {
                return (board.sideToMove() == Color::WHITE) ? -0.12 : 0.12;
            }
        }
    }

    auto [reason, result] = board.isGameOver();
    if (reason != GameResultReason::NONE)
    {
        if (result == GameResult::LOSE)
        {
            double mateScore = 1.0 + (depth * 0.01);
            return (board.sideToMove() == Color::WHITE) ? -mateScore : mateScore;
        }
        return (board.sideToMove() == Color::WHITE) ? -0.12 : 0.12;
    }

    double ttScore = 0.0;
    Move ttMove = Move::NO_MOVE;
    if (tt.probe(hash, depth, alpha, beta, ttScore, ttMove))
    {
        return ttScore;
    }

    if (depth <= 0)
    {
        return quiesce(board, net, sc, alpha, beta, ply);
    }

    HashPathGuard guard(hashPath, hash);

    bool inCheck = board.inCheck();
    bool isWhite = (board.sideToMove() == Color::WHITE);
    bool isPVNode = (beta - alpha) > 1e-4;

    // Reverse Futility Pruning (Static Null Move Pruning)
    if (!inCheck && !isPVNode && depth <= 3)
    {
        double staticEval = net.evaluateHybrid(board);
        double rfpMargin = 0.45 * depth;
        if (isWhite && staticEval - rfpMargin >= beta)
            return staticEval - rfpMargin;
        if (!isWhite && staticEval + rfpMargin <= alpha)
            return staticEval + rfpMargin;
    }

    // Zero-Window Null-Move Pruning
    if (allowNull && !inCheck && !isPVNode && depth >= 3 && ply > 0 && board.occ().count() > 7)
    {
        int R = 3 + depth / 5;
        board.makeNullMove();
        double nullScore = isWhite
                               ? alphaBeta(board, net, tt, sc, hashPath, depth - 1 - R, ply + 1, beta - 1e-5, beta, false)
                               : alphaBeta(board, net, tt, sc, hashPath, depth - 1 - R, ply + 1, alpha, alpha + 1e-5, false);
        board.unmakeNullMove();
        if (sc.stop)
            return 0.0;
        if (isWhite && nullScore >= beta)
            return beta;
        if (!isWhite && nullScore <= alpha)
            return alpha;
    }

    int stackIdx = std::min(ply, MAX_PLY - 1);
    Movelist &moves = sc.moveStack[stackIdx];
    moves.clear();
    movegen::legalmoves(moves, board);
    if (moves.empty())
        return 0.0;

    Move k1 = (ply < MAX_PLY) ? sc.killers[ply][0] : Move::NO_MOVE;
    Move k2 = (ply < MAX_PLY) ? sc.killers[ply][1] : Move::NO_MOVE;
    sortMoves(moves, board, ttMove, k1, k2, sc.history);

    double origAlpha = alpha;
    double origBeta = beta;
    Move bestMove = moves[0];

    if (isWhite)
    {
        double maxEval = -2.0;
        for (int i = 0; i < static_cast<int>(moves.size()); ++i)
        {
            const Move move = moves[i];
            bool isCapture = board.isCapture(move);
            bool isPromo = (move.typeOf() == Move::PROMOTION);

            if (!isPVNode && !inCheck && !isCapture && !isPromo && depth <= 2 && i >= (4 + depth * depth))
            {
                continue;
            }

            board.makeMove(move);
            int ext = (board.inCheck() && ply < 24) ? 1 : 0;
            double eval;
            if (i == 0)
            {
                eval = alphaBeta(board, net, tt, sc, hashPath, depth - 1 + ext, ply + 1, alpha, beta, true);
            }
            else
            {
                int reduction = 0;
                if (i >= 3 && depth >= 3 && !inCheck && !isCapture && !isPromo && ext == 0)
                {
                    reduction = LMR_TABLE[std::min(depth, 63)][std::min(i, 63)];
                    if (!isPVNode)
                        reduction += 1;
                    reduction = std::clamp(reduction, 0, depth - 2);
                }
                eval = alphaBeta(board, net, tt, sc, hashPath, depth - 1 - reduction, ply + 1, alpha, alpha + 1e-5, true);
                if (!sc.stop && eval > alpha && reduction > 0)
                {
                    eval = alphaBeta(board, net, tt, sc, hashPath, depth - 1, ply + 1, alpha, alpha + 1e-5, true);
                }
                if (!sc.stop && eval > alpha && eval < beta)
                {
                    eval = alphaBeta(board, net, tt, sc, hashPath, depth - 1, ply + 1, alpha, beta, true);
                }
            }
            board.unmakeMove(move);
            if (sc.stop)
                return 0.0;
            if (eval > maxEval)
            {
                maxEval = eval;
                bestMove = move;
            }
            alpha = std::max(alpha, eval);
            if (beta <= alpha)
            {
                if (!isCapture && !isPromo)
                {
                    sc.addKiller(ply, move);
                    sc.addHistory(true, move, depth);
                }
                break;
            }
        }
        TTFlag flag = (maxEval <= origAlpha)  ? TTFlag::UPPER
                      : (maxEval >= origBeta) ? TTFlag::LOWER
                                              : TTFlag::EXACT;
        tt.store(hash, depth, maxEval, flag, bestMove);
        return maxEval;
    }
    else
    {
        double minEval = 2.0;
        for (int i = 0; i < static_cast<int>(moves.size()); ++i)
        {
            const Move move = moves[i];
            bool isCapture = board.isCapture(move);
            bool isPromo = (move.typeOf() == Move::PROMOTION);

            if (!isPVNode && !inCheck && !isCapture && !isPromo && depth <= 2 && i >= (4 + depth * depth))
            {
                continue;
            }

            board.makeMove(move);
            int ext = (board.inCheck() && ply < 24) ? 1 : 0;
            double eval;
            if (i == 0)
            {
                eval = alphaBeta(board, net, tt, sc, hashPath, depth - 1 + ext, ply + 1, alpha, beta, true);
            }
            else
            {
                int reduction = 0;
                if (i >= 3 && depth >= 3 && !inCheck && !isCapture && !isPromo && ext == 0)
                {
                    reduction = LMR_TABLE[std::min(depth, 63)][std::min(i, 63)];
                    if (!isPVNode)
                        reduction += 1;
                    reduction = std::clamp(reduction, 0, depth - 2);
                }
                eval = alphaBeta(board, net, tt, sc, hashPath, depth - 1 - reduction, ply + 1, beta - 1e-5, beta, true);
                if (!sc.stop && eval < beta && reduction > 0)
                {
                    eval = alphaBeta(board, net, tt, sc, hashPath, depth - 1, ply + 1, beta - 1e-5, beta, true);
                }
                if (!sc.stop && eval < beta && eval > alpha)
                {
                    eval = alphaBeta(board, net, tt, sc, hashPath, depth - 1, ply + 1, alpha, beta, true);
                }
            }
            board.unmakeMove(move);
            if (sc.stop)
                return 0.0;
            if (eval < minEval)
            {
                minEval = eval;
                bestMove = move;
            }
            beta = std::min(beta, eval);
            if (beta <= alpha)
            {
                if (!isCapture && !isPromo)
                {
                    sc.addKiller(ply, move);
                    sc.addHistory(false, move, depth);
                }
                break;
            }
        }
        TTFlag flag = (minEval >= origBeta)    ? TTFlag::LOWER
                      : (minEval <= origAlpha) ? TTFlag::UPPER
                                               : TTFlag::EXACT;
        tt.store(hash, depth, minEval, flag, bestMove);
        return minEval;
    }
}
Move pickBestMove(Board &board, const ChessNet &net, TranspositionTable &tt,
                  int maxDepth, double epsilon, std::mt19937 &rng,
                  int maxTimeMs = 0, SearchStats *outStats = nullptr, int numThreads = 1)
{
    auto searchStart = std::chrono::steady_clock::now();
    initLMR();
    Movelist rootMoves;
    movegen::legalmoves(rootMoves, board);
    if (rootMoves.empty())
        return Move::NO_MOVE;
    std::uniform_real_distribution<double> prob(0.0, 1.0);
    if (epsilon > 0.0 && prob(rng) < epsilon)
    {
        std::uniform_int_distribution<size_t> idx(0, rootMoves.size() - 1);
        return rootMoves[idx(rng)];
    }
    int threadsToUse = (maxTimeMs > 0) ? std::max(1, numThreads) : 1;
    Move globalBestMove = rootMoves[0];
    int globalCompletedDepth = 0;
    double globalFinalScore = 0.0;
    uint64_t totalNodesAllThreads = 0;
    std::atomic<bool> globalStop{false};
    auto sharedDeadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(maxTimeMs);
#pragma omp parallel num_threads(threadsToUse)
    {
        int tid = omp_get_thread_num();
        Board localBoard = board;
        Movelist moves = rootMoves;
        SearchControl sc;
        std::vector<uint64_t> hashPath;
        if (maxTimeMs > 0)
        {
            sc.useTimeLimit = true;
            sc.deadline = sharedDeadline;
        }
        if (tid > 0 && moves.size() > 2)
        {
            std::mt19937 threadRng(1337 + tid * 97);
            std::shuffle(moves.begin() + 1, moves.end(), threadRng);
        }
        Move localBestMove = moves[0];
        bool isWhite = (localBoard.sideToMove() == Color::WHITE);
        int localCompletedDepth = 0;
        double localFinalScore = 0.0;
        int startDepth = (tid == 0) ? 1 : 1 + (tid % 4);
        double prevBestScore = 0.0;
        for (int d = startDepth; d <= maxDepth; ++d)
        {
            if (globalStop.load(std::memory_order_relaxed))
                break;
            uint64_t hash = localBoard.hash();
            double dummy = 0.0;
            Move ttMove = Move::NO_MOVE;
            tt.probe(hash, d, -2.0, 2.0, dummy, ttMove);
            sortMoves(moves, localBoard, ttMove, sc.killers[0][0], sc.killers[0][1], sc.history);

            double delta = 0.12;
            double aspAlpha = -2.0;
            double aspBeta = 2.0;
            if (d >= 5 && std::abs(prevBestScore) < 0.9)
            {
                aspAlpha = std::max(-2.0, prevBestScore - delta);
                aspBeta = std::min(2.0, prevBestScore + delta);
            }
            double bestScore = isWhite ? -2.0 : 2.0;
            Move iterBest = moves[0];
            while (true)
            {
                double alpha = aspAlpha;
                double beta = aspBeta;
                bestScore = isWhite ? -2.0 : 2.0;
                iterBest = moves[0];
                for (int i = 0; i < static_cast<int>(moves.size()); ++i)
                {
                    const Move move = moves[i];
                    localBoard.makeMove(move);
                    double score;
                    if (i == 0)
                    {
                        score = alphaBeta(localBoard, net, tt, sc, hashPath, d - 1, 1, alpha, beta, true);
                    }
                    else if (isWhite)
                    {
                        score = alphaBeta(localBoard, net, tt, sc, hashPath, d - 1, 1, alpha, alpha + 1e-5, true);
                        if (!sc.stop && score > alpha)
                        {
                            score = alphaBeta(localBoard, net, tt, sc, hashPath, d - 1, 1, alpha, beta, true);
                        }
                    }
                    else
                    {
                        score = alphaBeta(localBoard, net, tt, sc, hashPath, d - 1, 1, beta - 1e-5, beta, true);
                        if (!sc.stop && score < beta)
                        {
                            score = alphaBeta(localBoard, net, tt, sc, hashPath, d - 1, 1, alpha, beta, true);
                        }
                    }
                    localBoard.unmakeMove(move);
                    if (sc.stop || globalStop.load(std::memory_order_relaxed))
                        break;
                    if (i == 0 || (isWhite ? (score > bestScore) : (score < bestScore)))
                    {
                        bestScore = score;
                        iterBest = move;
                    }
                    if (isWhite)
                        alpha = std::max(alpha, bestScore);
                    else
                        beta = std::min(beta, bestScore);
                }
                if (sc.stop || globalStop.load(std::memory_order_relaxed))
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
            if (sc.stop || globalStop.load(std::memory_order_relaxed))
                break;
            localBestMove = iterBest;
            localCompletedDepth = d;
            localFinalScore = bestScore;
            prevBestScore = bestScore;
            tt.store(hash, d, bestScore, TTFlag::EXACT, localBestMove);
            auto it = std::find(moves.begin(), moves.end(), iterBest);
            if (it != moves.end() && it != moves.begin())
            {
                std::rotate(moves.begin(), it, it + 1);
            }
            if (maxTimeMs > 0 && std::abs(bestScore) > 1.0)
            {
                globalStop.store(true, std::memory_order_relaxed);
                break;
            }
        }
#pragma omp critical
        {
            totalNodesAllThreads += sc.nodes;
            if (localCompletedDepth > globalCompletedDepth ||
                (tid == 0 && localCompletedDepth >= globalCompletedDepth))
            {
                globalBestMove = localBestMove;
                globalCompletedDepth = localCompletedDepth;
                globalFinalScore = localFinalScore;
            }
        }
    }
    if (outStats)
    {
        auto searchEnd = std::chrono::steady_clock::now();
        outStats->depthReached = globalCompletedDepth;
        outStats->nodes = totalNodesAllThreads;
        outStats->eval = globalFinalScore;
        outStats->timeMs = std::chrono::duration_cast<std::chrono::milliseconds>(searchEnd - searchStart).count();
    }
    return globalBestMove;
}
// ============================================================================
// 4. STAGE 1: SUPERVISED TRAINING ON LEGEND WINS
// ============================================================================
class PGNTrainer : public pgn::Visitor
{
public:
    ChessNet &net;
    Board board;
    std::vector<Board> gamePositions;
    double resultTarget = 0.0;
    std::string whitePlayer, blackPlayer;
    int gamesProcessed = 0;
    int maxGames;
    PGNTrainer(ChessNet &n, int limit) : net(n), maxGames(limit) {}
    static bool isLegend(const std::string &name)
    {
        return name.find("Tal") != std::string::npos ||
               name.find("Morphy") != std::string::npos ||
               name.find("Fischer") != std::string::npos ||
               name.find("Kasparov") != std::string::npos ||
               name.find("Alekhine") != std::string::npos ||
               name.find("Polgar") != std::string::npos;
    }
    void startPgn() override
    {
        board = Board();
        gamePositions.clear();
        resultTarget = 0.0;
        whitePlayer.clear();
        blackPlayer.clear();
    }
    void header(std::string_view key, std::string_view value) override
    {
        if (key == "White")
            whitePlayer = std::string(value);
        else if (key == "Black")
            blackPlayer = std::string(value);
        else if (key == "Result")
        {
            if (value == "1-0")
                resultTarget = 1.0;
            else if (value == "0-1")
                resultTarget = -1.0;
            else
                resultTarget = 0.0;
        }
    }
    void startMoves() override {}
    void move(std::string_view move, std::string_view) override
    {
        Move m = uci::parseSan(board, move);
        if (m != Move::NO_MOVE)
        {
            board.makeMove(m);
            gamePositions.push_back(board);
        }
    }
    void endPgn() override
    {
        if (gamesProcessed >= maxGames)
            return;
        bool legendWonWhite = (resultTarget == 1.0 && isLegend(whitePlayer));
        bool legendWonBlack = (resultTarget == -1.0 && isLegend(blackPlayer));
        if (!legendWonWhite && !legendWonBlack)
            return;
        for (int pass = 0; pass < 2; ++pass)
        {
            for (size_t i = 4; i < gamePositions.size(); ++i)
            {
                net.trainPosition(gamePositions[i], resultTarget, 0.0005);
            }
        }
        gamesProcessed++;
        if (gamesProcessed % 250 == 0)
        {
            std::cout << "[Stage 1 - Legends] Trained on " << gamesProcessed << " winning games...\n";
        }
    }
};
// ============================================================================
// 5. STAGE 2: PARALLEL MULTI-CORE SELF-PLAY REINFORCEMENT LOOP
// ============================================================================
struct SelfPlayGameResult
{
    std::vector<Board> history;
    std::vector<bool> wasRandomMove;
    double outcome = 0.0;
    int winner = 0;
};

struct OpeningLine
{
    std::string name;
    std::vector<std::string> moves;
};

const std::vector<OpeningLine> OPENINGS = {
    // 1. King's Gambit (Accepted & Declined)
    {"King's Gambit Accepted: Kieseritzky", {"e2e4", "e7e5", "f2f4", "e5f4", "g1f3", "g7g5", "h2h4", "g5g4", "f3e5"}},
    {"King's Gambit Accepted: Classical", {"e2e4", "e7e5", "f2f4", "e5f4", "g1f3", "f8e7", "f1c4", "g8f6", "b1c3"}},
    {"King's Gambit Declined: Classical", {"e2e4", "e7e5", "f2f4", "f8c5", "g1f3", "d7d6", "b1c3", "g8f6"}},
    {"King's Gambit Declined: Falkbeer", {"e2e4", "e7e5", "f2f4", "d7d5", "e4d5", "e5e4", "d2d3", "g8f6"}},

    // 2. Smith-Morra Gambit & Anti-Sicilians
    {"Smith-Morra Gambit Accepted: Classical (d6)", {"e2e4", "c7c5", "d2d4", "c5d4", "c2c3", "d4c3", "b1c3", "b8c6", "g1f3", "d7d6", "f1c4", "e7e6"}},
    {"Smith-Morra Gambit Accepted: Scheveningen (e6)", {"e2e4", "c7c5", "d2d4", "c5d4", "c2c3", "d4c3", "b1c3", "b8c6", "g1f3", "e7e6", "f1c4"}},
    {"Smith-Morra Gambit Accepted: Paulsen (a6)", {"e2e4", "c7c5", "d2d4", "c5d4", "c2c3", "d4c3", "b1c3", "b8c6", "g1f3", "a7a6", "f1c4"}},
    {"Smith-Morra Gambit Accepted: Dragon Trap", {"e2e4", "c7c5", "d2d4", "c5d4", "c2c3", "d4c3", "b1c3", "b8c6", "g1f3", "g7g6", "f1c4", "f8g7", "e4e5", "c6e5", "f3e5", "g7e5", "c4f7", "e8f7", "d1d5"}},
    {"Smith-Morra Gambit Declined: Push", {"e2e4", "c7c5", "d2d4", "c5d4", "c2c3", "d4d3", "f1d3", "b8c6", "c3c4"}},
    {"Smith-Morra Gambit Declined: Nf6", {"e2e4", "c7c5", "d2d4", "c5d4", "c2c3", "g8f6", "e4e5", "f6d5", "c3d4"}},
    {"Sicilian Defense: Alapin", {"e2e4", "c7c5", "c2c3", "g8f6", "e4e5", "f6d5", "d2d4", "c5d4", "g1f3", "b8c6"}},

    // 3. Open Sicilian (Najdorf, Dragon, Classical, & Sveshnikov)
    {"Open Sicilian: Najdorf", {"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "f3d4", "g8f6", "b1c3", "a7a6", "c1g5", "e7e6"}},
    {"Open Sicilian: Dragon Yugoslav Attack", {"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "f3d4", "g8f6", "b1c3", "g7g6", "c1e3", "f8g7", "f2f3", "e8g8", "d1d2", "b8c6", "f1c4"}},
    {"Open Sicilian: Classical", {"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "f3d4", "g8f6", "b1c3", "b8c6", "c1g5", "e7e6"}},
    {"Open Sicilian: Sveshnikov", {"e2e4", "c7c5", "g1f3", "b8c6", "d2d4", "c5d4", "f3d4", "g8f6", "b1c3", "e7e5", "d4b5", "d7d6", "c1g5", "a7a6", "b5a3", "b7b5"}},

    // 4. Italian Game, Evans Gambit, & Scotch
    {"Italian Game: Two Knights Defense", {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "g8f6", "d2d3", "f8c5", "c2c3", "d7d6"}},
    {"Italian Game: Giuoco Piano", {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "c2c3", "g8f6", "d2d4", "e5d4", "c3d4", "c5b4"}},
    {"Italian Game: Evans Gambit", {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "b2b4", "c5b4", "c2c3", "b4a5", "d2d4"}},
    {"Scotch Game: Classical", {"e2e4", "e7e5", "g1f3", "b8c6", "d2d4", "e5d4", "f3d4", "f8c5", "c1e3", "d8f6", "c2c3", "g8e7"}},

    // 5. Ruy Lopez (Closed, Open, & Berlin Defense)
    {"Ruy Lopez: Closed", {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "g8f6", "e1g1", "f8e7", "f1e1", "b7b5", "a4b3", "d7d6"}},
    {"Ruy Lopez: Open", {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "g8f6", "e1g1", "f6e4", "d2d4", "b7b5", "a4b3", "d7d5"}},
    {"Ruy Lopez: Berlin Defense", {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "g8f6", "e1g1", "f6e4", "d2d4", "e4d6", "b5c6", "d7c6", "d4e5", "d6f5"}},

    // 6. French Defense (Classical, Advance, Exchange, & Winawer)
    {"French Defense: Classical", {"e2e4", "e7e6", "d2d4", "d7d5", "b1c3", "g8f6", "c1g5", "f8e7", "e4e5", "f6d7", "g5e7", "d8e7"}},
    {"French Defense: Advance", {"e2e4", "e7e6", "d2d4", "d7d5", "e4e5", "c7c5", "c2c3", "b8c6", "g1f3", "d8b6"}},
    {"French Defense: Exchange", {"e2e4", "e7e6", "d2d4", "d7d5", "e4d5", "e6d5", "g1f3", "g8f6", "f1d3", "f8d6", "e1g1", "e8g8"}},
    {"French Defense: Winawer", {"e2e4", "e7e6", "d2d4", "d7d5", "b1c3", "f8b4", "e4e5", "c7c5", "a2a3", "b4c3", "b2c3"}},

    // 7. Caro-Kann Defense (Classical, Advance, & Exchange)
    {"Caro-Kann: Classical", {"e2e4", "c7c6", "d2d4", "d7d5", "b1c3", "d5e4", "c3e4", "c8f5", "e4g3", "f5g6", "h2h4", "h7h6"}},
    {"Caro-Kann: Advance", {"e2e4", "c7c6", "d2d4", "d7d5", "e4e5", "c8f5", "g1f3", "e7e6", "f1e2", "c6c5", "e1g1"}},
    {"Caro-Kann: Exchange", {"e2e4", "c7c6", "d2d4", "d7d5", "e4d5", "c6d5", "f1d3", "b8c6", "c2c3", "g8f6", "c1f4"}},

    // 8. Hypermodern & Counter-Attacking 1. e4 Defenses (Alekhine, Pirc, & Scandinavian)
    {"Alekhine's Defense: Four Pawns Attack", {"e2e4", "g8f6", "e4e5", "f6d5", "d2d4", "d7d6", "c2c4", "d5b6", "f2f4"}},
    {"Pirc Defense: Austrian Attack", {"e2e4", "d7d6", "d2d4", "g8f6", "b1c3", "g7g6", "f2f4", "f8g7", "g1f3", "e8g8"}},
    {"Scandinavian Defense: Main Line", {"e2e4", "d7d5", "e4d5", "d8d5", "b1c3", "d5a5", "d2d4", "g8f6", "g1f3", "c8f5"}},

    // 9. Queen's Gambit, Tarrasch, Slav, & Albin Countergambit
    {"Queen's Gambit Accepted: Main Line", {"d2d4", "d7d5", "c2c4", "d5c4", "g1f3", "g8f6", "e2e3", "e7e6", "f1c4", "c7c5", "e1g1"}},
    {"Queen's Gambit Declined: Orthodox", {"d2d4", "d7d5", "c2c4", "e7e6", "b1c3", "g8f6", "c1g5", "f8e7", "e2e3", "e8g8", "g1f3"}},
    {"Queen's Gambit Declined: Exchange", {"d2d4", "d7d5", "c2c4", "e7e6", "b1c3", "g8f6", "c4d5", "e6d5", "c1g5", "c7c6", "e2e3"}},
    {"Tarrasch Defense: Main Line", {"d2d4", "d7d5", "c2c4", "e7e6", "b1c3", "c7c5", "c4d5", "e6d5", "g1f3", "b8c6", "g2g3", "g8f6"}},
    {"Slav Defense: Main Line", {"d2d4", "d7d5", "c2c4", "c7c6", "g1f3", "g8f6", "b1c3", "d5c4", "a2a4", "c8f5", "e2e3", "e7e6"}},
    {"Slav Defense: Semi-Slav", {"d2d4", "d7d5", "c2c4", "c7c6", "g1f3", "g8f6", "b1c3", "e7e6", "e2e3", "b8d7", "f1d3", "d5c4"}},
    {"Albin Countergambit", {"d2d4", "d7d5", "c2c4", "e7e5", "d4e5", "d5d4", "g1f3", "b8c6", "g2g3", "c8e6", "b1d2"}},

    // 10. Indian Defenses & Catalan (King's Indian, Nimzo, Queen's Indian, Grunfeld)
    {"King's Indian: Classical", {"d2d4", "g8f6", "c2c4", "g7g6", "b1c3", "f8g7", "e2e4", "d7d6", "g1f3", "e8g8", "f1e2", "e7e5"}},
    {"King's Indian: Saemisch", {"d2d4", "g8f6", "c2c4", "g7g6", "b1c3", "f8g7", "e2e4", "d7d6", "f2f3", "e8g8", "c1e3", "e7e5"}},
    {"Nimzo-Indian: Rubinstein", {"d2d4", "g8f6", "c2c4", "e7e6", "b1c3", "f8b4", "e2e3", "e8g8", "f1d3", "d7d5", "g1f3", "c7c5"}},
    {"Nimzo-Indian: Classical", {"d2d4", "g8f6", "c2c4", "e7e6", "b1c3", "f8b4", "d1c2", "e8g8", "a2a3", "b4c3", "c2c3", "b7b6"}},
    {"Queen's Indian Defense: Classical", {"d2d4", "g8f6", "c2c4", "e7e6", "g1f3", "b7b6", "g2g3", "c8b7", "f1g2", "f8e7", "e1g1", "e8g8"}},
    {"Grunfeld Defense: Exchange", {"d2d4", "g8f6", "c2c4", "g7g6", "b1c3", "d7d5", "c4d5", "f6d5", "e2e4", "d5c3", "b2c3", "f8g7"}},
    {"Catalan Opening: Open", {"d2d4", "g8f6", "c2c4", "e7e6", "g2g3", "d7d5", "f1g2", "d5c4", "g1f3", "f8e7", "e1g1", "e8g8"}},

    // 11. Sharp 1. d4 Flank Defenses (Benoni, Benko, & Leningrad Dutch)
    {"Modern Benoni: Classical", {"d2d4", "g8f6", "c2c4", "c7c5", "d4d5", "e7e6", "b1c3", "e6d5", "c4d5", "d7d6", "e2e4", "g7g6"}},
    {"Benko Gambit Accepted", {"d2d4", "g8f6", "c2c4", "c7c5", "d4d5", "b7b5", "c4b5", "a7a6", "b5a6", "g7g6", "b1c3", "f8a6"}},
    {"Dutch Defense: Leningrad", {"d2d4", "f7f5", "g2g3", "g8f6", "f1g2", "g7g6", "g1f3", "f8g7", "e1g1", "e8g8", "c2c4", "d7d6"}},

    // 12. Flank Openings (English & Reti)
    {"English Opening: Reversed Sicilian", {"c2c4", "e7e5", "b1c3", "g8f6", "g1f3", "b8c6", "g2g3", "d7d5", "c4d5", "f6d5", "f1g2"}},
    {"English Opening: Symmetrical", {"c2c4", "c7c5", "b1c3", "b8c6", "g1f3", "g8f6", "g2g3", "g7g6", "f1g2", "f8g7"}},
    {"Reti Opening: King's Indian Attack", {"g1f3", "d7d5", "g2g3", "g8f6", "f1g2", "c7c6", "e1g1", "c8g4", "d2d3", "b8d7", "b1d2", "e7e5"}}};

void runSelfPlay(ChessNet &net, int numGames)
{
    int whiteWins = 0, blackWins = 0, draws = 0;
    const int batchSize = 110;
    const int depth = 12;
    uint32_t baseSeed = std::random_device{}();
    net.syncFloatWeights();

    // Save initial 0-game weights
    // net.save("chessweights0games.bin");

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

            res.history.reserve(220);
            res.wasRandomMove.reserve(220);

            // Seed 80% of training games with one of the 13 curated openings
            if (gameIdx % 5 != 0)
            {
                const auto &line = OPENINGS[gameIdx % OPENINGS.size()];
                for (const auto &uciStr : line.moves)
                {
                    Move m = uci::uciToMove(board, uciStr);
                    if (m != Move::NO_MOVE)
                    {
                        board.makeMove(m);
                        res.history.push_back(board);
                        res.wasRandomMove.push_back(true); // Don't backpropagate forced book moves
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
                    // Self-play at depth 10 now takes roughly the same time as depth 8 did previously
                    m = pickBestMove(board, net, tt, depth, 0.0, rng, 0, nullptr, 1);
                }
                board.makeMove(m);
                res.history.push_back(board);
                res.wasRandomMove.push_back(isRandom);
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
        if (completed == 880 || completed == 1100 || completed == 1650 || completed == 2200)
        {
            net.save("Chessweights/chessweightsDepth" + std::to_string(depth) + "_" + std::to_string(completed) + "-new_games.bin");
        }
    }
}
// ============================================================================
// 6. TERMINAL DISPLAY & HUMAN PLAY MODE
// ============================================================================
void printFancyBoard(const Board &board, bool flipBoard = false)
{
    std::cout << (flipBoard ? "\n      h      g      f      e      d      c      b      a\n"
                            : "\n      a      b      c      d      e      f      g      h\n");
    for (int r = 0; r < 8; ++r)
    {
        int rank = flipBoard ? r : (7 - r);
        for (int subRow = 0; subRow < 3; ++subRow)
        {
            if (subRow == 1)
                std::cout << " " << (rank + 1) << " ";
            else
                std::cout << "   ";
            for (int f = 0; f < 8; ++f)
            {
                int file = flipBoard ? (7 - f) : f;
                Square sq(rank * 8 + file);
                Piece p = board.at(sq);
                bool isLight = ((rank + file) % 2 != 0);
                std::string bg = isLight ? "\033[48;5;252m\033[30m\033[1m"
                                         : "\033[48;5;240m\033[97m\033[1m";
                std::string cell = "       ";
                if (subRow == 1)
                {
                    std::string icon = " ";
                    if (p == Piece::WHITEPAWN)
                        icon = "♙";
                    else if (p == Piece::WHITEKNIGHT)
                        icon = "♘";
                    else if (p == Piece::WHITEBISHOP)
                        icon = "♗";
                    else if (p == Piece::WHITEROOK)
                        icon = "♖";
                    else if (p == Piece::WHITEQUEEN)
                        icon = "♕";
                    else if (p == Piece::WHITEKING)
                        icon = "♔";
                    else if (p == Piece::BLACKPAWN)
                        icon = "♟";
                    else if (p == Piece::BLACKKNIGHT)
                        icon = "♞";
                    else if (p == Piece::BLACKBISHOP)
                        icon = "♝";
                    else if (p == Piece::BLACKROOK)
                        icon = "♜";
                    else if (p == Piece::BLACKQUEEN)
                        icon = "♛";
                    else if (p == Piece::BLACKKING)
                        icon = "♚";
                    cell = "   " + icon + "   ";
                }
                std::cout << bg << cell << "\033[0m";
            }
            if (subRow == 1)
                std::cout << " " << (rank + 1);
            std::cout << "\n";
        }
    }
    std::cout << (flipBoard ? "      h      g      f      e      d      c      b      a\n"
                            : "      a      b      c      d      e      f      g      h\n");
}
void clearScreen()
{
    std::cout << "\033[2J\033[H" << std::flush;
}
void printBoard(const Board &board, bool flipBoard = false)
{
    std::string fileLabels = flipBoard ? "    h   g   f   e   d   c   b   a\n"
                                       : "    a   b   c   d   e   f   g   h\n";
    std::cout << "\n"
              << fileLabels;
    std::cout << "  +---+---+---+---+---+---+---+---+\n";
    for (int r = 0; r < 8; ++r)
    {
        int rank = flipBoard ? r : (7 - r);
        std::cout << (rank + 1) << " |";
        for (int f = 0; f < 8; ++f)
        {
            int file = flipBoard ? (7 - f) : f;
            Piece p = board.at(Square(rank * 8 + file));
            std::string sym = " ";
            if (p == Piece::WHITEPAWN)
                sym = "♙";
            else if (p == Piece::WHITEKNIGHT)
                sym = "♘";
            else if (p == Piece::WHITEBISHOP)
                sym = "♗";
            else if (p == Piece::WHITEROOK)
                sym = "♖";
            else if (p == Piece::WHITEQUEEN)
                sym = "♕";
            else if (p == Piece::WHITEKING)
                sym = "♔";
            else if (p == Piece::BLACKPAWN)
                sym = "♟";
            else if (p == Piece::BLACKKNIGHT)
                sym = "♞";
            else if (p == Piece::BLACKBISHOP)
                sym = "♝";
            else if (p == Piece::BLACKROOK)
                sym = "♜";
            else if (p == Piece::BLACKQUEEN)
                sym = "♛";
            else if (p == Piece::BLACKKING)
                sym = "♚";
            std::cout << " " << sym << " |";
        }
        std::cout << " " << (rank + 1) << "\n";
        std::cout << "  +---+---+---+---+---+---+---+---+\n";
    }
    std::cout << fileLabels;
}
void printMoveHistory(const std::vector<std::string> &moveHistory)
{
    std::cout << "Move History:\n";
    if (moveHistory.empty())
    {
        std::cout << "  (Game start)\n";
        return;
    }
    for (size_t i = 0; i < moveHistory.size(); i += 2)
    {
        int moveNum = (i / 2) + 1;
        std::cout << "  " << moveNum << ". " << moveHistory[i];
        if (i + 1 < moveHistory.size())
        {
            std::cout << "  " << moveHistory[i + 1];
        }
        std::cout << "\n";
    }
}
void saveGameToFile(const std::vector<std::string> &moveHistory, const std::string &resultStr, Color humanColor)
{
    std::string dir = "Games_Against_AI";
    std::filesystem::create_directories(dir);
    std::time_t now = std::time(nullptr);
    char timeBuf[64];
    std::strftime(timeBuf, sizeof(timeBuf), "%Y-%m-%d_%H-%M-%S", std::localtime(&now));
    std::string filePath = dir + "/chessgame_" + std::string(timeBuf) + ".txt";
    std::ofstream out(filePath);
    if (!out)
    {
        std::cout << "Warning: Could not save game to " << filePath << "\n";
        return;
    }
    char dateBuf[32];
    std::strftime(dateBuf, sizeof(dateBuf), "%Y.%m.%d", std::localtime(&now));
    out << "[Event \"Human vs Legend ChessNet\"]\n";
    out << "[Date \"" << dateBuf << "\"]\n";
    out << "[White \"" << (humanColor == Color::WHITE ? "Human" : "ChessNet AI") << "\"]\n";
    out << "[Black \"" << (humanColor == Color::BLACK ? "Human" : "ChessNet AI") << "\"]\n";
    out << "[Result \"" << resultStr << "\"]\n\n";

    for (size_t i = 0; i < moveHistory.size(); i += 2)
    {
        int moveNum = (i / 2) + 1;
        out << moveNum << ". " << moveHistory[i];
        if (i + 1 < moveHistory.size())
        {
            out << " " << moveHistory[i + 1];
        }
        out << "\n";
    }
    out << "\n"
        << resultStr << "\n";
    out.close();
    std::cout << "Game saved to: " << filePath << "\n";
}

Move getBookMove(const Board &board, const std::vector<std::string> &uciHistory, std::mt19937 &rng, std::string &outOpeningName)
{
    std::vector<std::pair<Move, std::string>> candidates;
    size_t ply = uciHistory.size();

    Movelist legal;
    movegen::legalmoves(legal, board);

    for (const auto &line : OPENINGS)
    {
        if (line.moves.size() <= ply)
            continue;

        bool matches = true;
        for (size_t i = 0; i < ply; ++i)
        {
            if (line.moves[i] != uciHistory[i])
            {
                matches = false;
                break;
            }
        }

        if (matches)
        {
            Move bookMove = uci::uciToMove(board, line.moves[ply]);
            if (bookMove != Move::NO_MOVE && std::find(legal.begin(), legal.end(), bookMove) != legal.end())
            {
                candidates.push_back({bookMove, line.name});
            }
        }
    }

    if (candidates.empty())
        return Move::NO_MOVE;

    std::uniform_int_distribution<size_t> dist(0, candidates.size() - 1);
    auto chosen = candidates[dist(rng)];
    outOpeningName = chosen.second;
    return chosen.first;
}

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
            moveHistory.push_back(uci::moveToSan(board, m));
            uciHistory.push_back(uci::moveToUci(m));
            board.makeMove(m);
        }
        else
        {
            std::string bookName;
            Move aiMove = getBookMove(board, uciHistory, rng, bookName);

            if (aiMove != Move::NO_MOVE)
            {
                lastStats = SearchStats{}; // Reset search stats on book moves
                // statusMessage = "AI played from Opening Book (" + bookName + ")";
            }
            else
            {
                std::cout << "AI (" << (isBlack ? "White" : "Black") << ") is calculating (max " << timeout << "s)...\n"
                          << std::flush;
                aiMove = pickBestMove(board, net, tt, maxDepth, playEpsilon, rng, timeout * 1000, &lastStats, omp_get_max_threads());
            }

            moveHistory.push_back(uci::moveToSan(board, aiMove));
            uciHistory.push_back(uci::moveToUci(aiMove));
            board.makeMove(aiMove);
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
// ============================================================================
// MAIN ENTRY POINT
// ============================================================================
int main(int argc, char *argv[])
{
    ChessNet net;
    std::string mode = (argc > 1) ? argv[1] : "train";
    if (mode == "train")
    {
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
        runSelfPlay(net, 2200);
        net.save("chess_weights.bin");
        std::cout << "All training complete! Run './chess_ai play' to challenge your AI.\n";
    }
    else if (mode == "play")
    {
        std::string sideChoice;
        if (argc > 2)
        {
            sideChoice = argv[2];
        }
        else
        {
            std::cout << "Play as White or Black? (w/b): ";
            std::cin >> sideChoice;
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
    }

    else
    {
        std::cout << "Usage:\n  ./chess_ai train          (Train on games.pgn if needed + self-play)\n  ./chess_ai play [w|b]     (Play against your trained model as White or Black)\n";
    }
    return 0;
}
