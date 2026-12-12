#pragma once

#include "analysis.hpp"
#include "chess.hpp"
#include "downloader.hpp"
#include "openings.hpp"
#include "uci.hpp"

#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace cs {

class StudioServer {
public:
    StudioServer(std::string asset_root, std::string user_root, OpeningBook& book, EngineRegistry& registry, MyGamesStore& my_games);
    ~StudioServer();

    bool start(uint16_t preferred_port, uint16_t& out_port);
    void stop();
    void broadcast_json(const JsonValue& msg);
    void install_default_engine(const std::string& preset_id);
    bool should_auto_exit() const;

private:
    std::string asset_root_;
    std::string user_root_;
    OpeningBook& book_;
    EngineRegistry& registry_;
    MyGamesStore& my_games_;

    uintptr_t listen_sock_ = ~uintptr_t(0);
    std::atomic<bool> running_{false};
    std::atomic<bool> match_analyzing_{false};
    std::atomic<bool> batch_analyzing_{false};
    std::atomic<bool> batch_stop_{false};
    std::atomic<bool> had_ws_client_{false};
    std::atomic<long long> last_ws_empty_ms_{0};

    mutable std::mutex ws_mu_;
    std::vector<uintptr_t> ws_clients_;

    std::mutex eng_mu_;
    std::map<std::string, std::unique_ptr<UciProcess>> active_procs_;

    void sync_active_engines();
    void revive_dead_engines_locked();  // caller holds eng_mu_
    void accept_loop();
    void handle_client(uintptr_t sock);
    void handle_http(uintptr_t sock,
                     const std::string& method,
                     const std::string& target,
                     const std::map<std::string, std::string>& headers,
                     const std::string& body);
    void handle_ws(uintptr_t sock, const std::map<std::string, std::string>& headers);

    void send_http(uintptr_t sock, int status, const std::string& content_type, const std::string& body);
    void send_json(uintptr_t sock, int status, const JsonValue& val);
    void send_ws_frame(uintptr_t sock, const std::string& text);
};

}  // namespace cs
