#pragma once

#include <string>

namespace cs {

// Launches a native Win32 window hosting Edge WebView2 pointed at url.
// Blocks until the window closes. Returns false if WebView2 Runtime is unavailable.
bool run_webview2_window(const std::string& url,
                         const std::string& title,
                         const std::string& user_data_dir);

}  // namespace cs
