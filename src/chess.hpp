#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cs {

enum Color : uint8_t { WHITE = 0, BLACK = 1 };
enum PieceType : uint8_t { PAWN = 0, KNIGHT = 1, BISHOP = 2, ROOK = 3, QUEEN = 4, KING = 5, NONE_PT = 6 };

enum CastlingRights : uint8_t {
    WK = 1 << 0,
    WQ = 1 << 1,
    BK = 1 << 2,
    BQ = 1 << 3
};

struct Move {
    uint8_t from = 0;
    uint8_t to = 0;
    uint8_t promo = NONE_PT;
    uint8_t flags = 0;  // bit 0: ep, bit 1: castle, bit 2: double push

    bool operator==(const Move& o) const {
        return from == o.from && to == o.to && promo == o.promo;
    }
    bool is_valid() const { return from != to; }
};

struct UndoInfo {
    uint8_t captured = NONE_PT;
    uint8_t castling = 0;
    int8_t ep_square = -1;
    uint16_t halfmove = 0;
    uint64_t hash = 0;
};

struct ParsedPgn {
    std::string white = "White";
    std::string black = "Black";
    std::string result = "*";
    std::string event;
    std::string date;
    std::string start_fen = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
    std::vector<Move> moves;
    std::vector<std::string> sans;
};

inline constexpr const char* START_FEN = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

void init_chess_tables();

class Board {
public:
    Board();

    bool from_fen(std::string_view fen);
    std::string to_fen() const;

    Color side_to_move() const { return stm_; }
    uint8_t castling() const { return castling_; }
    int8_t ep_square() const { return ep_square_; }
    uint16_t halfmove_clock() const { return halfmove_; }
    uint16_t fullmove_number() const { return fullmove_; }
    uint64_t hash() const { return hash_; }

    PieceType piece_at(int sq, Color& out_color) const;
    PieceType piece_type_at(int sq) const { return pt_at_[sq]; }
    Color color_at(int sq) const { return col_at_[sq]; }

    uint64_t pieces(Color c, PieceType pt) const { return bb_[c][pt]; }
    uint64_t occupancy(Color c) const { return occ_[c]; }
    uint64_t occupancy_all() const { return occ_all_; }

    bool is_square_attacked(int sq, Color by) const;
    bool is_in_check(Color c) const;
    bool is_check() const { return is_in_check(stm_); }

    std::vector<Move> generate_legal_moves() const;
    UndoInfo make_move(const Move& m);
    void unmake_move(const Move& m, const UndoInfo& u);

    std::optional<Move> parse_uci(std::string_view uci) const;
    std::optional<Move> parse_san(std::string_view san) const;
    std::string move_to_uci(const Move& m) const;
    std::string move_to_san(const Move& m) const;

    bool is_checkmate() const;
    bool is_stalemate() const;
    bool is_insufficient_material() const;
    int material_cp(Color c) const;
    bool is_capture(const Move& m) const;
    bool leaves_moved_piece_hanging(const Move& m) const;

    uint64_t perft(int depth);

private:
    std::array<std::array<uint64_t, 6>, 2> bb_{};
    std::array<uint64_t, 2> occ_{};
    uint64_t occ_all_ = 0;
    std::array<PieceType, 64> pt_at_{};
    std::array<Color, 64> col_at_{};

    Color stm_ = WHITE;
    uint8_t castling_ = 0;
    int8_t ep_square_ = -1;
    uint16_t halfmove_ = 0;
    uint16_t fullmove_ = 1;
    uint64_t hash_ = 0;

    void clear();
    void put_piece(int sq, Color c, PieceType pt);
    void remove_piece(int sq);
    uint64_t compute_hash() const;
    void generate_pseudo_legal(std::vector<Move>& out) const;
};

int square_from_str(std::string_view s);
std::string square_to_str(int sq);
ParsedPgn parse_pgn(std::string_view pgn);

}  // namespace cs
