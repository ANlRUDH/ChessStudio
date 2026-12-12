#pragma once

// Platform configuration shared by the portable core (server, UCI, downloader).
//
// The Windows desktop build never touches this: every field keeps its default
// value and the original Win32 code paths run unchanged. The Android build
// (android/app/src/main/cpp/android_main.cpp) fills it in at startup, and the
// headless POSIX build (src/main_posix.cpp) uses it for local testing.

#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>

namespace cs {

struct PlatformConfig {
    // Android: Build.VERSION.SDK_INT. 0 on every non-Android build.
    int android_sdk = 0;

    // Android: ApplicationInfo.nativeLibraryDir. Binaries packaged in the APK as
    // lib*.so are extracted here and may be executed directly on every Android
    // version (unlike files in the app's writable data directory).
    std::string native_lib_dir;

    // ABI of the running process, e.g. "arm64-v8a". Empty on desktop builds.
    std::string abi;

    // CPU supports the ARMv8.2 dot-product extension (used to pick engine builds).
    bool cpu_dotprod = false;

    // Optional HTTPS transport override. When empty, desktop builds use curl.
    // Android routes these through java.net.HttpURLConnection (see NativeHttp.java).
    std::function<bool(const std::string& url, std::string& out)> http_get_text;
    std::function<bool(const std::string& url, const std::string& dest_path)> http_download;

    // Optional HTML injected into /index.html when it is served.
    std::string html_head_inject;       // inserted right before </head>
    std::string html_after_board_js;    // inserted right after <script src="/board.js"></script>

    // Optional shared secret. When non-empty every HTTP/WebSocket request must
    // carry the cookie "cs_token=<value>" (Android sets it in the WebView's
    // CookieManager so other apps on the device cannot drive the local server).
    std::string access_token;
};

inline PlatformConfig& platform_config() {
    static PlatformConfig cfg;
    return cfg;
}

// ---------------------------------------------------------------------------
// Small ELF helpers (used on POSIX/Android to validate and launch engines).
// ---------------------------------------------------------------------------

struct ElfInfo {
    bool is_elf = false;
    int elf_class = 0;        // 1 = 32-bit, 2 = 64-bit
    int type = 0;             // 2 = ET_EXEC, 3 = ET_DYN (PIE / shared object)
    int machine = 0;          // 40 = ARM, 183 = AArch64, 62 = x86-64, 3 = x86
    bool has_interp = false;  // PT_INTERP present (dynamically linked executable)
};

inline ElfInfo read_elf_info(const std::string& path) {
    ElfInfo info;
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return info;
    unsigned char h[64] = {};
    size_t n = std::fread(h, 1, sizeof(h), f);
    if (n < 52 || h[0] != 0x7f || h[1] != 'E' || h[2] != 'L' || h[3] != 'F' || h[5] != 1 /* little endian */) {
        std::fclose(f);
        return info;
    }
    auto rd16 = [&](size_t off) -> uint32_t { return uint32_t(h[off]) | (uint32_t(h[off + 1]) << 8); };
    auto rd32 = [&](size_t off) -> uint32_t {
        return uint32_t(h[off]) | (uint32_t(h[off + 1]) << 8) | (uint32_t(h[off + 2]) << 16) | (uint32_t(h[off + 3]) << 24);
    };
    info.is_elf = true;
    info.elf_class = h[4];
    info.type = static_cast<int>(rd16(16));
    info.machine = static_cast<int>(rd16(18));

    uint64_t phoff = 0;
    uint32_t phentsize = 0, phnum = 0;
    if (info.elf_class == 2 && n >= 64) {
        phoff = uint64_t(rd32(32)) | (uint64_t(rd32(36)) << 32);
        phentsize = rd16(54);
        phnum = rd16(56);
    } else if (info.elf_class == 1) {
        phoff = rd32(28);
        phentsize = rd16(42);
        phnum = rd16(44);
    }
    if (phoff > 0 && phentsize >= 4 && phnum > 0 && phnum < 4096) {
        for (uint32_t i = 0; i < phnum; ++i) {
            if (std::fseek(f, static_cast<long>(phoff + uint64_t(i) * phentsize), SEEK_SET) != 0) break;
            unsigned char p[4] = {};
            if (std::fread(p, 1, 4, f) != 4) break;
            uint32_t p_type = uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
            if (p_type == 3 /* PT_INTERP */) {
                info.has_interp = true;
                break;
            }
        }
    }
    std::fclose(f);
    return info;
}

inline bool path_is_under(const std::string& path, const std::string& dir) {
    if (dir.empty()) return false;
    std::string d = dir;
    if (d.back() != '/') d.push_back('/');
    return path.rfind(d, 0) == 0;
}

// Android 10+ (targetSdk >= 29) refuses execve() on files in the app's writable
// data directory. Such engines are started through the system dynamic linker
// ("/system/bin/linker64 /abs/path/engine"), which only works for dynamically
// linked position-independent executables. Binaries inside nativeLibraryDir
// (packaged in the APK) can always be executed directly.
inline bool android_needs_linker_exec(const std::string& abs_path) {
    const PlatformConfig& pc = platform_config();
    if (pc.android_sdk < 29) return false;
    return !path_is_under(abs_path, pc.native_lib_dir);
}

// Returns an empty string when the file can be launched as an engine on this
// platform, otherwise a human-readable reason.
inline std::string engine_exec_problem(const std::string& abs_path) {
    ElfInfo e = read_elf_info(abs_path);
    if (!e.is_elf) {
        return "Not an Android/Linux executable (Windows .exe files cannot run here).";
    }
    const PlatformConfig& pc = platform_config();
    if (!pc.abi.empty()) {
        int want = 0;
        if (pc.abi == "arm64-v8a") want = 183;
        else if (pc.abi == "armeabi-v7a") want = 40;
        else if (pc.abi == "x86_64") want = 62;
        else if (pc.abi == "x86") want = 3;
        bool ok = (e.machine == want) || (pc.abi == "arm64-v8a" && e.machine == 40) || (pc.abi == "x86_64" && e.machine == 3);
        if (want != 0 && !ok) {
            return "Engine was built for a different CPU architecture than this device (" + pc.abi + ").";
        }
    }
    if (android_needs_linker_exec(abs_path) && !(e.type == 3 && e.has_interp)) {
        return "This engine binary is statically linked. Android 10+ only runs downloaded engines that are "
               "dynamically linked (built with the Android NDK); static builds must be packaged inside the APK.";
    }
    return "";
}

}  // namespace cs
