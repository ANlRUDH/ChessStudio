#include "webview_host.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <objbase.h>

#include "third_party/WebView2.h"

#include <atomic>
#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace cs {

namespace {

constexpr UINT WM_APP_WEBVIEW_FAILED = WM_APP + 1;

std::wstring utf8_to_wide(const std::string& s) {
    if (s.empty()) return {};
    int needed = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), needed);
    return out;
}

bool read_reg_pv(HKEY root, const wchar_t* subkey, std::wstring& out_pv) {
    HKEY hk = nullptr;
    if (RegOpenKeyExW(root, subkey, 0, KEY_READ | KEY_WOW64_32KEY, &hk) != ERROR_SUCCESS) {
        if (RegOpenKeyExW(root, subkey, 0, KEY_READ, &hk) != ERROR_SUCCESS) {
            return false;
        }
    }
    wchar_t buf[256]{};
    DWORD bytes = sizeof(buf);
    DWORD type = 0;
    LONG rc = RegQueryValueExW(hk, L"pv", nullptr, &type, reinterpret_cast<LPBYTE>(buf), &bytes);
    RegCloseKey(hk);
    if (rc == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ) && buf[0] != L'\0') {
        out_pv = buf;
        return true;
    }
    return false;
}

std::wstring find_embedded_webview_dll() {
    const wchar_t* client_key =
        L"SOFTWARE\\Microsoft\\EdgeUpdate\\Clients\\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}";
    std::wstring pv;
    std::vector<fs::path> base_dirs;

    auto add_pf_bases = [&](const wchar_t* env_name, const std::wstring& ver) {
        wchar_t pf[MAX_PATH]{};
        DWORD n = GetEnvironmentVariableW(env_name, pf, MAX_PATH);
        if (n > 0 && n < MAX_PATH) {
            base_dirs.push_back(fs::path(pf) / L"Microsoft" / L"EdgeWebView" / L"Application" / ver);
        }
    };

    if (read_reg_pv(HKEY_LOCAL_MACHINE, client_key, pv) || read_reg_pv(HKEY_CURRENT_USER, client_key, pv)) {
        add_pf_bases(L"ProgramFiles(x86)", pv);
        add_pf_bases(L"ProgramFiles", pv);
        wchar_t lad[MAX_PATH]{};
        if (GetEnvironmentVariableW(L"LOCALAPPDATA", lad, MAX_PATH) > 0) {
            base_dirs.push_back(fs::path(lad) / L"Microsoft" / L"EdgeWebView" / L"Application" / pv);
        }
    }

    // Fallback scan of standard EdgeWebView Application folder if registry key differed
    for (const wchar_t* env_name : {L"ProgramFiles(x86)", L"ProgramFiles"}) {
        wchar_t pf[MAX_PATH]{};
        if (GetEnvironmentVariableW(env_name, pf, MAX_PATH) > 0) {
            fs::path app_dir = fs::path(pf) / L"Microsoft" / L"EdgeWebView" / L"Application";
            std::error_code ec;
            if (fs::exists(app_dir, ec) && fs::is_directory(app_dir, ec)) {
                for (const auto& entry : fs::directory_iterator(app_dir, ec)) {
                    if (entry.is_directory(ec)) {
                        base_dirs.push_back(entry.path());
                    }
                }
            }
        }
    }

    std::error_code ec;
    for (const auto& b : base_dirs) {
        fs::path dll = b / L"EBWebView" / L"x64" / L"EmbeddedBrowserWebView.dll";
        if (fs::exists(dll, ec)) return dll.wstring();
    }
    return {};
}

void enable_dpi_awareness() {
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    if (u32) {
        using FnSetCtx = BOOL(WINAPI*)(HANDLE);
        auto fn_ctx = reinterpret_cast<FnSetCtx>(
            reinterpret_cast<void(*)()>(GetProcAddress(u32, "SetProcessDpiAwarenessContext")));
        // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 == ((DPI_AWARENESS_CONTEXT)-4)
        if (fn_ctx && fn_ctx(reinterpret_cast<HANDLE>(static_cast<intptr_t>(-4)))) return;
        // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE == ((DPI_AWARENESS_CONTEXT)-3)
        if (fn_ctx && fn_ctx(reinterpret_cast<HANDLE>(static_cast<intptr_t>(-3)))) return;
    }
    SetProcessDPIAware();
}

void enable_dark_title_bar(HWND hwnd) {
    HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    if (!dwm) return;
    using FnDwmSetWindowAttribute = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
    auto fn = reinterpret_cast<FnDwmSetWindowAttribute>(
        reinterpret_cast<void(*)()>(GetProcAddress(dwm, "DwmSetWindowAttribute")));
    if (fn) {
        BOOL dark = TRUE;
        if (FAILED(fn(hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof(dark)))) {
            fn(hwnd, 19, &dark, sizeof(dark));
        }
    }
    FreeLibrary(dwm);
}

struct HostState {
    HWND hwnd = nullptr;
    std::wstring url;
    ICoreWebView2Controller* controller = nullptr;
    ICoreWebView2* webview = nullptr;
    bool init_failed = false;
};

class ControllerCompletedHandler final : public ICoreWebView2CreateCoreWebView2ControllerCompletedHandler {
public:
    explicit ControllerCompletedHandler(HostState* state) : state_(state) {}

    ULONG STDMETHODCALLTYPE AddRef() override { return ++ref_; }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG r = --ref_;
        if (r == 0) delete this;
        return r;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (riid == IID_IUnknown || riid == IID_ICoreWebView2CreateCoreWebView2ControllerCompletedHandler) {
            *ppv = static_cast<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, ICoreWebView2Controller* controller) override {
        if (FAILED(result) || !controller || !state_ || !IsWindow(state_->hwnd)) {
            if (state_) {
                state_->init_failed = true;
                if (state_->hwnd) PostMessageW(state_->hwnd, WM_APP_WEBVIEW_FAILED, 0, 0);
            }
            return S_OK;
        }

        state_->controller = controller;
        controller->AddRef();

        RECT bounds{};
        GetClientRect(state_->hwnd, &bounds);
        controller->put_Bounds(bounds);
        controller->put_IsVisible(TRUE);

        ICoreWebView2* wv = nullptr;
        if (SUCCEEDED(controller->get_CoreWebView2(&wv)) && wv) {
            state_->webview = wv;
            ICoreWebView2Settings* settings = nullptr;
            if (SUCCEEDED(wv->get_Settings(&settings)) && settings) {
                settings->put_IsStatusBarEnabled(FALSE);
                settings->put_AreDefaultScriptDialogsEnabled(TRUE);
                settings->Release();
            }
            wv->Navigate(state_->url.c_str());
        }
        return S_OK;
    }

private:
    std::atomic<ULONG> ref_{1};
    HostState* state_;
};

class EnvironmentCompletedHandler final : public ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler {
public:
    explicit EnvironmentCompletedHandler(HostState* state) : state_(state) {}

    ULONG STDMETHODCALLTYPE AddRef() override { return ++ref_; }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG r = --ref_;
        if (r == 0) delete this;
        return r;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (riid == IID_IUnknown || riid == IID_ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler) {
            *ppv = static_cast<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, ICoreWebView2Environment* env) override {
        if (FAILED(result) || !env || !state_ || !IsWindow(state_->hwnd)) {
            if (state_) {
                state_->init_failed = true;
                if (state_->hwnd) PostMessageW(state_->hwnd, WM_APP_WEBVIEW_FAILED, 0, 0);
            }
            return S_OK;
        }
        auto* ctrl_cb = new ControllerCompletedHandler(state_);
        HRESULT hr = env->CreateCoreWebView2Controller(state_->hwnd, ctrl_cb);
        ctrl_cb->Release();
        if (FAILED(hr)) {
            state_->init_failed = true;
            PostMessageW(state_->hwnd, WM_APP_WEBVIEW_FAILED, 0, 0);
        }
        return S_OK;
    }

private:
    std::atomic<ULONG> ref_{1};
    HostState* state_;
};

LRESULT CALLBACK host_wnd_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* state = reinterpret_cast<HostState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_SIZE:
            if (state && state->controller) {
                RECT rc{};
                GetClientRect(hwnd, &rc);
                state->controller->put_Bounds(rc);
            }
            return 0;
        case WM_DPICHANGED:
            if (lParam) {
                const RECT* suggested = reinterpret_cast<const RECT*>(lParam);
                SetWindowPos(hwnd, nullptr,
                             suggested->left, suggested->top,
                             suggested->right - suggested->left,
                             suggested->bottom - suggested->top,
                             SWP_NOZORDER | SWP_NOACTIVATE);
            }
            return 0;
        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;
        case WM_APP_WEBVIEW_FAILED:
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            if (state) {
                if (state->webview) {
                    state->webview->Release();
                    state->webview = nullptr;
                }
                if (state->controller) {
                    state->controller->Close();
                    state->controller->Release();
                    state->controller = nullptr;
                }
            }
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

}  // namespace

bool run_webview2_window(const std::string& url,
                         const std::string& title,
                         const std::string& user_data_dir) {
    enable_dpi_awareness();
    std::wstring dll_path = find_embedded_webview_dll();
    if (dll_path.empty()) return false;

    HMODULE wv_mod = LoadLibraryExW(dll_path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!wv_mod) return false;

    using FnCreateEnvInternal = HRESULT(STDMETHODCALLTYPE*)(
        bool check_running_instance,
        int runtime_type,
        PCWSTR user_data_folder,
        IUnknown* environment_options,
        ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler* created_handler);

    auto create_env = reinterpret_cast<FnCreateEnvInternal>(
        reinterpret_cast<void(*)()>(GetProcAddress(wv_mod, "CreateWebViewEnvironmentWithOptionsInternal")));
    if (!create_env) {
        FreeLibrary(wv_mod);
        return false;
    }

    HRESULT com_hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    bool uninit_com = SUCCEEDED(com_hr);

    HINSTANCE hinst = GetModuleHandleW(nullptr);
    HICON icon_big = static_cast<HICON>(LoadImageW(hinst, MAKEINTRESOURCEW(1), IMAGE_ICON, 48, 48, LR_DEFAULTCOLOR));
    HICON icon_small = static_cast<HICON>(LoadImageW(hinst, MAKEINTRESOURCEW(1), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR));
    HBRUSH bg_brush = CreateSolidBrush(RGB(13, 18, 23));

    const wchar_t* cls_name = L"ChessStudioWebView2Window";
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = host_wnd_proc;
    wc.hInstance = hinst;
    wc.hIcon = icon_big;
    wc.hIconSm = icon_small;
    wc.hCursor = LoadCursorA(nullptr, IDC_ARROW);
    wc.hbrBackground = bg_brush;
    wc.lpszClassName = cls_name;
    RegisterClassExW(&wc);

    int scr_w = GetSystemMetrics(SM_CXSCREEN);
    int scr_h = GetSystemMetrics(SM_CYSCREEN);
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    UINT dpi = 96;
    if (u32) {
        using FnGetSysDpi = UINT(WINAPI*)();
        auto fn_dpi = reinterpret_cast<FnGetSysDpi>(
            reinterpret_cast<void(*)()>(GetProcAddress(u32, "GetDpiForSystem")));
        if (fn_dpi) dpi = fn_dpi();
    }
    int target_w = MulDiv(1440, static_cast<int>(dpi), 96);
    int target_h = MulDiv(920, static_cast<int>(dpi), 96);
    int win_w = std::min(target_w, std::max(MulDiv(980, static_cast<int>(dpi), 96), scr_w - 60));
    int win_h = std::min(target_h, std::max(MulDiv(680, static_cast<int>(dpi), 96), scr_h - 60));
    int win_x = std::max(0, (scr_w - win_w) / 2);
    int win_y = std::max(0, (scr_h - win_h) / 2);

    std::wstring wtitle = utf8_to_wide(title);
    HWND hwnd = CreateWindowExW(
        0,
        cls_name,
        wtitle.c_str(),
        WS_OVERLAPPEDWINDOW,
        win_x, win_y, win_w, win_h,
        nullptr, nullptr, hinst, nullptr);

    if (!hwnd) {
        DeleteObject(bg_brush);
        if (uninit_com) CoUninitialize();
        FreeLibrary(wv_mod);
        return false;
    }

    enable_dark_title_bar(hwnd);

    HostState state;
    state.hwnd = hwnd;
    state.url = utf8_to_wide(url);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&state));

    std::error_code ec;
    fs::create_directories(user_data_dir, ec);
    std::wstring wdata = utf8_to_wide(user_data_dir);

    auto* env_cb = new EnvironmentCompletedHandler(&state);
    HRESULT hr = create_env(false, 0, wdata.c_str(), nullptr, env_cb);
    env_cb->Release();

    if (FAILED(hr)) {
        DestroyWindow(hwnd);
        DeleteObject(bg_brush);
        if (uninit_com) CoUninitialize();
        FreeLibrary(wv_mod);
        return false;
    }

    ShowWindow(hwnd, SW_SHOWNORMAL);
    UpdateWindow(hwnd);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    UnregisterClassW(cls_name, hinst);
    DeleteObject(bg_brush);
    (void)uninit_com;
    return !state.init_failed;
}

}  // namespace cs
