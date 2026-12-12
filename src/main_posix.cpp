// Headless entry point for POSIX desktops (Linux/macOS).
//
// Same startup sequence as main.cpp (Windows) without the WebView2 window: it
// prints the local URL, which can be opened in any browser. The Android app
// uses android/app/src/main/cpp/android_main.cpp instead.
//
//   ./chess_studio_headless [--port=19480] [--root=/path/to/repo] [--mobile-overlay] [--no-default-engine] [--token=secret]
//
// --mobile-overlay serves index.html with the Android stylesheet/script overlay
// (copy android/app/src/main/web-overlay/* into <root>/web first) so the phone
// layout can be checked in a desktop browser.

#include "chess.hpp"
#include "downloader.hpp"
#include "openings.hpp"
#include "platform.hpp"
#include "server.hpp"

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;

namespace {

std::atomic<bool> g_keep_running{true};

void on_signal(int) { g_keep_running = false; }

std::string find_asset_root(const char* argv0, const std::string& override_root) {
    std::vector<fs::path> candidates;
    if (!override_root.empty()) candidates.push_back(override_root);
    std::error_code ec;
    fs::path self = fs::read_symlink("/proc/self/exe", ec);
    if (!ec) {
        candidates.push_back(self.parent_path());
        candidates.push_back(self.parent_path().parent_path());
    }
    if (argv0) {
        fs::path exe_dir = fs::absolute(fs::path(argv0), ec).parent_path();
        if (!ec) {
            candidates.push_back(exe_dir);
            candidates.push_back(exe_dir.parent_path());
        }
    }
    candidates.push_back(fs::current_path());
    for (const auto& c : candidates) {
        if (fs::exists(c / "web" / "index.html", ec) && fs::exists(c / "data" / "openings", ec)) {
            return c.string();
        }
    }
    return "";
}

std::string resolve_user_root(const std::string& asset_root) {
    if (!asset_root.empty()) return asset_root;
    fs::path base;
    if (const char* home = std::getenv("HOME"); home && *home) {
        base = fs::path(home) / ".local" / "share" / "ChessStudio";
    } else {
        base = fs::current_path() / "ChessStudioData";
    }
    std::error_code ec;
    fs::create_directories(base, ec);
    return base.string();
}

}  // namespace

int main(int argc, char** argv) {
    uint16_t preferred_port = 19480;
    std::string root_override;
    bool mobile_overlay = false;
    bool default_engine = true;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg.rfind("--port=", 0) == 0) preferred_port = static_cast<uint16_t>(std::stoi(arg.substr(7)));
        else if (arg.rfind("--root=", 0) == 0) root_override = arg.substr(7);
        else if (arg == "--mobile-overlay") mobile_overlay = true;
        else if (arg == "--no-default-engine") default_engine = false;
        else if (arg.rfind("--token=", 0) == 0) cs::platform_config().access_token = arg.substr(8);
    }

    std::signal(SIGINT, on_signal);
    std::signal(SIGTERM, on_signal);
    std::signal(SIGPIPE, SIG_IGN);  // engines/clients closing pipes must not kill the server

    cs::init_chess_tables();

    std::string asset_root = find_asset_root(argc > 0 ? argv[0] : nullptr, root_override);
    std::string user_root = resolve_user_root(asset_root);

    if (mobile_overlay) {
        cs::platform_config().html_head_inject = "<link rel=\"stylesheet\" href=\"/android.css\">";
        cs::platform_config().html_after_board_js = "<script src=\"/android.js\"></script>";
    }

    cs::OpeningBook book;
    if (!asset_root.empty()) {
        book.load_directory((fs::path(asset_root) / "data" / "openings").string());
    }
    if (book.count() == 0) {
        book.load_embedded();
    }

    cs::EngineRegistry registry((fs::path(user_root) / "engines").string());
    bool first_run_engines = !registry.has_registry_file();
    registry.load();

    cs::MyGamesStore my_games((fs::path(user_root) / "data").string());
    my_games.load();

    cs::StudioServer server(asset_root, user_root, book, registry, my_games);
    uint16_t port = 0;
    if (!server.start(preferred_port, port)) {
        std::cerr << "Failed to bind local server socket.\n";
        return 1;
    }

    if (first_run_engines && default_engine) {
        // Lc0 publishes no desktop-Linux build, so the POSIX desktop default is Stockfish.
        server.install_default_engine("stockfish-latest");
    }

    std::cout << "Chess Studio running at http://127.0.0.1:" << port << " (" << book.count() << " openings loaded)\n";
    std::cout.flush();

    while (g_keep_running.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
    server.stop();
    return 0;
}
