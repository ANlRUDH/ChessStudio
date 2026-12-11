#include "analysis.hpp"
#include "chess.hpp"
#include "commentary.hpp"
#include "openings.hpp"

#include <cassert>
#include <iostream>

int main() {
    using namespace cs;
    init_chess_tables();

    // 1. Standard Perft 1-4
    Board b;
    assert(b.perft(1) == 20);
    assert(b.perft(2) == 400);
    assert(b.perft(3) == 8902);
    assert(b.perft(4) == 197281);

    // 2. Kiwipete Perft 1-3 (castling, captures, promotions, EP)
    assert(b.from_fen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1"));
    assert(b.perft(1) == 48);
    assert(b.perft(2) == 2039);
    assert(b.perft(3) == 97862);

    // 3. Horizontal en-passant pin test (EP must be illegal because king would be exposed to rook)
    assert(b.from_fen("8/8/8/K2pP2r/8/8/8/4k3 w - d6 0 1"));
    auto moves = b.generate_legal_moves();
    bool has_ep = false;
    for (const auto& m : moves) {
        if (b.move_to_uci(m) == "e5d6") has_ep = true;
    }
    assert(!has_ep);

    // 4. FEN round-trip & PGN parse
    std::string sample_pgn = R"(
[Event "Test"]
[White "Carlsen"]
[Black "Nakamura"]
[Result "1-0"]

1. e4 e5 2. Nf3 Nc6 3. Bb5 a6 4. Ba4 Nf6 5. O-O Be7 1-0
)";
    ParsedPgn pgn = parse_pgn(sample_pgn);
    assert(pgn.moves.size() == 10);
    assert(pgn.sans[8] == "O-O");

    // 5. Openings database load & transposition detection
    OpeningBook book;
    bool loaded = book.load_directory("data/openings");
    assert(loaded && book.count() > 3000);

    auto match = book.detect_for_line(START_FEN, pgn.moves, pgn.moves.size());
    assert(match.has_value());
    assert(match->eco.rfind("C", 0) == 0);
    std::cout << "Detected opening: " << match->eco << " - " << match->name << "\n";

    // Transposition test: 1. c4 Nf6 2. d4 e6 == 1. d4 Nf6 2. c4 e6
    ParsedPgn transposed = parse_pgn("1. c4 Nf6 2. d4 e6");
    auto tmatch = book.detect_for_line(START_FEN, transposed.moves, transposed.moves.size());
    assert(tmatch.has_value());
    std::cout << "Transposed opening: " << tmatch->eco << " - " << tmatch->name << "\n";

    // 6. Move classification sanity check
    Board cur;
    auto m_e4 = cur.parse_uci("e2e4").value();
    auto cls_book = classify_move(cur, m_e4, true, EvalScore{false, 30}, nullptr, EvalScore{false, 30}, "e2e4");
    assert(cls_book == MoveClass::Book);

    auto cls_blunder = classify_move(cur, m_e4, false, EvalScore{false, 40}, nullptr, EvalScore{false, -350}, "d2d4");
    assert(cls_blunder == MoveClass::Blunder);

    // 7. Threefold repetition Zobrist hash stability test
    Board rep;
    uint64_t h0 = rep.hash();
    ParsedPgn rep_pgn = parse_pgn("1. Nf3 Nf6 2. Ng1 Ng8 3. Nf3 Nf6 4. Ng1 Ng8");
    int h0_count = 1;
    for (const auto& m : rep_pgn.moves) {
        rep.make_move(m);
        if (rep.hash() == h0) ++h0_count;
    }
    assert(h0_count == 3);

    // 8. Tactical motif & move explanation tests
    Board fk_board;
    assert(fk_board.from_fen("4k3/8/3q4/8/2N5/8/8/4K3 w - - 0 1"));
    assert(detect_pv_motif(fk_board, {"c4d6"}, EvalScore{false, 900}) == "Wins Queen");
    assert(fk_board.from_fen("4k3/8/8/3q4/8/4N3/8/4K3 w - - 0 1"));
    assert(detect_pv_motif(fk_board, {"e3f1"}, EvalScore{false, 100}) == "");
    assert(detect_pv_motif(fk_board, {"e3f5"}, EvalScore{false, 100}) == "Sacrifice");
    assert(fk_board.from_fen("4k3/1q6/8/5N2/8/8/8/4K3 w - - 0 1"));
    // Nd6+ forks king e8 and queen b7
    assert(detect_pv_motif(fk_board, {"f5d6"}, EvalScore{false, 900}) == "Royal Fork");

    Board bl_board;
    assert(bl_board.from_fen("4k3/8/8/8/8/2Q5/8/4K3 w - - 0 1"));
    auto hang_q = bl_board.parse_uci("c3e5").value();
    assert(bl_board.from_fen("4k3/8/3p4/8/8/2Q5/8/4K3 w - - 0 1"));
    hang_q = bl_board.parse_uci("c3e5").value();
    std::string why_hang = explain_move_reason(bl_board, hang_q, MoveClass::Blunder, EvalScore{false, 900}, EvalScore{false, 0}, "c3d3", "Qd3", {"c3d3"});
    assert(why_hang.find("attacked square") != std::string::npos);

    // 9. Funny commentary & personality bank tests
    CommentarySet cm_bl = generate_move_commentary(
        bl_board, hang_q, 12, MoveClass::Blunder, false,
        EvalScore{false, 900}, EvalScore{false, -200},
        "c3d3", "Qd3", {"c3d3"}, why_hang);
    assert(cm_bl.mood == "shock");
    assert(!cm_bl.coach.empty() && !cm_bl.roast.empty());
    assert(cm_bl.coach != cm_bl.roast);

    Board cas_b;
    auto m_e4_live = cas_b.parse_uci("e2e4").value();
    CommentarySet cm_book = generate_casual_move_commentary(cas_b, m_e4_live, 1, true, false);
    assert(cm_book.mood == "book" && !cm_book.roast.empty());

    std::cout << "All chess core, opening, and analysis tests passed!\n";
    return 0;
}
