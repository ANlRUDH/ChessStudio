#pragma once

#include "analysis.hpp"
#include "chess.hpp"

#include <string>
#include <vector>

namespace cs {

struct CommentarySet {
    std::string mood = "idle";  // idle, happy, hype, book, sweat, shock
    std::string coach;
    std::string roast;
    std::string fact;
};

CommentarySet generate_move_commentary(const Board& before,
                                       const Move& played,
                                       int ply,
                                       MoveClass mc,
                                       bool in_book,
                                       const EvalScore& best_eval_white,
                                       const EvalScore& after_eval_white,
                                       const std::string& best_uci,
                                       const std::string& best_san,
                                       const std::vector<std::string>& best_pv_uci,
                                       const std::string& factual_reason);

CommentarySet generate_casual_move_commentary(const Board& before,
                                              const Move& played,
                                              int ply,
                                              bool in_book,
                                              bool any_book_seen_yet);

}  // namespace cs
