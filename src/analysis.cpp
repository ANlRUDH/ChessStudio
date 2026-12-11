#include "analysis.hpp"

#include <algorithm>
#include <cmath>

namespace cs {

int EvalScore::to_white_cp_clamped() const {
    if (!is_mate) return std::clamp(value, -1500, 1500);
    return (value > 0) ? 1500 : -1500;
}

std::string EvalScore::display() const {
    if (is_mate) {
        if (value > 0) return "M" + std::to_string(value);
        return "-M" + std::to_string(-value);
    }
    double pawns = value / 100.0;
    char buf[24];
    std::snprintf(buf, sizeof(buf), "%+.2f", pawns);
    return std::string(buf);
}

double cp_to_win_pct(int cp) {
    return 50.0 + 50.0 * (2.0 / (1.0 + std::exp(-0.00368208 * static_cast<double>(cp))) - 1.0);
}

double eval_to_white_win_pct(const EvalScore& e) {
    if (e.is_mate) {
        if (e.value > 0) return 100.0;
        if (e.value < 0) return 0.0;
        return 50.0;
    }
    return cp_to_win_pct(e.value);
}

double move_accuracy_pct(double win_loss) {
    double wl = std::max(0.0, win_loss);
    double acc = 103.1668 * std::exp(-0.04354 * wl) - 3.1669;
    return std::clamp(acc, 0.0, 100.0);
}

std::string class_to_label(MoveClass c) {
    switch (c) {
        case MoveClass::Book: return "book";
        case MoveClass::Brilliant: return "brilliant";
        case MoveClass::Great: return "great";
        case MoveClass::Best: return "best";
        case MoveClass::Excellent: return "excellent";
        case MoveClass::Good: return "good";
        case MoveClass::Inaccuracy: return "inaccuracy";
        case MoveClass::Mistake: return "mistake";
        case MoveClass::Blunder: return "blunder";
    }
    return "good";
}

std::string class_to_symbol(MoveClass c) {
    switch (c) {
        case MoveClass::Book: return "";
        case MoveClass::Brilliant: return "!!";
        case MoveClass::Great: return "!";
        case MoveClass::Best: return "★";
        case MoveClass::Excellent: return "✓";
        case MoveClass::Good: return "";
        case MoveClass::Inaccuracy: return "?!";
        case MoveClass::Mistake: return "?";
        case MoveClass::Blunder: return "??";
    }
    return "";
}

MoveClass classify_move(const Board& before,
                        const Move& played,
                        bool in_book,
                        const EvalScore& best_eval_white,
                        const EvalScore* second_best_eval_white,
                        const EvalScore& after_eval_white,
                        const std::string& best_uci) {
    if (in_book) return MoveClass::Book;

    Color mover = before.side_to_move();
    double white_best = eval_to_white_win_pct(best_eval_white);
    double white_after = eval_to_white_win_pct(after_eval_white);

    double mover_best = (mover == WHITE) ? white_best : (100.0 - white_best);
    double mover_after = (mover == WHITE) ? white_after : (100.0 - white_after);
    double win_loss = std::max(0.0, mover_best - mover_after);

    std::string played_uci = before.move_to_uci(played);
    bool is_top = (played_uci == best_uci);

    // Brilliant: sacrifices material (piece left hanging to cheaper/undefended capture)
    // while maintaining high win% and not already completely winning (>92% before)
    if (win_loss <= 2.5 && mover_after >= 40.0 && mover_best < 92.0 &&
        before.leaves_moved_piece_hanging(played)) {
        return MoveClass::Brilliant;
    }

    // Great move: only move that maintains advantage / avoids losing (large gap to PV2)
    if (second_best_eval_white && win_loss <= 1.2) {
        double white_pv2 = eval_to_white_win_pct(*second_best_eval_white);
        double mover_pv2 = (mover == WHITE) ? white_pv2 : (100.0 - white_pv2);
        if ((mover_best - mover_pv2) >= 10.0 && mover_after >= 35.0) {
            return MoveClass::Great;
        }
    }

    if (is_top || win_loss <= 0.5) return MoveClass::Best;
    if (win_loss <= 2.5) return MoveClass::Excellent;
    if (win_loss <= 5.5) return MoveClass::Good;
    if (win_loss <= 11.0) return MoveClass::Inaccuracy;
    if (win_loss <= 22.0) return MoveClass::Mistake;
    return MoveClass::Blunder;
}

namespace {

int piece_cp(PieceType pt) {
    switch (pt) {
        case PAWN: return 100;
        case KNIGHT: return 300;
        case BISHOP: return 320;
        case ROOK: return 500;
        case QUEEN: return 900;
        case KING: return 10000;
        default: return 0;
    }
}

const char* piece_word(PieceType pt) {
    switch (pt) {
        case PAWN: return "pawn";
        case KNIGHT: return "knight";
        case BISHOP: return "bishop";
        case ROOK: return "rook";
        case QUEEN: return "queen";
        case KING: return "king";
        default: return "piece";
    }
}

bool piece_attacks_square(const Board& b, int from, PieceType pt, Color us, int to) {
    if (from == to) return false;
    int ff = from % 8, fr = from / 8;
    int tf = to % 8, tr = to / 8;
    int df = tf - ff, dr = tr - fr;
    int adf = std::abs(df), adr = std::abs(dr);

    if (pt == PAWN) {
        int dir = (us == WHITE) ? 1 : -1;
        return dr == dir && adf == 1;
    }
    if (pt == KNIGHT) {
        return (adf == 1 && adr == 2) || (adf == 2 && adr == 1);
    }
    if (pt == KING) {
        return adf <= 1 && adr <= 1;
    }
    bool diag = (adf == adr);
    bool ortho = (df == 0 || dr == 0);
    if (pt == BISHOP && !diag) return false;
    if (pt == ROOK && !ortho) return false;
    if (pt == QUEEN && !diag && !ortho) return false;

    int sf = (df > 0) ? 1 : ((df < 0) ? -1 : 0);
    int sr = (dr > 0) ? 1 : ((dr < 0) ? -1 : 0);
    int cf = ff + sf, cr = fr + sr;
    while (cf != tf || cr != tr) {
        if (b.piece_type_at(cr * 8 + cf) != NONE_PT) return false;
        cf += sf;
        cr += sr;
    }
    return true;
}

struct ForkInfo {
    bool found = false;
    bool royal = false;
    PieceType first = NONE_PT;
    PieceType second = NONE_PT;
};

ForkInfo detect_fork_after(const Board& after, int to_sq, PieceType attacker_pt, Color us) {
    ForkInfo info;
    if (attacker_pt == KING || attacker_pt == QUEEN) {
        // Queens naturally touch many squares; reserve "fork" label for K/Q royal hits or non-queen forks
        if (attacker_pt == KING) return info;
    }
    Color enemy = (us == WHITE) ? BLACK : WHITE;
    int att_val = piece_cp(attacker_pt);
    std::vector<PieceType> targets;
    bool hits_king = false;
    bool hits_queen = false;

    for (int sq = 0; sq < 64; ++sq) {
        if (after.piece_type_at(sq) == NONE_PT || after.color_at(sq) != enemy) continue;
        PieceType tp = after.piece_type_at(sq);
        if (!piece_attacks_square(after, to_sq, attacker_pt, us, sq)) continue;

        bool undefended = !after.is_square_attacked(sq, enemy);
        bool high_val = (tp == KING || piece_cp(tp) > att_val || (tp != PAWN && undefended));
        if (!high_val) continue;
        if (attacker_pt == QUEEN && tp != KING && !undefended && piece_cp(tp) < 500) continue;

        targets.push_back(tp);
        if (tp == KING) hits_king = true;
        if (tp == QUEEN) hits_queen = true;
    }

    if (targets.size() >= 2) {
        info.found = true;
        info.royal = (hits_king && hits_queen);
        std::sort(targets.begin(), targets.end(), [](PieceType a, PieceType b) {
            return piece_cp(a) > piece_cp(b);
        });
        info.first = targets[0];
        info.second = targets[1];
    }
    return info;
}

struct PinInfo {
    bool found = false;
    PieceType pinned = NONE_PT;
    PieceType behind = NONE_PT;
};

PinInfo detect_pin_after(const Board& after, int to_sq, PieceType attacker_pt, Color us) {
    PinInfo info;
    if (attacker_pt != BISHOP && attacker_pt != ROOK && attacker_pt != QUEEN) return info;
    Color enemy = (us == WHITE) ? BLACK : WHITE;

    static constexpr int DIRS[8][2] = {
        {1,0}, {-1,0}, {0,1}, {0,-1},
        {1,1}, {1,-1}, {-1,1}, {-1,-1}
    };
    int start_d = (attacker_pt == BISHOP) ? 4 : 0;
    int end_d = (attacker_pt == ROOK) ? 4 : 8;
    int ff = to_sq % 8, fr = to_sq / 8;

    for (int d = start_d; d < end_d; ++d) {
        int cf = ff + DIRS[d][0], cr = fr + DIRS[d][1];
        PieceType front_pt = NONE_PT;
        int front_sq = -1;
        while (cf >= 0 && cf < 8 && cr >= 0 && cr < 8) {
            int sq = cr * 8 + cf;
            PieceType pt = after.piece_type_at(sq);
            if (pt != NONE_PT) {
                if (after.color_at(sq) != enemy) break;
                if (front_sq < 0) {
                    if (pt == KING) break;
                    front_pt = pt;
                    front_sq = sq;
                } else {
                    if (pt == KING || (pt == QUEEN && piece_cp(front_pt) < piece_cp(QUEEN))) {
                        info.found = true;
                        info.pinned = front_pt;
                        info.behind = pt;
                        return info;
                    }
                    break;
                }
            }
            cf += DIRS[d][0];
            cr += DIRS[d][1];
        }
    }
    return info;
}

std::string summarize_good_move(const Board& before, const Move& m, bool is_brilliant, bool is_great) {
    Color us = before.side_to_move();
    PieceType moved = (m.promo != NONE_PT) ? static_cast<PieceType>(m.promo) : before.piece_type_at(m.from);
    PieceType captured = before.piece_type_at(m.to);
    if ((m.flags & 1) && captured == NONE_PT) captured = PAWN;

    Board after = before;
    after.make_move(m);
    if (after.is_checkmate()) return "Delivers checkmate";

    auto fk = detect_fork_after(after, m.to, moved, us);
    auto pn = detect_pin_after(after, m.to, moved, us);

    if (is_brilliant) {
        if (fk.found) return std::string("Sacrifices ") + piece_word(moved) + " with a fork";
        if (after.is_check()) return std::string("Sacrifices ") + piece_word(moved) + " to open the king";
        return std::string("Sound sacrifice of ") + piece_word(moved);
    }

    if (fk.royal) return "Royal fork on king and queen";
    if (fk.found) {
        return std::string("Forks ") + piece_word(fk.first) + " and " + piece_word(fk.second);
    }
    if (pn.found) {
        return std::string("Pins ") + piece_word(pn.pinned) + " to " + piece_word(pn.behind);
    }
    if (m.promo != NONE_PT) {
        return std::string("Promotes pawn to ") + piece_word(static_cast<PieceType>(m.promo));
    }
    if (captured != NONE_PT && piece_cp(captured) >= 300) {
        if (before.is_square_attacked(m.to, us) && piece_cp(moved) < piece_cp(captured)) {
            return std::string("Wins ") + piece_word(captured) + " cleanly";
        }
        if (!after.is_square_attacked(m.to, after.side_to_move())) {
            return std::string("Captures undefended ") + piece_word(captured);
        }
    }
    if (is_great) return "Critical only move holding the advantage";
    if (m.flags & 2) return "Castles king to safety";
    if (after.is_check()) return "Gives check with tempo";
    return "";
}

std::string find_threat_on_board(const Board& after, const Move& played) {
    Color mover = (after.side_to_move() == WHITE) ? BLACK : WHITE;
    auto replies = after.generate_legal_moves();

    for (const auto& r : replies) {
        Board tmp = after;
        tmp.make_move(r);
        if (tmp.is_checkmate()) {
            return "Allows checkmate on " + square_to_str(r.to);
        }
    }

    int best_gain = 0;
    PieceType best_victim = NONE_PT;
    int best_sq = -1;
    for (const auto& r : replies) {
        if (!after.is_capture(r)) continue;
        PieceType vic = after.piece_type_at(r.to);
        if ((r.flags & 1) && vic == NONE_PT) vic = PAWN;
        PieceType att = after.piece_type_at(r.from);
        bool undef = !after.is_square_attacked(r.to, mover);
        int net = undef ? piece_cp(vic) : (piece_cp(vic) - piece_cp(att));
        if (net > best_gain && piece_cp(vic) >= 300) {
            best_gain = net;
            best_victim = vic;
            best_sq = r.to;
        }
    }
    if (best_sq >= 0) {
        if (best_sq == played.to) {
            return std::string("Moves ") + piece_word(best_victim) + " onto an attacked square (" + square_to_str(best_sq) + ")";
        }
        return std::string("Leaves ") + piece_word(best_victim) + " hanging on " + square_to_str(best_sq);
    }
    return "";
}

}  // namespace

std::string detect_pv_motif(const Board& root,
                            const std::vector<std::string>& uci_moves,
                            const EvalScore& score) {
    if (uci_moves.empty()) return "";
    if (score.is_mate && std::abs(score.value) <= 6) {
        return "Mate in " + std::to_string(std::abs(score.value));
    }

    Board cur = root;
    auto mv0 = cur.parse_uci(uci_moves[0]);
    if (!mv0) return "";

    Color us = cur.side_to_move();
    PieceType moved = (mv0->promo != NONE_PT) ? static_cast<PieceType>(mv0->promo) : cur.piece_type_at(mv0->from);
    PieceType cap0 = cur.piece_type_at(mv0->to);
    bool is_sac = cur.leaves_moved_piece_hanging(*mv0);
    int start_mat = cur.material_cp(us) - cur.material_cp((us == WHITE) ? BLACK : WHITE);

    Board after0 = cur;
    after0.make_move(*mv0);
    if (after0.is_checkmate()) return "Checkmate";

    auto fk = detect_fork_after(after0, mv0->to, moved, us);
    if (fk.royal) return "Royal Fork";
    if (fk.found) return "Fork";

    auto pn = detect_pin_after(after0, mv0->to, moved, us);
    if (pn.found) return "Pin";

    if (mv0->promo != NONE_PT) return "Promotion";
    if (cap0 == QUEEN) return "Wins Queen";
    if (cap0 == ROOK && !after0.is_square_attacked(mv0->to, after0.side_to_move())) return "Wins Rook";
    if (is_sac) return "Sacrifice";

    // Check 3-ply net material swing along PV
    size_t plies = std::min<size_t>(uci_moves.size(), 4);
    for (size_t i = 0; i < plies; ++i) {
        auto mv = cur.parse_uci(uci_moves[i]);
        if (!mv) break;
        cur.make_move(*mv);
    }
    int end_mat = cur.material_cp(us) - cur.material_cp((us == WHITE) ? BLACK : WHITE);
    if (end_mat - start_mat >= 800) return "Wins Queen";
    if (end_mat - start_mat >= 450) return "Wins Exchange+";
    if (end_mat - start_mat >= 250) return "Wins Piece";
    if (mv0->flags & 2) return "Castles";
    return "";
}

std::string explain_move_reason(const Board& before,
                                const Move& played,
                                MoveClass mc,
                                const EvalScore& best_eval_white,
                                const EvalScore& after_eval_white,
                                const std::string& best_uci,
                                const std::string& best_san,
                                const std::vector<std::string>& best_pv_uci) {
    if (mc == MoveClass::Book) return "Standard opening book move";

    Color mover = before.side_to_move();
    if (mc == MoveClass::Blunder || mc == MoveClass::Mistake || mc == MoveClass::Inaccuracy) {
        Board after = before;
        after.make_move(played);

        bool mover_mates_best = best_eval_white.is_mate &&
                                ((mover == WHITE && best_eval_white.value > 0) ||
                                 (mover == BLACK && best_eval_white.value < 0));
        bool opp_mates_after = after_eval_white.is_mate &&
                               ((mover == WHITE && after_eval_white.value < 0) ||
                                (mover == BLACK && after_eval_white.value > 0));

        std::string threat = find_threat_on_board(after, played);
        std::string missed;
        if (!best_uci.empty()) {
            std::vector<std::string> pv = best_pv_uci.empty() ? std::vector<std::string>{best_uci} : best_pv_uci;
            std::string m_tag = detect_pv_motif(before, pv, best_eval_white);
            if (mover_mates_best) {
                missed = "Misses forced mate with " + best_san;
            } else if (!m_tag.empty()) {
                missed = best_san + " (" + m_tag + ")";
            } else if (!best_san.empty()) {
                missed = best_san + " was much stronger";
            }
        }

        if (opp_mates_after && threat.empty()) {
            threat = "Allows forced checkmate";
        }
        if (!threat.empty() && !missed.empty() && best_uci != before.move_to_uci(played)) {
            return threat + "; " + missed;
        }
        if (!threat.empty()) return threat;
        if (!missed.empty()) return missed;
        return "Drops advantage compared to " + (best_san.empty() ? best_uci : best_san);
    }

    return summarize_good_move(before, played, mc == MoveClass::Brilliant, mc == MoveClass::Great);
}

}  // namespace cs
