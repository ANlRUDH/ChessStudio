#pragma once

#include "chess.hpp"

#include <string>
#include <vector>

namespace cs {

enum class MoveClass {
    Book,
    Brilliant,
    Great,
    Best,
    Excellent,
    Good,
    Inaccuracy,
    Mistake,
    Blunder
};

struct EvalScore {
    bool is_mate = false;
    int value = 0;  // centipawns (White POV) or mate-in-N (White POV: +N White mates, -N Black mates)

    int to_white_cp_clamped() const;
    std::string display() const;
};

struct PvLine {
    int multipv = 1;
    int depth = 0;
    uint64_t nodes = 0;
    uint64_t nps = 0;
    EvalScore score;  // Always normalized to White POV
    std::vector<std::string> uci_moves;
    std::vector<std::string> san_moves;
};

struct MoveAnnotation {
    int ply = 0;
    std::string uci;
    std::string san;
    MoveClass classification = MoveClass::Best;
    std::string symbol;
    std::string label;
    EvalScore eval_after;
    double white_win_pct = 50.0;
    double win_loss = 0.0;
    std::string best_uci;
    std::string best_san;
    std::string reason;
};

double cp_to_win_pct(int cp);
double eval_to_white_win_pct(const EvalScore& e);
double move_accuracy_pct(double win_loss);

std::string class_to_label(MoveClass c);
std::string class_to_symbol(MoveClass c);

std::string detect_pv_motif(const Board& root,
                            const std::vector<std::string>& uci_moves,
                            const EvalScore& score);

std::string explain_move_reason(const Board& before,
                                const Move& played,
                                MoveClass mc,
                                const EvalScore& best_eval_white,
                                const EvalScore& after_eval_white,
                                const std::string& best_uci,
                                const std::string& best_san,
                                const std::vector<std::string>& best_pv_uci);

MoveClass classify_move(const Board& before,
                        const Move& played,
                        bool in_book,
                        const EvalScore& best_eval_white,
                        const EvalScore* second_best_eval_white,
                        const EvalScore& after_eval_white,
                        const std::string& best_uci);

}  // namespace cs
