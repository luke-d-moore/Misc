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

using namespace chess;
namespace fs = std::filesystem;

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
// PIECE-SQUARE TABLES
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
// 1. SPARSE NEURAL NETWORK (773 -> 64 -> 1)
// ============================================================================
class ChessNet
{
public:
    static constexpr int INPUT_SIZE = 773;
    static constexpr int HIDDEN_SIZE = 64;

    std::vector<std::array<double, HIDDEN_SIZE>> w1;
    std::array<double, HIDDEN_SIZE> b1{};
    std::array<double, HIDDEN_SIZE> w2{};
    double b2 = 0.0;

    std::vector<std::array<float, HIDDEN_SIZE>> fw1;
    std::array<float, HIDDEN_SIZE> fb1{};
    std::array<float, HIDDEN_SIZE> fw2{};
    float fb2 = 0.0f;

    ChessNet()
    {
        w1.resize(INPUT_SIZE);
        fw1.resize(INPUT_SIZE);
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

    double evaluateHybrid(const Board &board) const
    {
        int active[40];
        int count = 0;
        double classicalDiff = 0.0;
        int whiteAttackPieces = 0, blackAttackPieces = 0;
        int wkSq = 4, bkSq = 60;
        int whiteBishops = 0, blackBishops = 0;

        int whiteAttackers[16], blackAttackers[16];
        int numWAtt = 0, numBAtt = 0;

        int whitePawnsOnFile[8] = {0}, blackPawnsOnFile[8] = {0};
        int whitePawnSqs[8], blackPawnSqs[8];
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

        // Boosted development lead (0.16 per piece) + center control
        double spaceScore = 0.16 * (whiteDeveloped - blackDeveloped) + 0.05 * (whiteCenterCtrl - blackCenterCtrl);

        // Open-file (+0.25) & semi-open file (+0.12) compensation for Rooks only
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
        if (board.at(Square(11)) == Piece::WHITEPAWN && board.at(Square(19)) != Piece::NONE)
            pawnStructureScore -= 0.28;
        if (board.at(Square(12)) == Piece::WHITEPAWN && board.at(Square(20)) != Piece::NONE)
            pawnStructureScore -= 0.28;
        if (board.at(Square(51)) == Piece::BLACKPAWN && board.at(Square(43)) != Piece::NONE)
            pawnStructureScore += 0.28;
        if (board.at(Square(52)) == Piece::BLACKPAWN && board.at(Square(44)) != Piece::NONE)
            pawnStructureScore += 0.28;
        // Penalize Queen trades when down material (keep attacking chances alive)
        if (!hasWhiteQueen && !hasBlackQueen)
        {
            if (classicalDiff < -0.5)
                classicalDiff -= 0.35;
            else if (classicalDiff > 0.5)
                classicalDiff += 0.35;
        }
        double totalClassical = classicalDiff + pawnStructureScore + spaceScore + safetyScore;
        double classicalScore = std::tanh(totalClassical / 5.0);
        double nnScore = evaluateFromActiveFast(active, count);
        double tieBreaker = 0.0005 * totalClassical;
        return std::clamp(0.45 * classicalScore + 0.55 * nnScore + tieBreaker, -0.999, 0.999);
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
        if (!in)
            return false;
        syncFloatWeights();
        return true;
    }
};
// ============================================================================
// 2. ZOBRIST TRANSPOSITION TABLE & SEARCH ENGINE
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
    Move killers[MAX_PLY][2];
    int history[2][64][64];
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
        h += bonus - (h * bonus) / 16384;
    }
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
            scores[i] = 1000000;
        else if (board.isCapture(m))
        {
            int victim = static_cast<int>(std::abs(getPieceValue(board.at(m.to()))) * 100);
            int attacker = static_cast<int>(std::abs(getPieceValue(board.at(m.from()))) * 10);
            scores[i] = 100000 + victim - attacker;
        }
        else if (m.typeOf() == Move::PROMOTION)
            scores[i] = 90000;
        else if (m == k1)
            scores[i] = 80000;
        else if (m == k2)
            scores[i] = 70000;
        else
            scores[i] = history[side][m.from().index()][m.to().index()];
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
double quiesce(Board &board, const ChessNet &net, SearchControl &sc, double alpha, double beta, int ply, int qDepth = 4)
{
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
                if (eval > alpha && reduction > 0)
                {
                    eval = alphaBeta(board, net, tt, sc, hashPath, depth - 1, ply + 1, alpha, alpha + 1e-5, true);
                }
                if (eval > alpha && eval < beta)
                {
                    eval = alphaBeta(board, net, tt, sc, hashPath, depth - 1, ply + 1, alpha, beta, true);
                }
            }
            board.unmakeMove(move);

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
                if (eval < beta && reduction > 0)
                {
                    eval = alphaBeta(board, net, tt, sc, hashPath, depth - 1, ply + 1, beta - 1e-5, beta, true);
                }
                if (eval < beta && eval > alpha)
                {
                    eval = alphaBeta(board, net, tt, sc, hashPath, depth - 1, ply + 1, alpha, beta, true);
                }
            }
            board.unmakeMove(move);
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
Move pickBestMove(Board &board, const ChessNet &net, TranspositionTable &tt, int maxDepth,
                  std::mt19937 *jitterRng = nullptr)
{
    initLMR();
    Movelist moves;
    movegen::legalmoves(moves, board);
    if (moves.empty())
        return Move::NO_MOVE;
    SearchControl sc;
    std::vector<uint64_t> hashPath;
    Move bestMove = moves[0];
    bool isWhite = (board.sideToMove() == Color::WHITE);
    double prevBestScore = 0.0;
    std::uniform_real_distribution<double> jitterDist(-0.003, 0.003);

    for (int d = 1; d <= maxDepth; ++d)
    {
        uint64_t hash = board.hash();
        double dummy = 0.0;
        Move ttMove = Move::NO_MOVE;
        tt.probe(hash, d, -2.0, 2.0, dummy, ttMove);
        sortMoves(moves, board, ttMove, sc.killers[0][0], sc.killers[0][1], sc.history);
        double delta = 0.12;
        double aspAlpha = -2.0, aspBeta = 2.0;
        if (d >= 5 && std::abs(prevBestScore) < 0.9)
        {
            aspAlpha = std::max(-2.0, prevBestScore - delta);
            aspBeta = std::min(2.0, prevBestScore + delta);
        }
        double bestScore = isWhite ? -2.0 : 2.0;
        Move iterBest = moves[0];
        while (true)
        {
            double alpha = aspAlpha, beta = aspBeta;
            double pureBestScore = isWhite ? -2.0 : 2.0;   // Tracks true un-jittered best for PVS & Aspiration Windows
            double choiceBestScore = isWhite ? -2.0 : 2.0; // Tracks jittered best for move selection
            iterBest = moves[0];
            bool useJitter = (jitterRng && d == maxDepth);

            for (int i = 0; i < static_cast<int>(moves.size()); ++i)
            {
                const Move move = moves[i];
                board.makeMove(move);
                double score;

                // When jitter is active on the final depth, widen the null-window by the max
                // possible jitter swing (0.016) so close candidate moves get an exact score.
                double margin = useJitter ? 0.006 : 1e-5;

                if (i == 0)
                {
                    score = alphaBeta(board, net, tt, sc, hashPath, d - 1, 1, alpha, beta, true);
                }
                else if (isWhite)
                {
                    double scoutBeta = std::min(beta, alpha + margin);
                    score = alphaBeta(board, net, tt, sc, hashPath, d - 1, 1, alpha, scoutBeta, true);
                    if (score > alpha && scoutBeta < beta)
                        score = alphaBeta(board, net, tt, sc, hashPath, d - 1, 1, alpha, beta, true);
                }
                else
                {
                    double scoutAlpha = std::max(alpha, beta - margin);
                    score = alphaBeta(board, net, tt, sc, hashPath, d - 1, 1, scoutAlpha, beta, true);
                    if (score < beta && scoutAlpha > alpha)
                        score = alphaBeta(board, net, tt, sc, hashPath, d - 1, 1, alpha, beta, true);
                }
                board.unmakeMove(move);

                // 1. Update true search bounds using the PURE score (never the jittered score)
                if (i == 0 || (isWhite ? (score > pureBestScore) : (score < pureBestScore)))
                {
                    pureBestScore = score;
                }
                if (isWhite)
                    alpha = std::max(alpha, pureBestScore);
                else
                    beta = std::min(beta, pureBestScore);

                // 2. Apply jitter separately to pick the move
                double evalForChoice = score;
                if (useJitter && std::abs(score) < 0.9)
                {
                    evalForChoice += jitterDist(*jitterRng);
                }

                if (i == 0 || (isWhite ? (evalForChoice > choiceBestScore) : (evalForChoice < choiceBestScore)))
                {
                    choiceBestScore = evalForChoice;
                    iterBest = move;
                }
            }
            bestScore = pureBestScore; // Ensure aspiration window checks use the true score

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
        bestMove = iterBest;
        prevBestScore = bestScore;
        tt.store(hash, d, bestScore, TTFlag::EXACT, bestMove);
        auto it = std::find(moves.begin(), moves.end(), iterBest);
        if (it != moves.end() && it != moves.begin())
        {
            std::rotate(moves.begin(), it, it + 1);
        }
        if (std::abs(bestScore) > 1.0)
            break;
    }
    return bestMove;
}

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

struct OpeningLine
{
    std::string name;
    std::vector<std::string> moves;
};

const std::vector<OpeningLine> OPENINGS = {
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

    for (const auto &uciStr : OPENINGS[openingIdx].moves)
    {
        Move m = uci::uciToMove(board, uciStr);
        if (m != Move::NO_MOVE)
        {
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
        std::mt19937 *activeJitter = (roundIdx > 0 && ply < 6) ? &rng : nullptr;
        Move m = whiteTurn
                     ? pickBestMove(board, whiteNet, whiteTT, searchDepth, activeJitter)
                     : pickBestMove(board, blackNet, blackTT, searchDepth, activeJitter);

        if (m == Move::NO_MOVE)
            break;
        sanMoves.push_back(uci::moveToSan(board, m));
        board.makeMove(m);
        ++ply;
    }

    auto [reason, result] = board.isGameOver();
    outReason = reason; // Will be GameResultReason::NONE if it hit maxPlies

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

// // Returns: +1 if White won, -1 if Black won, 0 if Draw
// int playSingleGame(const ChessNet &whiteNet, const ChessNet &blackNet, int openingIdx, int searchDepth)
// {
//     Board board;
//     for (const auto &uciStr : OPENINGS[openingIdx])
//     {
//         Move m = uci::uciToMove(board, uciStr);
//         if (m != Move::NO_MOVE)
//             board.makeMove(m);
//     }
//     // Separate transposition tables so players cannot read each other's cached lines
//     TranspositionTable whiteTT(17);
//     TranspositionTable blackTT(17);
//     int ply = 0;
//     const int maxPlies = 220;
//     while (board.isGameOver().first == GameResultReason::NONE && ply < maxPlies)
//     {
//         bool whiteTurn = (board.sideToMove() == Color::WHITE);
//         Move m = whiteTurn
//                      ? pickBestMove(board, whiteNet, whiteTT, searchDepth)
//                      : pickBestMove(board, blackNet, blackTT, searchDepth);
//         if (m == Move::NO_MOVE)
//             break;
//         board.makeMove(m);
//         ++ply;
//     }
//     auto [reason, result] = board.isGameOver();
//     if (result == GameResult::LOSE)
//     {
//         return (board.sideToMove() == Color::BLACK) ? 1 : -1;
//     }
//     return 0;
// }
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
        p.openingStats.resize(OPENINGS.size()); // <-- Add this
        players.push_back(std::move(p));
    }

    // for (const auto &f : files)
    // {
    //     Participant p;
    //     p.name = f;
    //     if (!p.net.load(f))
    //     {
    //         std::cerr << "Warning: Failed to load " << f << ", skipping.\n";
    //         continue;
    //     }
    //     players.push_back(std::move(p));
    // }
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
    int gamesPerPair = static_cast<int>(OPENINGS.size()) * 2 * numRounds;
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

            // #pragma omp parallel for schedule(dynamic, 1)
            //     for (int g = 0; g < totalGames; ++g)
            //     {
            //         const auto &game = schedule[g];
            //         std::vector<std::string> sanMoves;
            //         int outcome = playSingleGame(players[game.whiteIdx].net, players[game.blackIdx].net,
            //                                      game.openingIdx, game.roundIdx, searchDepth, sanMoves);

            // #pragma omp critical
            //         {
            saveTournamentGamePGN(g + 1,
                                  players[game.whiteIdx].name,
                                  players[game.blackIdx].name,
                                  OPENINGS[game.openingIdx].name,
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

            // if (outcome == 1)
            // {
            //     players[game.whiteIdx].wins++;
            //     players[game.whiteIdx].points += 1.0;
            //     players[game.blackIdx].losses++;
            //     h2hPoints[game.whiteIdx][game.blackIdx] += 1.0;
            // }
            // else if (outcome == -1)
            // {
            //     players[game.blackIdx].wins++;
            //     players[game.blackIdx].points += 1.0;
            //     players[game.whiteIdx].losses++;
            //     h2hPoints[game.blackIdx][game.whiteIdx] += 1.0;
            // }
            // else
            // {
            //     players[game.whiteIdx].draws++;
            //     players[game.whiteIdx].points += 0.5;
            //     players[game.blackIdx].draws++;
            //     players[game.blackIdx].points += 0.5;
            //     h2hPoints[game.whiteIdx][game.blackIdx] += 0.5;
            //     h2hPoints[game.blackIdx][game.whiteIdx] += 0.5;
            // }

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
    // int gamesPerPlayer = (N - 1) * OPENINGS.size();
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

            std::cout << "    " << std::left << std::setw(30) << OPENINGS[op].name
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
