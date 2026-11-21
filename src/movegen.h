#pragma once

#include <string_view>

#include "position.h"

enum GenType { GEN_ALL, GEN_NOISY };

struct MoveList {
    Move moves[MAX_MOVES];
    int size = 0;

    void add(Move m) { moves[size++] = m; }
    Move* begin() { return moves; }
    Move* end() { return moves + size; }
    const Move* begin() const { return moves; }
    const Move* end() const { return moves + size; }
};

// GEN_NOISY: captures and queen promotions, for quiescence search.
template <GenType T>
void generate(const Position& pos, MoveList& list);

Move parse_move(const Position& pos, std::string_view uci);
