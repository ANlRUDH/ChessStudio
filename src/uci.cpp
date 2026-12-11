#include "uci.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <sstream>

namespace fs = std::filesystem;

namespace cs {

namespace {

long long now_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

std::wstring to_wide(const std::string& s) {
    if (s.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), w.data(), len);
    return w;
}

bool spawn_pipe_process(const std::string& exe_path,
                        void*& out_proc,
                        void*& out_thread,
                        void*& out_in_write,
                        void*& out_out_read) {
    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    HANDLE child_in_r = nullptr, child_in_w = nullptr;
    HANDLE child_out_r = nullptr, child_out_w = nullptr;

    if (!CreatePipe(&child_in_r, &child_in_w, &sa, 0)) return false;
    if (!SetHandleInformation(child_in_w, HANDLE_FLAG_INHERIT, 0)) {
        CloseHandle(child_in_r);
        CloseHandle(child_in_w);
        return false;
    }

    if (!CreatePipe(&child_out_r, &child_out_w, &sa, 0)) {
        CloseHandle(child_in_r);
        CloseHandle(child_in_w);
        return false;
    }
    if (!SetHandleInformation(child_out_r, HANDLE_FLAG_INHERIT, 0)) {
        CloseHandle(child_in_r);
        CloseHandle(child_in_w);
        CloseHandle(child_out_r);
        CloseHandle(child_out_w);
        return false;
    }

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdInput = child_in_r;
    si.hStdOutput = child_out_w;
    si.hStdError = child_out_w;

    PROCESS_INFORMATION pi{};
    std::wstring cmd = L"\"" + to_wide(exe_path) + L"\"";
    std::wstring cwd = to_wide(fs::path(exe_path).parent_path().string());

    BOOL ok = CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, TRUE,
                             CREATE_NO_WINDOW, nullptr,
                             cwd.empty() ? nullptr : cwd.c_str(), &si, &pi);

    CloseHandle(child_in_r);
    CloseHandle(child_out_w);

    if (!ok) {
        CloseHandle(child_in_w);
        CloseHandle(child_out_r);
        return false;
    }

    out_proc = pi.hProcess;
    out_thread = pi.hThread;
    out_in_write = child_in_w;
    out_out_read = child_out_r;
    return true;
}

std::string to_lower_str(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

}  // namespace

EngineSpec probe_uci_engine(const std::string& exe_path, const std::string& weights_path) {
    EngineSpec spec;
    spec.exe_path = exe_path;
    spec.weights_path = weights_path;

    void *proc = nullptr, *thr = nullptr, *in_w = nullptr, *out_r = nullptr;
    if (!spawn_pipe_process(exe_path, proc, thr, in_w, out_r)) {
        return spec;
    }

    auto write_cmd = [&](const std::string& line) {
        std::string msg = line + "\n";
        DWORD written = 0;
        WriteFile(static_cast<HANDLE>(in_w), msg.data(), static_cast<DWORD>(msg.size()), &written, nullptr);
    };

    write_cmd("uci");

    std::string buf;
    char tmp[2048];
    DWORD avail = 0;
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(4);
    bool got_uciok = false;

    while (std::chrono::steady_clock::now() < deadline && !got_uciok) {
        if (PeekNamedPipe(static_cast<HANDLE>(out_r), nullptr, 0, nullptr, &avail, nullptr) && avail > 0) {
            DWORD rd = 0;
            if (ReadFile(static_cast<HANDLE>(out_r), tmp, std::min<DWORD>(avail, sizeof(tmp)), &rd, nullptr) && rd > 0) {
                buf.append(tmp, rd);
                size_t pos = 0;
                while ((pos = buf.find('\n')) != std::string::npos) {
                    std::string line = buf.substr(0, pos);
                    buf.erase(0, pos + 1);
                    if (!line.empty() && line.back() == '\r') line.pop_back();

                    if (line.rfind("id name ", 0) == 0) {
                        spec.name = line.substr(8);
                    } else if (line.rfind("id author ", 0) == 0) {
                        spec.author = line.substr(10);
                    } else if (line.rfind("option name ", 0) == 0) {
                        std::string low = to_lower_str(line);
                        if (low.find("multipv") != std::string::npos) spec.supports_multipv = true;
                        if (low.find("uci_elo") != std::string::npos) spec.supports_elo = true;
                        if (low.find("skill level") != std::string::npos) spec.supports_skill = true;
                    } else if (line == "uciok") {
                        got_uciok = true;
                        break;
                    }
                }
            }
        } else {
            Sleep(15);
        }
    }

    write_cmd("quit");
    WaitForSingleObject(static_cast<HANDLE>(proc), 500);
    TerminateProcess(static_cast<HANDLE>(proc), 0);
    CloseHandle(static_cast<HANDLE>(in_w));
    CloseHandle(static_cast<HANDLE>(out_r));
    CloseHandle(static_cast<HANDLE>(thr));
    CloseHandle(static_cast<HANDLE>(proc));

    if (spec.name.empty()) {
        spec.name = fs::path(exe_path).stem().string();
    }
    std::string lname = to_lower_str(spec.name);
    if (lname.find("stockfish") != std::string::npos) spec.kind = "stockfish";
    else if (lname.find("obsidian") != std::string::npos) spec.kind = "obsidian";
    else if (lname.find("berserk") != std::string::npos) spec.kind = "berserk";
    else if (lname.find("caissa") != std::string::npos) spec.kind = "caissa";
    else if (lname.find("lc0") != std::string::npos || lname.find("leela") != std::string::npos) spec.kind = "lc0";
    else spec.kind = "custom";

    if (!weights_path.empty()) {
        std::string wstem = fs::path(weights_path).stem().string();
        if (wstem.ends_with(".pb")) wstem.resize(wstem.size() - 3);
        if (to_lower_str(wstem).find("maia") != std::string::npos) {
            spec.name = "Lc0 (" + wstem + ")";
            spec.kind = "maia";
        }
    }
    return spec;
}

UciProcess::~UciProcess() {
    stop_process();
}

bool UciProcess::start(const EngineSpec& spec, SnapshotCallback on_update) {
    stop_process();
    spec_ = spec;
    callback_ = std::move(on_update);

    if (!spawn_pipe_process(spec.exe_path, proc_handle_, thread_handle_, pipe_in_write_, pipe_out_read_)) {
        return false;
    }

    {
        std::lock_guard lk(state_mu_);
        uciok_seen_ = false;
        readyok_seen_ = false;
        bestmove_seen_ = false;
        pv_map_.clear();
    }

    running_ = true;
    reader_thread_ = std::thread(&UciProcess::reader_loop, this);

    write_line("uci");
    {
        std::unique_lock lk(state_mu_);
        if (!cv_.wait_for(lk, std::chrono::seconds(5), [&] { return uciok_seen_ || !running_; })) {
            lk.unlock();
            stop_process();
            return false;
        }
    }

    if (!spec_.weights_path.empty()) {
        set_option("WeightsFile", spec_.weights_path);
    }
    write_line("isready");
    {
        std::unique_lock lk(state_mu_);
        cv_.wait_for(lk, std::chrono::seconds(5), [&] { return readyok_seen_ || !running_; });
    }
    return running_.load();
}

void UciProcess::stop_process() {
    if (!running_.exchange(false)) {
        if (reader_thread_.joinable()) reader_thread_.join();
        return;
    }

    write_line("stop");
    write_line("quit");
    if (proc_handle_) {
        WaitForSingleObject(static_cast<HANDLE>(proc_handle_), 400);
        TerminateProcess(static_cast<HANDLE>(proc_handle_), 0);
    }
    if (pipe_in_write_) { CloseHandle(static_cast<HANDLE>(pipe_in_write_)); pipe_in_write_ = nullptr; }
    if (pipe_out_read_) { CloseHandle(static_cast<HANDLE>(pipe_out_read_)); pipe_out_read_ = nullptr; }
    if (reader_thread_.joinable()) reader_thread_.join();
    if (thread_handle_) { CloseHandle(static_cast<HANDLE>(thread_handle_)); thread_handle_ = nullptr; }
    if (proc_handle_) { CloseHandle(static_cast<HANDLE>(proc_handle_)); proc_handle_ = nullptr; }
    cv_.notify_all();
}

bool UciProcess::write_line(const std::string& cmd) {
    std::lock_guard lk(io_mu_);
    if (!pipe_in_write_) return false;
    std::string msg = cmd + "\n";
    DWORD written = 0;
    return WriteFile(static_cast<HANDLE>(pipe_in_write_), msg.data(), static_cast<DWORD>(msg.size()), &written, nullptr) != 0;
}

void UciProcess::set_option(const std::string& name, const std::string& value) {
    write_line("setoption name " + name + " value " + value);
}

uint64_t UciProcess::analyze_position(const std::string& fen, int multipv, int threads, int hash_mb, int movetime_ms, int depth_limit) {
    if (!running_) return 0;

    stop_search();

    uint64_t sid = 0;
    {
        std::lock_guard lk(state_mu_);
        sid = ++current_search_id_;
        current_fen_ = fen;
        Board b;
        b.from_fen(fen);
        current_stm_ = b.side_to_move();
        requested_multipv_ = std::clamp(multipv, 1, 10);
        pv_map_.clear();
        last_bestmove_.clear();
        bestmove_seen_ = false;
        readyok_seen_ = false;
        last_emit_ms_ = 0;
    }

    if (spec_.supports_elo) set_option("UCI_LimitStrength", "false");
    if (spec_.supports_skill) set_option("Skill Level", "20");
    if (spec_.supports_multipv) set_option("MultiPV", std::to_string(std::clamp(multipv, 1, 10)));
    set_option("Threads", std::to_string(std::clamp(threads, 1, 64)));
    set_option("Hash", std::to_string(std::clamp(hash_mb, 16, 4096)));

    write_line("isready");
    {
        std::unique_lock lk(state_mu_);
        cv_.wait_for(lk, std::chrono::seconds(2), [&] { return readyok_seen_ || !running_; });
    }

    write_line("position fen " + fen);
    if (depth_limit > 0) {
        write_line("go depth " + std::to_string(std::clamp(depth_limit, 1, 60)));
    } else if (movetime_ms > 0) {
        write_line("go movetime " + std::to_string(movetime_ms));
    } else {
        write_line("go infinite");
    }
    return sid;
}

void UciProcess::stop_search() {
    if (!running_) return;
    write_line("stop");
    write_line("isready");
    std::unique_lock lk(state_mu_);
    readyok_seen_ = false;
    cv_.wait_for(lk, std::chrono::milliseconds(600), [&] { return readyok_seen_ || !running_; });
}

EngineAnalysisSnapshot UciProcess::evaluate_blocking(const std::string& fen,
                                                   int multipv,
                                                   int movetime_ms,
                                                   int elo_limit,
                                                   int skill_level) {
    EngineAnalysisSnapshot snap;
    if (!running_) return snap;

    stop_search();

    {
        std::lock_guard lk(state_mu_);
        ++current_search_id_;
        current_fen_ = fen;
        Board b;
        b.from_fen(fen);
        current_stm_ = b.side_to_move();
        requested_multipv_ = std::clamp(multipv, 1, 10);
        pv_map_.clear();
        last_bestmove_.clear();
        bestmove_seen_ = false;
        readyok_seen_ = false;
    }

    if (elo_limit > 0 && spec_.supports_elo) {
        set_option("UCI_LimitStrength", "true");
        set_option("UCI_Elo", std::to_string(std::clamp(elo_limit, spec_.min_elo, spec_.max_elo)));
    } else {
        if (spec_.supports_elo) set_option("UCI_LimitStrength", "false");
        if (spec_.supports_skill) set_option("Skill Level", std::to_string(std::clamp(skill_level, 0, 20)));
    }

    if (spec_.supports_multipv) set_option("MultiPV", std::to_string(requested_multipv_));
    write_line("isready");
    {
        std::unique_lock lk(state_mu_);
        cv_.wait_for(lk, std::chrono::seconds(2), [&] { return readyok_seen_ || !running_; });
    }

    write_line("position fen " + fen);
    write_line("go movetime " + std::to_string(std::max(50, movetime_ms)));

    {
        std::unique_lock lk(state_mu_);
        cv_.wait_for(lk, std::chrono::milliseconds(movetime_ms + 3000), [&] {
            return bestmove_seen_ || !running_;
        });
        snap.engine_id = spec_.id;
        snap.engine_name = spec_.name;
        snap.fen = current_fen_;
        snap.search_id = current_search_id_;
        snap.bestmove_uci = last_bestmove_;
        snap.finished = bestmove_seen_;
        for (const auto& [idx, line] : pv_map_) {
            if (idx <= requested_multipv_) {
                snap.lines.push_back(line);
                snap.depth = std::max(snap.depth, line.depth);
                snap.nodes = std::max(snap.nodes, line.nodes);
                snap.nps = std::max(snap.nps, line.nps);
            }
        }
    }
    return snap;
}

void UciProcess::reader_loop() {
    std::string buf;
    char tmp[4096];
    while (running_) {
        DWORD avail = 0;
        if (pipe_out_read_ && PeekNamedPipe(static_cast<HANDLE>(pipe_out_read_), nullptr, 0, nullptr, &avail, nullptr) && avail > 0) {
            DWORD rd = 0;
            if (ReadFile(static_cast<HANDLE>(pipe_out_read_), tmp, std::min<DWORD>(avail, sizeof(tmp)), &rd, nullptr) && rd > 0) {
                buf.append(tmp, rd);
                size_t pos = 0;
                while ((pos = buf.find('\n')) != std::string::npos) {
                    std::string line = buf.substr(0, pos);
                    buf.erase(0, pos + 1);
                    if (!line.empty() && line.back() == '\r') line.pop_back();
                    if (!line.empty()) handle_line(line);
                }
            }
        } else {
            Sleep(5);
        }
    }
}

void UciProcess::handle_line(const std::string& line) {
    if (line == "uciok") {
        std::lock_guard lk(state_mu_);
        uciok_seen_ = true;
        cv_.notify_all();
        return;
    }
    if (line == "readyok") {
        std::lock_guard lk(state_mu_);
        readyok_seen_ = true;
        cv_.notify_all();
        return;
    }
    if (line.rfind("bestmove ", 0) == 0) {
        std::istringstream iss(line.substr(9));
        std::string bm;
        iss >> bm;
        {
            std::lock_guard lk(state_mu_);
            last_bestmove_ = bm;
            bestmove_seen_ = true;
            cv_.notify_all();
        }
        emit_snapshot(true);
        return;
    }
    if (line.rfind("info ", 0) != 0) return;

    std::istringstream iss(line);
    std::string tok;
    iss >> tok;  // "info"

    int depth = 0;
    int multipv = 1;
    uint64_t nodes = 0;
    uint64_t nps = 0;
    bool has_score = false;
    bool is_mate = false;
    int score_val = 0;
    bool is_bound = false;
    std::vector<std::string> uci_moves;

    while (iss >> tok) {
        if (tok == "depth") {
            iss >> depth;
        } else if (tok == "multipv") {
            iss >> multipv;
        } else if (tok == "nodes") {
            iss >> nodes;
        } else if (tok == "nps") {
            iss >> nps;
        } else if (tok == "score") {
            std::string kind;
            int val = 0;
            iss >> kind >> val;
            has_score = true;
            is_mate = (kind == "mate");
            score_val = val;
            // Peek for lowerbound/upperbound
            auto pos = iss.tellg();
            std::string maybe_bound;
            if (iss >> maybe_bound) {
                if (maybe_bound == "lowerbound" || maybe_bound == "upperbound") {
                    is_bound = true;
                } else {
                    iss.clear();
                    iss.seekg(pos);
                }
            }
        } else if (tok == "pv") {
            std::string mv;
            while (iss >> mv) uci_moves.push_back(mv);
            break;
        }
    }

    if (!has_score || uci_moves.empty() || is_bound) return;

    {
        std::lock_guard lk(state_mu_);
        PvLine pv;
        pv.multipv = multipv;
        pv.depth = depth;
        pv.nodes = nodes;
        pv.nps = nps;
        int sign = (current_stm_ == WHITE) ? 1 : -1;
        pv.score = EvalScore{is_mate, score_val * sign};
        pv.uci_moves = std::move(uci_moves);

        Board b;
        if (b.from_fen(current_fen_)) {
            size_t cap = std::min<size_t>(pv.uci_moves.size(), 12);
            for (size_t i = 0; i < cap; ++i) {
                auto m = b.parse_uci(pv.uci_moves[i]);
                if (!m) break;
                pv.san_moves.push_back(b.move_to_san(*m));
                b.make_move(*m);
            }
        }

        pv_map_[multipv] = std::move(pv);
    }

    emit_snapshot(false);
}

void UciProcess::emit_snapshot(bool force) {
    if (!callback_) return;
    EngineAnalysisSnapshot snap;
    {
        std::lock_guard lk(state_mu_);
        long long now = now_ms();
        if (!force && (now - last_emit_ms_ < 75)) return;
        last_emit_ms_ = now;

        snap.engine_id = spec_.id;
        snap.engine_name = spec_.name;
        snap.fen = current_fen_;
        snap.search_id = current_search_id_;
        snap.bestmove_uci = last_bestmove_;
        snap.finished = bestmove_seen_;
        for (const auto& [idx, line] : pv_map_) {
            if (idx <= requested_multipv_) {
                snap.lines.push_back(line);
                snap.depth = std::max(snap.depth, line.depth);
                snap.nodes = std::max(snap.nodes, line.nodes);
                snap.nps = std::max(snap.nps, line.nps);
            }
        }
    }
    if (!snap.lines.empty() || snap.finished) {
        callback_(snap);
    }
}

}  // namespace cs
