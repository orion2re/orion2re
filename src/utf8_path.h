#pragma once

#include <filesystem>
#include <string>

namespace startup {
    // Paths cross module boundaries as UTF-8 std::string; std::filesystem needs them as char8_t on every platform.
    inline std::filesystem::path Utf8_To_Path(const std::string& utf8) {
        return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
    }

    inline std::string Path_To_Utf8(const std::filesystem::path& path) {
        const std::u8string text = path.u8string();
        return std::string(text.begin(), text.end());
    }
} // namespace startup
