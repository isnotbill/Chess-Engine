#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "types.h"

enum Bound : std::uint8_t { BOUND_NONE, BOUND_UPPER, BOUND_LOWER, BOUND_EXACT };

struct TTEntry {
    std::uint16_t key16;
    std::uint16_t move;
    std::int16_t score;
    std::uint8_t depth;
    std::uint8_t gen_bound;

    Bound bound() const { return Bound(gen_bound & 3); }
    std::uint8_t generation() const { return gen_bound >> 2; }
};

class TranspositionTable {
public:
    TranspositionTable() { resize(16); }

    void resize(std::size_t mb);
    void clear();
    void new_search() { generation_ = (generation_ + 1) & 63; }

    bool probe(Key key, TTEntry& out) const;
    void store(Key key, Move move, int score, int depth, Bound bound);
    int hashfull() const;

private:
    struct alignas(32) Cluster {
        TTEntry entries[4];
    };

    Cluster& cluster(Key key) { return table_[(unsigned __int128)key * table_.size() >> 64]; }
    const Cluster& cluster(Key key) const { return table_[(unsigned __int128)key * table_.size() >> 64]; }

    std::vector<Cluster> table_;
    std::uint8_t generation_ = 1;
};

// Mate scores are stored relative to the node, not the root.
inline int score_to_tt(int score, int ply) {
    return score >= VALUE_MATE_IN_MAX_PLY ? score + ply : score <= -VALUE_MATE_IN_MAX_PLY ? score - ply : score;
}

inline int score_from_tt(int score, int ply) {
    return score >= VALUE_MATE_IN_MAX_PLY ? score - ply : score <= -VALUE_MATE_IN_MAX_PLY ? score + ply : score;
}
