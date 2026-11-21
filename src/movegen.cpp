#include "movegen.h"

namespace {

void add_promotions(MoveList& list, Square from, Square to, bool capture, bool underpromotions) {
    const int base = capture ? PROMO_CAPTURE : PROMOTION;
    list.add(Move(from, to, base | (QUEEN - KNIGHT)));
    if (underpromotions) {
        list.add(Move(from, to, base | (KNIGHT - KNIGHT)));
        list.add(Move(from, to, base | (BISHOP - KNIGHT)));
        list.add(Move(from, to, base | (ROOK - KNIGHT)));
    }
}

template <Color Us, GenType T>
void generate_pawn_moves(const Position& pos, MoveList& list, Bitboard check_mask) {
    constexpr Color Them = ~Us;
    constexpr Direction Up = pawn_push(Us);
    constexpr Direction UpWest = Us == WHITE ? NORTH_WEST : SOUTH_WEST;
    constexpr Direction UpEast = Us == WHITE ? NORTH_EAST : SOUTH_EAST;
    constexpr Bitboard Rank3 = rank_bb(Us == WHITE ? 2 : 5);
    constexpr Bitboard Rank7 = rank_bb(Us == WHITE ? 6 : 1);
    constexpr bool All = T == GEN_ALL;

    const Square ksq = pos.king_square(Us);
    const Bitboard pinned = pos.pinned();
    const Bitboard empty = ~pos.pieces();
    const Bitboard enemies = pos.pieces(Them) & check_mask;
    const Bitboard pawns = pos.pieces(Us, PAWN) & ~Rank7;
    const Bitboard promoters = pos.pieces(Us, PAWN) & Rank7;

    auto pin_allows = [&](Square from, Square to) {
        return !(pinned & square_bb(from)) || (line_bb(ksq, from) & square_bb(to));
    };

    auto add_all = [&](Bitboard targets, Direction step, int flag) {
        while (targets) {
            Square to = pop_lsb(targets);
            Square from = to - step;
            if (pin_allows(from, to))
                list.add(Move(from, to, flag));
        }
    };

    auto add_promos = [&](Bitboard targets, Direction step, bool capture) {
        while (targets) {
            Square to = pop_lsb(targets);
            Square from = to - step;
            if (pin_allows(from, to))
                add_promotions(list, from, to, capture, All);
        }
    };

    if constexpr (All) {
        Bitboard single = shift<Up>(pawns) & empty;
        Bitboard twice = shift<Up>(single & Rank3) & empty & check_mask;
        single &= check_mask;

        add_all(single, Up, QUIET);
        while (twice) {
            Square to = pop_lsb(twice);
            Square from = to - Up - Up;
            if (pin_allows(from, to))
                list.add(Move(from, to, DOUBLE_PUSH));
        }
    }

    add_all(shift<UpWest>(pawns) & enemies, UpWest, CAPTURE);
    add_all(shift<UpEast>(pawns) & enemies, UpEast, CAPTURE);

    if (promoters) {
        add_promos(shift<Up>(promoters) & empty & check_mask, Up, false);
        add_promos(shift<UpWest>(promoters) & enemies, UpWest, true);
        add_promos(shift<UpEast>(promoters) & enemies, UpEast, true);
    }

    // Tested by removing both pawns from the board: this catches the
    // horizontal discovered check as well as an unresolved check.
    if (const Square ep = pos.ep_square(); ep != SQ_NONE) {
        const Square cap_sq = ep - Up;
        Bitboard candidates = pawn_attacks(Them, ep) & pawns;
        while (candidates) {
            Square from = pop_lsb(candidates);
            Bitboard occupied = (pos.pieces() ^ square_bb(from) ^ square_bb(cap_sq)) | square_bb(ep);
            if (!(pos.attackers_to(ksq, occupied) & pos.pieces(Them) & ~square_bb(cap_sq)))
                list.add(Move(from, ep, EP_CAPTURE));
        }
    }
}

template <PieceType Pt>
void generate_piece_moves(const Position& pos, MoveList& list, Bitboard targets) {
    const Color us = pos.side_to_move();
    const Square ksq = pos.king_square(us);
    const Bitboard pinned = pos.pinned();
    const Bitboard occupied = pos.pieces();
    const Bitboard enemies = pos.pieces(~us);

    Bitboard pieces = pos.pieces(us, Pt);
    while (pieces) {
        Square from = pop_lsb(pieces);
        Bitboard attacks = attacks_bb<Pt>(from, occupied) & targets;
        if (pinned & square_bb(from))
            attacks &= line_bb(ksq, from);

        for (Bitboard b = attacks & enemies; b;)
            list.add(Move(from, pop_lsb(b), CAPTURE));
        for (Bitboard b = attacks & ~enemies; b;)
            list.add(Move(from, pop_lsb(b), QUIET));
    }
}

template <GenType T>
void generate_king_moves(const Position& pos, MoveList& list) {
    const Color us = pos.side_to_move(), them = ~us;
    const Square ksq = pos.king_square(us);
    const Bitboard enemies = pos.pieces(them);
    const Bitboard occupied = pos.pieces();
    const Bitboard without_king = occupied ^ square_bb(ksq);

    auto attacked = [&](Square s, Bitboard occ) { return pos.attackers_to(s, occ) & enemies; };

    Bitboard targets = king_attacks(ksq) & (T == GEN_ALL ? ~pos.pieces(us) : enemies);
    while (targets) {
        Square to = pop_lsb(targets);
        if (!attacked(to, without_king))
            list.add(Move(ksq, to, (enemies & square_bb(to)) ? CAPTURE : QUIET));
    }

    if (T != GEN_ALL || pos.checkers())
        return;

    const CastlingRight short_right = us == WHITE ? WHITE_OO : BLACK_OO;
    const CastlingRight long_right = us == WHITE ? WHITE_OOO : BLACK_OOO;
    const Square f = relative_square(us, SQ_F1), g = relative_square(us, SQ_G1);
    const Square d = relative_square(us, SQ_D1), c = relative_square(us, SQ_C1);
    const Square b = relative_square(us, SQ_B1);

    if (pos.can_castle(short_right) && !(occupied & (square_bb(f) | square_bb(g)))
        && !attacked(f, occupied) && !attacked(g, occupied))
        list.add(Move(ksq, g, KING_CASTLE));

    if (pos.can_castle(long_right) && !(occupied & (square_bb(b) | square_bb(c) | square_bb(d)))
        && !attacked(d, occupied) && !attacked(c, occupied))
        list.add(Move(ksq, c, QUEEN_CASTLE));
}

}  // namespace

template <GenType T>
void generate(const Position& pos, MoveList& list) {
    const Color us = pos.side_to_move();
    const Bitboard checkers = pos.checkers();

    if (!more_than_one(checkers)) {
        const Bitboard check_mask =
            checkers ? between_bb(pos.king_square(us), lsb(checkers)) | checkers : ~0ULL;
        const Bitboard targets = (T == GEN_ALL ? ~pos.pieces(us) : pos.pieces(~us)) & check_mask;

        if (us == WHITE)
            generate_pawn_moves<WHITE, T>(pos, list, check_mask);
        else
            generate_pawn_moves<BLACK, T>(pos, list, check_mask);

        generate_piece_moves<KNIGHT>(pos, list, targets);
        generate_piece_moves<BISHOP>(pos, list, targets);
        generate_piece_moves<ROOK>(pos, list, targets);
        generate_piece_moves<QUEEN>(pos, list, targets);
    }

    generate_king_moves<T>(pos, list);
}

template void generate<GEN_ALL>(const Position&, MoveList&);
template void generate<GEN_NOISY>(const Position&, MoveList&);

Move parse_move(const Position& pos, std::string_view uci) {
    MoveList list;
    generate<GEN_ALL>(pos, list);
    for (Move m : list)
        if (move_to_uci(m) == uci)
            return m;
    return Move::none();
}
