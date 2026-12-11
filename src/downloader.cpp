#include "downloader.hpp"
#include "embedded.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <thread>
#include <unordered_set>

namespace fs = std::filesystem;

namespace cs {

namespace {

std::string sanitize_filename(const std::string& name) {
    std::string base = fs::path(name).filename().string();
    std::string clean;
    for (unsigned char c : base) {
        if (std::isalnum(c) || c == '.' || c == '-' || c == '_') {
            clean.push_back(static_cast<char>(c));
        } else if (c == ' ') {
            clean.push_back('_');
        }
    }
    if (clean.empty() || clean == "." || clean == "..") return "";
    return clean;
}

std::string to_lower_copy(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool run_cmd_capture(const std::string& cmd_line, std::string& output) {
    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    HANDLE out_r = nullptr, out_w = nullptr;
    if (!CreatePipe(&out_r, &out_w, &sa, 0)) return false;
    SetHandleInformation(out_r, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOA si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = out_w;
    si.hStdError = out_w;

    PROCESS_INFORMATION pi{};
    std::string mutable_cmd = cmd_line;
    BOOL ok = CreateProcessA(nullptr, mutable_cmd.data(), nullptr, nullptr, TRUE,
                             CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    CloseHandle(out_w);
    if (!ok) {
        CloseHandle(out_r);
        return false;
    }

    output.clear();
    char buf[4096];
    DWORD rd = 0;
    while (ReadFile(out_r, buf, sizeof(buf), &rd, nullptr) && rd > 0) {
        output.append(buf, rd);
    }
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD exit_code = 1;
    GetExitCodeProcess(pi.hProcess, &exit_code);
    CloseHandle(out_r);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return exit_code == 0;
}

bool curl_get_text(const std::string& url, std::string& out) {
    std::string cmd = "curl.exe -fsSL --retry 2 --connect-timeout 15 -H \"User-Agent: chess-studio\" \"" + url + "\"";
    return run_cmd_capture(cmd, out);
}

bool curl_download_with_progress(const std::string& url,
                                 const std::string& dest_path,
                                 uint64_t expected_bytes,
                                 const std::function<void(int pct, uint64_t done_bytes)>& on_prog) {
    std::error_code ec;
    std::string part_path = dest_path + ".part";
    fs::remove(part_path, ec);

    std::string cmd = "curl.exe -fsSL --retry 2 --connect-timeout 15 -H \"User-Agent: chess-studio\" \"" + url + "\" -o \"" + part_path + "\"";
    STARTUPINFOA si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;

    PROCESS_INFORMATION pi{};
    if (!CreateProcessA(nullptr, cmd.data(), nullptr, nullptr, FALSE,
                        CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        return false;
    }

    while (WaitForSingleObject(pi.hProcess, 150) == WAIT_TIMEOUT) {
        if (fs::exists(part_path, ec)) {
            uint64_t sz = fs::file_size(part_path, ec);
            if (!ec && sz > 0) {
                int pct = expected_bytes > 0
                    ? static_cast<int>(std::clamp<uint64_t>((sz * 98) / expected_bytes, 2, 98))
                    : 15;
                if (on_prog) on_prog(pct, sz);
            }
        }
    }

    DWORD exit_code = 1;
    GetExitCodeProcess(pi.hProcess, &exit_code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);

    if (exit_code != 0 || !fs::exists(part_path, ec)) {
        fs::remove(part_path, ec);
        return false;
    }

    fs::remove(dest_path, ec);
    fs::rename(part_path, dest_path, ec);
    if (ec) {
        fs::copy_file(part_path, dest_path, fs::copy_options::overwrite_existing, ec);
        fs::remove(part_path, ec);
        if (ec) return false;
    }
    return true;
}

bool extract_zip(const std::string& zip_path, const std::string& dest_dir) {
    std::error_code ec;
    fs::create_directories(dest_dir, ec);
    std::string dummy;
    std::string ps_cmd = "powershell.exe -NoProfile -NonInteractive -Command \"Expand-Archive -LiteralPath '" + zip_path + "' -DestinationPath '" + dest_dir + "' -Force\"";
    if (run_cmd_capture(ps_cmd, dummy)) return true;
    std::string tar_cmd = "tar.exe -xf \"" + zip_path + "\" -C \"" + dest_dir + "\"";
    return run_cmd_capture(tar_cmd, dummy);
}

std::string find_first_exe(const fs::path& dir, const std::string& prefer_substr) {
    std::error_code ec;
    std::string fallback;
    for (const auto& entry : fs::recursive_directory_iterator(dir, ec)) {
        if (!entry.is_regular_file()) continue;
        if (to_lower_copy(entry.path().extension().string()) == ".exe") {
            std::string s = entry.path().string();
            if (!prefer_substr.empty() && to_lower_copy(entry.path().filename().string()).find(prefer_substr) != std::string::npos) {
                return s;
            }
            if (fallback.empty()) fallback = s;
        }
    }
    return fallback;
}

}  // namespace

EngineRegistry::EngineRegistry(std::string base_dir)
    : base_dir_(std::move(base_dir)),
      registry_path_((fs::path(base_dir_) / "registry.json").string()) {
    std::error_code ec;
    fs::create_directories(base_dir_, ec);
}

bool EngineRegistry::has_registry_file() const {
    std::error_code ec;
    return fs::exists(registry_path_, ec);
}

std::string EngineRegistry::make_id(const std::string& seed) const {
    std::string slug;
    for (unsigned char c : seed) {
        if (std::isalnum(c)) slug.push_back(static_cast<char>(std::tolower(c)));
        else if (!slug.empty() && slug.back() != '-') slug.push_back('-');
    }
    while (!slug.empty() && slug.back() == '-') slug.pop_back();
    if (slug.empty()) slug = "engine";

    std::string candidate = slug;
    int n = 2;
    while (true) {
        bool exists = false;
        for (const auto& e : engines_) {
            if (e.id == candidate) { exists = true; break; }
        }
        if (!exists) return candidate;
        candidate = slug + "-" + std::to_string(n++);
    }
}

void EngineRegistry::load() {
    std::lock_guard lk(mu_);
    engines_.clear();

    std::ifstream in(registry_path_);
    if (in) {
        std::string raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        try {
            JsonValue j = parse_json(raw);
            for (const auto& item : j.as_array()) {
                EngineSpec s;
                s.id = item["id"].as_string();
                s.name = item["name"].as_string();
                s.author = item["author"].as_string();
                s.exe_path = item["exe_path"].as_string();
                s.weights_path = item["weights_path"].as_string();
                s.kind = item["kind"].as_string("custom");
                s.active = item["active"].as_bool(false);
                s.supports_multipv = item["supports_multipv"].as_bool(true);
                s.supports_elo = item["supports_elo"].as_bool(false);
                s.supports_skill = item["supports_skill"].as_bool(false);
                if (!s.exe_path.empty() && fs::exists(s.exe_path)) {
                    engines_.push_back(std::move(s));
                }
            }
        } catch (...) {
        }
    }
}

void EngineRegistry::save() {
    std::lock_guard lk(mu_);
    JsonArray arr;
    for (const auto& s : engines_) {
        JsonObject o;
        o["id"] = s.id;
        o["name"] = s.name;
        o["author"] = s.author;
        o["exe_path"] = s.exe_path;
        o["weights_path"] = s.weights_path;
        o["kind"] = s.kind;
        o["active"] = s.active;
        o["supports_multipv"] = s.supports_multipv;
        o["supports_elo"] = s.supports_elo;
        o["supports_skill"] = s.supports_skill;
        arr.emplace_back(std::move(o));
    }
    std::ofstream out(registry_path_);
    out << to_json(JsonValue(std::move(arr)));
}

std::vector<EngineSpec> EngineRegistry::list() const {
    std::lock_guard lk(mu_);
    return engines_;
}

bool EngineRegistry::set_active(const std::string& id, bool active) {
    {
        std::lock_guard lk(mu_);
        bool found = false;
        for (auto& e : engines_) {
            if (e.id == id) {
                e.active = active;
                found = true;
                break;
            }
        }
        if (!found) return false;
    }
    save();
    return true;
}

bool EngineRegistry::remove_engine(const std::string& id, bool delete_files) {
    EngineSpec removed;
    bool found = false;
    bool exe_still_used = false;
    bool weights_still_used = false;
    {
        std::lock_guard lk(mu_);
        for (const auto& e : engines_) {
            if (e.id == id) {
                removed = e;
                found = true;
                break;
            }
        }
        if (!found) return false;
        engines_.erase(std::remove_if(engines_.begin(), engines_.end(), [&](const EngineSpec& e) {
            return e.id == id;
        }), engines_.end());

        for (const auto& e : engines_) {
            if (!removed.exe_path.empty() && e.exe_path == removed.exe_path) exe_still_used = true;
            if (!removed.weights_path.empty() && e.weights_path == removed.weights_path) weights_still_used = true;
        }
    }
    save();

    if (delete_files) {
        std::error_code ec;
        auto remove_retry = [&](const fs::path& p) {
            if (!fs::exists(p, ec)) return;
            if (!fs::remove(p, ec)) {
                Sleep(120);
                fs::remove(p, ec);
            }
        };

        if (!weights_still_used && !removed.weights_path.empty()) {
            remove_retry(removed.weights_path);
        }
        if (!exe_still_used && !removed.exe_path.empty()) {
            fs::path exe_p = fs::weakly_canonical(removed.exe_path, ec);
            fs::path base_p = fs::weakly_canonical(base_dir_, ec);

            bool deleted_sub = false;
            std::string rel = fs::relative(exe_p, base_p, ec).string();
            if (!ec && !rel.empty() && rel.rfind("..", 0) != 0) {
                fs::path sub_rel = *fs::path(rel).begin();
                std::string sub_name = to_lower_copy(sub_rel.string());
                if (sub_name != "custom" && sub_name != "." && !sub_name.empty()) {
                    fs::path sub_dir = base_p / sub_rel;
                    bool dir_still_used = false;
                    {
                        std::lock_guard lk(mu_);
                        for (const auto& e : engines_) {
                            if (to_lower_copy(e.exe_path).find(to_lower_copy(sub_dir.string())) != std::string::npos ||
                                to_lower_copy(e.weights_path).find(to_lower_copy(sub_dir.string())) != std::string::npos) {
                                dir_still_used = true;
                                break;
                            }
                        }
                    }
                    if (!dir_still_used) {
                        if (!fs::remove_all(sub_dir, ec)) {
                            Sleep(120);
                            fs::remove_all(sub_dir, ec);
                        }
                        deleted_sub = true;
                    }
                }
            }
            if (!deleted_sub) {
                remove_retry(removed.exe_path);
            }
        }
    }
    return true;
}

EngineSpec EngineRegistry::add_or_update(EngineSpec spec) {
    {
        std::lock_guard lk(mu_);
        for (auto& e : engines_) {
            if (e.exe_path == spec.exe_path && e.weights_path == spec.weights_path) {
                e.name = spec.name;
                e.author = spec.author;
                e.kind = spec.kind;
                e.supports_multipv = spec.supports_multipv;
                e.supports_elo = spec.supports_elo;
                e.supports_skill = spec.supports_skill;
                if (spec.active) e.active = true;
                spec = e;
                goto done;
            }
        }
        if (spec.id.empty()) spec.id = make_id(spec.name);
        engines_.push_back(spec);
    }
done:
    save();
    return spec;
}

std::string EngineRegistry::find_lc0_exe_locked() const {
    for (const auto& e : engines_) {
        if (e.kind == "lc0" || to_lower_copy(e.exe_path).find("lc0") != std::string::npos) {
            if (fs::exists(e.exe_path)) return e.exe_path;
        }
    }
    fs::path def_lc0 = fs::path(base_dir_) / "lc0" / "lc0.exe";
    if (fs::exists(def_lc0)) return def_lc0.string();
    return "";
}

bool EngineRegistry::register_local_file(const std::string& file_path, std::string& out_error, EngineSpec& out_spec) {
    fs::path p(file_path);
    std::error_code ec;
    if (!fs::exists(p, ec) || !fs::is_regular_file(p, ec)) {
        out_error = "File does not exist.";
        return false;
    }

    std::string ext = to_lower_copy(p.extension().string());
    if (ext == ".gz" || ext == ".pb") {
        std::string lc0_exe;
        {
            std::lock_guard lk(mu_);
            lc0_exe = find_lc0_exe_locked();
        }
        if (lc0_exe.empty()) {
            out_error = "Lc0 binary not installed yet. Download Lc0 first, then drop weights (.pb.gz).";
            return false;
        }
        EngineSpec spec = probe_uci_engine(lc0_exe, p.string());
        spec.active = true;
        out_spec = add_or_update(std::move(spec));
        return true;
    }

    if (ext != ".exe") {
        out_error = "Unsupported file type. Drop a UCI .exe engine or a .pb.gz Lc0/Maia weights file.";
        return false;
    }

    EngineSpec spec = probe_uci_engine(p.string());
    if (spec.name.empty()) {
        out_error = "Executable did not respond to UCI handshake.";
        return false;
    }
    spec.active = true;
    out_spec = add_or_update(std::move(spec));
    return true;
}

bool EngineRegistry::save_uploaded_bytes(const std::string& filename,
                                         const std::string& bytes,
                                         std::string& out_error,
                                         EngineSpec& out_spec) {
    std::string clean = sanitize_filename(filename);
    if (clean.empty()) {
        out_error = "Invalid filename.";
        return false;
    }
    fs::path dest_dir = fs::path(base_dir_) / "custom";
    std::error_code ec;
    fs::create_directories(dest_dir, ec);
    fs::path dest = dest_dir / clean;

    {
        std::ofstream out(dest, std::ios::binary);
        if (!out) {
            out_error = "Could not write uploaded file.";
            return false;
        }
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    }

    if (!register_local_file(dest.string(), out_error, out_spec)) {
        fs::remove(dest, ec);
        return false;
    }
    return true;
}

DownloadStatus EngineRegistry::download_status() const {
    std::lock_guard lk(mu_);
    return dl_status_;
}

void EngineRegistry::start_download(const std::string& preset_id,
                                    std::function<void(const DownloadStatus&)> on_progress) {
    if (downloading_.exchange(true)) {
        return;
    }

    auto emit = [this, on_progress](bool active, const std::string& target, int progress, const std::string& msg, bool ok) {
        DownloadStatus s{active, target, msg, progress, ok};
        {
            std::lock_guard lk(mu_);
            dl_status_ = s;
        }
        if (on_progress) on_progress(s);
    };

    std::thread([this, preset_id, emit]() {
        auto finish = [&](bool ok, const std::string& msg) {
            emit(false, preset_id, ok ? 100 : 0, msg, ok);
            downloading_.store(false);
        };

        auto fmt_mib = [](uint64_t b) -> std::string {
            char buf[32];
            std::snprintf(buf, sizeof(buf), "%.1f MiB", static_cast<double>(b) / 1048576.0);
            return std::string(buf);
        };

        if (preset_id == "stockfish-latest") {
            emit(true, preset_id, 4, "Querying latest Stockfish release...", false);
            std::string rel_json;
            if (!curl_get_text("https://api.github.com/repos/official-stockfish/Stockfish/releases/latest", rel_json)) {
                finish(false, "Failed to reach GitHub releases API.");
                return;
            }
            std::string asset_url;
            std::string asset_name;
            uint64_t asset_size = 0;
            try {
                JsonValue rel = parse_json(rel_json);
                for (const auto& a : rel["assets"].as_array()) {
                    std::string nm = a["name"].as_string();
                    std::string low = to_lower_copy(nm);
                    if (low.find("windows") != std::string::npos &&
                        low.find("x86-64") != std::string::npos &&
                        low.ends_with(".zip")) {
                        asset_url = a["browser_download_url"].as_string();
                        asset_name = nm;
                        asset_size = static_cast<uint64_t>(a["size"].as_double(0));
                        break;
                    }
                }
            } catch (...) {
            }
            if (asset_url.empty()) {
                finish(false, "Could not locate Windows x86-64 Stockfish asset.");
                return;
            }

            fs::path sf_dir = fs::path(base_dir_) / "stockfish";
            fs::path zip_path = sf_dir / asset_name;
            std::error_code ec;
            fs::create_directories(sf_dir, ec);

            emit(true, preset_id, 6, "Downloading " + asset_name + "...", false);
            bool dl_ok = curl_download_with_progress(asset_url, zip_path.string(), asset_size, [&](int pct, uint64_t done) {
                emit(true, preset_id, pct, "Downloading " + asset_name + " (" + fmt_mib(done) + " / " + fmt_mib(asset_size) + ")...", false);
            });
            if (!dl_ok) {
                finish(false, "Download failed.");
                return;
            }

            emit(true, preset_id, 98, "Extracting Stockfish...", false);
            if (!extract_zip(zip_path.string(), sf_dir.string())) {
                finish(false, "Extraction failed.");
                return;
            }
            fs::remove(zip_path, ec);

            std::string exe = find_first_exe(sf_dir, "stockfish");
            if (exe.empty()) {
                finish(false, "No Stockfish executable found after extraction.");
                return;
            }

            EngineSpec spec = probe_uci_engine(exe);
            spec.active = true;
            add_or_update(std::move(spec));
            finish(true, "Stockfish installed to engines\\stockfish and loaded.");
            return;
        }

        if (preset_id == "caissa-latest" || preset_id == "obsidian-latest" || preset_id == "berserk-latest") {
            std::string repo, folder, label, target_substr;
            if (preset_id == "caissa-latest") {
                repo = "Witek902/Caissa";
                folder = "caissa";
                label = "Caissa";
                target_substr = "x64-avx2.exe";
            } else if (preset_id == "obsidian-latest") {
                repo = "gab8192/Obsidian";
                folder = "obsidian";
                label = "Obsidian";
                target_substr = "avx2.exe";
            } else {
                repo = "jhonnold/berserk";
                folder = "berserk";
                label = "Berserk";
                target_substr = "avx2.exe";
            }

            emit(true, preset_id, 4, "Querying latest " + label + " release...", false);
            std::string rel_json;
            if (!curl_get_text("https://api.github.com/repos/" + repo + "/releases/latest", rel_json)) {
                finish(false, "Failed to reach GitHub releases API for " + label + ".");
                return;
            }
            std::string asset_url, asset_name;
            uint64_t asset_size = 0;
            try {
                JsonValue rel = parse_json(rel_json);
                for (const auto& a : rel["assets"].as_array()) {
                    std::string nm = a["name"].as_string();
                    std::string low = to_lower_copy(nm);
                    if (low.ends_with(".exe") && low.find(target_substr) != std::string::npos &&
                        low.find("pext") == std::string::npos && low.find("bmi2") == std::string::npos) {
                        asset_url = a["browser_download_url"].as_string();
                        asset_name = nm;
                        asset_size = static_cast<uint64_t>(a["size"].as_double(0));
                        break;
                    }
                }
                if (asset_url.empty()) {
                    for (const auto& a : rel["assets"].as_array()) {
                        std::string nm = a["name"].as_string();
                        std::string low = to_lower_copy(nm);
                        if (low.ends_with(".exe") && low.find("avx2") != std::string::npos) {
                            asset_url = a["browser_download_url"].as_string();
                            asset_name = nm;
                            asset_size = static_cast<uint64_t>(a["size"].as_double(0));
                            break;
                        }
                    }
                }
            } catch (...) {
            }
            if (asset_url.empty()) {
                finish(false, "Could not locate Windows executable for " + label + ".");
                return;
            }

            fs::path eng_dir = fs::path(base_dir_) / folder;
            std::error_code ec;
            fs::create_directories(eng_dir, ec);
            fs::path exe_path = eng_dir / asset_name;

            emit(true, preset_id, 6, "Downloading " + asset_name + "...", false);
            bool dl_ok = curl_download_with_progress(asset_url, exe_path.string(), asset_size, [&](int pct, uint64_t done) {
                emit(true, preset_id, pct, "Downloading " + asset_name + " (" + fmt_mib(done) + " / " + fmt_mib(asset_size) + ")...", false);
            });
            if (!dl_ok) {
                finish(false, label + " download failed.");
                return;
            }

            emit(true, preset_id, 99, "Verifying " + label + " UCI...", false);
            EngineSpec spec = probe_uci_engine(exe_path.string());
            if (spec.name.empty()) {
                finish(false, label + " executable did not respond to UCI handshake.");
                return;
            }
            spec.active = true;
            add_or_update(std::move(spec));
            finish(true, label + " installed to engines\\" + folder + " and loaded.");
            return;
        }

        if (preset_id == "lc0-maia-1900" || preset_id == "lc0-maia-1500" || preset_id == "lc0-maia-1100") {
            std::string lc0_exe;
            {
                std::lock_guard lk(mu_);
                lc0_exe = find_lc0_exe_locked();
            }

            fs::path lc0_dir = fs::path(base_dir_) / "lc0";
            std::error_code ec;
            fs::create_directories(lc0_dir, ec);

            if (lc0_exe.empty()) {
                emit(true, preset_id, 4, "Querying latest Lc0 release...", false);
                std::string rel_json;
                if (!curl_get_text("https://api.github.com/repos/LeelaChessZero/lc0/releases/latest", rel_json)) {
                    finish(false, "Failed to reach Lc0 releases API.");
                    return;
                }
                std::string asset_url;
                std::string asset_name;
                uint64_t asset_size = 0;
                try {
                    JsonValue rel = parse_json(rel_json);
                    for (const auto& a : rel["assets"].as_array()) {
                        std::string nm = a["name"].as_string();
                        std::string low = to_lower_copy(nm);
                        if (low.find("windows-cpu-dnnl") != std::string::npos && low.ends_with(".zip")) {
                            asset_url = a["browser_download_url"].as_string();
                            asset_name = nm;
                            asset_size = static_cast<uint64_t>(a["size"].as_double(0));
                            break;
                        }
                    }
                } catch (...) {
                }
                if (asset_url.empty()) {
                    finish(false, "Could not locate Lc0 Windows CPU archive.");
                    return;
                }

                fs::path zip_path = lc0_dir / asset_name;
                emit(true, preset_id, 6, "Downloading " + asset_name + "...", false);
                bool dl_ok = curl_download_with_progress(asset_url, zip_path.string(), asset_size, [&](int pct, uint64_t done) {
                    int scaled = 5 + (pct * 85) / 100;
                    emit(true, preset_id, scaled, "Downloading " + asset_name + " (" + fmt_mib(done) + " / " + fmt_mib(asset_size) + ")...", false);
                });
                if (!dl_ok) {
                    finish(false, "Lc0 download failed.");
                    return;
                }
                emit(true, preset_id, 92, "Extracting Lc0...", false);
                if (!extract_zip(zip_path.string(), lc0_dir.string())) {
                    finish(false, "Lc0 extraction failed.");
                    return;
                }
                fs::remove(zip_path, ec);
                lc0_exe = find_first_exe(lc0_dir, "lc0");
                if (lc0_exe.empty()) {
                    finish(false, "lc0.exe not found after extraction.");
                    return;
                }
            }

            std::string elo_tag = preset_id.substr(preset_id.rfind('-') + 1);
            std::string wfile = "maia-" + elo_tag + ".pb.gz";
            fs::path wpath = lc0_dir / wfile;
            if (!fs::exists(wpath)) {
                fs::path bundled = fs::path(base_dir_).parent_path() / "data" / wfile;
                if (fs::exists(bundled)) {
                    fs::copy_file(bundled, wpath, fs::copy_options::overwrite_existing, ec);
                } else if (wfile == "maia-1500.pb.gz") {
                    std::string_view emb = get_embedded_resource(RES_MAIA_1500);
                    if (!emb.empty()) {
                        std::ofstream out(wpath, std::ios::binary);
                        out.write(emb.data(), static_cast<std::streamsize>(emb.size()));
                    }
                }
            }
            if (!fs::exists(wpath)) {
                emit(true, preset_id, 94, "Downloading " + wfile + " (~1.2 MiB)...", false);
                std::string wurl = "https://raw.githubusercontent.com/CSSLab/maia-chess/master/maia_weights/" + wfile;
                if (!curl_download_with_progress(wurl, wpath.string(), 1262607, [&](int pct, uint64_t) {
                    emit(true, preset_id, std::max(93, pct), "Downloading " + wfile + "...", false);
                })) {
                    finish(false, "Failed to download Maia weights.");
                    return;
                }
            }

            emit(true, preset_id, 98, "Registering Maia " + elo_tag + "...", false);
            EngineSpec spec = probe_uci_engine(lc0_exe, wpath.string());
            spec.active = true;
            EngineSpec saved = add_or_update(std::move(spec));
            finish(true, "Installed " + saved.name + " to engines\\lc0.");
            return;
        }

        finish(false, "Unknown download preset.");
    }).detach();
}

namespace {

std::string extract_pgn_header(const std::string& pgn, const std::string& key) {
    std::string pat = "[" + key + " \"";
    auto pos = pgn.find(pat);
    if (pos == std::string::npos) return "";
    pos += pat.size();
    auto end = pgn.find('"', pos);
    if (end == std::string::npos) return "";
    return pgn.substr(pos, end - pos);
}

std::string opening_label_from_pgn(const std::string& pgn) {
    std::string eco = extract_pgn_header(pgn, "ECO");
    std::string url = extract_pgn_header(pgn, "ECOUrl");
    if (!url.empty()) {
        auto slash = url.rfind('/');
        if (slash != std::string::npos) {
            std::string slug = url.substr(slash + 1);
            for (char& c : slug) if (c == '-') c = ' ';
            if (!eco.empty()) return eco + " · " + slug;
            return slug;
        }
    }
    return eco;
}

std::string fetch_player_country_http(const std::string& username) {
    std::string clean;
    for (unsigned char c : username) {
        if (std::isalnum(c) || c == '_' || c == '-') {
            clean.push_back(static_cast<char>(std::tolower(c)));
        }
    }
    if (clean.empty()) return "";
    std::string raw;
    if (!curl_get_text("https://api.chess.com/pub/player/" + clean, raw)) return "";
    try {
        JsonValue j = parse_json(raw);
        std::string curl_str = j["country"].as_string();
        auto slash = curl_str.rfind('/');
        if (slash != std::string::npos && slash + 1 < curl_str.size()) {
            return curl_str.substr(slash + 1);
        }
    } catch (...) {
    }
    return "";
}

}  // namespace

JsonValue fetch_chesscom_recent_games(const std::string& username, std::string& out_error) {
    std::string clean_user;
    for (unsigned char c : username) {
        if (std::isalnum(c) || c == '_' || c == '-') {
            clean_user.push_back(static_cast<char>(std::tolower(c)));
        }
    }
    if (clean_user.empty()) {
        out_error = "Enter a valid Chess.com username.";
        return JsonArray{};
    }

    std::string archives_raw;
    if (!curl_get_text("https://api.chess.com/pub/player/" + clean_user + "/games/archives", archives_raw)) {
        out_error = "Could not fetch Chess.com archives for user.";
        return JsonArray{};
    }

    std::string latest_archive;
    try {
        JsonValue arch = parse_json(archives_raw);
        const auto& arr = arch["archives"].as_array();
        if (arr.empty()) {
            out_error = "No archived games found for that user.";
            return JsonArray{};
        }
        latest_archive = arr.back().as_string();
    } catch (...) {
        out_error = "Invalid response from Chess.com.";
        return JsonArray{};
    }

    std::string games_raw;
    if (!curl_get_text(latest_archive, games_raw)) {
        out_error = "Could not download latest monthly games.";
        return JsonArray{};
    }

    JsonArray out_games;
    try {
        JsonValue doc = parse_json(games_raw);
        const auto& games = doc["games"].as_array();
        int count = 0;
        for (auto it = games.rbegin(); it != games.rend() && count < 20; ++it) {
            const auto& g = *it;
            if (g["rules"].as_string() != "chess") continue;
            std::string pgn = g["pgn"].as_string();
            if (pgn.empty()) continue;

            JsonObject item;
            item["white"] = g["white"]["username"].as_string("White");
            item["white_rating"] = g["white"]["rating"].as_int(0);
            item["white_result"] = g["white"]["result"].as_string();
            item["black"] = g["black"]["username"].as_string("Black");
            item["black_rating"] = g["black"]["rating"].as_int(0);
            item["black_result"] = g["black"]["result"].as_string();
            item["time_class"] = g["time_class"].as_string();
            item["url"] = g["url"].as_string();
            item["pgn"] = pgn;
            out_games.emplace_back(std::move(item));
            ++count;
        }
    } catch (...) {
        out_error = "Failed to parse Chess.com games list.";
        return JsonArray{};
    }

    return JsonValue(std::move(out_games));
}

MyGamesStore::MyGamesStore(std::string data_dir)
    : data_dir_(std::move(data_dir)),
      db_path_((fs::path(data_dir_) / "my_games_db.json").string()),
      country_cache_path_((fs::path(data_dir_) / "country_cache.json").string()) {
    std::error_code ec;
    fs::create_directories(data_dir_, ec);
}

void MyGamesStore::load() {
    std::lock_guard lk(mu_);
    username_.clear();
    games_.clear();
    synced_archives_.clear();
    country_cache_.clear();

    if (std::ifstream in(country_cache_path_); in) {
        std::string raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        try {
            JsonValue j = parse_json(raw);
            for (const auto& [k, v] : j.as_object()) {
                country_cache_[k] = v.as_string();
            }
        } catch (...) {
        }
    }

    if (std::ifstream in(db_path_); in) {
        std::string raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        try {
            JsonValue j = parse_json(raw);
            username_ = j["username"].as_string();
            games_ = j["games"].as_array();
            for (const auto& a : j["synced_archives"].as_array()) {
                std::string s = a.as_string();
                if (!s.empty()) synced_archives_.insert(std::move(s));
            }
        } catch (...) {
        }
    }
}

void MyGamesStore::save_locked() {
    {
        JsonObject db;
        db["username"] = username_;
        db["games"] = games_;
        JsonArray sa;
        for (const auto& a : synced_archives_) sa.emplace_back(a);
        db["synced_archives"] = JsonValue(std::move(sa));
        std::ofstream out(db_path_);
        out << to_json(JsonValue(std::move(db)));
    }
    {
        JsonObject cc;
        for (const auto& [k, v] : country_cache_) cc[k] = v;
        std::ofstream out(country_cache_path_);
        out << to_json(JsonValue(std::move(cc)));
    }
}

JsonValue MyGamesStore::state_json() const {
    std::lock_guard lk(mu_);
    JsonObject o;
    o["username"] = username_;
    o["games"] = games_;
    o["total"] = static_cast<int>(games_.size());
    JsonObject st;
    st["active"] = status_.active;
    st["added"] = status_.added;
    st["total"] = status_.total;
    st["message"] = status_.message;
    st["ok"] = status_.ok;
    o["status"] = JsonValue(std::move(st));
    return JsonValue(std::move(o));
}

void MyGamesStore::clear() {
    clear_epoch_.fetch_add(1);
    std::lock_guard lk(mu_);
    username_.clear();
    games_.clear();
    synced_archives_.clear();
    country_cache_.clear();
    status_ = MyGamesSyncStatus{};
    std::error_code ec;
    fs::remove(db_path_, ec);
    fs::remove(country_cache_path_, ec);
}

bool MyGamesStore::delete_game(const std::string& url) {
    std::lock_guard lk(mu_);
    auto it = std::remove_if(games_.begin(), games_.end(), [&](const JsonValue& g) {
        return g["url"].as_string() == url;
    });
    if (it == games_.end()) return false;
    games_.erase(it, games_.end());
    save_locked();
    return true;
}

int MyGamesStore::prune_before(double min_end_time) {
    std::lock_guard lk(mu_);
    size_t before = games_.size();
    games_.erase(std::remove_if(games_.begin(), games_.end(), [&](const JsonValue& g) {
        return g["end_time"].as_double(0) < min_end_time;
    }), games_.end());
    int removed = static_cast<int>(before - games_.size());
    if (removed > 0) save_locked();
    return removed;
}

std::pair<std::string, JsonArray> MyGamesStore::games_snapshot() const {
    std::lock_guard lk(mu_);
    return {username_, games_};
}

bool MyGamesStore::save_analysis(const std::string& url, double white_acc, double black_acc, const JsonArray& mistakes) {
    std::lock_guard lk(mu_);
    bool updated = false;
    for (auto& g : games_) {
        if (g["url"].as_string() == url && g.is_object()) {
            JsonObject obj = g.as_object();
            obj["white_accuracy"] = white_acc;
            obj["black_accuracy"] = black_acc;
            obj["mistakes"] = JsonValue(mistakes);
            obj["mistakes_count"] = static_cast<int>(mistakes.size());
            g = JsonValue(std::move(obj));
            updated = true;
            break;
        }
    }
    if (updated) save_locked();
    return updated;
}

MyGamesSyncStatus MyGamesStore::sync_status() const {
    std::lock_guard lk(mu_);
    return status_;
}

std::string MyGamesStore::cached_country_locked(const std::string& uname) const {
    std::string key = to_lower_copy(uname);
    if (key.empty()) return "";
    auto it = country_cache_.find(key);
    return (it != country_cache_.end()) ? it->second : "";
}

void MyGamesStore::start_flag_enrichment(std::function<void()> on_flags_updated) {
    if (enriching_flags_.exchange(true)) return;
    uint64_t epoch = clear_epoch_.load();
    std::thread([this, on_flags_updated, epoch]() {
        std::vector<std::string> missing_users;
        {
            std::lock_guard lk(mu_);
            if (epoch != clear_epoch_.load()) { enriching_flags_.store(false); return; }
            std::unordered_set<std::string> seen;
            for (const auto& g : games_) {
                for (const char* k : {"white", "black"}) {
                    std::string u = to_lower_copy(g[k].as_string());
                    if (!u.empty() && !country_cache_.count(u) && seen.insert(u).second) {
                        missing_users.push_back(u);
                    }
                }
            }
        }

        int updated_count = 0;
        for (const auto& u : missing_users) {
            if (epoch != clear_epoch_.load()) break;
            std::string cc = fetch_player_country_http(u);
            if (!cc.empty()) {
                std::lock_guard lk(mu_);
                if (epoch != clear_epoch_.load()) break;
                country_cache_[u] = cc;
                for (auto& g : games_) {
                    if (!g.is_object()) continue;
                    JsonObject obj = g.as_object();
                    bool changed = false;
                    if (to_lower_copy(obj["white"].as_string()) == u && obj["white_country"].as_string().empty()) {
                        obj["white_country"] = cc;
                        changed = true;
                    }
                    if (to_lower_copy(obj["black"].as_string()) == u && obj["black_country"].as_string().empty()) {
                        obj["black_country"] = cc;
                        changed = true;
                    }
                    if (changed) g = JsonValue(std::move(obj));
                }
                ++updated_count;
                if (updated_count % 15 == 0) {
                    save_locked();
                    if (on_flags_updated) on_flags_updated();
                }
            }
            Sleep(65);
        }

        if (updated_count > 0 && epoch == clear_epoch_.load()) {
            std::lock_guard lk(mu_);
            if (epoch == clear_epoch_.load()) save_locked();
        }
        if (updated_count > 0 && epoch == clear_epoch_.load() && on_flags_updated) on_flags_updated();
        enriching_flags_.store(false);
    }).detach();
}

void MyGamesStore::start_sync(const std::string& raw_username,
                                std::function<void(const MyGamesSyncStatus&)> on_progress,
                                std::function<void()> on_flags_updated) {
    if (syncing_.exchange(true)) return;
    uint64_t epoch = clear_epoch_.load();

    std::string clean_user;
    for (unsigned char c : raw_username) {
        if (std::isalnum(c) || c == '_' || c == '-') {
            clean_user.push_back(static_cast<char>(std::tolower(c)));
        }
    }

    auto emit = [this, on_progress, epoch](bool active, int added, int total, const std::string& msg, bool ok) {
        if (epoch != clear_epoch_.load()) return;
        MyGamesSyncStatus s{active, added, total, msg, ok};
        {
            std::lock_guard lk(mu_);
            if (epoch != clear_epoch_.load()) return;
            status_ = s;
        }
        if (on_progress) on_progress(s);
    };

    std::thread([this, clean_user, emit, on_flags_updated, epoch]() {
        auto finish = [&](bool ok, int added, int total, const std::string& msg) {
            emit(false, added, total, msg, ok);
            syncing_.store(false);
        };

        if (clean_user.empty()) {
            finish(false, 0, 0, "Enter a valid Chess.com username.");
            return;
        }

        std::unordered_set<std::string> seen_urls;
        std::set<std::string> done_archives;
        {
            std::lock_guard lk(mu_);
            if (to_lower_copy(username_) != clean_user) {
                username_ = clean_user;
                synced_archives_.clear();
            }
            for (const auto& g : games_) {
                std::string u = g["url"].as_string();
                if (!u.empty()) seen_urls.insert(u);
            }
            done_archives = synced_archives_;
        }

        emit(true, 0, static_cast<int>(seen_urls.size()), "Fetching Chess.com archives...", false);
        std::string archives_raw;
        if (!curl_get_text("https://api.chess.com/pub/player/" + clean_user + "/games/archives", archives_raw)) {
            finish(false, 0, static_cast<int>(seen_urls.size()), "Could not reach Chess.com archives.");
            return;
        }

        std::vector<std::string> archive_urls;
        try {
            JsonValue arch = parse_json(archives_raw);
            for (const auto& a : arch["archives"].as_array()) {
                archive_urls.push_back(a.as_string());
            }
        } catch (...) {
            finish(false, 0, static_cast<int>(seen_urls.size()), "Invalid Chess.com archive response.");
            return;
        }

        if (archive_urls.empty()) {
            finish(true, 0, static_cast<int>(seen_urls.size()), "No games found for " + clean_user + ".");
            return;
        }

        constexpr double CUTOFF_2025_JAN_1 = 1735689600.0;  // 2025-01-01T00:00:00Z
        int total_archives = static_cast<int>(archive_urls.size());
        int added_total = 0;

        for (int idx = total_archives - 1; idx >= 0; --idx) {
            if (epoch != clear_epoch_.load()) {
                syncing_.store(false);
                return;
            }
            const std::string& arch_url = archive_urls[idx];
            // Archive URL format: .../games/YYYY/MM
            if (arch_url.size() >= 7) {
                size_t sl2 = arch_url.rfind('/');
                size_t sl1 = (sl2 != std::string::npos && sl2 > 0) ? arch_url.rfind('/', sl2 - 1) : std::string::npos;
                if (sl1 != std::string::npos && sl2 != std::string::npos && sl2 > sl1 + 1) {
                    int arch_year = std::atoi(arch_url.substr(sl1 + 1, sl2 - sl1 - 1).c_str());
                    if (arch_year > 0 && arch_year < 2025) break;
                }
            }
            bool is_latest_month = (idx == total_archives - 1);
            if (!is_latest_month && done_archives.count(arch_url)) {
                continue;
            }

            int done_idx = total_archives - idx;
            emit(true, added_total, static_cast<int>(seen_urls.size()),
                 "Syncing archive " + std::to_string(done_idx) + "/" + std::to_string(total_archives) + "...", false);

            std::string games_raw;
            if (!curl_get_text(arch_url, games_raw)) {
                // Retry once after brief pause in case of transient rate-limit
                Sleep(350);
                if (!curl_get_text(arch_url, games_raw)) continue;
            }

            JsonArray batch;
            try {
                JsonValue doc = parse_json(games_raw);
                const auto& games = doc["games"].as_array();
                for (auto it = games.rbegin(); it != games.rend(); ++it) {
                    const auto& g = *it;
                    if (g["rules"].as_string() != "chess") continue;
                    double end_ts = g["end_time"].as_double(0);
                    if (end_ts > 0 && end_ts < CUTOFF_2025_JAN_1) continue;
                    std::string url = g["url"].as_string();
                    if (url.empty() || seen_urls.count(url)) continue;
                    std::string pgn = g["pgn"].as_string();
                    if (pgn.empty()) continue;

                    std::string wuser = g["white"]["username"].as_string("White");
                    std::string buser = g["black"]["username"].as_string("Black");

                    JsonObject item;
                    item["url"] = url;
                    item["end_time"] = g["end_time"].as_double(0);
                    item["date"] = extract_pgn_header(pgn, "UTCDate");
                    item["white"] = wuser;
                    item["white_rating"] = g["white"]["rating"].as_int(0);
                    item["white_result"] = g["white"]["result"].as_string();
                    item["black"] = buser;
                    item["black_rating"] = g["black"]["rating"].as_int(0);
                    item["black_result"] = g["black"]["result"].as_string();
                    item["time_class"] = g["time_class"].as_string();
                    item["opening"] = opening_label_from_pgn(pgn);
                    item["pgn"] = pgn;

                    const JsonValue& acc = g["accuracies"];
                    if (acc.is_object()) {
                        if (acc["white"].is_number()) item["white_accuracy"] = acc["white"].as_double();
                        if (acc["black"].is_number()) item["black_accuracy"] = acc["black"].as_double();
                    }

                    {
                        std::lock_guard lk(mu_);
                        item["white_country"] = cached_country_locked(wuser);
                        item["black_country"] = cached_country_locked(buser);
                    }

                    seen_urls.insert(url);
                    batch.emplace_back(std::move(item));
                }
            } catch (...) {
                continue;
            }

            {
                std::lock_guard lk(mu_);
                if (epoch != clear_epoch_.load()) {
                    syncing_.store(false);
                    return;
                }
                for (auto& item : batch) games_.push_back(std::move(item));
                added_total += static_cast<int>(batch.size());
                if (!is_latest_month) synced_archives_.insert(arch_url);

                std::sort(games_.begin(), games_.end(), [](const JsonValue& a, const JsonValue& b) {
                    return a["end_time"].as_double(0) > b["end_time"].as_double(0);
                });
                save_locked();
            }
        }

        if (epoch != clear_epoch_.load()) {
            syncing_.store(false);
            return;
        }
        int final_total = 0;
        {
            std::lock_guard lk(mu_);
            final_total = static_cast<int>(games_.size());
        }

        std::string msg = added_total > 0
            ? ("Fetched " + std::to_string(added_total) + " new games (" + std::to_string(final_total) + " total).")
            : ("Up to date (" + std::to_string(final_total) + " games stored).");
        finish(true, added_total, final_total, msg);

        start_flag_enrichment(on_flags_updated);
    }).detach();
}

}  // namespace cs
