// Android entry point for Chess Studio.
//
// This is the Android counterpart of src/main.cpp (Windows): it runs the same
// startup sequence (opening book, engine registry, My Games store, local
// HTTP/WebSocket server) inside the app process. MainActivity then points a
// WebView at http://127.0.0.1:<port>/ exactly like the Windows app points
// WebView2 at it.

#include <jni.h>

#include "chess.hpp"
#include "downloader.hpp"
#include "json.hpp"
#include "openings.hpp"
#include "platform.hpp"
#include "server.hpp"

#include <csignal>
#include <cstdarg>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>

#if defined(__aarch64__)
#include <sys/auxv.h>
#ifndef HWCAP_ASIMDDP
#define HWCAP_ASIMDDP (1 << 20)
#endif
#endif

#ifdef __ANDROID__
#include <android/log.h>
#endif

namespace fs = std::filesystem;

namespace {

#if defined(__aarch64__)
constexpr const char* kProcessAbi = "arm64-v8a";
#elif defined(__arm__)
constexpr const char* kProcessAbi = "armeabi-v7a";
#elif defined(__x86_64__)
constexpr const char* kProcessAbi = "x86_64";
#elif defined(__i386__)
constexpr const char* kProcessAbi = "x86";
#else
constexpr const char* kProcessAbi = "";
#endif

void log_info(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
#ifdef __ANDROID__
    __android_log_vprint(ANDROID_LOG_INFO, "ChessStudio", fmt, ap);
#else
    std::vfprintf(stderr, fmt, ap);
    std::fputc('\n', stderr);
#endif
    va_end(ap);
}

bool cpu_has_dotprod() {
#if defined(__aarch64__)
    return (getauxval(AT_HWCAP) & HWCAP_ASIMDDP) != 0;
#else
    return false;
#endif
}

// ---------------------------------------------------------------------------
// JNI plumbing for the HTTPS hooks (NativeHttp.java).
// ---------------------------------------------------------------------------
JavaVM* g_vm = nullptr;
jclass g_http_cls = nullptr;     // global ref to com.chessstudio.android.NativeHttp
jmethodID g_get_bytes = nullptr; // static byte[] getBytes(String url)
jmethodID g_download = nullptr;  // static boolean download(String url, String destPath)

// Attaches the calling native thread to the JVM for the lifetime of the scope.
class ScopedJniEnv {
public:
    ScopedJniEnv() {
        if (!g_vm) return;
        if (g_vm->GetEnv(reinterpret_cast<void**>(&env_), JNI_VERSION_1_6) == JNI_EDETACHED) {
#ifdef __ANDROID__
            if (g_vm->AttachCurrentThread(&env_, nullptr) == JNI_OK) attached_ = true;
#else
            if (g_vm->AttachCurrentThread(reinterpret_cast<void**>(&env_), nullptr) == JNI_OK) attached_ = true;
#endif
            else env_ = nullptr;
        }
    }
    ~ScopedJniEnv() {
        if (attached_) g_vm->DetachCurrentThread();
    }
    ScopedJniEnv(const ScopedJniEnv&) = delete;
    ScopedJniEnv& operator=(const ScopedJniEnv&) = delete;
    JNIEnv* get() const { return env_; }

private:
    JNIEnv* env_ = nullptr;
    bool attached_ = false;
};

bool clear_java_exception(JNIEnv* env) {
    if (!env->ExceptionCheck()) return false;
    env->ExceptionDescribe();
    env->ExceptionClear();
    return true;
}

bool jni_http_get_text(const std::string& url, std::string& out) {
    ScopedJniEnv scoped;
    JNIEnv* env = scoped.get();
    if (!env || !g_http_cls || !g_get_bytes) return false;
    jstring jurl = env->NewStringUTF(url.c_str());
    auto body = static_cast<jbyteArray>(env->CallStaticObjectMethod(g_http_cls, g_get_bytes, jurl));
    env->DeleteLocalRef(jurl);
    if (clear_java_exception(env) || !body) return false;
    jsize n = env->GetArrayLength(body);
    out.assign(static_cast<size_t>(n), '\0');
    if (n > 0) env->GetByteArrayRegion(body, 0, n, reinterpret_cast<jbyte*>(out.data()));
    env->DeleteLocalRef(body);
    return true;
}

bool jni_http_download(const std::string& url, const std::string& dest_path) {
    ScopedJniEnv scoped;
    JNIEnv* env = scoped.get();
    if (!env || !g_http_cls || !g_download) return false;
    jstring jurl = env->NewStringUTF(url.c_str());
    jstring jdest = env->NewStringUTF(dest_path.c_str());
    jboolean ok = env->CallStaticBooleanMethod(g_http_cls, g_download, jurl, jdest);
    env->DeleteLocalRef(jurl);
    env->DeleteLocalRef(jdest);
    if (clear_java_exception(env)) return false;
    return ok == JNI_TRUE;
}

std::string to_std(JNIEnv* env, jstring s) {
    if (!s) return "";
    const char* c = env->GetStringUTFChars(s, nullptr);
    std::string out = c ? c : "";
    if (c) env->ReleaseStringUTFChars(s, c);
    return out;
}

// nativeLibraryDir changes on every app update/reinstall (/data/app/~~<random>/...),
// so registry entries that point at a bundled lib*.so are re-pointed at the
// current directory before the registry is loaded (it drops missing paths).
void relink_bundled_engines(const std::string& registry_path, const std::string& native_dir) {
    std::error_code ec;
    if (native_dir.empty() || !fs::exists(registry_path, ec)) return;
    std::ifstream in(registry_path);
    std::string raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    in.close();
    try {
        cs::JsonValue j = cs::parse_json(raw);
        cs::JsonArray out;
        bool changed = false;
        for (const auto& item : j.as_array()) {
            cs::JsonObject o = item.as_object();
            std::string exe = item["exe_path"].as_string();
            std::string name = fs::path(exe).filename().string();
            bool bundled_name = name.rfind("lib", 0) == 0 && name.size() > 6 && name.ends_with(".so");
            fs::path current = fs::path(native_dir) / name;
            if (bundled_name && !fs::exists(exe, ec) && fs::exists(current, ec)) {
                o["exe_path"] = current.string();
                changed = true;
            }
            out.emplace_back(std::move(o));
        }
        if (changed) {
            std::ofstream outf(registry_path);
            outf << cs::to_json(cs::JsonValue(std::move(out)));
        }
    } catch (...) {
        // leave a malformed registry alone; EngineRegistry::load() copes with it
    }
}

// Everything the server needs lives for the whole process (like main() on Windows).
struct Runtime {
    std::unique_ptr<cs::OpeningBook> book;
    std::unique_ptr<cs::EngineRegistry> registry;
    std::unique_ptr<cs::MyGamesStore> my_games;
    std::unique_ptr<cs::StudioServer> server;
    uint16_t port = 0;
};

std::mutex g_start_mu;
Runtime* g_runtime = nullptr;

}  // namespace

extern "C" JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* vm, void*) {
    g_vm = vm;
    JNIEnv* env = nullptr;
    if (vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) return JNI_ERR;
    // Resolve app classes here: native threads only see the system class loader.
    jclass local = env->FindClass("com/chessstudio/android/NativeHttp");
    if (!local) {
        clear_java_exception(env);
        return JNI_ERR;
    }
    g_http_cls = static_cast<jclass>(env->NewGlobalRef(local));
    env->DeleteLocalRef(local);
    g_get_bytes = env->GetStaticMethodID(g_http_cls, "getBytes", "(Ljava/lang/String;)[B");
    g_download = env->GetStaticMethodID(g_http_cls, "download", "(Ljava/lang/String;Ljava/lang/String;)Z");
    if (!g_get_bytes || !g_download) {
        clear_java_exception(env);
        return JNI_ERR;
    }
    return JNI_VERSION_1_6;
}

// Starts the Chess Studio server once per process and returns its port
// (subsequent calls return the running server's port). Returns -1 on failure.
//   rootDir      <filesDir>/ChessStudio with web/ and data/ copied from the APK assets
//   nativeLibDir ApplicationInfo.nativeLibraryDir (bundled engines live there)
//   sdkInt       Build.VERSION.SDK_INT
//   token        secret the WebView sends as the cs_token cookie
extern "C" JNIEXPORT jint JNICALL
Java_com_chessstudio_android_NativeBridge_nativeStart(JNIEnv* env, jclass, jstring root_dir, jstring native_lib_dir,
                                                      jint sdk_int, jstring token, jint preferred_port) {
    std::lock_guard lk(g_start_mu);
    if (g_runtime) return g_runtime->port;

    // Engines/clients that close a pipe or socket must not kill the app.
    std::signal(SIGPIPE, SIG_IGN);

    const std::string root = to_std(env, root_dir);
    const std::string native_dir = to_std(env, native_lib_dir);

    cs::PlatformConfig& pc = cs::platform_config();
    pc.android_sdk = sdk_int;
    pc.native_lib_dir = native_dir;
    pc.abi = kProcessAbi;
    pc.cpu_dotprod = cpu_has_dotprod();
    pc.http_get_text = jni_http_get_text;
    pc.http_download = jni_http_download;
    pc.html_head_inject = "<link rel=\"stylesheet\" href=\"/android.css\">\n";
    pc.html_after_board_js = "\n  <script src=\"/android.js\"></script>";
    pc.access_token = to_std(env, token);

    cs::init_chess_tables();

    // Same layout as the Windows build when it runs next to its web/ and data/
    // folders: asset root and user data root are the same directory.
    const std::string asset_root = root;
    const std::string user_root = root;
    relink_bundled_engines((fs::path(user_root) / "engines" / "registry.json").string(), native_dir);

    auto rt = std::make_unique<Runtime>();
    rt->book = std::make_unique<cs::OpeningBook>();
    rt->book->load_directory((fs::path(asset_root) / "data" / "openings").string());

    rt->registry = std::make_unique<cs::EngineRegistry>((fs::path(user_root) / "engines").string());
    bool first_run_engines = !rt->registry->has_registry_file();
    rt->registry->load();

    rt->my_games = std::make_unique<cs::MyGamesStore>((fs::path(user_root) / "data").string());
    rt->my_games->load();

    rt->server = std::make_unique<cs::StudioServer>(asset_root, user_root, *rt->book, *rt->registry, *rt->my_games);
    uint16_t port = 0;
    if (!rt->server->start(static_cast<uint16_t>(preferred_port), port)) {
        log_info("Failed to bind local server socket.");
        return -1;
    }
    rt->port = port;

    if (first_run_engines) {
        // Windows installs Maia 1500 on first run. On Android the APK already
        // carries Stockfish, so register that one (no download); otherwise fall
        // back to the Windows default.
        std::error_code ec;
        bool has_bundled_stockfish = fs::exists(fs::path(native_dir) / "libstockfish.so", ec);
        rt->server->install_default_engine(has_bundled_stockfish ? "stockfish-latest" : "lc0-maia-1500");
    }

    log_info("Chess Studio running at http://127.0.0.1:%u (%zu openings loaded)", static_cast<unsigned>(port),
             rt->book->count());
    g_runtime = rt.release();  // lives until the process exits
    return port;
}
