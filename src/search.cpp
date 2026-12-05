#include "search.h"

#include <algorithm>
#include <cstdlib>
#include <format>
#include <utility>

#include "eval.h"
#include "uci.h"

namespace {

constexpr int PieceValue[6] = {100, 320, 330, 500, 900, 0};

std::string format_score(int score) {
    if (std::abs(score) >= VALUE_MATE_IN_MAX_PLY) {
        const int moves = (VALUE_MATE - std::abs(score) + 1) / 2;
        return std::format("mate {}", score > 0 ? moves : -moves);
    }
    return std::format("cp {}", score);
}

Move pick_move(MoveList& list, int* scores, int index) {
    int best = index;
    for (int i = index + 1; i < list.size; ++i)
        if (scores[i] > scores[best])
            best = i;
    std::swap(list.moves[index], list.moves[best]);
    std::swap(scores[index], scores[best]);
    return list.moves[index];
}

}  // namespace

SearchResult Search::run(const Position& root, const SearchLimits& limits, int move_overhead, bool report) {
    pos_ = root;
    limits_ = limits;
    nodes_ = 0;
    stopped_ = false;
    time_.start(limits, root.side_to_move(), move_overhead);
    tt_.new_search();

    SearchResult result;
    MoveList root_moves;
    generate<GEN_ALL>(pos_, root_moves);
    if (root_moves.size == 0)
        return result;
    result.best_move = root_moves.moves[0];

    const int max_depth = limits.depth > 0 ? std::min(limits.depth, MAX_PLY - 1) : MAX_PLY - 1;
    for (int depth = 1; depth <= max_depth; ++depth) {
        seldepth_ = 0;
        const int score = negamax(-VALUE_INFINITE, VALUE_INFINITE, depth, 0);
        if (stopped_)
            break;

        result.best_move = pv_[0][0];
        result.score = score;
        if (report)
            report_iteration(depth, score);

        if (time_.soft_limit_reached())
            break;
    }

    result.nodes = nodes_;
    return result;
}

int Search::negamax(int alpha, int beta, int depth, int ply) {
    pv_length_[ply] = ply;

    if (depth <= 0)
        return qsearch(alpha, beta, ply);

    if (should_stop())
        return 0;
    ++nodes_;

    if (ply > 0 && pos_.is_draw())
        return VALUE_DRAW;

    if (ply >= MAX_PLY)
        return evaluate(pos_);

    TTEntry tte;
    const bool tt_hit = tt_.probe(pos_.key(), tte);
    const Move tt_move = tt_hit ? Move(tte.move) : Move::none();

    if (tt_hit && ply > 0 && tte.depth >= depth) {
        const int tt_score = score_from_tt(tte.score, ply);
        const Bound bound = tte.bound();
        if (bound == BOUND_EXACT || (bound == BOUND_LOWER && tt_score >= beta)
            || (bound == BOUND_UPPER && tt_score <= alpha))
            return tt_score;
    }

    MoveList list;
    generate<GEN_ALL>(pos_, list);
    if (list.size == 0)
        return pos_.in_check() ? mated_in(ply) : VALUE_DRAW;

    int scores[MAX_MOVES];
    order_moves(list, scores, tt_move);

    const int original_alpha = alpha;
    int best = -VALUE_INFINITE;
    Move best_move = Move::none();
    for (int i = 0; i < list.size; ++i) {
        const Move m = pick_move(list, scores, i);

        pos_.make_move(m);
        const int score = -negamax(-beta, -alpha, depth - 1, ply + 1);
        pos_.unmake_move(m);

        if (stopped_)
            return 0;

        if (score > best) {
            best = score;
            if (score > alpha) {
                alpha = score;
                best_move = m;
                update_pv(ply, m);
                if (alpha >= beta)
                    break;
            }
        }
    }

    const Bound bound = best >= beta ? BOUND_LOWER : alpha > original_alpha ? BOUND_EXACT : BOUND_UPPER;
    tt_.store(pos_.key(), best_move, score_to_tt(best, ply), depth, bound);
    return best;
}

int Search::qsearch(int alpha, int beta, int ply) {
    pv_length_[ply] = ply;

    if (should_stop())
        return 0;
    ++nodes_;
    seldepth_ = std::max(seldepth_, ply);

    if (ply >= MAX_PLY)
        return evaluate(pos_);

    // In check every evasion is searched; standing pat would miss mates.
    const bool in_check = pos_.in_check();
    int best = -VALUE_INFINITE;
    MoveList list;

    if (in_check) {
        generate<GEN_ALL>(pos_, list);
        if (list.size == 0)
            return mated_in(ply);
    } else {
        best = evaluate(pos_);
        if (best >= beta)
            return best;
        alpha = std::max(alpha, best);
        generate<GEN_NOISY>(pos_, list);
    }

    int scores[MAX_MOVES];
    order_moves(list, scores, Move::none());

    for (int i = 0; i < list.size; ++i) {
        const Move m = pick_move(list, scores, i);

        pos_.make_move(m);
        const int score = -qsearch(-beta, -alpha, ply + 1);
        pos_.unmake_move(m);

        if (stopped_)
            return 0;

        if (score > best) {
            best = score;
            if (score > alpha) {
                alpha = score;
                update_pv(ply, m);
                if (alpha >= beta)
                    break;
            }
        }
    }

    return best;
}

// MVV-LVA: most valuable victim first, cheapest attacker breaks ties.
void Search::order_moves(const MoveList& list, int* scores, Move tt_move) const {
    for (int i = 0; i < list.size; ++i) {
        const Move m = list.moves[i];
        if (m == tt_move) {
            scores[i] = 1'000'000;
            continue;
        }
        int score = 0;
        if (m.is_capture()) {
            const PieceType victim = m.flag() == EP_CAPTURE ? PAWN : type_of(pos_.piece_on(m.to()));
            const PieceType attacker = type_of(pos_.piece_on(m.from()));
            score = 100'000 + PieceValue[victim] * 10 - PieceValue[attacker];
        }
        if (m.is_promotion())
            score += 90'000 + PieceValue[m.promotion_type()];
        scores[i] = score;
    }
}

void Search::update_pv(int ply, Move m) {
    pv_[ply][ply] = m;
    for (int i = ply + 1; i < pv_length_[ply + 1]; ++i)
        pv_[ply][i] = pv_[ply + 1][i];
    pv_length_[ply] = std::max(pv_length_[ply + 1], ply + 1);
}

bool Search::should_stop() {
    if (!stopped_ && (nodes_ & 2047) == 0)
        stopped_ = stop_.load(std::memory_order_relaxed) || time_.hard_limit_reached()
                || (limits_.nodes && nodes_ >= limits_.nodes);
    return stopped_;
}

void Search::report_iteration(int depth, int score) const {
    const std::int64_t ms = time_.elapsed();
    std::string pv;
    for (int i = 0; i < pv_length_[0]; ++i)
        pv += ' ' + move_to_uci(pv_[0][i]);

    send_line(std::format("info depth {} seldepth {} score {} nodes {} nps {} hashfull {} time {} pv{}", depth,
                          seldepth_, format_score(score), nodes_, nodes_ * 1000 / std::max<std::int64_t>(ms, 1),
                          tt_.hashfull(), ms, pv));
}
