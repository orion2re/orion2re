#pragma once

#include <cstdio>
#include <filesystem>
#include <iterator>
#include <string>
#include <system_error>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace file_io {
    inline std::filesystem::path Path(const std::string& text) {
        return std::filesystem::path(std::u8string(text.begin(), text.end()));
    }

    inline std::string Text(const std::filesystem::path& path) {
        const auto text = path.u8string();
        return std::string(text.begin(), text.end());
    }

    inline bool Plain_Output(const std::filesystem::path& path, bool directory) {
        namespace fs = std::filesystem;
        std::error_code error;
        const auto status = fs::symlink_status(path, error);
        if (status.type() == fs::file_type::not_found && (!error || error == std::errc::no_such_file_or_directory)) return true;
        if (error || (directory ? !fs::is_directory(status) : !fs::is_regular_file(status))) return false;
#if defined(_WIN32)
        const DWORD attributes = GetFileAttributesW(path.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0) return false;
#endif
        return directory || (fs::hard_link_count(path, error) == 1 && !error);
    }

    // The root itself may be a user-redirected location.
    inline bool Plain_Output_Path(const std::filesystem::path& root,
        const std::filesystem::path& relative,
        bool directory) {
        if (relative.empty() || relative.has_root_path()) return false;
        auto path = root;
        for (auto part = relative.begin(); part != relative.end(); ++part) {
            if (part->empty() || *part == "." || *part == "..") return false;
            path /= *part;
            if (!Plain_Output(path, std::next(part) != relative.end() || directory)) return false;
        }
        return true;
    }

    inline FILE* Open(const char* path, const char* mode) {
#if defined(_WIN32)
        const std::string text = mode;
        return _wfopen(Path(path).c_str(), std::wstring(text.begin(), text.end()).c_str());
#else
        return std::fopen(path, mode);
#endif
    }

    inline int Remove(const char* path) {
#if defined(_WIN32)
        return _wremove(Path(path).c_str());
#else
        return std::remove(path);
#endif
    }
} // namespace file_io
