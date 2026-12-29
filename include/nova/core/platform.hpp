// include/nova/core/platform.hpp
//
// Cross-platform abstraction layer for NovaMenuFramework.
// Provides OS detection, portable paths, and file/directory operations.

#pragma once

#include <string>
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <sstream>

#ifdef _WIN32
// Windows: include only Win32 headers (no POSIX assumptions).
#include <windows.h>
#include <shlobj.h>
#else
// Linux/POSIX: include only POSIX headers.
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#endif

namespace nova::platform {

// ---------------------------------------------------------------------------
// OS Detection
// ---------------------------------------------------------------------------

inline bool isWindows() {
#ifdef _WIN32
    return true;
#else
    return false;
#endif
}

inline bool isLinux() {
#ifndef _WIN32
    return true;
#else
    return false;
#endif
}

// ---------------------------------------------------------------------------
// Portable Path Utilities
// ---------------------------------------------------------------------------

inline std::string get_separator() {
#ifdef _WIN32
    return "\\";
#else
    return "/";
#endif
}

inline std::string join_paths(const std::string& a, const std::string& b) {
    // Use std::filesystem for canonical path joining.
    return (std::filesystem::path(a) / std::filesystem::path(b)).string();
}

// ---------------------------------------------------------------------------
// Executable Directory Resolution
// ---------------------------------------------------------------------------

#ifdef _WIN32
inline std::wstring utf8_to_wide(const std::string& utf8);
inline std::string wide_to_utf8(const std::wstring& wide);

inline std::string get_executable_dir() {
    // Get the full path of this module (the .exe or .dll).
    wchar_t module_path[MAX_PATH] = {};
    if (GetModuleFileNameW(nullptr, module_path, ARRAYSIZE(module_path))) {
        std::wstring wstr(module_path);
        std::string utf8 = wide_to_utf8(wstr);
        // Strip the executable filename to get the directory.
        std::filesystem::path fsPath(utf8);
        if (fsPath.has_parent_path()) {
            return fsPath.parent_path().string();
        }
    }
    return ".";
}

inline std::string get_font_dir() {
    // Fonts are stored alongside the executable in Story Mode builds.
    return get_executable_dir();
}
#else
inline std::string get_executable_dir() {
    // On Linux, use /proc/self/exe for reliable resolution.
    char path[4096] = {};
    ssize_t len = readlink("/proc/self/exe", path, sizeof(path) - 1);
    if (len > 0) {
        path[len] = '\0';
        std::filesystem::path fsPath(path);
        if (fsPath.has_parent_path()) {
            return fsPath.parent_path().string();
        }
    }
    return ".";
}

inline std::string get_font_dir() {
    // On Linux, fonts are stored alongside the executable.
    return get_executable_dir();
}
#endif

// ---------------------------------------------------------------------------
// Forward Declarations (needed because inline functions call each other)
// ---------------------------------------------------------------------------

inline bool directory_exists(const std::string& path);

#ifdef _WIN32
inline std::wstring utf8_to_wide(const std::string& utf8);
inline std::string wide_to_utf8(const std::wstring& wide);
#endif

// ---------------------------------------------------------------------------
// Configuration Directory Resolution
// ---------------------------------------------------------------------------

inline std::string get_config_dir() {
#ifdef _WIN32
    // Windows: use SHGetKnownFolderPath(Folder_RoamingAppData) for %APPDATA%.
    PWSTR path_ptr = nullptr;
    HRESULT hr = SHGetKnownFolderPath(
        FOLDERID_RoamingAppData, 0, nullptr, &path_ptr);
    if (SUCCEEDED(hr) && path_ptr) {
        std::string appdata = wide_to_utf8(std::wstring(path_ptr));
        CoTaskMemFree(path_ptr);
        return appdata + "\\NovaMenu";
    }
    // Fallback: raw environment variable.
    wchar_t appdata_w[MAX_PATH] = {};
    if (GetEnvironmentVariableW(L"APPDATA", appdata_w, ARRAYSIZE(appdata_w))) {
        return wide_to_utf8(std::wstring(appdata_w)) + "\\NovaMenu";
    }
    // Final fallback: ProgramData.
    return "C:\\ProgramData\\NovaMenu";
#else
    // Linux: ~/.config/NovaMenu (XDG Base Directory spec).
    const char* home = getenv("HOME");
    if (home) {
        std::string config_dir = std::string(home) + "/.config/NovaMenu";
        if (directory_exists(config_dir)) return config_dir;
    }
    // Fallback: XDG_CONFIG_HOME if set.
    const char* xdg_config = getenv("XDG_CONFIG_HOME");
    if (xdg_config) {
        std::string config_dir = std::string(xdg_config) + "/NovaMenu";
        if (directory_exists(config_dir)) return config_dir;
    }
    return "./NovaMenu";
#endif
}

inline std::string get_log_dir() {
    return join_paths(get_config_dir(), "logs");
}

inline std::string get_save_dir() {
    return join_paths(get_config_dir(), "profiles");
}

// ---------------------------------------------------------------------------
// File / Directory Operations
// ---------------------------------------------------------------------------

inline bool directory_exists(const std::string& path) {
    return std::filesystem::exists(path) && std::filesystem::is_directory(path);
}

inline bool file_exists(const std::string& path) {
    return std::filesystem::exists(path) && std::filesystem::is_regular_file(path);
}

inline bool create_directory(const std::string& path) {
    std::error_code ec;
    return std::filesystem::create_directories(path, ec) || !ec;
}

inline bool create_directories_recursive(const std::string& path) {
    return create_directory(path);
}

inline bool delete_file(const std::string& path) {
    std::error_code ec;
    return std::filesystem::remove(path, ec);
}

inline bool copy_file(const std::string& src, const std::string& dst) {
    std::error_code ec;
    return std::filesystem::copy_file(src, dst, std::filesystem::copy_options::overwrite_existing, ec);
}

inline bool move_file(const std::string& src, const std::string& dst) {
#ifdef _WIN32
    // On Windows, use MoveFileExW with MOVEFILE_REPLACE_EXISTING to handle
    // overwriting files that may be in use (e.g., config backups).
    std::wstring w_src = utf8_to_wide(src);
    std::wstring w_dst = utf8_to_wide(dst);
    return MoveFileExW(w_src.c_str(), w_dst.c_str(), MOVEFILE_REPLACE_EXISTING) != FALSE;
#else
    // On POSIX, std::filesystem::rename is sufficient.
    std::error_code ec;
    std::filesystem::rename(src, dst, ec);
    return !ec;
#endif
}

inline bool write_text_file(const std::string& path, const std::string& content) {
    std::ofstream ofs(path, std::ios::out | std::ios::trunc);
    if (!ofs.is_open()) return false;
    ofs << content;
    return ofs.good();
}

inline std::string read_text_file(const std::string& path) {
    std::ifstream ifs(path);
    if (!ifs.is_open()) return "";
    return std::string((std::istreambuf_iterator<char>(ifs)),
                       std::istreambuf_iterator<char>());
}

inline bool write_binary_file(const std::string& path, const void* data, size_t size) {
    std::ofstream ofs(path, std::ios::out | std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) return false;
    ofs.write(static_cast<const char*>(data), static_cast<std::streamsize>(size));
    return ofs.good();
}

inline bool read_binary_file(const std::string& path, std::vector<char>& out) {
    std::ifstream ifs(path, std::ios::in | std::ios::binary);
    if (!ifs.is_open()) return false;
    out.assign(std::istreambuf_iterator<char>(ifs), std::istreambuf_iterator<char>());
    return ifs.good();
}

// ---------------------------------------------------------------------------
// Directory Listing
// ---------------------------------------------------------------------------

inline std::vector<std::string> list_directory(const std::string& path) {
    std::vector<std::string> entries;
    if (!directory_exists(path)) return entries;

    for (const auto& entry : std::filesystem::directory_iterator(path)) {
        entries.push_back(entry.path().filename().string());
    }
    std::sort(entries.begin(), entries.end());
    return entries;
}

inline std::vector<std::string> list_files(const std::string& path, const std::string& extension) {
    std::vector<std::string> files;
    if (!directory_exists(path)) return files;

    for (const auto& entry : std::filesystem::directory_iterator(path)) {
        if (entry.is_regular_file() && entry.path().extension().string() == extension) {
            files.push_back(entry.path().filename().string());
        }
    }
    std::sort(files.begin(), files.end());
    return files;
}

// ---------------------------------------------------------------------------
// Platform-Specific Helpers
// ---------------------------------------------------------------------------

#ifdef _WIN32
inline std::wstring utf8_to_wide(const std::string& utf8) {
    if (utf8.empty()) return L"";
    int size_needed = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), nullptr, 0);
    if (size_needed <= 0) return L"";
    std::wstring wide(size_needed, 0);
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), &wide[0], size_needed);
    // Null-terminate (size_needed includes the null terminator).
    return wide;
}

inline std::string wide_to_utf8(const std::wstring& wide) {
    if (wide.empty()) return "";
    int size_needed = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    if (size_needed <= 0) return "";
    std::string utf8(size_needed, 0);
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), static_cast<int>(wide.size()), &utf8[0], size_needed, nullptr, nullptr);
    return utf8;
}
#endif

} // namespace nova::platform
