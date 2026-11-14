#include "attacks.h"

#include <initializer_list>

#include "prng.h"

namespace Attacks {

Bitboard Pawn[2][64];
Bitboard Knight[64];
Bitboard King[64];
Bitboard Between[64][64];
Bitboard Line[64][64];
Magic BishopMagics[64];
Magic RookMagics[64];

}  // namespace Attacks

namespace {

Bitboard BishopTable[0x1480];
Bitboard RookTable[0x19000];

Bitboard sliding_attacks(PieceType pt, Square s, Bitboard occupied) {
    static constexpr int RookSteps[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    static constexpr int BishopSteps[4][2] = {{1, 1}, {1, -1}, {-1, 1}, {-1, -1}};

    Bitboard attacks = 0;
    for (const auto& [df, dr] : pt == ROOK ? RookSteps : BishopSteps) {
        int f = file_of(s) + df;
        int r = rank_of(s) + dr;
        while (f >= 0 && f < 8 && r >= 0 && r < 8) {
            Bitboard b = square_bb(make_square(f, r));
            attacks |= b;
            if (occupied & b)
                break;
            f += df;
            r += dr;
        }
    }
    return attacks;
}

// Fancy magic bitboards (Kannan 2007): one shared table per piece type,
// magics found by trial with sparse random numbers.
void init_magics(PieceType pt, Bitboard* table, Magic* magics) {
    static Bitboard occupancy[4096];
    static Bitboard reference[4096];
    static int epoch[4096];
    int attempt = 0;

    Prng rng(0x2545F4914F6CDD1DULL);
    Bitboard* next = table;

    for (Square s = SQ_A1; s <= SQ_H8; ++s) {
        Bitboard edges = ((RANK_1_BB | RANK_8_BB) & ~rank_bb(rank_of(s)))
                       | ((FILE_A_BB | FILE_H_BB) & ~file_bb(file_of(s)));

        Magic& m = magics[s];
        m.mask = sliding_attacks(pt, s, 0) & ~edges;
        m.shift = 64 - popcount(m.mask);
        m.attacks = next;

        int size = 0;
        Bitboard subset = 0;
        do {
            occupancy[size] = subset;
            reference[size] = sliding_attacks(pt, s, subset);
            ++size;
            subset = (subset - m.mask) & m.mask;
        } while (subset);
        next += size;

        for (int i = 0; i < size;) {
            do
                m.magic = rng.sparse();
            while (popcount((m.magic * m.mask) >> 56) < 6);

            ++attempt;
            for (i = 0; i < size; ++i) {
                unsigned idx = m.index(occupancy[i]);
                if (epoch[idx] < attempt) {
                    epoch[idx] = attempt;
                    m.attacks[idx] = reference[i];
                } else if (m.attacks[idx] != reference[i]) {
                    break;
                }
            }
        }
    }
}

}  // namespace

void Attacks::init() {
    static constexpr int KnightSteps[8][2] = {{1, 2}, {2, 1}, {2, -1}, {1, -2},
                                              {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}};

    for (Square s = SQ_A1; s <= SQ_H8; ++s) {
        Bitboard b = square_bb(s);
        Pawn[WHITE][s] = shift<NORTH_EAST>(b) | shift<NORTH_WEST>(b);
        Pawn[BLACK][s] = shift<SOUTH_EAST>(b) | shift<SOUTH_WEST>(b);

        King[s] = shift<NORTH>(b) | shift<SOUTH>(b) | shift<EAST>(b) | shift<WEST>(b)
                | shift<NORTH_EAST>(b) | shift<NORTH_WEST>(b) | shift<SOUTH_EAST>(b)
                | shift<SOUTH_WEST>(b);

        Knight[s] = 0;
        for (const auto& [df, dr] : KnightSteps) {
            int f = file_of(s) + df;
            int r = rank_of(s) + dr;
            if (f >= 0 && f < 8 && r >= 0 && r < 8)
                Knight[s] |= square_bb(make_square(f, r));
        }
    }

    init_magics(BISHOP, BishopTable, BishopMagics);
    init_magics(ROOK, RookTable, RookMagics);

    for (Square a = SQ_A1; a <= SQ_H8; ++a)
        for (Square b = SQ_A1; b <= SQ_H8; ++b) {
            Between[a][b] = Line[a][b] = 0;
            if (a == b)
                continue;
            for (PieceType pt : {BISHOP, ROOK}) {
                if (!(sliding_attacks(pt, a, 0) & square_bb(b)))
                    continue;
                Line[a][b] = (sliding_attacks(pt, a, 0) & sliding_attacks(pt, b, 0))
                           | square_bb(a) | square_bb(b);
                Between[a][b] = sliding_attacks(pt, a, square_bb(b))
                              & sliding_attacks(pt, b, square_bb(a));
            }
        }
}
