#pragma once

#include <atomic>
#include <cstdint>

#include "movegen.h"
#include "position.h"
#include "timeman.h"

struct SearchResult {
    Move best_move = Move::none();
    int score = 0;
    std::uint64_t nodes = 0;
};

class Search {
public:
    explicit Search(const std::atomic<bool>& stop) : stop_(stop) {}

    SearchResult run(const Position& root, const SearchLimits& limits, int move_overhead, bool report);

private:
    int negamax(int alpha, int beta, int depth, int ply);
    int qsearch(int alpha, int beta, int ply);

    void order_moves(const MoveList& list, int* scores) const;
    void update_pv(int ply, Move m);
    bool should_stop();
    void report_iteration(int depth, int score) const;

    const std::atomic<bool>& stop_;
    Position pos_;
    SearchLimits limits_;
    TimeManager time_;
    std::uint64_t nodes_ = 0;
    int seldepth_ = 0;
    bool stopped_ = false;

    Move pv_[MAX_PLY + 1][MAX_PLY + 1];
    int pv_length_[MAX_PLY + 1];
};
