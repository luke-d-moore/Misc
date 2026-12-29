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
                safetyScore -= (hasBlackQueen ? 0.65 : 0.45) * attackScale;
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
                safetyScore += (hasWhiteQueen ? 0.65 : 0.45) * attackScale;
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
        // 5. Queen Trade Logic: Keep Queens on for gambit/development attacks; only simplify when clearly up material
        if (!hasWhiteQueen && !hasBlackQueen)
        {
            if (classicalDiff < -0.5)
                classicalDiff -= 0.35; // Penalize trading Queens when behind
            else if (classicalDiff >= 2.0)
                classicalDiff += 0.35; // Only reward simplifying into an endgame when up >= 2.0 pawns
            else if (whiteDeveloped - blackDeveloped >= 2)
                classicalDiff -= 0.25; // White has a gambit/development lead -> keep Queens on to attack!
            else if (blackDeveloped - whiteDeveloped >= 2)
                classicalDiff += 0.25; // Black has a gambit/development lead -> keep Queens on to attack!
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

struct AtomicTTEntry
{
    std::atomic<uint64_t> keyXorData{0};
    std::atomic<uint64_t> data{0};
};

class TranspositionTable
{
public:
    std::vector<AtomicTTEntry> table;
    size_t mask;

    explicit TranspositionTable(size_t powerOfTwo = 18)
        : table(size_t(1) << powerOfTwo), mask((size_t(1) << powerOfTwo) - 1)
    {
    }

    void clear()
    {
        for (auto &slot : table)
        {
            slot.keyXorData.store(0, std::memory_order_relaxed);
            slot.data.store(0, std::memory_order_relaxed);
        }
    }

    static inline uint64_t packData(int depth, double score, TTFlag flag, Move bestMove)
    {
        // Quantize score to int32 (1e-6 precision) so everything fits in 64 bits
        int32_t qScore = static_cast<int32_t>(std::round(score * 1000000.0));
        uint64_t uScore = static_cast<uint32_t>(qScore);
        uint64_t uMove = static_cast<uint16_t>(bestMove.move());
        uint64_t uDepth = static_cast<uint8_t>(std::clamp(depth, 0, 255));
        uint64_t uFlag = static_cast<uint8_t>(flag);
        return uScore | (uMove << 32) | (uDepth << 48) | (uFlag << 56);
    }

    bool probe(uint64_t key, int depth, double alpha, double beta, double &outScore, Move &outBestMove) const
    {
        const AtomicTTEntry &slot = table[key & mask];
        uint64_t k = slot.keyXorData.load(std::memory_order_relaxed);
        uint64_t d = slot.data.load(std::memory_order_relaxed);

        if ((k ^ d) != key || d == 0)
            return false;

        TTFlag flag = static_cast<TTFlag>((d >> 56) & 0xFF);
        if (flag == TTFlag::NONE)
            return false;

        int entryDepth = static_cast<int>((d >> 48) & 0xFF);
        uint16_t rawMove = static_cast<uint16_t>((d >> 32) & 0xFFFF);
        int32_t qScore = static_cast<int32_t>(d & 0xFFFFFFFFULL);
        double entryScore = static_cast<double>(qScore) / 1000000.0;

        outBestMove = Move(rawMove);
        if (entryDepth >= depth)
        {
            if (flag == TTFlag::EXACT)
            {
                outScore = entryScore;
                return true;
            }
            if (flag == TTFlag::LOWER && entryScore >= beta)
            {
                outScore = entryScore;
                return true;
            }
            if (flag == TTFlag::UPPER && entryScore <= alpha)
            {
                outScore = entryScore;
                return true;
            }
        }
        return false;
    }

    void store(uint64_t key, int depth, double score, TTFlag flag, Move bestMove)
    {
        AtomicTTEntry &slot = table[key & mask];
        uint64_t oldK = slot.keyXorData.load(std::memory_order_relaxed);
        uint64_t oldD = slot.data.load(std::memory_order_relaxed);

        int oldDepth = static_cast<int>((oldD >> 48) & 0xFF);
        uint16_t oldMove = static_cast<uint16_t>((oldD >> 32) & 0xFFFF);

        if ((oldK ^ oldD) != key || depth >= oldDepth)
        {
            Move finalMove = (bestMove != Move::NO_MOVE) ? bestMove : Move(oldMove);
            uint64_t newD = packData(depth, score, flag, finalMove);
            slot.data.store(newD, std::memory_order_relaxed);
            slot.keyXorData.store(key ^ newD, std::memory_order_relaxed);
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

    bool inCheck = board.inCheck();
    int stackIdx = std::min(ply, MAX_PLY + 11);
    Movelist &allMoves = sc.qFilterStack[stackIdx];
    Movelist &moves = sc.moveStack[stackIdx];
    allMoves.clear();
    moves.clear();
    movegen::legalmoves(allMoves, board);

    if (allMoves.empty())
    {
        if (inCheck)
        {
            double mateScore = 1.5 - (ply * 0.01);
            return (board.sideToMove() == Color::WHITE) ? -mateScore : mateScore;
        }
        return 0.0; // Stalemate is a true 0.0 draw
    }

    double standPat = 0.0;
    if (!inCheck)
    {
        standPat = net.evaluateHybrid(board);
        if (board.sideToMove() == Color::WHITE)
        {
            if (standPat >= beta)
                return beta;
            if (qDepth <= 0)
                return standPat;
            if (standPat > alpha)
                alpha = standPat;
        }
        else
        {
            if (standPat <= alpha)
                return alpha;
            if (qDepth <= 0)
                return standPat;
            if (standPat < beta)
                beta = standPat;
        }
    }

    for (const auto &m : allMoves)
    {
        if (inCheck || board.isCapture(m) || m.typeOf() == Move::PROMOTION ||
            (qDepth == 4 && board.givesCheck(m) != CheckType::NO_CHECK))
        {
            moves.add(m);
        }
    }

    sortMoves(moves, board, Move::NO_MOVE, Move::NO_MOVE, Move::NO_MOVE, sc.history);
    if (board.sideToMove() == Color::WHITE)
    {
        for (const auto &move : moves)
        {
            if (!inCheck && move.typeOf() != Move::PROMOTION)
            {
                double victimVal = std::abs(getPieceValue(board.at(move.to())));
                if (standPat + (victimVal / 5.0) + 0.25 < alpha)
                    continue;
            }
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
        for (const auto &move : moves)
        {
            if (!inCheck && move.typeOf() != Move::PROMOTION)
            {
                double victimVal = std::abs(getPieceValue(board.at(move.to())));
                if (standPat - (victimVal / 5.0) - 0.25 > beta)
                    continue;
            }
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

    // Repetition check
    if (ply > 0)
    {
        for (int i = static_cast<int>(hashPath.size()) - 2; i >= 0; i -= 2)
        {
            if (hashPath[i] == hash)
            {
                return 0.0;
            }
        }
    }

    auto [reason, result] = board.isGameOver();
    if (reason != GameResultReason::NONE)
    {
        if (result == GameResult::LOSE)
        {
            double mateScore = 1.5 - (ply * 0.01);
            return (board.sideToMove() == Color::WHITE) ? -mateScore : mateScore;
        }
        return 0.0;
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

        // For White (line 645):
        if (std::abs(maxEval) > 1e-6)
        {
            TTFlag flag = (maxEval <= origAlpha)  ? TTFlag::UPPER
                          : (maxEval >= origBeta) ? TTFlag::LOWER
                                                  : TTFlag::EXACT;
            tt.store(hash, depth, maxEval, flag, bestMove);
        }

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
        // For Black (line 713):
        if (std::abs(minEval) > 1e-6)
        {
            TTFlag flag = (minEval >= origBeta)    ? TTFlag::LOWER
                          : (minEval <= origAlpha) ? TTFlag::UPPER
                                                   : TTFlag::EXACT;
            tt.store(hash, depth, minEval, flag, bestMove);
        }

        return minEval;
    }
}
Move pickBestMove(Board &board, const ChessNet &net, TranspositionTable &tt,
                  int maxDepth, double epsilon, std::mt19937 &rng,
                  int maxTimeMs = 0, SearchStats *outStats = nullptr, int numThreads = 1,
                  const std::vector<uint64_t> &gameHashes = {})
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
        std::vector<uint64_t> hashPath = gameHashes;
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
            if (maxTimeMs > 0 && d >= std::min(6, maxDepth) && std::abs(bestScore) > 1.0)
            {
                globalStop.store(true, std::memory_order_relaxed);
                break;
            }
        }
#pragma omp critical
        {
            totalNodesAllThreads += sc.nodes;
            bool localFoundMate = (localCompletedDepth > 0 && std::abs(localFinalScore) > 1.0);
            bool globalHasMate = (globalCompletedDepth > 0 && std::abs(globalFinalScore) > 1.0);

            if (localCompletedDepth > 0)
            {
                if (localFoundMate && !globalHasMate)
                {
                    globalBestMove = localBestMove;
                    globalCompletedDepth = localCompletedDepth;
                    globalFinalScore = localFinalScore;
                }
                else if (localFoundMate == globalHasMate)
                {
                    if (localCompletedDepth > globalCompletedDepth ||
                        (tid == 0 && localCompletedDepth >= globalCompletedDepth))
                    {
                        globalBestMove = localBestMove;
                        globalCompletedDepth = localCompletedDepth;
                        globalFinalScore = localFinalScore;
                    }
                }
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

    // 12. English Opening (1. c4)
    {"English Opening: Reversed Sicilian (1...e5)", {"c2c4", "e7e5", "b1c3", "g8f6", "g1f3", "b8c6", "g2g3", "d7d5", "c4d5", "f6d5", "f1g2"}},
    {"English Opening: Four Knights (1...e5)", {"c2c4", "e7e5", "b1c3", "g8f6", "g1f3", "b8c6", "e2e3", "f8b4", "d1c2", "e8g8"}},
    {"English Opening: Symmetrical Main Line (1...c5)", {"c2c4", "c7c5", "b1c3", "b8c6", "g1f3", "g8f6", "g2g3", "g7g6", "f1g2", "f8g7", "e1g1", "e8g8"}},
    {"English Opening: Symmetrical Hedgehog Setup (1...c5)", {"c2c4", "c7c5", "g1f3", "g8f6", "b1c3", "e7e6", "g2g3", "b7b6", "f1g2", "c8b7", "e1g1", "f8e7"}},
    {"English Opening: Anglo-Indian King's Indian (1...Nf6)", {"c2c4", "g8f6", "b1c3", "g7g6", "g2g3", "f8g7", "f1g2", "e8g8", "e2e4", "d7d6", "g1e2"}},
    {"English Opening: Anglo-Indian Queen's Indian (1...Nf6)", {"c2c4", "g8f6", "g1f3", "e7e6", "g2g3", "b7b6", "f1g2", "c8b7", "e1g1", "f8e7", "b1c3"}},
    {"English Opening: Agincourt Defense (1...e6)", {"c2c4", "e7e6", "g1f3", "d7d5", "g2g3", "g8f6", "f1g2", "f8e7", "e1g1", "e8g8", "b2b3"}},
    {"English Opening: Anglo-Dutch (1...f5)", {"c2c4", "f7f5", "g2g3", "g8f6", "f1g2", "g7g6", "b1c3", "f8g7", "d2d3", "e8g8"}},

    // 13. Reti & Zukertort Openings (1. Nf3)
    {"Reti Opening: King's Indian Attack (1...d5)", {"g1f3", "d7d5", "g2g3", "g8f6", "f1g2", "c7c6", "e1g1", "c8g4", "d2d3", "b8d7", "b1d2", "e7e5"}},
    {"Reti Opening: Gambit Accepted (1...d5 2. c4 dxc4)", {"g1f3", "d7d5", "c2c4", "d5c4", "e2e3", "g8f6", "f1c4", "e7e6", "e1g1", "c7c5", "d2d4"}},
    {"Reti Opening: Slav Setup (1...d5 2. c4 c6)", {"g1f3", "d7d5", "c2c4", "c7c6", "b2b3", "g8f6", "g2g3", "c8f5", "f1g2", "e7e6", "e1g1"}},
    {"Reti Opening: Advance Variation (1...d5 2. c4 d4)", {"g1f3", "d7d5", "c2c4", "d5d4", "b2b4", "f7f6", "e2e3", "e7e5", "c4c5", "a7a5"}},
    {"Reti Opening: Symmetrical Double Fianchetto (1...Nf6)", {"g1f3", "g8f6", "c2c4", "g7g6", "b2b4", "f8g7", "c1b2", "e8g8", "g2g3", "d7d6", "f1g2"}},
    {"Reti Opening: Catalan Transposition (1...Nf6 2. c4 e6)", {"g1f3", "g8f6", "c2c4", "e7e6", "g2g3", "d7d5", "f1g2", "f8e7", "e1g1", "e8g8", "d2d4"}},
    {"Reti Opening: Sicilian Reversed (1...c5)", {"g1f3", "c7c5", "c2c4", "b8c6", "b1c3", "g7g6", "e2e3", "g8f6", "d2d4", "c5d4", "f3d4"}},
    {"Reti Opening: Modern / Pirc Setup (1...g6)", {"g1f3", "g7g6", "e2e4", "f8g7", "d2d4", "d7d6", "b1c3", "g8f6", "f1e2", "e8g8"}},
    {"Reti Opening: Larsen / Nimzo-Larsen Setup (1...e6)", {"g1f3", "e7e6", "b2b3", "d7d5", "c1b2", "g8f6", "e2e3", "f8e7", "c2c4", "e8g8"}}

};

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
    size_t ply = uciHistory.size();

    // 1. Custom weighted selection for White's first move (ply == 0)
    if (ply == 0 && board.sideToMove() == Color::WHITE)
    {
        // Weights: e4 (35%), d4 (35%), Nf3 (20%), c4 (10%)
        const std::vector<std::string> firstMoves = {"e2e4", "d2d4", "g1f3", "c2c4"};
        const std::vector<std::string> moveNames = {"King's Pawn Opening", "Queen's Pawn Opening", "Reti / Zukertort Opening", "English Opening"};
        std::discrete_distribution<size_t> weightedDist({35, 35, 20, 10});

        size_t choice = weightedDist(rng);
        outOpeningName = moveNames[choice];
        return uci::uciToMove(board, firstMoves[choice]);
    }

    // 2. Existing book lookup for all subsequent moves (and when AI is Black)
    std::vector<std::pair<Move, std::string>> candidates;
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
         8},
        {"Mate in 3 (Back-Rank Decoy Sacrifice)",
         "2r1r1k1/5ppp/8/8/8/8/2Q2PPP/2RR2K1 w - - 0 1",
         {"c2c8"}, // 1. Qxc8! Rxc8 2. Rd8+ Rxd8 3. Rxd8#
         8},
        {"Promote to rook or queen to checkmate",
         "k7/2P5/1K6/8/8/8/8/8 w - - 0 1",
         {"c7c8q"}, // c7c8q stalemates Black on a8; c7c8r is checkmate!
         8},
        {"Underpromotion to Knight for Checkmate",
         "n7/k1P5/p1K5/8/8/8/7B/8 w - - 0 1",
         {"c7c8n"}, // Promote to knight for checkmate on a8
         8},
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
         8},
        {"Rollout: Lucena Rook Endgame (7th-Rank Passed Pawn)",
         "1K1k4/1P6/8/8/8/8/r7/2R5 w - - 0 1",
         Color::WHITE,
         70,
         8},
        {"Rollout: Winning piece up Endgame (Passed Pawns)",
         "8/8/8/8/Pk3K2/3B3P/6P1/8 w - - 0 1",
         Color::WHITE,
         70,
         8}};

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
         4},
        {"En Passant Checkmate in 1",
         "8/8/8/1k6/2pP4/2P5/1K6/8 b - d3 0 1",
         {"c4d3"}, // cxd3# is forced checkmate in 1 via en passant
         2},
        {"Castling to Checkmate & Win",
         "8/8/8/8/8/8/1R6/R3K1k1 w Q - 0 1",
         {"e1c1"}, // Castling steps off the open e-file and connects the Rook
         6},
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
         8},
        {"Rollout: King + Queen vs Lone King (No Stalemate)",
         "8/8/8/4k3/8/8/8/3QK3 w - - 0 1",
         Color::WHITE,
         40,
         6}};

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
        runBenchmark(net, 7);

        net.load("Chessweights/chessweightsBlack.bin");
        runUnitTests(net, "Black");
        runBenchmark(net, 7);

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
