#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "attacks.h"
#include "types.h"

struct StateInfo {
    Key key;
    Bitboard checkers;
    Bitboard pinned;
    Square ep_square;
    int castling;
    int rule50;
    Piece captured;
};

class Position {
public:
    static constexpr std::string_view StartFen =
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

    Position();

    void set(std::string_view fen);
    std::string fen() const;

    void make_move(Move m);
    void unmake_move(Move m);

    Bitboard pieces() const { return by_color_[WHITE] | by_color_[BLACK]; }
    Bitboard pieces(Color c) const { return by_color_[c]; }
    Bitboard pieces(PieceType pt) const { return by_type_[pt]; }
    Bitboard pieces(PieceType a, PieceType b) const { return by_type_[a] | by_type_[b]; }
    Bitboard pieces(Color c, PieceType pt) const { return by_color_[c] & by_type_[pt]; }
    Bitboard pieces(Color c, PieceType a, PieceType b) const { return by_color_[c] & pieces(a, b); }

    Piece piece_on(Square s) const { return board_[s]; }
    Square king_square(Color c) const { return lsb(pieces(c, KING)); }
    Color side_to_move() const { return side_; }

    Key key() const { return state().key; }
    Bitboard checkers() const { return state().checkers; }
    Bitboard pinned() const { return state().pinned; }
    bool in_check() const { return state().checkers; }
    Square ep_square() const { return state().ep_square; }
    bool can_castle(CastlingRight cr) const { return state().castling & cr; }
    int rule50() const { return state().rule50; }

    Bitboard attackers_to(Square s, Bitboard occupied) const;
    bool is_draw() const;

private:
    const StateInfo& state() const { return history_[ply_]; }
    StateInfo& state() { return history_[ply_]; }

    void put_piece(Piece p, Square s);
    void remove_piece(Square s);
    void move_piece(Square from, Square to);
    void update_check_info();
    Key compute_key() const;

    Bitboard by_type_[6];
    Bitboard by_color_[2];
    Piece board_[64];
    Color side_;
    int ply_;
    int game_ply_;
    std::vector<StateInfo> history_;
};

std::string square_name(Square s);
std::string move_to_uci(Move m);
