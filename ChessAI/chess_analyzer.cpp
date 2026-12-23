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
    0.05, -0.05, -0.10, 0.00, 0.00, -0.10, -0.05, 0.05,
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
// 1. SPARSE NEURAL NETWORK (773 -> 64 -> 1) WITH FLOAT SIMD ACCELERATION
// ============================================================================
class ChessNet
{
public:
    static constexpr int INPUT_SIZE = 773;
    static constexpr int HIDDEN_SIZE = 64;

    std::vector<std::array<float, HIDDEN_SIZE>> w1;
    std::array<float, HIDDEN_SIZE> b1{};
    std::array<float, HIDDEN_SIZE> w2{};
    float b2 = 0.0f;

    ChessNet()
    {
        w1.resize(INPUT_SIZE);
        for (auto &row : w1)
            row.fill(0.0f);
    }

    double evaluateFromActive(const int active[40], int activeCount) const
    {
        float outSum = b2;
        for (int j = 0; j < HIDDEN_SIZE; ++j)
        {
            float sum = b1[j];
            for (int k = 0; k < activeCount; ++k)
            {
                sum += w1[active[k]][j];
            }
            float h = (sum > 0.0f) ? sum : 0.01f * sum;
            outSum += h * w2[j];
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
            }
            else if (pIdx == 4)
            {
                whiteAttackPieces += 3;
                if (numWAtt < 16)
                    whiteAttackers[numWAtt++] = sq;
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
            }
            else if (pIdx == 10)
            {
                blackAttackPieces += 3;
                if (numBAtt < 16)
                    blackAttackers[numBAtt++] = sq;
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

        double spaceScore = 0.06 * (whiteDeveloped - blackDeveloped) + 0.05 * (whiteCenterCtrl - blackCenterCtrl);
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
                safetyScore -= 0.25 * (zoneAttackers - 1) * zoneAttackers;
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
                safetyScore += 0.25 * (zoneAttackers - 1) * zoneAttackers;
        }

        if (numWAtt > numBAtt)
            classicalDiff += 0.25 * (numWAtt - numBAtt);
        else if (numBAtt > numWAtt)
            classicalDiff -= 0.25 * (numBAtt - numWAtt);

        if (whiteBishops >= 2)
            classicalDiff += 0.35;
        if (blackBishops >= 2)
            classicalDiff -= 0.35;

        // Penalize blocking unmoved central pawns (prevents awkward moves like 2...Bd6 or 2...Nd7)
        if (board.at(Square(11)) == Piece::WHITEPAWN && board.at(Square(19)) != Piece::NONE)
            pawnStructureScore -= 0.28; // d2 blocked at d3
        if (board.at(Square(12)) == Piece::WHITEPAWN && board.at(Square(20)) != Piece::NONE)
            pawnStructureScore -= 0.28; // e2 blocked at e3
        if (board.at(Square(51)) == Piece::BLACKPAWN && board.at(Square(43)) != Piece::NONE)
            pawnStructureScore += 0.28; // d7 blocked at d6
        if (board.at(Square(52)) == Piece::BLACKPAWN && board.at(Square(44)) != Piece::NONE)
            pawnStructureScore += 0.28; // e7 blocked at e6

        double totalClassical = classicalDiff + pawnStructureScore + spaceScore + safetyScore;
        double classicalScore = std::tanh(totalClassical / 5.0);
        double nnScore = evaluateFromActive(active, count);

        double tieBreaker = 0.0005 * totalClassical;
        return std::clamp(0.75 * classicalScore + 0.25 * nnScore + tieBreaker, -0.999, 0.999);
    }

    bool load(const std::string &path)
    {
        std::ifstream in(path, std::ios::binary);
        if (!in)
            return false;
        std::vector<double> buf(HIDDEN_SIZE);

        for (int i = 0; i < INPUT_SIZE; ++i)
        {
            in.read(reinterpret_cast<char *>(buf.data()), HIDDEN_SIZE * sizeof(double));
            for (int j = 0; j < HIDDEN_SIZE; ++j)
                w1[i][j] = static_cast<float>(buf[j]);
        }
        in.read(reinterpret_cast<char *>(buf.data()), HIDDEN_SIZE * sizeof(double));
        for (int j = 0; j < HIDDEN_SIZE; ++j)
            b1[j] = static_cast<float>(buf[j]);

        in.read(reinterpret_cast<char *>(buf.data()), HIDDEN_SIZE * sizeof(double));
        for (int j = 0; j < HIDDEN_SIZE; ++j)
            w2[j] = static_cast<float>(buf[j]);

        double b2Double = 0.0;
        in.read(reinterpret_cast<char *>(&b2Double), sizeof(double));
        b2 = static_cast<float>(b2Double);
        return true;
    }
};

// ============================================================================
// 2. ZOBRIST TRANSPOSITION TABLE & SEARCH CONTROL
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

    explicit TranspositionTable(size_t powerOfTwo = 24)
    {
        size_t size = size_t(1) << powerOfTwo;
        table.resize(size);
        mask = size - 1;
    }

    void clear() { std::fill(table.begin(), table.end(), TTEntry{}); }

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

    std::vector<std::string> extractPV(Board board, Move firstMove, int maxLen = 16) const
    {
        std::vector<std::string> pv;
        if (firstMove == Move::NO_MOVE)
            return pv;

        std::vector<uint64_t> seenHashes;
        Move currentMove = firstMove;

        for (int i = 0; i < maxLen; ++i)
        {
            Movelist legal;
            movegen::legalmoves(legal, board);
            if (std::find(legal.begin(), legal.end(), currentMove) == legal.end())
                break;

            pv.push_back(uci::moveToSan(board, currentMove));
            board.makeMove(currentMove);

            uint64_t h = board.hash();
            if (std::find(seenHashes.begin(), seenHashes.end(), h) != seenHashes.end())
                break;
            seenHashes.push_back(h);

            TTEntry entry = table[h & mask];
            if (entry.flag != TTFlag::NONE &&
                entry.key == computeSignature(h, entry.depth, entry.score, entry.flag, entry.bestMove) &&
                entry.bestMove != Move::NO_MOVE)
            {
                currentMove = entry.bestMove;
            }
            else
            {
                break;
            }
        }
        return pv;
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
    std::atomic<uint64_t> *sharedNodes = nullptr;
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
        if ((nodes & 2047) == 0)
        {
            if (sharedNodes)
                sharedNodes->fetch_add(2048, std::memory_order_relaxed);
            if (useTimeLimit && std::chrono::steady_clock::now() >= deadline)
            {
                stop = true;
            }
        }
        return stop;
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
            scores[i] = 90000;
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
// 3. QUIESCENCE & HIGH-PRUNING PVS ALPHA-BETA SEARCH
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
            if (board.isCapture(m) || m.typeOf() == Move::PROMOTION)
                moves.add(m);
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
            if (board.isCapture(m) || m.typeOf() == Move::PROMOTION)
                moves.add(m);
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

double alphaBeta(Board &board, const ChessNet &net, TranspositionTable &tt, SearchControl &sc,
                 int depth, int ply, double alpha, double beta, bool allowNull = true)
{
    if (sc.timeExpired())
        return 0.0;

    auto [reason, result] = board.isGameOver();
    if (reason != GameResultReason::NONE)
    {
        if (result == GameResult::LOSE)
        {
            double mateScore = 1.0 + (depth * 0.01);
            return (board.sideToMove() == Color::WHITE) ? -mateScore : mateScore;
        }
        return (board.sideToMove() == Color::WHITE) ? -0.05 : 0.05;
    }

    uint64_t hash = board.hash();
    double ttScore = 0.0;
    Move ttMove = Move::NO_MOVE;
    if (tt.probe(hash, depth, alpha, beta, ttScore, ttMove))
        return ttScore;

    if (depth <= 0)
    {
        // Do not overwrite deep TT entries with depth=0 quiescence nodes
        return quiesce(board, net, sc, alpha, beta, ply);
    }

    bool inCheck = board.inCheck();
    bool isWhite = (board.sideToMove() == Color::WHITE);
    bool isPVNode = (beta - alpha) > 1e-4;

    // Reverse Futility Pruning (Static Null Move Pruning)
    if (!inCheck && !isPVNode && depth <= 5)
    {
        double staticEval = net.evaluateHybrid(board);
        double rfpMargin = 0.14 * depth;
        if (isWhite && staticEval - rfpMargin >= beta)
            return staticEval - rfpMargin;
        if (!isWhite && staticEval + rfpMargin <= alpha)
            return staticEval + rfpMargin;
    }

    // Null-Move Pruning
    if (allowNull && !inCheck && !isPVNode && depth >= 3 && ply > 0 && board.occ().count() > 7)
    {
        int R = 3 + depth / 5;
        board.makeNullMove();
        double nullScore = isWhite
                               ? alphaBeta(board, net, tt, sc, depth - 1 - R, ply + 1, beta - 1e-5, beta, false)
                               : alphaBeta(board, net, tt, sc, depth - 1 - R, ply + 1, alpha, alpha + 1e-5, false);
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

    double origAlpha = alpha, origBeta = beta;
    Move bestMove = moves[0];

    if (isWhite)
    {
        double maxEval = -2.0;
        for (int i = 0; i < static_cast<int>(moves.size()); ++i)
        {
            const Move move = moves[i];
            bool isCapture = board.isCapture(move);
            bool isPromo = (move.typeOf() == Move::PROMOTION);

            // Late Move Pruning (skip hopeless quiet moves near leaves)
            if (!isPVNode && !inCheck && !isCapture && !isPromo && depth <= 3 && i >= (4 + depth * depth))
            {
                continue;
            }

            board.makeMove(move);
            double eval;

            if (i == 0)
            {
                eval = alphaBeta(board, net, tt, sc, depth - 1, ply + 1, alpha, beta, true);
            }
            else
            {
                int reduction = 0;
                if (i >= 3 && depth >= 3 && !inCheck && !isCapture && !isPromo)
                {
                    reduction = LMR_TABLE[std::min(depth, 63)][std::min(i, 63)];
                    if (!isPVNode)
                        reduction += 1;
                    reduction = std::clamp(reduction, 0, depth - 2);
                }

                // Zero-Window Scout Search
                eval = alphaBeta(board, net, tt, sc, depth - 1 - reduction, ply + 1, alpha, alpha + 1e-5, true);

                // Re-search at full depth if reduced search beat alpha
                if (!sc.stop && eval > alpha && reduction > 0)
                {
                    eval = alphaBeta(board, net, tt, sc, depth - 1, ply + 1, alpha, alpha + 1e-5, true);
                }
                // Full window re-search on PV nodes if zero-window scout beat alpha
                if (!sc.stop && eval > alpha && eval < beta)
                {
                    eval = alphaBeta(board, net, tt, sc, depth - 1, ply + 1, alpha, beta, true);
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
        TTFlag flag = (maxEval <= origAlpha) ? TTFlag::UPPER : (maxEval >= origBeta) ? TTFlag::LOWER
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

            if (!isPVNode && !inCheck && !isCapture && !isPromo && depth <= 3 && i >= (4 + depth * depth))
            {
                continue;
            }

            board.makeMove(move);
            double eval;

            if (i == 0)
            {
                eval = alphaBeta(board, net, tt, sc, depth - 1, ply + 1, alpha, beta, true);
            }
            else
            {
                int reduction = 0;
                if (i >= 3 && depth >= 3 && !inCheck && !isCapture && !isPromo)
                {
                    reduction = LMR_TABLE[std::min(depth, 63)][std::min(i, 63)];
                    if (!isPVNode)
                        reduction += 1;
                    reduction = std::clamp(reduction, 0, depth - 2);
                }

                eval = alphaBeta(board, net, tt, sc, depth - 1 - reduction, ply + 1, beta - 1e-5, beta, true);

                if (!sc.stop && eval < beta && reduction > 0)
                {
                    eval = alphaBeta(board, net, tt, sc, depth - 1, ply + 1, beta - 1e-5, beta, true);
                }
                if (!sc.stop && eval < beta && eval > alpha)
                {
                    eval = alphaBeta(board, net, tt, sc, depth - 1, ply + 1, alpha, beta, true);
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
        TTFlag flag = (minEval >= origBeta) ? TTFlag::LOWER : (minEval <= origAlpha) ? TTFlag::UPPER
                                                                                     : TTFlag::EXACT;
        tt.store(hash, depth, minEval, flag, bestMove);
        return minEval;
    }
}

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
        sc.sharedNodes = &globalNodes;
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
                        double score;

                        if (!searchedFirst)
                        {
                            score = alphaBeta(bCopy, net, tt, sc, d - 1, 1, alpha, beta, true);
                            searchedFirst = true;
                        }
                        else if (isWhite)
                        {
                            score = alphaBeta(bCopy, net, tt, sc, d - 1, 1, alpha, alpha + 1e-5, true);
                            if (!sc.stop && score > alpha)
                            {
                                score = alphaBeta(bCopy, net, tt, sc, d - 1, 1, alpha, beta, true);
                            }
                        }
                        else
                        {
                            score = alphaBeta(bCopy, net, tt, sc, d - 1, 1, beta - 1e-5, beta, true);
                            if (!sc.stop && score < beta)
                            {
                                score = alphaBeta(bCopy, net, tt, sc, d - 1, 1, alpha, beta, true);
                            }
                        }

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

                    // Compare against original aspiration bounds (aspAlpha / aspBeta), NOT mutated alpha / beta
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
                line.pv = tt.extractPV(board, bestMove, 16);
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
                            std::cout << "  #" << (i + 1) << " : ";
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
    }
}

// ============================================================================
// 5. BOARD DISPLAY & INTERACTIVE ANALYSIS CLI
// ============================================================================
void printBoard(const Board &board)
{
    std::cout << "\n    a   b   c   d   e   f   g   h\n";
    std::cout << "  +---+---+---+---+---+---+---+---+\n";
    for (int rank = 7; rank >= 0; --rank)
    {
        std::cout << (rank + 1) << " |";
        for (int file = 0; file < 8; ++file)
        {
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
    std::cout << "    a   b   c   d   e   f   g   h\n";
    std::cout << "FEN: " << board.getFen() << "\n";
}

int main()
{
    ChessNet net;
    if (!net.load("chess_weights_to_play.bin"))
    {
        std::cout << "Warning: chess_weights_to_play.bin not found. Using zero-initialized NN weights.\n";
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
