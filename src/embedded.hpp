#pragma once

#include <string_view>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace cs {

inline constexpr int RES_INDEX_HTML = 101;
inline constexpr int RES_STYLES_CSS = 102;
inline constexpr int RES_BOARD_JS = 103;
inline constexpr int RES_APP_JS = 104;
inline constexpr int RES_WORLD_MAP_SVG = 105;
inline constexpr int RES_APP_ICON_PNG = 106;
inline constexpr int RES_APP_ICO = 107;

inline constexpr int RES_OPENINGS_A = 201;
inline constexpr int RES_OPENINGS_B = 202;
inline constexpr int RES_OPENINGS_C = 203;
inline constexpr int RES_OPENINGS_D = 204;
inline constexpr int RES_OPENINGS_E = 205;

inline constexpr int RES_ENDGAMES_JSON = 301;
inline constexpr int RES_MAIA_1500 = 302;

inline std::string_view get_embedded_resource(int res_id) {
#ifdef _WIN32
    HRSRC hr = FindResourceA(nullptr, MAKEINTRESOURCEA(res_id), RT_RCDATA);
    if (!hr) return {};
    HGLOBAL hg = LoadResource(nullptr, hr);
    if (!hg) return {};
    DWORD sz = SizeofResource(nullptr, hr);
    const char* ptr = static_cast<const char*>(LockResource(hg));
    if (!ptr || sz == 0) return {};
    return std::string_view(ptr, sz);
#else
    (void)res_id;
    return {};
#endif
}

inline std::string_view get_embedded_web_file(std::string_view path) {
    if (path == "/" || path == "/index.html") return get_embedded_resource(RES_INDEX_HTML);
    if (path == "/styles.css") return get_embedded_resource(RES_STYLES_CSS);
    if (path == "/board.js") return get_embedded_resource(RES_BOARD_JS);
    if (path == "/app.js") return get_embedded_resource(RES_APP_JS);
    if (path == "/world-map.svg") return get_embedded_resource(RES_WORLD_MAP_SVG);
    if (path == "/app-icon.png") return get_embedded_resource(RES_APP_ICON_PNG);
    if (path == "/favicon.ico") return get_embedded_resource(RES_APP_ICO);
    return {};
}

}  // namespace cs
