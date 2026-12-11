#pragma once

#include "json.hpp"
#include "uci.hpp"

#include <atomic>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>

namespace cs {

struct DownloadStatus {
    bool active = false;
    std::string target;
    std::string message;
    int progress = 0;
    bool ok = false;
};

class EngineRegistry {
public:
    explicit EngineRegistry(std::string base_dir);

    const std::string& engines_dir() const { return base_dir_; }
    bool has_registry_file() const;
    void load();
    void save();

    std::vector<EngineSpec> list() const;
    bool set_active(const std::string& id, bool active);
    bool remove_engine(const std::string& id, bool delete_files = true);
    EngineSpec add_or_update(EngineSpec spec);

    bool register_local_file(const std::string& file_path, std::string& out_error, EngineSpec& out_spec);
    bool save_uploaded_bytes(const std::string& filename, const std::string& bytes, std::string& out_error, EngineSpec& out_spec);

    void start_download(const std::string& preset_id, std::function<void(const DownloadStatus&)> on_progress);
    DownloadStatus download_status() const;

private:
    std::string base_dir_;
    std::string registry_path_;
    mutable std::mutex mu_;
    std::vector<EngineSpec> engines_;
    DownloadStatus dl_status_;
    std::atomic<bool> downloading_{false};

    std::string find_lc0_exe_locked() const;
    std::string make_id(const std::string& seed) const;
};

JsonValue fetch_chesscom_recent_games(const std::string& username, std::string& out_error);

struct MyGamesSyncStatus {
    bool active = false;
    int added = 0;
    int total = 0;
    std::string message;
    bool ok = false;
};

class MyGamesStore {
public:
    explicit MyGamesStore(std::string data_dir);

    void load();
    JsonValue state_json() const;
    std::pair<std::string, JsonArray> games_snapshot() const;
    void clear();
    bool delete_game(const std::string& url);
    int prune_before(double min_end_time);
    bool save_analysis(const std::string& url, double white_acc, double black_acc, const JsonArray& mistakes = {});

    void start_sync(const std::string& username,
                    std::function<void(const MyGamesSyncStatus&)> on_progress,
                    std::function<void()> on_flags_updated = nullptr);
    MyGamesSyncStatus sync_status() const;

private:
    std::string data_dir_;
    std::string db_path_;
    std::string country_cache_path_;
    mutable std::mutex mu_;

    std::string username_;
    JsonArray games_;
    std::set<std::string> synced_archives_;
    std::map<std::string, std::string> country_cache_;
    std::atomic<bool> syncing_{false};
    std::atomic<bool> enriching_flags_{false};
    std::atomic<uint64_t> clear_epoch_{0};
    MyGamesSyncStatus status_;

    void save_locked();
    void start_flag_enrichment(std::function<void()> on_flags_updated);
    std::string cached_country_locked(const std::string& uname) const;
};

}  // namespace cs
