#include "position.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cctype>
#include <sstream>

#include "zobrist.h"

namespace {

constexpr std::string_view PieceChars = "PNBRQKpnbrqk";
constexpr int MaxHistory = 4096;

// Castling rights that survive a move from or to each square.
constexpr auto CastlingMask = [] {
    std::array<int, 64> mask{};
    mask.fill(ALL_CASTLING);
    mask[SQ_E1] &= ~(WHITE_OO | WHITE_OOO);
    mask[SQ_H1] &= ~WHITE_OO;
    mask[SQ_A1] &= ~WHITE_OOO;
    mask[SQ_E8] &= ~(BLACK_OO | BLACK_OOO);
    mask[SQ_H8] &= ~BLACK_OO;
    mask[SQ_A8] &= ~BLACK_OOO;
    return mask;
}();

struct RookMove {
    Square from, to;
};

constexpr RookMove castling_rook(Square king_to) {
    switch (king_to) {
    case SQ_G1: return {SQ_H1, SQ_F1};
    case SQ_C1: return {SQ_A1, SQ_D1};
    case SQ_G8: return {SQ_H8, SQ_F8};
    default:    return {SQ_A8, SQ_D8};
    }
}

}  // namespace

Position::Position() : history_(MaxHistory) { set(StartFen); }

void Position::set(std::string_view fen) {
    std::fill(std::begin(by_type_), std::end(by_type_), 0);
    std::fill(std::begin(by_color_), std::end(by_color_), 0);
    std::fill(std::begin(board_), std::end(board_), NO_PIECE);
    ply_ = 0;

    std::istringstream is{std::string(fen)};
    std::string placement, side, castling, ep;
    int rule50 = 0, fullmove = 1;
    is >> placement >> side >> castling >> ep >> rule50 >> fullmove;

    int file = 0, rank = 7;
    for (char c : placement) {
        if (c == '/') {
            --rank;
            file = 0;
        } else if (std::isdigit(static_cast<unsigned char>(c))) {
            file += c - '0';
        } else if (auto idx = PieceChars.find(c); idx != std::string_view::npos) {
            put_piece(Piece(idx), make_square(file++, rank));
        }
    }

    side_ = side == "b" ? BLACK : WHITE;

    StateInfo& st = state();
    st = {};
    st.captured = NO_PIECE;
    for (char c : castling) {
        switch (c) {
        case 'K': st.castling |= WHITE_OO; break;
        case 'Q': st.castling |= WHITE_OOO; break;
        case 'k': st.castling |= BLACK_OO; break;
        case 'q': st.castling |= BLACK_OOO; break;
        }
    }

    // Only keep an en passant square that a pawn can actually capture on,
    // so that transpositions hash identically.
    st.ep_square = SQ_NONE;
    if (ep.size() == 2 && ep[0] >= 'a' && ep[0] <= 'h' && ep[1] >= '1' && ep[1] <= '8') {
        Square sq = make_square(ep[0] - 'a', ep[1] - '1');
        if (pawn_attacks(~side_, sq) & pieces(side_, PAWN))
            st.ep_square = sq;
    }

    st.rule50 = rule50;
    game_ply_ = 2 * (std::max(fullmove, 1) - 1) + (side_ == BLACK);

    update_check_info();
    st.key = compute_key();
}

std::string Position::fen() const {
    std::string out;
    for (int rank = 7; rank >= 0; --rank) {
        int empty = 0;
        for (int file = 0; file < 8; ++file) {
            Piece p = board_[make_square(file, rank)];
            if (p == NO_PIECE) {
                ++empty;
                continue;
            }
            if (empty) {
                out += char('0' + empty);
                empty = 0;
            }
            out += PieceChars[p];
        }
        if (empty)
            out += char('0' + empty);
        if (rank)
            out += '/';
    }

    out += side_ == WHITE ? " w " : " b ";

    const int cr = state().castling;
    if (!cr)
        out += '-';
    if (cr & WHITE_OO) out += 'K';
    if (cr & WHITE_OOO) out += 'Q';
    if (cr & BLACK_OO) out += 'k';
    if (cr & BLACK_OOO) out += 'q';

    out += ' ';
    out += ep_square() == SQ_NONE ? "-" : square_name(ep_square());
    out += ' ' + std::to_string(rule50()) + ' ' + std::to_string(game_ply_ / 2 + 1);
    return out;
}

void Position::make_move(Move m) {
    assert(ply_ + 1 < int(history_.size()));

    const StateInfo& prev = history_[ply_];
    StateInfo& next = history_[++ply_];
    ++game_ply_;

    const Color us = side_, them = ~us;
    const Square from = m.from(), to = m.to();
    const Piece pc = board_[from];

    Key key = prev.key ^ Zobrist::Side;
    if (prev.ep_square != SQ_NONE)
        key ^= Zobrist::EnPassant[file_of(prev.ep_square)];

    next.castling = prev.castling;
    next.rule50 = prev.rule50 + 1;
    next.ep_square = SQ_NONE;
    next.captured = NO_PIECE;

    if (m.is_capture()) {
        Square cap_sq = m.flag() == EP_CAPTURE ? to - pawn_push(us) : to;
        next.captured = board_[cap_sq];
        key ^= Zobrist::Psq[next.captured][cap_sq];
        remove_piece(cap_sq);
        next.rule50 = 0;
    }

    if (m.is_castle()) {
        auto [rook_from, rook_to] = castling_rook(to);
        Piece rook = make_piece(us, ROOK);
        key ^= Zobrist::Psq[rook][rook_from] ^ Zobrist::Psq[rook][rook_to];
        move_piece(rook_from, rook_to);
    }

    key ^= Zobrist::Psq[pc][from] ^ Zobrist::Psq[pc][to];
    move_piece(from, to);

    if (type_of(pc) == PAWN) {
        next.rule50 = 0;

        if (m.is_promotion()) {
            Piece promoted = make_piece(us, m.promotion_type());
            key ^= Zobrist::Psq[pc][to] ^ Zobrist::Psq[promoted][to];
            remove_piece(to);
            put_piece(promoted, to);
        } else if (m.flag() == DOUBLE_PUSH) {
            Square ep = to - pawn_push(us);
            if (pawn_attacks(us, ep) & pieces(them, PAWN)) {
                next.ep_square = ep;
                key ^= Zobrist::EnPassant[file_of(ep)];
            }
        }
    }

    key ^= Zobrist::Castling[next.castling];
    next.castling &= CastlingMask[from] & CastlingMask[to];
    key ^= Zobrist::Castling[next.castling];

    next.key = key;
    side_ = them;
    update_check_info();

    assert(next.key == compute_key());
}

void Position::unmake_move(Move m) {
    side_ = ~side_;
    const Color us = side_;
    const Square from = m.from(), to = m.to();
    const Piece captured = state().captured;

    if (m.is_promotion()) {
        remove_piece(to);
        put_piece(make_piece(us, PAWN), to);
    }

    move_piece(to, from);

    if (m.is_castle()) {
        auto [rook_from, rook_to] = castling_rook(to);
        move_piece(rook_to, rook_from);
    }

    if (captured != NO_PIECE)
        put_piece(captured, m.flag() == EP_CAPTURE ? to - pawn_push(us) : to);

    --ply_;
    --game_ply_;
}

Bitboard Position::attackers_to(Square s, Bitboard occupied) const {
    return (pawn_attacks(BLACK, s) & pieces(WHITE, PAWN))
         | (pawn_attacks(WHITE, s) & pieces(BLACK, PAWN))
         | (knight_attacks(s) & pieces(KNIGHT))
         | (king_attacks(s) & pieces(KING))
         | (bishop_attacks(s, occupied) & pieces(BISHOP, QUEEN))
         | (rook_attacks(s, occupied) & pieces(ROOK, QUEEN));
}

// A single repetition counts as a draw. The 50-move rule is left to the
// search when in check, since the position might be mate.
bool Position::is_draw() const {
    const StateInfo& st = state();

    if (st.rule50 >= 100 && !st.checkers)
        return true;

    const int lookback = std::min(st.rule50, ply_);
    for (int i = 4; i <= lookback; i += 2)
        if (history_[ply_ - i].key == st.key)
            return true;

    return !pieces(PAWN, ROOK) && !pieces(QUEEN) && !more_than_one(pieces(KNIGHT, BISHOP));
}

void Position::put_piece(Piece p, Square s) {
    board_[s] = p;
    by_type_[type_of(p)] |= square_bb(s);
    by_color_[color_of(p)] |= square_bb(s);
}

void Position::remove_piece(Square s) {
    Piece p = board_[s];
    by_type_[type_of(p)] ^= square_bb(s);
    by_color_[color_of(p)] ^= square_bb(s);
    board_[s] = NO_PIECE;
}

void Position::move_piece(Square from, Square to) {
    Piece p = board_[from];
    Bitboard from_to = square_bb(from) | square_bb(to);
    by_type_[type_of(p)] ^= from_to;
    by_color_[color_of(p)] ^= from_to;
    board_[from] = NO_PIECE;
    board_[to] = p;
}

void Position::update_check_info() {
    StateInfo& st = state();
    const Color us = side_, them = ~us;
    const Square ksq = king_square(us);

    st.checkers = attackers_to(ksq, pieces()) & pieces(them);
    st.pinned = 0;

    Bitboard snipers = (rook_attacks(ksq, 0) & pieces(them, ROOK, QUEEN))
                     | (bishop_attacks(ksq, 0) & pieces(them, BISHOP, QUEEN));
    while (snipers) {
        Bitboard blockers = between_bb(ksq, pop_lsb(snipers)) & pieces();
        if (blockers && !more_than_one(blockers))
            st.pinned |= blockers & pieces(us);
    }
}

Key Position::compute_key() const {
    Key key = side_ == BLACK ? Zobrist::Side : 0;
    for (Bitboard b = pieces(); b;) {
        Square s = pop_lsb(b);
        key ^= Zobrist::Psq[board_[s]][s];
    }
    key ^= Zobrist::Castling[state().castling];
    if (ep_square() != SQ_NONE)
        key ^= Zobrist::EnPassant[file_of(ep_square())];
    return key;
}

std::string square_name(Square s) {
    return {char('a' + file_of(s)), char('1' + rank_of(s))};
}

std::string move_to_uci(Move m) {
    if (!m)
        return "0000";
    std::string out = square_name(m.from()) + square_name(m.to());
    if (m.is_promotion())
        out += "nbrq"[m.promotion_type() - KNIGHT];
    return out;
}
