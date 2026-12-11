#include "chess.hpp"

#include <algorithm>
#include <bit>
#include <cctype>
#include <sstream>

namespace cs {

namespace {

constexpr uint64_t FILE_A = 0x0101010101010101ULL;
constexpr uint64_t FILE_B = FILE_A << 1;
constexpr uint64_t FILE_G = FILE_A << 6;
constexpr uint64_t FILE_H = FILE_A << 7;
constexpr uint64_t NOT_A = ~FILE_A;
constexpr uint64_t NOT_H = ~FILE_H;
constexpr uint64_t NOT_AB = ~(FILE_A | FILE_B);
constexpr uint64_t NOT_GH = ~(FILE_G | FILE_H);

uint64_t g_knight_atk[64]{};
uint64_t g_king_atk[64]{};
uint64_t g_pawn_atk[2][64]{};

uint64_t g_zobrist_piece[12][64]{};
uint64_t g_zobrist_side = 0;
uint64_t g_zobrist_castle[16]{};
uint64_t g_zobrist_ep[8]{};
bool g_tables_ready = false;

constexpr uint8_t CASTLE_MASK[64] = {
    13, 15, 15, 15, 12, 15, 15, 14,
    15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15,
     7, 15, 15, 15,  3, 15, 15, 11
};

inline uint64_t splitmix64(uint64_t& state) {
    uint64_t z = (state += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

inline int lsb(uint64_t bb) { return std::countr_zero(bb); }
inline int pop_lsb(uint64_t& bb) {
    int s = std::countr_zero(bb);
    bb &= (bb - 1);
    return s;
}

uint64_t bishop_attacks(int sq, uint64_t occ) {
    uint64_t atk = 0;
    int r = sq / 8, f = sq % 8;
    for (int rr = r + 1, ff = f + 1; rr < 8 && ff < 8; ++rr, ++ff) {
        uint64_t b = 1ULL << (rr * 8 + ff);
        atk |= b;
        if (occ & b) break;
    }
    for (int rr = r + 1, ff = f - 1; rr < 8 && ff >= 0; ++rr, --ff) {
        uint64_t b = 1ULL << (rr * 8 + ff);
        atk |= b;
        if (occ & b) break;
    }
    for (int rr = r - 1, ff = f + 1; rr >= 0 && ff < 8; --rr, ++ff) {
        uint64_t b = 1ULL << (rr * 8 + ff);
        atk |= b;
        if (occ & b) break;
    }
    for (int rr = r - 1, ff = f - 1; rr >= 0 && ff >= 0; --rr, --ff) {
        uint64_t b = 1ULL << (rr * 8 + ff);
        atk |= b;
        if (occ & b) break;
    }
    return atk;
}

uint64_t rook_attacks(int sq, uint64_t occ) {
    uint64_t atk = 0;
    int r = sq / 8, f = sq % 8;
    for (int rr = r + 1; rr < 8; ++rr) {
        uint64_t b = 1ULL << (rr * 8 + f);
        atk |= b;
        if (occ & b) break;
    }
    for (int rr = r - 1; rr >= 0; --rr) {
        uint64_t b = 1ULL << (rr * 8 + f);
        atk |= b;
        if (occ & b) break;
    }
    for (int ff = f + 1; ff < 8; ++ff) {
        uint64_t b = 1ULL << (r * 8 + ff);
        atk |= b;
        if (occ & b) break;
    }
    for (int ff = f - 1; ff >= 0; --ff) {
        uint64_t b = 1ULL << (r * 8 + ff);
        atk |= b;
        if (occ & b) break;
    }
    return atk;
}

inline int piece_zobrist_idx(Color c, PieceType pt) {
    return static_cast<int>(c) * 6 + static_cast<int>(pt);
}

inline char piece_char(Color c, PieceType pt) {
    static constexpr char W[] = "PNBRQK";
    static constexpr char B[] = "pnbrqk";
    return c == WHITE ? W[pt] : B[pt];
}

inline char san_piece_char(PieceType pt) {
    static constexpr char P[] = " PNBRQK";
    return P[pt + 1];
}

inline int piece_val(PieceType pt) {
    static constexpr int V[] = {100, 320, 330, 500, 900, 0, 0};
    return V[pt];
}

}  // namespace

void init_chess_tables() {
    if (g_tables_ready) return;
    for (int sq = 0; sq < 64; ++sq) {
        uint64_t b = 1ULL << sq;
        g_knight_atk[sq] =
            ((b << 17) & NOT_A) | ((b << 15) & NOT_H) |
            ((b << 10) & NOT_AB) | ((b << 6) & NOT_GH) |
            ((b >> 17) & NOT_H) | ((b >> 15) & NOT_A) |
            ((b >> 10) & NOT_GH) | ((b >> 6) & NOT_AB);

        uint64_t k = b | ((b << 1) & NOT_A) | ((b >> 1) & NOT_H);
        k |= (k << 8) | (k >> 8);
        g_king_atk[sq] = k ^ b;

        g_pawn_atk[WHITE][sq] = ((b << 9) & NOT_A) | ((b << 7) & NOT_H);
        g_pawn_atk[BLACK][sq] = ((b >> 7) & NOT_A) | ((b >> 9) & NOT_H);
    }

    uint64_t seed = 0x243F6A8885A308D3ULL;
    for (int p = 0; p < 12; ++p) {
        for (int sq = 0; sq < 64; ++sq) {
            g_zobrist_piece[p][sq] = splitmix64(seed);
        }
    }
    g_zobrist_side = splitmix64(seed);
    for (int i = 0; i < 16; ++i) g_zobrist_castle[i] = splitmix64(seed);
    for (int i = 0; i < 8; ++i) g_zobrist_ep[i] = splitmix64(seed);
    g_tables_ready = true;
}

int square_from_str(std::string_view s) {
    if (s.size() < 2) return -1;
    char f = s[0];
    char r = s[1];
    if (f < 'a' || f > 'h' || r < '1' || r > '8') return -1;
    return (r - '1') * 8 + (f - 'a');
}

std::string square_to_str(int sq) {
    if (sq < 0 || sq >= 64) return "-";
    std::string out(2, ' ');
    out[0] = static_cast<char>('a' + (sq % 8));
    out[1] = static_cast<char>('1' + (sq / 8));
    return out;
}

Board::Board() {
    init_chess_tables();
    from_fen(START_FEN);
}

void Board::clear() {
    for (auto& arr : bb_) arr.fill(0);
    occ_.fill(0);
    occ_all_ = 0;
    pt_at_.fill(NONE_PT);
    col_at_.fill(WHITE);
    stm_ = WHITE;
    castling_ = 0;
    ep_square_ = -1;
    halfmove_ = 0;
    fullmove_ = 1;
    hash_ = 0;
}

void Board::put_piece(int sq, Color c, PieceType pt) {
    uint64_t b = 1ULL << sq;
    bb_[c][pt] |= b;
    occ_[c] |= b;
    occ_all_ |= b;
    pt_at_[sq] = pt;
    col_at_[sq] = c;
    hash_ ^= g_zobrist_piece[piece_zobrist_idx(c, pt)][sq];
}

void Board::remove_piece(int sq) {
    PieceType pt = pt_at_[sq];
    if (pt == NONE_PT) return;
    Color c = col_at_[sq];
    uint64_t b = ~(1ULL << sq);
    bb_[c][pt] &= b;
    occ_[c] &= b;
    occ_all_ &= b;
    pt_at_[sq] = NONE_PT;
    hash_ ^= g_zobrist_piece[piece_zobrist_idx(c, pt)][sq];
}

uint64_t Board::compute_hash() const {
    uint64_t h = 0;
    for (int sq = 0; sq < 64; ++sq) {
        if (pt_at_[sq] != NONE_PT) {
            h ^= g_zobrist_piece[piece_zobrist_idx(col_at_[sq], pt_at_[sq])][sq];
        }
    }
    if (stm_ == BLACK) h ^= g_zobrist_side;
    h ^= g_zobrist_castle[castling_];
    if (ep_square_ >= 0) h ^= g_zobrist_ep[ep_square_ % 8];
    return h;
}

PieceType Board::piece_at(int sq, Color& out_color) const {
    out_color = col_at_[sq];
    return pt_at_[sq];
}

bool Board::from_fen(std::string_view fen) {
    init_chess_tables();
    clear();

    std::istringstream iss{std::string(fen)};
    std::string board_part, stm_part, castle_part, ep_part;
    if (!(iss >> board_part >> stm_part >> castle_part >> ep_part)) return false;

    int rank = 7;
    int file = 0;
    for (char ch : board_part) {
        if (ch == '/') {
            if (file != 8 || rank == 0) return false;
            --rank;
            file = 0;
        } else if (ch >= '1' && ch <= '8') {
            file += (ch - '0');
            if (file > 8) return false;
        } else {
            if (file >= 8) return false;
            Color c = std::isupper(static_cast<unsigned char>(ch)) ? WHITE : BLACK;
            char lc = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            PieceType pt = NONE_PT;
            switch (lc) {
                case 'p': pt = PAWN; break;
                case 'n': pt = KNIGHT; break;
                case 'b': pt = BISHOP; break;
                case 'r': pt = ROOK; break;
                case 'q': pt = QUEEN; break;
                case 'k': pt = KING; break;
                default: return false;
            }
            put_piece(rank * 8 + file, c, pt);
            ++file;
        }
    }
    if (rank != 0 || file != 8) return false;

    if (stm_part == "w") stm_ = WHITE;
    else if (stm_part == "b") stm_ = BLACK;
    else return false;

    if (castle_part != "-") {
        for (char c : castle_part) {
            if (c == 'K') castling_ |= WK;
            else if (c == 'Q') castling_ |= WQ;
            else if (c == 'k') castling_ |= BK;
            else if (c == 'q') castling_ |= BQ;
            else return false;
        }
    }

    if (ep_part != "-") {
        int sq = square_from_str(ep_part);
        if (sq < 0) return false;
        ep_square_ = static_cast<int8_t>(sq);
    }

    int hm = 0, fm = 1;
    if (iss >> hm) halfmove_ = static_cast<uint16_t>(std::max(0, hm));
    if (iss >> fm) fullmove_ = static_cast<uint16_t>(std::max(1, fm));

    hash_ = compute_hash();
    return bb_[WHITE][KING] != 0 && bb_[BLACK][KING] != 0;
}

std::string Board::to_fen() const {
    std::string fen;
    fen.reserve(72);
    for (int r = 7; r >= 0; --r) {
        int empty = 0;
        for (int f = 0; f < 8; ++f) {
            int sq = r * 8 + f;
            PieceType pt = pt_at_[sq];
            if (pt == NONE_PT) {
                ++empty;
            } else {
                if (empty > 0) {
                    fen.push_back(static_cast<char>('0' + empty));
                    empty = 0;
                }
                fen.push_back(piece_char(col_at_[sq], pt));
            }
        }
        if (empty > 0) fen.push_back(static_cast<char>('0' + empty));
        if (r > 0) fen.push_back('/');
    }

    fen += (stm_ == WHITE) ? " w " : " b ";
    if (castling_ == 0) {
        fen.push_back('-');
    } else {
        if (castling_ & WK) fen.push_back('K');
        if (castling_ & WQ) fen.push_back('Q');
        if (castling_ & BK) fen.push_back('k');
        if (castling_ & BQ) fen.push_back('q');
    }
    fen.push_back(' ');
    fen += (ep_square_ >= 0) ? square_to_str(ep_square_) : "-";
    fen += ' ';
    fen += std::to_string(halfmove_);
    fen += ' ';
    fen += std::to_string(fullmove_);
    return fen;
}

bool Board::is_square_attacked(int sq, Color by) const {
    Color victim = (by == WHITE) ? BLACK : WHITE;
    if (g_pawn_atk[victim][sq] & bb_[by][PAWN]) return true;
    if (g_knight_atk[sq] & bb_[by][KNIGHT]) return true;
    if (g_king_atk[sq] & bb_[by][KING]) return true;

    uint64_t bq = bb_[by][BISHOP] | bb_[by][QUEEN];
    if (bq && (bishop_attacks(sq, occ_all_) & bq)) return true;

    uint64_t rq = bb_[by][ROOK] | bb_[by][QUEEN];
    if (rq && (rook_attacks(sq, occ_all_) & rq)) return true;

    return false;
}

bool Board::is_in_check(Color c) const {
    uint64_t k = bb_[c][KING];
    if (!k) return false;
    return is_square_attacked(lsb(k), c == WHITE ? BLACK : WHITE);
}

void Board::generate_pseudo_legal(std::vector<Move>& out) const {
    Color us = stm_;
    Color them = (us == WHITE) ? BLACK : WHITE;
    uint64_t empty = ~occ_all_;
    uint64_t enemies = occ_[them];
    uint64_t not_ours = ~occ_[us];

    uint64_t pawns = bb_[us][PAWN];
    if (us == WHITE) {
        uint64_t single = (pawns << 8) & empty;
        uint64_t doubles = ((single & 0x0000000000FF0000ULL) << 8) & empty;
        uint64_t promos = single & 0xFF00000000000000ULL;
        uint64_t quiet_single = single ^ promos;

        while (quiet_single) {
            int to = pop_lsb(quiet_single);
            out.push_back(Move{static_cast<uint8_t>(to - 8), static_cast<uint8_t>(to), NONE_PT, 0});
        }
        while (doubles) {
            int to = pop_lsb(doubles);
            out.push_back(Move{static_cast<uint8_t>(to - 16), static_cast<uint8_t>(to), NONE_PT, 4});
        }
        while (promos) {
            int to = pop_lsb(promos);
            uint8_t fr = static_cast<uint8_t>(to - 8);
            for (uint8_t pr : {QUEEN, ROOK, BISHOP, KNIGHT}) {
                out.push_back(Move{fr, static_cast<uint8_t>(to), pr, 0});
            }
        }

        uint64_t cap_l = ((pawns << 7) & NOT_H) & enemies;
        uint64_t cap_r = ((pawns << 9) & NOT_A) & enemies;
        while (cap_l) {
            int to = pop_lsb(cap_l);
            uint8_t fr = static_cast<uint8_t>(to - 7);
            if (to >= 56) {
                for (uint8_t pr : {QUEEN, ROOK, BISHOP, KNIGHT})
                    out.push_back(Move{fr, static_cast<uint8_t>(to), pr, 0});
            } else {
                out.push_back(Move{fr, static_cast<uint8_t>(to), NONE_PT, 0});
            }
        }
        while (cap_r) {
            int to = pop_lsb(cap_r);
            uint8_t fr = static_cast<uint8_t>(to - 9);
            if (to >= 56) {
                for (uint8_t pr : {QUEEN, ROOK, BISHOP, KNIGHT})
                    out.push_back(Move{fr, static_cast<uint8_t>(to), pr, 0});
            } else {
                out.push_back(Move{fr, static_cast<uint8_t>(to), NONE_PT, 0});
            }
        }
        if (ep_square_ >= 0) {
            uint64_t ep_attackers = g_pawn_atk[BLACK][ep_square_] & pawns;
            while (ep_attackers) {
                int fr = pop_lsb(ep_attackers);
                out.push_back(Move{static_cast<uint8_t>(fr), static_cast<uint8_t>(ep_square_), NONE_PT, 1});
            }
        }
    } else {
        uint64_t single = (pawns >> 8) & empty;
        uint64_t doubles = ((single & 0x0000FF0000000000ULL) >> 8) & empty;
        uint64_t promos = single & 0x00000000000000FFULL;
        uint64_t quiet_single = single ^ promos;

        while (quiet_single) {
            int to = pop_lsb(quiet_single);
            out.push_back(Move{static_cast<uint8_t>(to + 8), static_cast<uint8_t>(to), NONE_PT, 0});
        }
        while (doubles) {
            int to = pop_lsb(doubles);
            out.push_back(Move{static_cast<uint8_t>(to + 16), static_cast<uint8_t>(to), NONE_PT, 4});
        }
        while (promos) {
            int to = pop_lsb(promos);
            uint8_t fr = static_cast<uint8_t>(to + 8);
            for (uint8_t pr : {QUEEN, ROOK, BISHOP, KNIGHT}) {
                out.push_back(Move{fr, static_cast<uint8_t>(to), pr, 0});
            }
        }

        uint64_t cap_l = ((pawns >> 9) & NOT_H) & enemies;
        uint64_t cap_r = ((pawns >> 7) & NOT_A) & enemies;
        while (cap_l) {
            int to = pop_lsb(cap_l);
            uint8_t fr = static_cast<uint8_t>(to + 9);
            if (to <= 7) {
                for (uint8_t pr : {QUEEN, ROOK, BISHOP, KNIGHT})
                    out.push_back(Move{fr, static_cast<uint8_t>(to), pr, 0});
            } else {
                out.push_back(Move{fr, static_cast<uint8_t>(to), NONE_PT, 0});
            }
        }
        while (cap_r) {
            int to = pop_lsb(cap_r);
            uint8_t fr = static_cast<uint8_t>(to + 7);
            if (to <= 7) {
                for (uint8_t pr : {QUEEN, ROOK, BISHOP, KNIGHT})
                    out.push_back(Move{fr, static_cast<uint8_t>(to), pr, 0});
            } else {
                out.push_back(Move{fr, static_cast<uint8_t>(to), NONE_PT, 0});
            }
        }
        if (ep_square_ >= 0) {
            uint64_t ep_attackers = g_pawn_atk[WHITE][ep_square_] & pawns;
            while (ep_attackers) {
                int fr = pop_lsb(ep_attackers);
                out.push_back(Move{static_cast<uint8_t>(fr), static_cast<uint8_t>(ep_square_), NONE_PT, 1});
            }
        }
    }

    uint64_t knights = bb_[us][KNIGHT];
    while (knights) {
        int fr = pop_lsb(knights);
        uint64_t m = g_knight_atk[fr] & not_ours;
        while (m) {
            int to = pop_lsb(m);
            out.push_back(Move{static_cast<uint8_t>(fr), static_cast<uint8_t>(to), NONE_PT, 0});
        }
    }

    uint64_t bishops = bb_[us][BISHOP];
    while (bishops) {
        int fr = pop_lsb(bishops);
        uint64_t m = bishop_attacks(fr, occ_all_) & not_ours;
        while (m) {
            int to = pop_lsb(m);
            out.push_back(Move{static_cast<uint8_t>(fr), static_cast<uint8_t>(to), NONE_PT, 0});
        }
    }

    uint64_t rooks = bb_[us][ROOK];
    while (rooks) {
        int fr = pop_lsb(rooks);
        uint64_t m = rook_attacks(fr, occ_all_) & not_ours;
        while (m) {
            int to = pop_lsb(m);
            out.push_back(Move{static_cast<uint8_t>(fr), static_cast<uint8_t>(to), NONE_PT, 0});
        }
    }

    uint64_t queens = bb_[us][QUEEN];
    while (queens) {
        int fr = pop_lsb(queens);
        uint64_t m = (bishop_attacks(fr, occ_all_) | rook_attacks(fr, occ_all_)) & not_ours;
        while (m) {
            int to = pop_lsb(m);
            out.push_back(Move{static_cast<uint8_t>(fr), static_cast<uint8_t>(to), NONE_PT, 0});
        }
    }

    uint64_t kings = bb_[us][KING];
    if (kings) {
        int fr = lsb(kings);
        uint64_t m = g_king_atk[fr] & not_ours;
        while (m) {
            int to = pop_lsb(m);
            out.push_back(Move{static_cast<uint8_t>(fr), static_cast<uint8_t>(to), NONE_PT, 0});
        }

        if (us == WHITE) {
            if ((castling_ & WK) && !(occ_all_ & 0x60ULL)) {
                if (!is_square_attacked(4, BLACK) && !is_square_attacked(5, BLACK) && !is_square_attacked(6, BLACK)) {
                    out.push_back(Move{4, 6, NONE_PT, 2});
                }
            }
            if ((castling_ & WQ) && !(occ_all_ & 0x0EULL)) {
                if (!is_square_attacked(4, BLACK) && !is_square_attacked(3, BLACK) && !is_square_attacked(2, BLACK)) {
                    out.push_back(Move{4, 2, NONE_PT, 2});
                }
            }
        } else {
            if ((castling_ & BK) && !(occ_all_ & (0x60ULL << 56))) {
                if (!is_square_attacked(60, WHITE) && !is_square_attacked(61, WHITE) && !is_square_attacked(62, WHITE)) {
                    out.push_back(Move{60, 62, NONE_PT, 2});
                }
            }
            if ((castling_ & BQ) && !(occ_all_ & (0x0EULL << 56))) {
                if (!is_square_attacked(60, WHITE) && !is_square_attacked(59, WHITE) && !is_square_attacked(58, WHITE)) {
                    out.push_back(Move{60, 58, NONE_PT, 2});
                }
            }
        }
    }
}

std::vector<Move> Board::generate_legal_moves() const {
    std::vector<Move> pseudo;
    pseudo.reserve(48);
    generate_pseudo_legal(pseudo);

    std::vector<Move> legal;
    legal.reserve(pseudo.size());
    Board copy = *this;
    Color us = stm_;
    for (const auto& m : pseudo) {
        UndoInfo u = copy.make_move(m);
        if (!copy.is_in_check(us)) legal.push_back(m);
        copy.unmake_move(m, u);
    }
    return legal;
}

UndoInfo Board::make_move(const Move& m) {
    UndoInfo u;
    u.castling = castling_;
    u.ep_square = ep_square_;
    u.halfmove = halfmove_;
    u.hash = hash_;
    u.captured = pt_at_[m.to];

    Color us = stm_;
    Color them = (us == WHITE) ? BLACK : WHITE;
    PieceType moved = pt_at_[m.from];

    if (ep_square_ >= 0) {
        hash_ ^= g_zobrist_ep[ep_square_ % 8];
        ep_square_ = -1;
    }

    if (m.flags & 1) {
        int cap_sq = (us == WHITE) ? (m.to - 8) : (m.to + 8);
        u.captured = PAWN;
        remove_piece(cap_sq);
    } else if (u.captured != NONE_PT) {
        remove_piece(m.to);
    }

    remove_piece(m.from);
    PieceType placed = (m.promo != NONE_PT) ? static_cast<PieceType>(m.promo) : moved;
    put_piece(m.to, us, placed);

    if (m.flags & 2) {
        if (m.to == 6) { remove_piece(7); put_piece(5, WHITE, ROOK); }
        else if (m.to == 2) { remove_piece(0); put_piece(3, WHITE, ROOK); }
        else if (m.to == 62) { remove_piece(63); put_piece(61, BLACK, ROOK); }
        else if (m.to == 58) { remove_piece(56); put_piece(59, BLACK, ROOK); }
    }

    if (m.flags & 4) {
        ep_square_ = static_cast<int8_t>((m.from + m.to) / 2);
        hash_ ^= g_zobrist_ep[ep_square_ % 8];
    }

    hash_ ^= g_zobrist_castle[castling_];
    castling_ &= CASTLE_MASK[m.from] & CASTLE_MASK[m.to];
    hash_ ^= g_zobrist_castle[castling_];

    if (moved == PAWN || u.captured != NONE_PT) halfmove_ = 0;
    else ++halfmove_;

    if (us == BLACK) ++fullmove_;
    stm_ = them;
    hash_ ^= g_zobrist_side;
    return u;
}

void Board::unmake_move(const Move& m, const UndoInfo& u) {
    Color them = stm_;
    Color us = (them == WHITE) ? BLACK : WHITE;
    stm_ = us;
    if (us == BLACK) --fullmove_;

    PieceType current_pt = pt_at_[m.to];
    PieceType orig_pt = (m.promo != NONE_PT) ? PAWN : current_pt;

    remove_piece(m.to);
    put_piece(m.from, us, orig_pt);

    if (m.flags & 1) {
        int cap_sq = (us == WHITE) ? (m.to - 8) : (m.to + 8);
        put_piece(cap_sq, them, PAWN);
    } else if (u.captured != NONE_PT) {
        put_piece(m.to, them, static_cast<PieceType>(u.captured));
    }

    if (m.flags & 2) {
        if (m.to == 6) { remove_piece(5); put_piece(7, WHITE, ROOK); }
        else if (m.to == 2) { remove_piece(3); put_piece(0, WHITE, ROOK); }
        else if (m.to == 62) { remove_piece(61); put_piece(63, BLACK, ROOK); }
        else if (m.to == 58) { remove_piece(59); put_piece(56, BLACK, ROOK); }
    }

    castling_ = u.castling;
    ep_square_ = u.ep_square;
    halfmove_ = u.halfmove;
    hash_ = u.hash;
}

std::string Board::move_to_uci(const Move& m) const {
    std::string s = square_to_str(m.from) + square_to_str(m.to);
    if (m.promo != NONE_PT) {
        static constexpr char P[] = "pnbrqk";
        s.push_back(P[m.promo]);
    }
    return s;
}

std::optional<Move> Board::parse_uci(std::string_view uci) const {
    if (uci.size() < 4) return std::nullopt;
    int fr = square_from_str(uci.substr(0, 2));
    int to = square_from_str(uci.substr(2, 2));
    if (fr < 0 || to < 0) return std::nullopt;

    uint8_t promo = NONE_PT;
    if (uci.size() >= 5) {
        char pc = static_cast<char>(std::tolower(static_cast<unsigned char>(uci[4])));
        if (pc == 'q') promo = QUEEN;
        else if (pc == 'r') promo = ROOK;
        else if (pc == 'b') promo = BISHOP;
        else if (pc == 'n') promo = KNIGHT;
        else return std::nullopt;
    }

    for (const auto& m : generate_legal_moves()) {
        if (m.from == fr && m.to == to && m.promo == promo) return m;
    }
    return std::nullopt;
}

std::string Board::move_to_san(const Move& m) const {
    if (m.flags & 2) {
        std::string s = (m.to % 8 == 6) ? "O-O" : "O-O-O";
        Board copy = *this;
        copy.make_move(m);
        if (copy.is_check()) {
            s.push_back(copy.generate_legal_moves().empty() ? '#' : '+');
        }
        return s;
    }

    PieceType pt = pt_at_[m.from];
    bool cap = (pt_at_[m.to] != NONE_PT) || (m.flags & 1);
    std::string san;

    if (pt == PAWN) {
        if (cap) {
            san.push_back(static_cast<char>('a' + (m.from % 8)));
            san.push_back('x');
        }
        san += square_to_str(m.to);
        if (m.promo != NONE_PT) {
            san.push_back('=');
            san.push_back(san_piece_char(static_cast<PieceType>(m.promo)));
        }
    } else {
        san.push_back(san_piece_char(pt));
        bool need_file = false;
        bool need_rank = false;
        for (const auto& other : generate_legal_moves()) {
            if (other.from != m.from && other.to == m.to && pt_at_[other.from] == pt) {
                if ((other.from % 8) != (m.from % 8)) need_file = true;
                else need_rank = true;
            }
        }
        if (need_file) san.push_back(static_cast<char>('a' + (m.from % 8)));
        if (need_rank) san.push_back(static_cast<char>('1' + (m.from / 8)));
        if (cap) san.push_back('x');
        san += square_to_str(m.to);
    }

    Board copy = *this;
    copy.make_move(m);
    if (copy.is_check()) {
        san.push_back(copy.generate_legal_moves().empty() ? '#' : '+');
    }
    return san;
}

std::optional<Move> Board::parse_san(std::string_view raw) const {
    std::string s(raw);
    while (!s.empty() && (s.back() == '+' || s.back() == '#' || s.back() == '!' || s.back() == '?')) {
        s.pop_back();
    }
    if (s.empty()) return std::nullopt;

    auto legal = generate_legal_moves();
    if (s == "O-O" || s == "0-0") {
        int fr = (stm_ == WHITE) ? 4 : 60;
        int to = (stm_ == WHITE) ? 6 : 62;
        for (const auto& m : legal) {
            if (m.from == fr && m.to == to && (m.flags & 2)) return m;
        }
        return std::nullopt;
    }
    if (s == "O-O-O" || s == "0-0-0") {
        int fr = (stm_ == WHITE) ? 4 : 60;
        int to = (stm_ == WHITE) ? 2 : 58;
        for (const auto& m : legal) {
            if (m.from == fr && m.to == to && (m.flags & 2)) return m;
        }
        return std::nullopt;
    }

    uint8_t promo = NONE_PT;
    auto eq = s.find('=');
    if (eq != std::string::npos && eq + 1 < s.size()) {
        char pc = static_cast<char>(std::toupper(static_cast<unsigned char>(s[eq + 1])));
        if (pc == 'Q') promo = QUEEN;
        else if (pc == 'R') promo = ROOK;
        else if (pc == 'B') promo = BISHOP;
        else if (pc == 'N') promo = KNIGHT;
        s.resize(eq);
    }

    PieceType pt = PAWN;
    size_t idx = 0;
    if (s[0] >= 'A' && s[0] <= 'Z') {
        switch (s[0]) {
            case 'N': pt = KNIGHT; break;
            case 'B': pt = BISHOP; break;
            case 'R': pt = ROOK; break;
            case 'Q': pt = QUEEN; break;
            case 'K': pt = KING; break;
            default: return std::nullopt;
        }
        idx = 1;
    }

    std::string body = s.substr(idx);
    body.erase(std::remove(body.begin(), body.end(), 'x'), body.end());
    if (body.size() < 2) return std::nullopt;

    int to = square_from_str(std::string_view(body).substr(body.size() - 2, 2));
    if (to < 0) return std::nullopt;

    int disambig_file = -1;
    int disambig_rank = -1;
    std::string pre = body.substr(0, body.size() - 2);
    for (char c : pre) {
        if (c >= 'a' && c <= 'h') disambig_file = c - 'a';
        else if (c >= '1' && c <= '8') disambig_rank = c - '1';
    }

    for (const auto& m : legal) {
        if (pt_at_[m.from] != pt) continue;
        if (m.to != to || m.promo != promo) continue;
        if (disambig_file >= 0 && (m.from % 8) != disambig_file) continue;
        if (disambig_rank >= 0 && (m.from / 8) != disambig_rank) continue;
        return m;
    }
    return std::nullopt;
}

bool Board::is_checkmate() const {
    return is_check() && generate_legal_moves().empty();
}

bool Board::is_stalemate() const {
    return !is_check() && generate_legal_moves().empty();
}

bool Board::is_insufficient_material() const {
    if (bb_[WHITE][PAWN] || bb_[BLACK][PAWN] || bb_[WHITE][ROOK] || bb_[BLACK][ROOK] ||
        bb_[WHITE][QUEEN] || bb_[BLACK][QUEEN]) {
        return false;
    }
    int wn = std::popcount(bb_[WHITE][KNIGHT]);
    int wb = std::popcount(bb_[WHITE][BISHOP]);
    int bn = std::popcount(bb_[BLACK][KNIGHT]);
    int bb_cnt = std::popcount(bb_[BLACK][BISHOP]);
    int total_minor = wn + wb + bn + bb_cnt;
    if (total_minor <= 1) return true;
    if (total_minor == 2 && wn == 0 && bn == 0 && wb == 1 && bb_cnt == 1) {
        int wsq = lsb(bb_[WHITE][BISHOP]);
        int bsq = lsb(bb_[BLACK][BISHOP]);
        return ((wsq / 8 + wsq % 8) & 1) == ((bsq / 8 + bsq % 8) & 1);
    }
    return false;
}

int Board::material_cp(Color c) const {
    int sum = 0;
    for (int pt = PAWN; pt <= QUEEN; ++pt) {
        sum += std::popcount(bb_[c][pt]) * piece_val(static_cast<PieceType>(pt));
    }
    return sum;
}

bool Board::is_capture(const Move& m) const {
    return pt_at_[m.to] != NONE_PT || (m.flags & 1);
}

bool Board::leaves_moved_piece_hanging(const Move& m) const {
    Color mover = stm_;
    PieceType moved = (m.promo != NONE_PT) ? static_cast<PieceType>(m.promo) : pt_at_[m.from];
    int val = piece_val(moved);
    if (val < 300) return false;

    Board after = *this;
    after.make_move(m);
    Color enemy = after.side_to_move();
    if (!after.is_square_attacked(m.to, enemy)) return false;

    // Rough sacrifice check: attacked by a strictly cheaper piece or undefended
    bool defended = after.is_square_attacked(m.to, mover);
    if (!defended) return true;

    for (const auto& reply : after.generate_legal_moves()) {
        if (reply.to == m.to && piece_val(after.piece_type_at(reply.from)) < val) {
            return true;
        }
    }
    return false;
}

uint64_t Board::perft(int depth) {
    if (depth == 0) return 1;
    auto moves = generate_legal_moves();
    if (depth == 1) return moves.size();
    uint64_t nodes = 0;
    for (const auto& m : moves) {
        UndoInfo u = make_move(m);
        nodes += perft(depth - 1);
        unmake_move(m, u);
    }
    return nodes;
}

ParsedPgn parse_pgn(std::string_view pgn) {
    ParsedPgn out;
    size_t i = 0;
    while (i < pgn.size()) {
        while (i < pgn.size() && std::isspace(static_cast<unsigned char>(pgn[i]))) ++i;
        if (i >= pgn.size() || pgn[i] != '[') break;
        size_t end = pgn.find(']', i);
        if (end == std::string_view::npos) break;
        std::string_view tag = pgn.substr(i + 1, end - i - 1);
        auto q1 = tag.find('"');
        auto q2 = tag.rfind('"');
        if (q1 != std::string_view::npos && q2 != std::string_view::npos && q2 > q1) {
            std::string key(tag.substr(0, q1));
            while (!key.empty() && std::isspace(static_cast<unsigned char>(key.back()))) key.pop_back();
            std::string val(tag.substr(q1 + 1, q2 - q1 - 1));
            if (key == "White") out.white = val;
            else if (key == "Black") out.black = val;
            else if (key == "Result") out.result = val;
            else if (key == "Event") out.event = val;
            else if (key == "Date") out.date = val;
            else if (key == "FEN") out.start_fen = val;
        }
        i = end + 1;
    }

    Board board;
    if (!board.from_fen(out.start_fen)) {
        out.start_fen = START_FEN;
        board.from_fen(START_FEN);
    }

    int paren_depth = 0;
    while (i < pgn.size()) {
        char c = pgn[i];
        if (c == '{') {
            auto end = pgn.find('}', i + 1);
            i = (end == std::string_view::npos) ? pgn.size() : end + 1;
            continue;
        }
        if (c == ';') {
            auto end = pgn.find('\n', i + 1);
            i = (end == std::string_view::npos) ? pgn.size() : end + 1;
            continue;
        }
        if (c == '(') { ++paren_depth; ++i; continue; }
        if (c == ')') { if (paren_depth > 0) --paren_depth; ++i; continue; }
        if (paren_depth > 0 || std::isspace(static_cast<unsigned char>(c))) { ++i; continue; }

        size_t start = i;
        while (i < pgn.size() && !std::isspace(static_cast<unsigned char>(pgn[i])) &&
               pgn[i] != '{' && pgn[i] != '(' && pgn[i] != ')') {
            ++i;
        }
        std::string_view tok = pgn.substr(start, i - start);
        if (tok.empty() || tok[0] == '$') continue;
        if (tok == "1-0" || tok == "0-1" || tok == "1/2-1/2" || tok == "*") {
            out.result = std::string(tok);
            break;
        }

        // Strip leading move numbers like "1." or "12..."
        auto dot = tok.rfind('.');
        if (dot != std::string_view::npos) {
            tok = tok.substr(dot + 1);
            if (tok.empty()) continue;
        }

        auto mv = board.parse_san(tok);
        if (!mv) mv = board.parse_uci(tok);
        if (!mv) break;

        out.sans.push_back(board.move_to_san(*mv));
        out.moves.push_back(*mv);
        board.make_move(*mv);
    }
    return out;
}

}  // namespace cs
