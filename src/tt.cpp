#include "tt.h"

#include <algorithm>

void TranspositionTable::resize(std::size_t mb) {
    const std::size_t clusters = std::max<std::size_t>(1, mb * 1024 * 1024 / sizeof(Cluster));
    table_.assign(clusters, Cluster{});
    generation_ = 1;
}

void TranspositionTable::clear() {
    std::fill(table_.begin(), table_.end(), Cluster{});
    generation_ = 1;
}

bool TranspositionTable::probe(Key key, TTEntry& out) const {
    const auto key16 = std::uint16_t(key);
    for (const TTEntry& e : cluster(key).entries)
        if (e.key16 == key16 && e.bound() != BOUND_NONE) {
            out = e;
            return true;
        }
    return false;
}

// Replace the same position if present, otherwise the entry with the
// lowest depth, counting older searches as shallower.
void TranspositionTable::store(Key key, Move move, int score, int depth, Bound bound) {
    const auto key16 = std::uint16_t(key);
    auto worth = [&](const TTEntry& e) { return e.depth - 8 * ((generation_ - e.generation()) & 63); };

    TTEntry* replace = nullptr;
    for (TTEntry& e : cluster(key).entries) {
        if (e.key16 == key16 || e.bound() == BOUND_NONE) {
            replace = &e;
            break;
        }
        if (!replace || worth(e) < worth(*replace))
            replace = &e;
    }

    if (move || replace->key16 != key16)
        replace->move = move.raw();
    replace->key16 = key16;
    replace->score = std::int16_t(score);
    replace->depth = std::uint8_t(std::clamp(depth, 0, 255));
    replace->gen_bound = std::uint8_t(generation_ << 2 | bound);
}

int TranspositionTable::hashfull() const {
    const std::size_t sample = std::min<std::size_t>(250, table_.size());
    int used = 0;
    for (std::size_t i = 0; i < sample; ++i)
        for (const TTEntry& e : table_[i].entries)
            used += e.bound() != BOUND_NONE && e.generation() == generation_;
    return int(used * 1000 / (sample * 4));
}
