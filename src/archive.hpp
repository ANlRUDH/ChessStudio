#pragma once

// Minimal archive extraction for the POSIX/Android build (the Windows build uses
// PowerShell Expand-Archive / tar.exe instead and does not compile archive.cpp).
// Needs zlib (part of the Android NDK and every Linux distribution).

#include <string>
#include <vector>

namespace cs::archive {

// Lists the names of all entries in a .zip/.apk file. Empty on error.
std::vector<std::string> zip_list(const std::string& zip_path);

// Extracts a single entry (exact name, e.g. "lib/arm64-v8a/liblc0.so") to dest_file.
bool zip_extract_entry(const std::string& zip_path, const std::string& entry_name, const std::string& dest_file);

// Extracts every regular file into dest_dir (directories are created as needed).
bool zip_extract_all(const std::string& zip_path, const std::string& dest_dir);

// Extracts a .tar or .tar.gz archive (auto-detected) into dest_dir.
bool tar_extract_all(const std::string& tar_path, const std::string& dest_dir);

}  // namespace cs::archive
