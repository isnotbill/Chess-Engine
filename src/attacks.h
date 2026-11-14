#pragma once

#include "bitboard.h"

struct Magic {
    Bitboard mask;
    Bitboard magic;
    Bitboard* attacks;
    unsigned shift;

    unsigned index(Bitboard occupied) const { return unsigned(((occupied & mask) * magic) >> shift); }
};

namespace Attacks {

void init();

extern Bitboard Pawn[2][64];
extern Bitboard Knight[64];
extern Bitboard King[64];
extern Bitboard Between[64][64];
extern Bitboard Line[64][64];
extern Magic BishopMagics[64];
extern Magic RookMagics[64];

}  // namespace Attacks

inline Bitboard pawn_attacks(Color c, Square s) { return Attacks::Pawn[c][s]; }
inline Bitboard knight_attacks(Square s) { return Attacks::Knight[s]; }
inline Bitboard king_attacks(Square s) { return Attacks::King[s]; }

inline Bitboard bishop_attacks(Square s, Bitboard occupied) {
    const Magic& m = Attacks::BishopMagics[s];
    return m.attacks[m.index(occupied)];
}

inline Bitboard rook_attacks(Square s, Bitboard occupied) {
    const Magic& m = Attacks::RookMagics[s];
    return m.attacks[m.index(occupied)];
}

inline Bitboard queen_attacks(Square s, Bitboard occupied) {
    return bishop_attacks(s, occupied) | rook_attacks(s, occupied);
}

template <PieceType Pt>
inline Bitboard attacks_bb(Square s, Bitboard occupied) {
    if constexpr (Pt == KNIGHT) return knight_attacks(s);
    else if constexpr (Pt == BISHOP) return bishop_attacks(s, occupied);
    else if constexpr (Pt == ROOK) return rook_attacks(s, occupied);
    else if constexpr (Pt == QUEEN) return queen_attacks(s, occupied);
    else return king_attacks(s);
}

// Squares strictly between a and b, empty if they don't share a line.
inline Bitboard between_bb(Square a, Square b) { return Attacks::Between[a][b]; }

// The full edge-to-edge line through a and b, empty if they don't share one.
inline Bitboard line_bb(Square a, Square b) { return Attacks::Line[a][b]; }
