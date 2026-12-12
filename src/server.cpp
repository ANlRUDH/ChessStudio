#include "server.hpp"
#include "commentary.hpp"
#include "embedded.hpp"
#include "platform.hpp"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
// POSIX (Android / Linux) equivalents of the few Winsock names used below.
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <thread>
#include <unordered_map>

namespace fs = std::filesystem;

#ifndef _WIN32
namespace {
using SOCKET = int;
constexpr SOCKET INVALID_SOCKET = -1;
constexpr int SOCKET_ERROR = -1;
inline int closesocket(SOCKET s) {
    ::shutdown(s, SHUT_RDWR);  // also wakes a thread blocked in accept()/recv() on this socket
    return ::close(s);
}
inline void Sleep(unsigned ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
}  // namespace
#endif

namespace cs {

namespace {

#ifdef _WIN32
constexpr int kSendFlags = 0;
#else
constexpr int kSendFlags = MSG_NOSIGNAL;  // never raise SIGPIPE when the WebView drops a connection
#endif

inline uint32_t rol32(uint32_t v, int bits) { return (v << bits) | (v >> (32 - bits)); }

long long now_epoch_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

std::array<uint8_t, 20> sha1_raw(const std::string& input) {
    std::vector<uint8_t> data(input.begin(), input.end());
    uint64_t bit_len = static_cast<uint64_t>(data.size()) * 8;
    data.push_back(0x80);
    while ((data.size() % 64) != 56) data.push_back(0);
    for (int i = 7; i >= 0; --i) data.push_back(static_cast<uint8_t>((bit_len >> (i * 8)) & 0xFF));

    uint32_t h[5] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};
    for (size_t off = 0; off < data.size(); off += 64) {
        uint32_t w[80];
        for (int i = 0; i < 16; ++i) {
            w[i] = (uint32_t(data[off + i * 4]) << 24) |
                   (uint32_t(data[off + i * 4 + 1]) << 16) |
                   (uint32_t(data[off + i * 4 + 2]) << 8) |
                   uint32_t(data[off + i * 4 + 3]);
        }
        for (int i = 16; i < 80; ++i) w[i] = rol32(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);

        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
        for (int i = 0; i < 80; ++i) {
            uint32_t f = 0, k = 0;
            if (i < 20) { f = (b & c) | ((~b) & d); k = 0x5A827999; }
            else if (i < 40) { f = b ^ c ^ d; k = 0x6ED9EBA1; }
            else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDC; }
            else { f = b ^ c ^ d; k = 0xCA62C1D6; }
            uint32_t tmp = rol32(a, 5) + f + e + k + w[i];
            e = d; d = c; c = rol32(b, 30); b = a; a = tmp;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
    }

    std::array<uint8_t, 20> out{};
    for (int i = 0; i < 5; ++i) {
        out[i * 4] = static_cast<uint8_t>(h[i] >> 24);
        out[i * 4 + 1] = static_cast<uint8_t>(h[i] >> 16);
        out[i * 4 + 2] = static_cast<uint8_t>(h[i] >> 8);
        out[i * 4 + 3] = static_cast<uint8_t>(h[i]);
    }
    return out;
}

std::string base64_encode(const uint8_t* data, size_t len) {
    static constexpr char TBL[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((len + 2) / 3) * 4);
    for (size_t i = 0; i < len; i += 3) {
        uint32_t b = uint32_t(data[i]) << 16;
        if (i + 1 < len) b |= uint32_t(data[i + 1]) << 8;
        if (i + 2 < len) b |= uint32_t(data[i + 2]);
        out.push_back(TBL[(b >> 18) & 0x3F]);
        out.push_back(TBL[(b >> 12) & 0x3F]);
        out.push_back((i + 1 < len) ? TBL[(b >> 6) & 0x3F] : '=');
        out.push_back((i + 2 < len) ? TBL[b & 0x3F] : '=');
    }
    return out;
}

std::string to_lower_copy(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string url_decode(std::string_view s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '%' && i + 2 < s.size()) {
            auto hex = [](char c) -> int {
                if (c >= '0' && c <= '9') return c - '0';
                if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                if (c >= 'A' && c <= 'F') return c - 'A' + 10;
                return -1;
            };
            int h1 = hex(s[i + 1]);
            int h2 = hex(s[i + 2]);
            if (h1 >= 0 && h2 >= 0) {
                out.push_back(static_cast<char>((h1 << 4) | h2));
                i += 2;
                continue;
            }
        } else if (s[i] == '+') {
            out.push_back(' ');
            continue;
        }
        out.push_back(s[i]);
    }
    return out;
}

std::string get_query_param(const std::string& query, const std::string& key) {
    std::istringstream iss(query);
    std::string part;
    while (std::getline(iss, part, '&')) {
        auto eq = part.find('=');
        if (eq != std::string::npos && part.substr(0, eq) == key) {
            return url_decode(part.substr(eq + 1));
        }
    }
    return "";
}

std::string mime_type_for(const fs::path& p) {
    std::string ext = to_lower_copy(p.extension().string());
    if (ext == ".html") return "text/html; charset=utf-8";
    if (ext == ".css") return "text/css; charset=utf-8";
    if (ext == ".js") return "application/javascript; charset=utf-8";
    if (ext == ".json") return "application/json; charset=utf-8";
    if (ext == ".svg") return "image/svg+xml";
    if (ext == ".png") return "image/png";
    if (ext == ".ico") return "image/x-icon";
    if (ext == ".jpg" || ext == ".jpeg") return "image/jpeg";
    return "application/octet-stream";
}

bool send_all(SOCKET s, const char* data, size_t len) {
    size_t sent = 0;
    while (sent < len) {
        int n = static_cast<int>(::send(s, data + sent, static_cast<int>(std::min<size_t>(len - sent, 65536)), kSendFlags));
        if (n <= 0) return false;
        sent += static_cast<size_t>(n);
    }
    return true;
}

// Android: the WebView carries "cs_token=<secret>" as a cookie; anything else on
// the device that connects to 127.0.0.1 without it is rejected. Desktop builds
// leave the token empty, so this always passes there.
bool request_is_authorized(const std::map<std::string, std::string>& headers) {
    const std::string& token = platform_config().access_token;
    if (token.empty()) return true;
    auto it = headers.find("cookie");
    if (it == headers.end()) return false;
    const std::string needle = "cs_token=" + token;
    size_t pos = it->second.find(needle);
    while (pos != std::string::npos) {
        bool start_ok = (pos == 0) || it->second[pos - 1] == ' ' || it->second[pos - 1] == ';';
        size_t end = pos + needle.size();
        bool end_ok = (end == it->second.size()) || it->second[end] == ';';
        if (start_ok && end_ok) return true;
        pos = it->second.find(needle, pos + 1);
    }
    return false;
}

// Android: adds the mobile stylesheet/script overlay to index.html.
std::string apply_index_html_injection(std::string html) {
    const PlatformConfig& pc = platform_config();
    if (!pc.html_after_board_js.empty()) {
        const std::string tag = "<script src=\"/board.js\"></script>";
        size_t pos = html.find(tag);
        if (pos != std::string::npos) html.insert(pos + tag.size(), pc.html_after_board_js);
    }
    if (!pc.html_head_inject.empty()) {
        size_t pos = html.find("</head>");
        if (pos != std::string::npos) html.insert(pos, pc.html_head_inject);
    }
    return html;
}

JsonValue engine_spec_to_json(const EngineSpec& s) {
    JsonObject o;
    o["id"] = s.id;
    o["name"] = s.name;
    o["author"] = s.author;
    o["kind"] = s.kind;
    o["exe_path"] = s.exe_path;
    o["weights_path"] = s.weights_path;
    o["active"] = s.active;
    o["supports_multipv"] = s.supports_multipv;
    o["supports_elo"] = s.supports_elo;
    o["supports_skill"] = s.supports_skill;
    o["min_elo"] = s.min_elo;
    o["max_elo"] = s.max_elo;
    return JsonValue(std::move(o));
}

JsonValue snapshot_to_json(const EngineAnalysisSnapshot& snap) {
    Board root_board;
    bool valid_fen = root_board.from_fen(snap.fen);

    JsonObject msg;
    msg["type"] = "pv";
    msg["engine_id"] = snap.engine_id;
    msg["engine_name"] = snap.engine_name;
    msg["search_id"] = static_cast<double>(snap.search_id);
    msg["depth"] = snap.depth;
    msg["nodes"] = static_cast<double>(snap.nodes);
    msg["nps"] = static_cast<double>(snap.nps);
    msg["bestmove"] = snap.bestmove_uci;
    msg["finished"] = snap.finished;

    JsonArray lines;
    for (const auto& l : snap.lines) {
        JsonObject lo;
        lo["multipv"] = l.multipv;
        lo["depth"] = l.depth;
        lo["is_mate"] = l.score.is_mate;
        lo["score"] = l.score.value;
        lo["display"] = l.score.display();
        lo["win_pct"] = eval_to_white_win_pct(l.score);
        if (valid_fen && !l.uci_moves.empty()) {
            lo["motif"] = detect_pv_motif(root_board, l.uci_moves, l.score);
        }
        JsonArray ucis, sans;
        for (const auto& u : l.uci_moves) ucis.emplace_back(u);
        for (const auto& s : l.san_moves) sans.emplace_back(s);
        lo["uci"] = JsonValue(std::move(ucis));
        lo["san"] = JsonValue(std::move(sans));
        lines.emplace_back(std::move(lo));
    }
    msg["lines"] = JsonValue(std::move(lines));
    return JsonValue(std::move(msg));
}

struct FullGameEvalResult {
    JsonArray annotations;
    JsonArray mistakes;
    double white_acc = 100.0;
    double black_acc = 100.0;
};

FullGameEvalResult evaluate_full_game(UciProcess& worker,
                                      const OpeningBook& book,
                                      const std::string& start_fen,
                                      const std::vector<std::string>& uci_list,
                                      int movetime_ms,
                                      const std::function<bool()>& should_continue,
                                      const std::function<void(int done, int total)>& on_ply) {
    FullGameEvalResult res;
    Board b;
    b.from_fen(start_fen);
    std::vector<Board> boards;
    std::vector<Move> moves;
    boards.push_back(b);
    for (const auto& u : uci_list) {
        auto mv = b.parse_uci(u);
        if (!mv) break;
        moves.push_back(*mv);
        b.make_move(*mv);
        boards.push_back(b);
    }

    std::vector<EngineAnalysisSnapshot> evals(boards.size());
    for (size_t i = 0; i < boards.size(); ++i) {
        if (should_continue && !should_continue()) break;
        if (boards[i].is_checkmate()) {
            EngineAnalysisSnapshot s;
            EvalScore mate{true, (boards[i].side_to_move() == WHITE) ? -1 : 1};
            s.lines.push_back(PvLine{1, 0, 0, 0, mate, {}, {}});
            evals[i] = std::move(s);
        } else if (boards[i].is_stalemate()) {
            EngineAnalysisSnapshot s;
            s.lines.push_back(PvLine{1, 0, 0, 0, EvalScore{false, 0}, {}, {}});
            evals[i] = std::move(s);
        } else {
            evals[i] = worker.evaluate_blocking(boards[i].to_fen(), 2, movetime_ms);
        }
        if (on_ply) on_ply(static_cast<int>(i + 1), static_cast<int>(boards.size()));
    }

    double w_acc_sum = 0.0, b_acc_sum = 0.0;
    int w_cnt = 0, b_cnt = 0;

    for (size_t i = 0; i < moves.size(); ++i) {
        if (should_continue && !should_continue()) break;
        const Board& before = boards[i];
        const Board& after = boards[i + 1];
        bool in_book = book.lookup_hash(after.hash()).has_value();

        EvalScore best_e = evals[i].lines.empty() ? EvalScore{false, 0} : evals[i].lines[0].score;
        EvalScore* second_e = (evals[i].lines.size() > 1) ? &evals[i].lines[1].score : nullptr;
        EvalScore after_e = evals[i + 1].lines.empty() ? EvalScore{false, 0} : evals[i + 1].lines[0].score;
        std::vector<std::string> best_pv = evals[i].lines.empty() ? std::vector<std::string>{} : evals[i].lines[0].uci_moves;
        std::string best_uci = best_pv.empty() ? evals[i].bestmove_uci : best_pv[0];
        std::string best_san = evals[i].lines.empty() || evals[i].lines[0].san_moves.empty()
                                   ? best_uci
                                   : evals[i].lines[0].san_moves[0];

        MoveClass mc = classify_move(before, moves[i], in_book, best_e, second_e, after_e, best_uci);
        std::string reason = explain_move_reason(before, moves[i], mc, best_e, after_e, best_uci, best_san, best_pv);
        CommentarySet cm = generate_move_commentary(
            before, moves[i], static_cast<int>(i + 1), mc, in_book,
            best_e, after_e, best_uci, best_san, best_pv, reason);

        Color mover = before.side_to_move();
        double w_best = eval_to_white_win_pct(best_e);
        double w_after = eval_to_white_win_pct(after_e);
        double m_best = (mover == WHITE) ? w_best : (100.0 - w_best);
        double m_after = (mover == WHITE) ? w_after : (100.0 - w_after);
        double win_loss = std::max(0.0, m_best - m_after);
        double acc = in_book ? 100.0 : move_accuracy_pct(win_loss);
        if (mover == WHITE) { w_acc_sum += acc; ++w_cnt; }
        else { b_acc_sum += acc; ++b_cnt; }

        std::string played_uci = before.move_to_uci(moves[i]);
        std::string played_san = before.move_to_san(moves[i]);
        std::string cls_str = class_to_label(mc);
        std::string sym_str = class_to_symbol(mc);

        JsonObject ao;
        ao["ply"] = static_cast<int>(i + 1);
        ao["uci"] = played_uci;
        ao["san"] = played_san;
        ao["class"] = cls_str;
        ao["symbol"] = sym_str;
        ao["eval_cp"] = after_e.to_white_cp_clamped();
        ao["eval_display"] = after_e.display();
        ao["win_pct"] = w_after;
        ao["best_uci"] = best_uci;
        ao["best_san"] = best_san;
        if (!reason.empty()) ao["reason"] = reason;
        ao["mood"] = cm.mood;
        if (!cm.coach.empty()) ao["quip_coach"] = cm.coach;
        if (!cm.roast.empty()) ao["quip_roast"] = cm.roast;
        res.annotations.emplace_back(std::move(ao));

        if ((mc == MoveClass::Blunder || mc == MoveClass::Mistake) && !best_uci.empty() && best_uci != played_uci) {
            JsonObject pz;
            pz["ply"] = static_cast<int>(i + 1);
            pz["fen"] = before.to_fen();
            pz["mover"] = (mover == WHITE) ? "w" : "b";
            pz["uci"] = played_uci;
            pz["san"] = played_san;
            pz["best_uci"] = best_uci;
            pz["best_san"] = best_san;
            pz["class"] = cls_str;
            pz["symbol"] = sym_str;
            pz["eval_before"] = best_e.display();
            pz["eval_after"] = after_e.display();
            pz["reason"] = reason;
            pz["mood"] = cm.mood;
            if (!cm.coach.empty()) pz["quip_coach"] = cm.coach;
            if (!cm.roast.empty()) pz["quip_roast"] = cm.roast;
            JsonArray pv_arr;
            for (size_t k = 0; k < std::min<size_t>(best_pv.size(), 6); ++k) pv_arr.emplace_back(best_pv[k]);
            pz["best_pv"] = JsonValue(std::move(pv_arr));
            res.mistakes.emplace_back(std::move(pz));
        }
    }

    res.white_acc = w_cnt > 0 ? (w_acc_sum / w_cnt) : 100.0;
    res.black_acc = b_cnt > 0 ? (b_acc_sum / b_cnt) : 100.0;
    return res;
}

int chesscom_outcome_score(const std::string& result_code) {
    if (result_code == "win") return 1; // win
    if (result_code == "agreed" || result_code == "repetition" || result_code == "stalemate" ||
        result_code == "insufficient" || result_code == "50move" || result_code == "timevsinsufficient") {
        return 0; // draw
    }
    return -1; // loss
}

}  // namespace

StudioServer::StudioServer(std::string asset_root, std::string user_root, OpeningBook& book, EngineRegistry& registry, MyGamesStore& my_games)
    : asset_root_(std::move(asset_root)), user_root_(std::move(user_root)), book_(book), registry_(registry), my_games_(my_games) {
#ifdef _WIN32
    WSADATA wsa{};
    WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
}

StudioServer::~StudioServer() {
    stop();
#ifdef _WIN32
    WSACleanup();
#endif
}

void StudioServer::sync_active_engines() {
    auto list = registry_.list();
    std::lock_guard lk(eng_mu_);

    // Stop deactivated or removed engines (and drop engines whose process died,
    // so the loop below restarts them; only detectable on POSIX/Android)
    for (auto it = active_procs_.begin(); it != active_procs_.end();) {
        bool keep = false;
        for (const auto& s : list) {
            if (s.id == it->first && s.active) {
                keep = true;
                break;
            }
        }
        if (!keep || !it->second->alive()) {
            it->second->stop_process();
            it = active_procs_.erase(it);
        } else {
            ++it;
        }
    }

    // Start newly activated engines
    for (const auto& s : list) {
        if (!s.active) continue;
        if (active_procs_.find(s.id) == active_procs_.end()) {
            auto proc = std::make_unique<UciProcess>();
            bool ok = proc->start(s, [this](const EngineAnalysisSnapshot& snap) {
                broadcast_json(snapshot_to_json(snap));
            });
            if (ok) {
                active_procs_[s.id] = std::move(proc);
            }
        }
    }
}

// Restarts loaded engines whose process exited on its own. Android may kill an
// app's child processes while it is in the background; this brings them back on
// the next analysis/move request. On Windows alive() never reports an exit, so
// this does nothing there.
void StudioServer::revive_dead_engines_locked() {
    for (auto& [id, proc] : active_procs_) {
        if (proc->alive()) continue;
        EngineSpec spec = proc->spec();
        proc->stop_process();
        proc->start(spec, [this](const EngineAnalysisSnapshot& snap) {
            broadcast_json(snapshot_to_json(snap));
        });
    }
}

bool StudioServer::start(uint16_t preferred_port, uint16_t& out_port) {
    SOCKET s = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) return false;

    int opt = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&opt), sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(preferred_port);

    if (::bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        addr.sin_port = 0;
        if (::bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
            closesocket(s);
            return false;
        }
    }

    socklen_t namelen = sizeof(addr);
    getsockname(s, reinterpret_cast<sockaddr*>(&addr), &namelen);
    out_port = ntohs(addr.sin_port);

    if (::listen(s, SOMAXCONN) == SOCKET_ERROR) {
        closesocket(s);
        return false;
    }

    listen_sock_ = static_cast<uintptr_t>(s);
    running_ = true;
    sync_active_engines();

    std::thread(&StudioServer::accept_loop, this).detach();
    return true;
}

void StudioServer::stop() {
    if (!running_.exchange(false)) return;
    if (listen_sock_ != ~uintptr_t(0)) {
        closesocket(static_cast<SOCKET>(listen_sock_));
        listen_sock_ = ~uintptr_t(0);
    }
    {
        std::lock_guard lk(eng_mu_);
        for (auto& [id, proc] : active_procs_) proc->stop_process();
        active_procs_.clear();
    }
    {
        std::lock_guard lk(ws_mu_);
        for (auto s : ws_clients_) closesocket(static_cast<SOCKET>(s));
        ws_clients_.clear();
    }
}

void StudioServer::accept_loop() {
    while (running_) {
        SOCKET client = ::accept(static_cast<SOCKET>(listen_sock_), nullptr, nullptr);
        if (client == INVALID_SOCKET) {
            if (!running_) break;
            Sleep(10);
            continue;
        }
        std::thread(&StudioServer::handle_client, this, static_cast<uintptr_t>(client)).detach();
    }
}

void StudioServer::handle_client(uintptr_t sock_val) {
    SOCKET s = static_cast<SOCKET>(sock_val);
    std::string buf;
    char tmp[8192];

    while (running_) {
        size_t header_end = buf.find("\r\n\r\n");
        while (header_end == std::string::npos) {
            int n = ::recv(s, tmp, sizeof(tmp), 0);
            if (n <= 0) { closesocket(s); return; }
            buf.append(tmp, n);
            if (buf.size() > 64 * 1024 * 1024) { closesocket(s); return; }
            header_end = buf.find("\r\n\r\n");
        }

        std::string head = buf.substr(0, header_end);
        std::string rest = buf.substr(header_end + 4);

        std::istringstream iss(head);
        std::string method, target, version;
        iss >> method >> target >> version;

        std::map<std::string, std::string> headers;
        std::string line;
        std::getline(iss, line);
        while (std::getline(iss, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            auto col = line.find(':');
            if (col != std::string::npos) {
                std::string k = to_lower_copy(line.substr(0, col));
                std::string v = line.substr(col + 1);
                size_t first = v.find_first_not_of(" \t");
                if (first != std::string::npos) v.erase(0, first);
                headers[k] = v;
            }
        }

        if (!request_is_authorized(headers)) {
            send_http(sock_val, 403, "text/plain", "Forbidden");
            break;
        }

        if (target == "/ws" && to_lower_copy(headers["upgrade"]) == "websocket") {
            handle_ws(sock_val, headers);
            return;
        }

        size_t content_len = 0;
        if (headers.count("content-length")) {
            content_len = static_cast<size_t>(std::strtoull(headers["content-length"].c_str(), nullptr, 10));
        }

        while (rest.size() < content_len) {
            int n = ::recv(s, tmp, sizeof(tmp), 0);
            if (n <= 0) { closesocket(s); return; }
            rest.append(tmp, n);
        }

        std::string body = rest.substr(0, content_len);
        buf = rest.substr(content_len);

        handle_http(sock_val, method, target, headers, body);

        if (to_lower_copy(headers["connection"]) == "close") break;
    }
    closesocket(s);
}

void StudioServer::handle_ws(uintptr_t sock_val, const std::map<std::string, std::string>& headers) {
    SOCKET s = static_cast<SOCKET>(sock_val);
    auto it = headers.find("sec-websocket-key");
    if (it == headers.end()) {
        closesocket(s);
        return;
    }

    std::string accept_src = it->second + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    auto digest = sha1_raw(accept_src);
    std::string accept_b64 = base64_encode(digest.data(), digest.size());

    std::string resp =
        "HTTP/1.1 101 Switching Protocols\r\n"
        "Upgrade: websocket\r\n"
        "Connection: Upgrade\r\n"
        "Sec-WebSocket-Accept: " + accept_b64 + "\r\n\r\n";
    if (!send_all(s, resp.data(), resp.size())) {
        closesocket(s);
        return;
    }

    {
        std::lock_guard lk(ws_mu_);
        ws_clients_.push_back(sock_val);
        had_ws_client_.store(true);
    }

    // Keep reading until client closes
    uint8_t buf[1024];
    while (running_) {
        int n = ::recv(s, reinterpret_cast<char*>(buf), sizeof(buf), 0);
        if (n <= 0) break;
        if ((buf[0] & 0x0F) == 0x8) break;  // Close frame
    }

    {
        std::lock_guard lk(ws_mu_);
        ws_clients_.erase(std::remove(ws_clients_.begin(), ws_clients_.end(), sock_val), ws_clients_.end());
        if (ws_clients_.empty()) {
            last_ws_empty_ms_.store(now_epoch_ms());
        }
    }
    closesocket(s);
}

bool StudioServer::should_auto_exit() const {
    if (!had_ws_client_.load()) return false;
    std::lock_guard lk(ws_mu_);
    if (!ws_clients_.empty()) return false;
    long long last_empty = last_ws_empty_ms_.load();
    return last_empty > 0 && (now_epoch_ms() - last_empty) >= 4000;
}

void StudioServer::send_ws_frame(uintptr_t sock_val, const std::string& text) {
    SOCKET s = static_cast<SOCKET>(sock_val);
    std::string frame;
    frame.reserve(text.size() + 10);
    frame.push_back(static_cast<char>(0x81));  // FIN + text
    size_t len = text.size();
    if (len < 126) {
        frame.push_back(static_cast<char>(len));
    } else if (len <= 65535) {
        frame.push_back(126);
        frame.push_back(static_cast<char>((len >> 8) & 0xFF));
        frame.push_back(static_cast<char>(len & 0xFF));
    } else {
        frame.push_back(127);
        for (int i = 7; i >= 0; --i) {
            frame.push_back(static_cast<char>((len >> (i * 8)) & 0xFF));
        }
    }
    frame.append(text);
    send_all(s, frame.data(), frame.size());
}

void StudioServer::broadcast_json(const JsonValue& msg) {
    std::string text = to_json(msg);
    std::lock_guard lk(ws_mu_);
    for (auto sock_val : ws_clients_) {
        send_ws_frame(sock_val, text);
    }
}

void StudioServer::install_default_engine(const std::string& preset_id) {
    registry_.start_download(preset_id, [this](const DownloadStatus& st) {
        if (!st.active && st.ok) sync_active_engines();
        JsonObject msg;
        msg["type"] = "download";
        msg["active"] = st.active;
        msg["target"] = st.target;
        msg["progress"] = st.progress;
        msg["message"] = st.message;
        msg["ok"] = st.ok;
        broadcast_json(JsonValue(std::move(msg)));
    });
}

void StudioServer::send_http(uintptr_t sock_val, int status, const std::string& content_type, const std::string& body) {
    std::string status_text = (status == 200) ? "OK" : (status == 400 ? "Bad Request" : (status == 403 ? "Forbidden" : (status == 404 ? "Not Found" : "Internal Server Error")));
    std::ostringstream oss;
    oss << "HTTP/1.1 " << status << " " << status_text << "\r\n"
        << "Content-Type: " << content_type << "\r\n"
        << "Content-Length: " << body.size() << "\r\n"
        << "Cache-Control: no-store, max-age=0\r\n"
        << "\r\n";
    std::string head = oss.str();
    SOCKET s = static_cast<SOCKET>(sock_val);
    send_all(s, head.data(), head.size());
    if (!body.empty()) send_all(s, body.data(), body.size());
}

void StudioServer::send_json(uintptr_t sock_val, int status, const JsonValue& val) {
    send_http(sock_val, status, "application/json; charset=utf-8", to_json(val));
}

void StudioServer::handle_http(uintptr_t sock_val,
                               const std::string& method,
                               const std::string& target,
                               const std::map<std::string, std::string>&,
                               const std::string& body) {
    std::string path = target;
    std::string query;
    if (auto qm = target.find('?'); qm != std::string::npos) {
        path = target.substr(0, qm);
        query = target.substr(qm + 1);
    }

    if (method == "GET" && path == "/api/state") {
        JsonObject o;
        o["openings_count"] = static_cast<int>(book_.count());
        o["engines_dir"] = registry_.engines_dir();
        JsonArray engs;
        for (const auto& e : registry_.list()) engs.push_back(engine_spec_to_json(e));
        o["engines"] = JsonValue(std::move(engs));
        auto dl = registry_.download_status();
        JsonObject dlo;
        dlo["active"] = dl.active;
        dlo["target"] = dl.target;
        dlo["message"] = dl.message;
        dlo["progress"] = dl.progress;
        dlo["ok"] = dl.ok;
        o["download"] = JsonValue(std::move(dlo));
        send_json(sock_val, 200, JsonValue(std::move(o)));
        return;
    }

    if (method == "GET" && path == "/api/settings") {
        fs::path sp = fs::path(user_root_) / "data" / "settings.json";
        if (std::ifstream in(sp); in) {
            std::string raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            try {
                JsonValue j = parse_json(raw);
                send_json(sock_val, 200, j);
                return;
            } catch (...) {
            }
        }
        send_json(sock_val, 200, JsonObject{
            {"startup_mode", "ask"},
            {"startup_page", "play"},
            {"last_page", "play"}
        });
        return;
    }

    if (method == "POST" && path == "/api/settings") {
        try {
            JsonValue incoming = parse_json(body);
            fs::path sp = fs::path(user_root_) / "data" / "settings.json";
            JsonObject merged{
                {"startup_mode", "ask"},
                {"startup_page", "play"},
                {"last_page", "play"}
            };
            if (std::ifstream in(sp); in) {
                std::string raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                try {
                    JsonValue cur = parse_json(raw);
                    for (const auto& [k, v] : cur.as_object()) merged[k] = v;
                } catch (...) {
                }
            }
            for (const auto& [k, v] : incoming.as_object()) merged[k] = v;
            std::error_code ec;
            fs::create_directories(sp.parent_path(), ec);
            std::ofstream out(sp);
            JsonValue res(std::move(merged));
            out << to_json(res);
            send_json(sock_val, 200, res);
        } catch (...) {
            send_json(sock_val, 400, JsonObject{{"error", "Invalid JSON"}});
        }
        return;
    }

    if (method == "GET" && path == "/api/engines") {
        JsonArray engs;
        for (const auto& e : registry_.list()) engs.push_back(engine_spec_to_json(e));
        send_json(sock_val, 200, JsonValue(std::move(engs)));
        return;
    }

    if (method == "POST" && path == "/api/engines/toggle") {
        try {
            JsonValue j = parse_json(body);
            bool ok = registry_.set_active(j["id"].as_string(), j["active"].as_bool());
            sync_active_engines();
            JsonObject res;
            res["ok"] = ok;
            send_json(sock_val, ok ? 200 : 404, JsonValue(std::move(res)));
        } catch (...) {
            send_json(sock_val, 400, JsonObject{{"error", "Invalid JSON"}});
        }
        return;
    }

    if (method == "POST" && path == "/api/engines/remove") {
        try {
            JsonValue j = parse_json(body);
            std::string id = j["id"].as_string();
            bool delete_files = j["delete_files"].is_bool() ? j["delete_files"].as_bool() : true;
            // Stop active process first so Windows releases file locks before deletion
            registry_.set_active(id, false);
            sync_active_engines();
            bool ok = registry_.remove_engine(id, delete_files);
            sync_active_engines();
            send_json(sock_val, ok ? 200 : 404, JsonObject{{"ok", ok}});
        } catch (...) {
            send_json(sock_val, 400, JsonObject{{"error", "Invalid JSON"}});
        }
        return;
    }

    if (method == "POST" && path == "/api/engines/download") {
        try {
            JsonValue j = parse_json(body);
            std::string preset = j["preset"].as_string();
            registry_.start_download(preset, [this](const DownloadStatus& st) {
                if (!st.active && st.ok) sync_active_engines();
                JsonObject msg;
                msg["type"] = "download";
                msg["active"] = st.active;
                msg["target"] = st.target;
                msg["progress"] = st.progress;
                msg["message"] = st.message;
                msg["ok"] = st.ok;
                broadcast_json(JsonValue(std::move(msg)));
            });
            send_json(sock_val, 200, JsonObject{{"started", true}});
        } catch (...) {
            send_json(sock_val, 400, JsonObject{{"error", "Invalid JSON"}});
        }
        return;
    }

    if (method == "POST" && path == "/api/engines/upload") {
        std::string filename = get_query_param(query, "filename");
        std::string err;
        EngineSpec spec;
        if (!registry_.save_uploaded_bytes(filename, body, err, spec)) {
            send_json(sock_val, 400, JsonObject{{"ok", false}, {"error", err}});
            return;
        }
        sync_active_engines();
        send_json(sock_val, 200, JsonObject{{"ok", true}, {"engine", engine_spec_to_json(spec)}});
        return;
    }

    if (method == "POST" && path == "/api/engines/register-path") {
        try {
            JsonValue j = parse_json(body);
            std::string fpath = j["path"].as_string();
            std::string err;
            EngineSpec spec;
            if (!registry_.register_local_file(fpath, err, spec)) {
                send_json(sock_val, 400, JsonObject{{"ok", false}, {"error", err}});
                return;
            }
            sync_active_engines();
            send_json(sock_val, 200, JsonObject{{"ok", true}, {"engine", engine_spec_to_json(spec)}});
        } catch (...) {
            send_json(sock_val, 400, JsonObject{{"ok", false}, {"error", "Invalid JSON"}});
        }
        return;
    }

    if (method == "GET" && path == "/api/openings") {
        std::string q = get_query_param(query, "q");
        auto list = book_.search(q, 80);
        JsonArray arr;
        for (const auto& e : list) {
            JsonObject o;
            o["eco"] = e.eco;
            o["name"] = e.name;
            o["pgn"] = e.pgn;
            o["fen"] = e.fen;
            o["ply"] = e.ply;
            arr.emplace_back(std::move(o));
        }
        send_json(sock_val, 200, JsonValue(std::move(arr)));
        return;
    }

    if (method == "GET" && path == "/api/endgames") {
        if (!asset_root_.empty()) {
            fs::path p = fs::path(asset_root_) / "data" / "endgames.json";
            if (std::ifstream in(p); in) {
                std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                send_http(sock_val, 200, "application/json; charset=utf-8", content);
                return;
            }
        }
        std::string_view emb = get_embedded_resource(RES_ENDGAMES_JSON);
        if (!emb.empty()) {
            send_http(sock_val, 200, "application/json; charset=utf-8", std::string(emb));
            return;
        }
        send_json(sock_val, 200, JsonArray{});
        return;
    }

    if (method == "GET" && path == "/api/chesscom") {
        std::string user = get_query_param(query, "user");
        std::string err;
        JsonValue games = fetch_chesscom_recent_games(user, err);
        if (!err.empty()) {
            send_json(sock_val, 400, JsonObject{{"ok", false}, {"error", err}});
            return;
        }
        send_json(sock_val, 200, JsonObject{{"ok", true}, {"games", games}});
        return;
    }

    if (method == "GET" && path == "/api/mygames") {
        send_json(sock_val, 200, my_games_.state_json());
        return;
    }

    if (method == "POST" && path == "/api/mygames/sync") {
        try {
            JsonValue j = parse_json(body);
            std::string user = j["username"].as_string();
            my_games_.start_sync(
                user,
                [this](const MyGamesSyncStatus& st) {
                    JsonObject msg;
                    msg["type"] = "mygames_sync";
                    msg["active"] = st.active;
                    msg["added"] = st.added;
                    msg["total"] = st.total;
                    msg["message"] = st.message;
                    msg["ok"] = st.ok;
                    broadcast_json(JsonValue(std::move(msg)));
                },
                [this]() {
                    broadcast_json(JsonObject{{"type", "mygames_flags"}});
                });
            send_json(sock_val, 200, JsonObject{{"started", true}});
        } catch (...) {
            send_json(sock_val, 400, JsonObject{{"error", "Invalid JSON"}});
        }
        return;
    }

    if (method == "POST" && path == "/api/mygames/delete") {
        try {
            JsonValue j = parse_json(body);
            bool ok = my_games_.delete_game(j["url"].as_string());
            send_json(sock_val, 200, JsonObject{{"ok", ok}});
        } catch (...) {
            send_json(sock_val, 400, JsonObject{{"error", "Invalid JSON"}});
        }
        return;
    }

    if (method == "POST" && path == "/api/mygames/clear") {
        my_games_.clear();
        send_json(sock_val, 200, JsonObject{{"ok", true}});
        return;
    }

    if (method == "POST" && path == "/api/mygames/prune") {
        constexpr double CUTOFF_2025_JAN_1 = 1735689600.0;
        int removed = my_games_.prune_before(CUTOFF_2025_JAN_1);
        send_json(sock_val, 200, JsonObject{{"ok", true}, {"removed", removed}});
        return;
    }

    if (method == "POST" && path == "/api/mygames/analyze-batch/stop") {
        batch_stop_.store(true);
        send_json(sock_val, 200, JsonObject{{"ok", true}});
        return;
    }

    if (method == "POST" && path == "/api/mygames/analyze-batch") {
        try {
            JsonValue j = body.empty() ? JsonValue(JsonObject{}) : parse_json(body);
            int limit = std::clamp(j["limit"].as_int(20), 1, 200);
            int movetime_ms = std::clamp(j["movetime_ms"].as_int(80), 40, 500);

            if (batch_analyzing_.exchange(true)) {
                send_json(sock_val, 409, JsonObject{{"ok", false}, {"error", "Batch analysis already running."}});
                return;
            }
            EngineSpec chosen_spec;
            {
                std::lock_guard lk(eng_mu_);
                for (const auto& [id, proc] : active_procs_) {
                    chosen_spec = proc->spec();
                    if (chosen_spec.kind == "stockfish") break;
                }
            }
            if (chosen_spec.exe_path.empty()) {
                batch_analyzing_.store(false);
                send_json(sock_val, 400, JsonObject{{"ok", false}, {"error", "Activate an engine first to analyze games."}});
                return;
            }

            batch_stop_.store(false);
            auto [uname, all_games] = my_games_.games_snapshot();
            JsonArray queue;
            for (const auto& g : all_games) {
                bool has_acc = g["white_accuracy"].is_number() && g["black_accuracy"].is_number();
                bool has_mistakes = g["mistakes"].is_array();
                if (!has_acc || !has_mistakes) {
                    queue.push_back(g);
                    if (static_cast<int>(queue.size()) >= limit) break;
                }
            }

            if (queue.empty()) {
                batch_analyzing_.store(false);
                send_json(sock_val, 200, JsonObject{{"ok", true}, {"total", 0}, {"message", "All stored games already analyzed."}});
                return;
            }

            const int queued_total = static_cast<int>(queue.size());  // read before queue is moved into the worker
            std::thread([this, queue = std::move(queue), movetime_ms, chosen_spec]() {
                UciProcess worker;
                if (!worker.start(chosen_spec, nullptr)) {
                    broadcast_json(JsonObject{{"type", "batch_progress"}, {"active", false}, {"ok", false}, {"error", "Failed to start analysis worker."}});
                    batch_analyzing_.store(false);
                    return;
                }

                int total_g = static_cast<int>(queue.size());
                int done_g = 0;
                for (const auto& g : queue) {
                    if (!running_ || batch_stop_.load()) break;
                    std::string gurl = g["url"].as_string();
                    std::string pgn = g["pgn"].as_string();
                    std::string label = g["white"].as_string() + " vs " + g["black"].as_string();

                    broadcast_json(JsonObject{
                        {"type", "batch_progress"},
                        {"active", true},
                        {"done_games", done_g},
                        {"total_games", total_g},
                        {"message", "Analyzing " + label + " (" + std::to_string(done_g + 1) + "/" + std::to_string(total_g) + ")..."}
                    });

                    ParsedPgn parsed = parse_pgn(pgn);
                    Board b;
                    b.from_fen(parsed.start_fen);
                    std::vector<std::string> ucis;
                    ucis.reserve(parsed.moves.size());
                    for (const auto& mv : parsed.moves) {
                        ucis.push_back(b.move_to_uci(mv));
                        b.make_move(mv);
                    }

                    auto should_cont = [this]() { return running_.load() && !batch_stop_.load(); };
                    FullGameEvalResult res = evaluate_full_game(worker, book_, parsed.start_fen, ucis, movetime_ms, should_cont, nullptr);
                    if (should_cont()) {
                        my_games_.save_analysis(gurl, res.white_acc, res.black_acc, res.mistakes);
                        ++done_g;
                    }
                }
                worker.stop_process();

                bool stopped = batch_stop_.load();
                broadcast_json(JsonObject{
                    {"type", "batch_progress"},
                    {"active", false},
                    {"ok", true},
                    {"done_games", done_g},
                    {"total_games", total_g},
                    {"message", stopped
                        ? ("Stopped after " + std::to_string(done_g) + " games.")
                        : ("Analyzed " + std::to_string(done_g) + " games & extracted mistakes.")}
                });
                batch_analyzing_.store(false);
            }).detach();

            send_json(sock_val, 200, JsonObject{{"ok", true}, {"total", queued_total}});
        } catch (...) {
            batch_analyzing_.store(false);
            send_json(sock_val, 400, JsonObject{{"ok", false}, {"error", "Invalid request"}});
        }
        return;
    }

    if (method == "GET" && path == "/api/mygames/puzzles") {
        auto [uname, all_games] = my_games_.games_snapshot();
        std::string low_u = to_lower_copy(uname);
        JsonArray puzzles;
        for (const auto& g : all_games) {
            if (!g["mistakes"].is_array()) continue;
            std::string w_low = to_lower_copy(g["white"].as_string());
            std::string b_low = to_lower_copy(g["black"].as_string());
            std::string user_side;
            if (!low_u.empty()) {
                if (w_low == low_u) user_side = "w";
                else if (b_low == low_u) user_side = "b";
            }
            for (const auto& m : g["mistakes"].as_array()) {
                if (!user_side.empty() && m["mover"].as_string() != user_side) continue;
                JsonObject p = m.as_object();
                p["url"] = g["url"];
                p["white"] = g["white"];
                p["black"] = g["black"];
                p["white_rating"] = g["white_rating"];
                p["black_rating"] = g["black_rating"];
                p["opening"] = g["opening"];
                p["date"] = g["date"];
                p["time_class"] = g["time_class"];
                p["pgn"] = g["pgn"];
                puzzles.emplace_back(std::move(p));
            }
        }
        send_json(sock_val, 200, JsonObject{{"username", uname}, {"total", static_cast<int>(puzzles.size())}, {"puzzles", JsonValue(std::move(puzzles))}});
        return;
    }

    if (method == "GET" && path == "/api/mygames/opening-tree") {
        std::string moves_param = get_query_param(query, "moves");
        std::string color_filter = to_lower_copy(get_query_param(query, "color"));
        if (color_filter.empty()) color_filter = "all";

        std::vector<std::string> prefix_ucis;
        {
            std::istringstream iss(moves_param);
            std::string tok;
            while (std::getline(iss, tok, ',')) {
                if (!tok.empty()) prefix_ucis.push_back(tok);
            }
        }

        Board target;
        target.from_fen(START_FEN);
        std::vector<Move> prefix_moves;
        for (const auto& u : prefix_ucis) {
            auto mv = target.parse_uci(u);
            if (!mv) break;
            prefix_moves.push_back(*mv);
            target.make_move(*mv);
        }
        size_t depth_n = prefix_moves.size();
        auto cur_op = book_.lookup_hash(target.hash());

        struct MoveAgg {
            std::string uci;
            std::string san;
            int games = 0;
            int wins = 0;
            int draws = 0;
            int losses = 0;
            long long opp_elo_sum = 0;
            int opp_elo_cnt = 0;
            std::string eco;
            std::string opening_name;
        };

        auto [uname, all_games] = my_games_.games_snapshot();
        std::string low_u = to_lower_copy(uname);
        std::unordered_map<std::string, MoveAgg> by_move;
        int matched_games = 0, total_w = 0, total_d = 0, total_l = 0;

        for (const auto& g : all_games) {
            std::string w_low = to_lower_copy(g["white"].as_string());
            std::string b_low = to_lower_copy(g["black"].as_string());
            bool user_white = (!low_u.empty() && w_low == low_u);
            bool user_black = (!low_u.empty() && b_low == low_u);
            if (!low_u.empty() && !user_white && !user_black) continue;
            if (color_filter == "w" && !user_white) continue;
            if (color_filter == "b" && !user_black) continue;

            ParsedPgn parsed = parse_pgn(g["pgn"].as_string());
            if (parsed.start_fen != START_FEN || parsed.moves.size() <= depth_n) continue;

            bool prefix_ok = true;
            for (size_t i = 0; i < depth_n; ++i) {
                if (!(parsed.moves[i] == prefix_moves[i])) {
                    prefix_ok = false;
                    break;
                }
            }
            if (!prefix_ok) continue;

            Move next_mv = parsed.moves[depth_n];
            std::string next_uci = target.move_to_uci(next_mv);
            std::string next_san = (depth_n < parsed.sans.size()) ? parsed.sans[depth_n] : target.move_to_san(next_mv);

            int outcome = 0;
            int opp_elo = 0;
            if (user_white) {
                outcome = chesscom_outcome_score(g["white_result"].as_string());
                opp_elo = g["black_rating"].as_int(0);
            } else if (user_black) {
                outcome = chesscom_outcome_score(g["black_result"].as_string());
                opp_elo = g["white_rating"].as_int(0);
            } else {
                outcome = chesscom_outcome_score(g["white_result"].as_string());
            }

            ++matched_games;
            if (outcome > 0) ++total_w;
            else if (outcome == 0) ++total_d;
            else ++total_l;

            auto& agg = by_move[next_uci];
            if (agg.uci.empty()) {
                agg.uci = next_uci;
                agg.san = next_san;
                Board after_next = target;
                after_next.make_move(next_mv);
                if (auto op = book_.lookup_hash(after_next.hash())) {
                    agg.eco = op->eco;
                    agg.opening_name = op->name;
                }
            }
            ++agg.games;
            if (outcome > 0) ++agg.wins;
            else if (outcome == 0) ++agg.draws;
            else ++agg.losses;
            if (opp_elo > 0) {
                agg.opp_elo_sum += opp_elo;
                ++agg.opp_elo_cnt;
            }
        }

        std::vector<MoveAgg> sorted;
        sorted.reserve(by_move.size());
        for (auto& [k, v] : by_move) sorted.push_back(std::move(v));
        std::sort(sorted.begin(), sorted.end(), [](const MoveAgg& a, const MoveAgg& b) {
            return a.games > b.games;
        });

        JsonArray moves_arr;
        for (const auto& a : sorted) {
            JsonObject o;
            o["uci"] = a.uci;
            o["san"] = a.san;
            o["games"] = a.games;
            o["wins"] = a.wins;
            o["draws"] = a.draws;
            o["losses"] = a.losses;
            o["win_pct"] = a.games > 0 ? (100.0 * (a.wins + 0.5 * a.draws) / a.games) : 0.0;
            o["avg_opp_elo"] = a.opp_elo_cnt > 0 ? static_cast<int>(a.opp_elo_sum / a.opp_elo_cnt) : 0;
            if (!a.eco.empty()) o["eco"] = a.eco;
            if (!a.opening_name.empty()) o["opening_name"] = a.opening_name;
            moves_arr.emplace_back(std::move(o));
        }

        JsonObject res;
        res["username"] = uname;
        res["color"] = color_filter;
        res["fen"] = target.to_fen();
        res["stm"] = (target.side_to_move() == WHITE) ? "w" : "b";
        res["total_games"] = matched_games;
        res["wins"] = total_w;
        res["draws"] = total_d;
        res["losses"] = total_l;
        if (cur_op) {
            res["current_opening"] = JsonObject{{"eco", cur_op->eco}, {"name", cur_op->name}};
        } else {
            res["current_opening"] = nullptr;
        }
        res["moves"] = JsonValue(std::move(moves_arr));
        send_json(sock_val, 200, JsonValue(std::move(res)));
        return;
    }

    if (method == "POST" && path == "/api/board/analyze") {
        try {
            JsonValue j = parse_json(body);
            std::string fen = j["fen"].as_string(START_FEN);
            std::string start_fen = j["start_fen"].as_string(START_FEN);
            int multipv = std::clamp(j["multipv"].as_int(2), 1, 10);
            int threads = std::clamp(j["threads"].as_int(4), 1, 64);
            int hash_mb = std::clamp(j["hash_mb"].as_int(128), 16, 2048);
            int movetime_ms = std::clamp(j["movetime_ms"].as_int(0), 0, 60000);
            int depth_limit = std::clamp(j["depth_limit"].as_int(0), 0, 60);
            bool run_engine = j["run_engine"].as_bool(true);
            std::string target_engine = j["engine_id"].as_string();

            Board b;
            if (!b.from_fen(fen)) {
                // Allow cleared / partial editor boards (e.g. missing kings) cleanly
                // without running UCI analysis or returning 400.
                std::istringstream iss(fen);
                std::string board_part, stm_part;
                bool structural = (iss >> board_part >> stm_part) && (stm_part == "w" || stm_part == "b");
                if (!structural) {
                    send_json(sock_val, 400, JsonObject{{"error", "Invalid FEN"}});
                    return;
                }
                {
                    std::lock_guard lk(eng_mu_);
                    for (auto& [id, proc] : active_procs_) proc->stop_search();
                }
                JsonObject res;
                res["fen"] = fen;
                res["stm"] = stm_part;
                res["in_check"] = false;
                res["checkmate"] = false;
                res["stalemate"] = false;
                res["insufficient"] = false;
                res["threefold"] = false;
                res["fifty_move"] = false;
                res["valid_kings"] = false;
                res["legal_moves"] = JsonArray{};
                res["opening"] = nullptr;
                send_json(sock_val, 200, JsonValue(std::move(res)));
                return;
            }

            std::vector<Move> line_moves;
            std::unordered_map<uint64_t, int> hash_counts;
            Board track;
            if (track.from_fen(start_fen)) {
                hash_counts[track.hash()]++;
                for (const auto& u : j["moves"].as_array()) {
                    auto mv = track.parse_uci(u.as_string());
                    if (!mv) break;
                    line_moves.push_back(*mv);
                    track.make_move(*mv);
                    hash_counts[track.hash()]++;
                }
            }

            int ply = j["ply"].as_int(static_cast<int>(line_moves.size()));
            bool threefold = (hash_counts[b.hash()] >= 3);
            bool fifty_move = (b.halfmove_clock() >= 100);
            auto opening = book_.detect_for_line(start_fen, line_moves, static_cast<size_t>(std::max(0, ply)));
            if (!opening) {
                if (auto direct = book_.lookup_hash(b.hash())) {
                    opening = OpeningMatch{direct->eco, direct->name, direct->pgn, true, ply};
                }
            }

            JsonArray legal_arr;
            for (const auto& m : b.generate_legal_moves()) {
                JsonObject mo;
                mo["uci"] = b.move_to_uci(m);
                mo["san"] = b.move_to_san(m);
                mo["from"] = square_to_str(m.from);
                mo["to"] = square_to_str(m.to);
                if (m.promo != NONE_PT) {
                    static constexpr char P[] = "pnbrqk";
                    mo["promo"] = std::string(1, P[m.promo]);
                }
                legal_arr.emplace_back(std::move(mo));
            }

            if (run_engine && !b.is_checkmate() && !b.is_stalemate() && !threefold && !fifty_move) {
                if (!target_engine.empty()) {
                    std::lock_guard lk(eng_mu_);
                    revive_dead_engines_locked();
                    if (!active_procs_.count(target_engine)) {
                        for (const auto& s : registry_.list()) {
                            if (s.id == target_engine) {
                                auto proc = std::make_unique<UciProcess>();
                                if (proc->start(s, [this](const EngineAnalysisSnapshot& snap) {
                                        broadcast_json(snapshot_to_json(snap));
                                    })) {
                                    active_procs_[s.id] = std::move(proc);
                                }
                                break;
                            }
                        }
                    }
                    for (auto& [id, proc] : active_procs_) {
                        if (id == target_engine) {
                            proc->analyze_position(fen, multipv, threads, hash_mb, movetime_ms, depth_limit);
                        } else {
                            proc->stop_search();
                        }
                    }
                } else {
                    std::lock_guard lk(eng_mu_);
                    revive_dead_engines_locked();
                    for (auto& [id, proc] : active_procs_) {
                        proc->analyze_position(fen, multipv, threads, hash_mb, movetime_ms, depth_limit);
                    }
                }
            } else {
                std::lock_guard lk(eng_mu_);
                for (auto& [id, proc] : active_procs_) proc->stop_search();
            }

            JsonObject res;
            res["fen"] = b.to_fen();
            res["stm"] = (b.side_to_move() == WHITE) ? "w" : "b";
            res["valid_kings"] = true;
            res["in_check"] = b.is_check();
            res["checkmate"] = b.is_checkmate();
            res["stalemate"] = b.is_stalemate();
            res["insufficient"] = b.is_insufficient_material();
            res["threefold"] = threefold;
            res["fifty_move"] = fifty_move;
            res["legal_moves"] = JsonValue(std::move(legal_arr));
            if (opening) {
                JsonObject op;
                op["eco"] = opening->eco;
                op["name"] = opening->name;
                op["in_book"] = opening->exact_position;
                res["opening"] = JsonValue(std::move(op));
            } else {
                res["opening"] = nullptr;
            }
            if (ply > 0 && static_cast<size_t>(ply) <= line_moves.size()) {
                Board before_last;
                if (before_last.from_fen(start_fen)) {
                    bool prev_book = false;
                    for (int k = 0; k < ply - 1; ++k) {
                        before_last.make_move(line_moves[k]);
                        if (book_.lookup_hash(before_last.hash()).has_value()) prev_book = true;
                    }
                    bool now_in_book = (opening && opening->exact_position);
                    CommentarySet live_cm = generate_casual_move_commentary(
                        before_last, line_moves[ply - 1], ply, now_in_book, prev_book);
                    if (!live_cm.coach.empty() || !live_cm.roast.empty()) {
                        JsonObject co;
                        co["mood"] = live_cm.mood;
                        co["coach"] = live_cm.coach;
                        co["roast"] = live_cm.roast;
                        if (!live_cm.fact.empty()) co["fact"] = live_cm.fact;
                        res["commentary"] = JsonValue(std::move(co));
                    }
                }
            }
            send_json(sock_val, 200, JsonValue(std::move(res)));
        } catch (...) {
            send_json(sock_val, 400, JsonObject{{"error", "Invalid request"}});
        }
        return;
    }

    if (method == "POST" && path == "/api/board/stop") {
        std::lock_guard lk(eng_mu_);
        for (auto& [id, proc] : active_procs_) proc->stop_search();
        send_json(sock_val, 200, JsonObject{{"ok", true}});
        return;
    }

    if (method == "POST" && path == "/api/play/move") {
        try {
            JsonValue j = parse_json(body);
            std::string fen = j["fen"].as_string(START_FEN);
            std::string engine_id = j["engine_id"].as_string();
            int movetime_ms = std::clamp(j["movetime_ms"].as_int(400), 60, 10000);
            int elo_limit = j["elo_limit"].as_int(0);
            int skill_level = std::clamp(j["skill_level"].as_int(20), 0, 20);

            Board b;
            if (!b.from_fen(fen)) {
                send_json(sock_val, 400, JsonObject{{"ok", false}, {"error", "Invalid FEN"}});
                return;
            }
            if (b.is_checkmate() || b.is_stalemate()) {
                send_json(sock_val, 200, JsonObject{{"ok", false}, {"error", "Game over"}});
                return;
            }

            EngineAnalysisSnapshot snap;
            bool found_engine = false;
            {
                std::lock_guard lk(eng_mu_);
                revive_dead_engines_locked();
                UciProcess* target_proc = nullptr;
                if (!engine_id.empty()) {
                    if (!active_procs_.count(engine_id)) {
                        for (const auto& s : registry_.list()) {
                            if (s.id == engine_id) {
                                auto proc = std::make_unique<UciProcess>();
                                if (proc->start(s, [this](const EngineAnalysisSnapshot& s_up) {
                                        broadcast_json(snapshot_to_json(s_up));
                                    })) {
                                    active_procs_[s.id] = std::move(proc);
                                }
                                break;
                            }
                        }
                    }
                    if (active_procs_.count(engine_id)) target_proc = active_procs_[engine_id].get();
                } else if (!active_procs_.empty()) {
                    target_proc = active_procs_.begin()->second.get();
                }
                if (target_proc) {
                    found_engine = true;
                    snap = target_proc->evaluate_blocking(fen, 1, movetime_ms, elo_limit, skill_level);
                }
            }

            if (!found_engine || snap.bestmove_uci.empty()) {
                send_json(sock_val, 400, JsonObject{{"ok", false}, {"error", "No active engine available. Download or activate an engine first."}});
                return;
            }

            auto mv = b.parse_uci(snap.bestmove_uci);
            if (!mv) {
                send_json(sock_val, 400, JsonObject{{"ok", false}, {"error", "Engine returned illegal move"}});
                return;
            }
            std::string san = b.move_to_san(*mv);
            b.make_move(*mv);
            JsonArray legal_arr;
            for (const auto& lm : b.generate_legal_moves()) {
                JsonObject mo;
                mo["uci"] = b.move_to_uci(lm);
                mo["san"] = b.move_to_san(lm);
                mo["from"] = square_to_str(lm.from);
                mo["to"] = square_to_str(lm.to);
                if (lm.promo != NONE_PT) {
                    static constexpr char P[] = "pnbrqk";
                    mo["promo"] = std::string(1, P[lm.promo]);
                }
                legal_arr.emplace_back(std::move(mo));
            }
            JsonObject res{
                {"ok", true},
                {"uci", snap.bestmove_uci},
                {"san", san},
                {"fen", b.to_fen()},
                {"engine_name", snap.engine_name},
                {"in_check", b.is_check()},
                {"checkmate", b.is_checkmate()},
                {"stalemate", b.is_stalemate()},
                {"insufficient", b.is_insufficient_material()},
                {"legal_moves", JsonValue(std::move(legal_arr))}
            };
            if (!snap.lines.empty()) {
                res["eval_display"] = snap.lines[0].score.display();
                res["win_pct"] = eval_to_white_win_pct(snap.lines[0].score);
            }
            send_json(sock_val, 200, JsonValue(std::move(res)));
        } catch (...) {
            send_json(sock_val, 400, JsonObject{{"ok", false}, {"error", "Invalid request"}});
        }
        return;
    }

    if (method == "POST" && path == "/api/pgn/parse") {
        try {
            JsonValue j = parse_json(body);
            std::string raw_pgn = j["pgn"].as_string();
            ParsedPgn p = parse_pgn(raw_pgn);

            Board b;
            b.from_fen(p.start_fen);

            JsonArray moves_arr;
            std::string last_eco, last_name;
            for (size_t i = 0; i < p.moves.size(); ++i) {
                std::string uci = b.move_to_uci(p.moves[i]);
                std::string san = p.sans[i];
                b.make_move(p.moves[i]);

                bool in_book = false;
                if (auto op = book_.lookup_hash(b.hash())) {
                    last_eco = op->eco;
                    last_name = op->name;
                    in_book = true;
                }

                JsonObject mo;
                mo["ply"] = static_cast<int>(i + 1);
                mo["uci"] = uci;
                mo["san"] = san;
                mo["fen"] = b.to_fen();
                mo["in_book"] = in_book;
                mo["eco"] = last_eco;
                mo["opening_name"] = last_name;
                moves_arr.emplace_back(std::move(mo));
            }

            JsonObject res;
            res["white"] = p.white;
            res["black"] = p.black;
            res["result"] = p.result;
            res["event"] = p.event;
            res["start_fen"] = p.start_fen;
            res["moves"] = JsonValue(std::move(moves_arr));
            res["opening_eco"] = last_eco;
            res["opening_name"] = last_name;
            send_json(sock_val, 200, JsonValue(std::move(res)));
        } catch (...) {
            send_json(sock_val, 400, JsonObject{{"error", "Failed to parse PGN"}});
        }
        return;
    }

    if (method == "POST" && path == "/api/move/classify") {
        try {
            JsonValue j = parse_json(body);
            std::string before_fen = j["before_fen"].as_string();
            std::string uci = j["uci"].as_string();
            std::string engine_id = j["engine_id"].as_string();
            int movetime_ms = std::clamp(j["movetime_ms"].as_int(95), 50, 1000);
            int ply = j["ply"].as_int(1);

            Board before;
            if (!before.from_fen(before_fen)) {
                send_json(sock_val, 200, JsonObject{{"ok", false}});
                return;
            }
            auto mv = before.parse_uci(uci);
            if (!mv) {
                send_json(sock_val, 200, JsonObject{{"ok", false}});
                return;
            }
            Board after = before;
            after.make_move(*mv);
            std::string after_fen = after.to_fen();
            bool in_book = book_.lookup_hash(after.hash()).has_value();

            EngineAnalysisSnapshot s_before, s_after;
            bool ran = false;
            {
                std::lock_guard lk(eng_mu_);
                revive_dead_engines_locked();
                UciProcess* target = nullptr;
                if (!engine_id.empty() && active_procs_.count(engine_id)) {
                    target = active_procs_[engine_id].get();
                } else {
                    for (const auto& [id, proc] : active_procs_) {
                        target = proc.get();
                        if (proc->spec().kind == "stockfish") break;
                    }
                }
                if (target) {
                    ran = true;
                    s_before = target->evaluate_blocking(before_fen, 2, movetime_ms);
                    s_after = after.is_checkmate() || after.is_stalemate()
                        ? EngineAnalysisSnapshot{}
                        : target->evaluate_blocking(after_fen, 1, movetime_ms);
                }
            }
            if (!ran || s_before.lines.empty()) {
                send_json(sock_val, 200, JsonObject{{"ok", false}});
                return;
            }
            EvalScore best_e = s_before.lines[0].score;
            EvalScore* second_e = (s_before.lines.size() > 1) ? &s_before.lines[1].score : nullptr;
            EvalScore after_e{false, 0};
            if (after.is_checkmate()) {
                after_e = EvalScore{true, (after.side_to_move() == WHITE) ? -1 : 1};
            } else if (!after.is_stalemate() && !s_after.lines.empty()) {
                after_e = s_after.lines[0].score;
            }
            const auto& best_pv = s_before.lines[0].uci_moves;
            std::string best_uci = best_pv.empty() ? s_before.bestmove_uci : best_pv[0];
            std::string best_san = s_before.lines[0].san_moves.empty() ? best_uci : s_before.lines[0].san_moves[0];

            MoveClass mc = classify_move(before, *mv, in_book, best_e, second_e, after_e, best_uci);
            std::string reason = explain_move_reason(before, *mv, mc, best_e, after_e, best_uci, best_san, best_pv);
            CommentarySet cm = generate_move_commentary(before, *mv, ply, mc, in_book, best_e, after_e, best_uci, best_san, best_pv, reason);

            JsonObject res{
                {"ok", true},
                {"uci", uci},
                {"class", class_to_label(mc)},
                {"symbol", class_to_symbol(mc)},
                {"eval_display", after_e.display()},
                {"win_pct", eval_to_white_win_pct(after_e)},
                {"best_uci", best_uci},
                {"best_san", best_san},
                {"in_book", in_book}
            };
            if (!reason.empty()) res["reason"] = reason;
            res["mood"] = cm.mood;
            if (!cm.coach.empty()) res["quip_coach"] = cm.coach;
            if (!cm.roast.empty()) res["quip_roast"] = cm.roast;
            send_json(sock_val, 200, JsonValue(std::move(res)));
        } catch (...) {
            send_json(sock_val, 200, JsonObject{{"ok", false}});
        }
        return;
    }

    if (method == "POST" && path == "/api/pgn/analyze") {
        try {
            JsonValue j = parse_json(body);
            std::string start_fen = j["start_fen"].as_string(START_FEN);
            std::string game_url = j["game_url"].as_string();
            int movetime_ms = std::clamp(j["movetime_ms"].as_int(140), 50, 2000);
            std::vector<std::string> uci_list;
            for (const auto& u : j["moves"].as_array()) uci_list.push_back(u.as_string());

            if (match_analyzing_.exchange(true)) {
                send_json(sock_val, 409, JsonObject{{"ok", false}, {"error", "Match analysis already running."}});
                return;
            }

            EngineSpec chosen_spec;
            {
                std::lock_guard lk(eng_mu_);
                for (const auto& [id, proc] : active_procs_) {
                    chosen_spec = proc->spec();
                    if (chosen_spec.kind == "stockfish") break;
                }
            }
            if (chosen_spec.exe_path.empty()) {
                match_analyzing_.store(false);
                send_json(sock_val, 400, JsonObject{{"ok", false}, {"error", "Activate an engine first to run Match Analysis."}});
                return;
            }

            std::thread([this, start_fen, game_url, uci_list, movetime_ms, chosen_spec]() {
                UciProcess worker;
                if (!worker.start(chosen_spec, nullptr)) {
                    broadcast_json(JsonObject{{"type", "match_error"}, {"error", "Failed to start analysis worker."}});
                    match_analyzing_.store(false);
                    return;
                }

                auto should_cont = [this]() { return running_.load(); };
                auto on_ply = [this](int done, int total) {
                    broadcast_json(JsonObject{
                        {"type", "match_progress"},
                        {"done", done},
                        {"total", total}
                    });
                };
                FullGameEvalResult res = evaluate_full_game(worker, book_, start_fen, uci_list, movetime_ms, should_cont, on_ply);
                worker.stop_process();

                if (!game_url.empty()) {
                    my_games_.save_analysis(game_url, res.white_acc, res.black_acc, res.mistakes);
                }

                JsonObject done;
                done["type"] = "match_done";
                done["game_url"] = game_url;
                done["white_accuracy"] = res.white_acc;
                done["black_accuracy"] = res.black_acc;
                done["annotations"] = JsonValue(std::move(res.annotations));
                broadcast_json(JsonValue(std::move(done)));
                match_analyzing_.store(false);
            }).detach();

            send_json(sock_val, 200, JsonObject{{"ok", true}});
        } catch (...) {
            match_analyzing_.store(false);
            send_json(sock_val, 400, JsonObject{{"ok", false}, {"error", "Invalid request"}});
        }
        return;
    }

    // Static web assets
    if (method == "GET") {
        if (path == "/favicon.ico") {
            if (!asset_root_.empty()) {
                fs::path ico_path = fs::path(asset_root_) / "src" / "app.ico";
                std::error_code ec;
                if (fs::exists(ico_path, ec)) {
                    std::ifstream in(ico_path, std::ios::binary);
                    std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                    send_http(sock_val, 200, "image/x-icon", content);
                    return;
                }
            }
            std::string_view emb_ico = get_embedded_web_file("/favicon.ico");
            if (!emb_ico.empty()) {
                send_http(sock_val, 200, "image/x-icon", std::string(emb_ico));
                return;
            }
            send_http(sock_val, 404, "text/plain", "Not Found");
            return;
        }
        std::string rel = (path == "/") ? "/index.html" : path;
        if (rel.find("..") != std::string::npos) {
            send_http(sock_val, 404, "text/plain", "Not Found");
            return;
        }
        if (!asset_root_.empty()) {
            fs::path file_path = fs::path(asset_root_) / "web" / rel.substr(1);
            std::error_code ec;
            if (fs::exists(file_path, ec) && fs::is_regular_file(file_path, ec)) {
                std::ifstream in(file_path, std::ios::binary);
                std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                if (rel == "/index.html") content = apply_index_html_injection(std::move(content));
                send_http(sock_val, 200, mime_type_for(file_path), content);
                return;
            }
        }
        std::string_view emb = get_embedded_web_file(rel);
        if (!emb.empty()) {
            std::string content(emb);
            if (rel == "/index.html") content = apply_index_html_injection(std::move(content));
            send_http(sock_val, 200, mime_type_for(fs::path(rel)), content);
            return;
        }
        send_http(sock_val, 404, "text/plain", "Not Found");
        return;
    }

    send_http(sock_val, 404, "text/plain", "Not Found");
}

}  // namespace cs
