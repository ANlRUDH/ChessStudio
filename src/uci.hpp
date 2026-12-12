#pragma once

#include "analysis.hpp"
#include "chess.hpp"

#include <atomic>
#include <condition_variable>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace cs {

struct EngineSpec {
    std::string id;
    std::string name;
    std::string author;
    std::string exe_path;
    std::string weights_path;
    std::string kind;  // "stockfish", "lc0", "custom"
    bool active = false;
    bool supports_multipv = true;
    bool supports_elo = false;
    bool supports_skill = false;
    int min_elo = 1320;
    int max_elo = 3190;
};

struct EngineAnalysisSnapshot {
    std::string engine_id;
    std::string engine_name;
    std::string fen = START_FEN;
    uint64_t search_id = 0;
    int depth = 0;
    uint64_t nodes = 0;
    uint64_t nps = 0;
    std::vector<PvLine> lines;
    std::string bestmove_uci;
    bool finished = false;
};

EngineSpec probe_uci_engine(const std::string& exe_path, const std::string& weights_path = "");

class UciProcess {
public:
    using SnapshotCallback = std::function<void(const EngineAnalysisSnapshot&)>;

    UciProcess() = default;
    ~UciProcess();

    UciProcess(const UciProcess&) = delete;
    UciProcess& operator=(const UciProcess&) = delete;

    bool start(const EngineSpec& spec, SnapshotCallback on_update);
    void stop_process();
    bool is_running() const { return running_.load(); }
    // False once the engine process has exited on its own (detected on POSIX/Android,
    // where the system may kill background child processes). Same as is_running() on Windows.
    bool alive() const { return running_.load() && !exited_.load(); }
    const EngineSpec& spec() const { return spec_; }

    void set_option(const std::string& name, const std::string& value);
    uint64_t analyze_position(const std::string& fen, int multipv, int threads, int hash_mb, int movetime_ms, int depth_limit = 0);
    void stop_search();

    // Blocking evaluation for full-game analysis or AI opponent move
    EngineAnalysisSnapshot evaluate_blocking(const std::string& fen,
                                             int multipv,
                                             int movetime_ms,
                                             int elo_limit = 0,
                                             int skill_level = 20);

private:
    EngineSpec spec_;
    SnapshotCallback callback_;

    void* proc_handle_ = nullptr;
    void* thread_handle_ = nullptr;
    void* pipe_in_write_ = nullptr;
    void* pipe_out_read_ = nullptr;
#ifndef _WIN32
    // POSIX (Android / Linux): child pid and pipe descriptors.
    int child_pid_ = -1;
    int in_fd_ = -1;   // engine stdin (we write)
    int out_fd_ = -1;  // engine stdout+stderr (we read)
#endif

    std::atomic<bool> running_{false};
    std::atomic<bool> exited_{false};
    std::thread reader_thread_;
    std::mutex io_mu_;
    std::mutex state_mu_;
    std::condition_variable cv_;

    uint64_t current_search_id_ = 0;
    std::string current_fen_ = START_FEN;
    Color current_stm_ = WHITE;
    int requested_multipv_ = 2;
    std::map<int, PvLine> pv_map_;
    std::string last_bestmove_;
    bool uciok_seen_ = false;
    bool readyok_seen_ = false;
    bool bestmove_seen_ = false;
    long long last_emit_ms_ = 0;

    bool write_line(const std::string& cmd);
    void reader_loop();
    void handle_line(const std::string& line);
    void emit_snapshot(bool force);
};

}  // namespace cs
