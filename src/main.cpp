#include "chess.hpp"
#include "downloader.hpp"
#include "openings.hpp"
#include "server.hpp"
#include "webview_host.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>

#include <atomic>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

std::atomic<bool> g_keep_running{true};

BOOL WINAPI console_handler(DWORD) {
    g_keep_running = false;
    return TRUE;
}

std::string find_asset_root(const char* argv0) {
    std::vector<fs::path> candidates;
    char mod_buf[MAX_PATH]{};
    DWORD n = GetModuleFileNameA(nullptr, mod_buf, MAX_PATH);
    if (n > 0 && n < MAX_PATH) {
        fs::path exe_dir = fs::path(std::string(mod_buf, n)).parent_path();
        candidates.push_back(exe_dir);
        candidates.push_back(exe_dir.parent_path());
    }
    if (argv0) {
        std::error_code ec;
        fs::path exe_dir = fs::absolute(fs::path(argv0), ec).parent_path();
        if (!ec) {
            candidates.push_back(exe_dir);
            candidates.push_back(exe_dir.parent_path());
        }
    }
    candidates.push_back(fs::current_path());

    std::error_code ec;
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
    char buf[4096]{};
    DWORD len = GetEnvironmentVariableA("LOCALAPPDATA", buf, sizeof(buf));
    if (len > 0 && len < sizeof(buf)) {
        base = fs::path(std::string(buf, len)) / "ChessStudio";
    } else {
        base = fs::current_path() / "ChessStudioData";
    }
    std::error_code ec;
    fs::create_directories(base, ec);
    return base.string();
}

void launch_app_window(const std::string& url) {
    const char* browsers[] = {
        "C:\\Program Files (x86)\\Microsoft\\Edge\\Application\\msedge.exe",
        "C:\\Program Files\\Microsoft\\Edge\\Application\\msedge.exe",
        "C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe",
    };

    for (const char* b : browsers) {
        if (fs::exists(b)) {
            std::string cmd = "\"" + std::string(b) + "\" --app=" + url + " --window-size=1420,900";
            STARTUPINFOA si{};
            si.cb = sizeof(si);
            PROCESS_INFORMATION pi{};
            if (CreateProcessA(nullptr, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
                CloseHandle(pi.hThread);
                CloseHandle(pi.hProcess);
                return;
            }
        }
    }
    ShellExecuteA(nullptr, "open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

}  // namespace

int main(int argc, char** argv) {
    bool headless = false;
    uint16_t preferred_port = 19480;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--headless") headless = true;
        else if (arg.rfind("--port=", 0) == 0) {
            preferred_port = static_cast<uint16_t>(std::stoi(arg.substr(7)));
        }
    }

    SetConsoleCtrlHandler(console_handler, TRUE);
    cs::init_chess_tables();

    std::string asset_root = find_asset_root(argc > 0 ? argv[0] : nullptr);
    std::string user_root = resolve_user_root(asset_root);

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

    if (first_run_engines) {
        server.install_default_engine("lc0-maia-1500");
    }

    std::string url = "http://127.0.0.1:" + std::to_string(port);
    std::cout << "Chess Studio running at " << url << " (" << book.count() << " openings loaded)\n";
    std::cout.flush();

    if (headless) {
        while (g_keep_running.load()) {
            Sleep(200);
        }
    } else {
        fs::path wv_data;
        char lad_buf[4096]{};
        DWORD lad_len = GetEnvironmentVariableA("LOCALAPPDATA", lad_buf, sizeof(lad_buf));
        if (lad_len > 0 && lad_len < sizeof(lad_buf)) {
            wv_data = fs::path(std::string(lad_buf, lad_len)) / "ChessStudio" / "webview2";
        } else {
            wv_data = fs::path(user_root) / "webview2";
        }

        if (!cs::run_webview2_window(url, "Chess Studio", wv_data.string())) {
            launch_app_window(url);
            while (g_keep_running.load()) {
                if (server.should_auto_exit()) break;
                Sleep(200);
            }
        }
    }

    server.stop();
    if (!headless) {
        ExitProcess(0);
    }
    return 0;
}
