#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "startup/platform_services.h"

namespace startup {
    struct s_game_fingerprint {
        const char* name;
        const char* patch_sha256;
        const char* fonts_sha256;
    };

    struct s_game_validation {
        bool usable = false;
        std::filesystem::path legacy_cd_directory;
        std::string profile;
        std::string patch_sha256;
        std::string fonts_sha256;
        std::string diagnostic;
    };

    s_game_validation Validate_Game(const std::filesystem::path& directory,
        const std::vector<s_game_fingerprint>& fingerprints = {},
        bool allow_cd = true);
    bool Resolve_Game_Layout(const std::filesystem::path& selection,
        std::filesystem::path* directory,
        s_game_validation* validation);

    struct s_game_candidate {
        std::filesystem::path directory;
        std::string source;
    };

    struct s_detected_game {
        std::filesystem::path directory;
        std::string source;
        s_game_validation validation;
    };

    struct s_game_detector {
        const char* name;
        void (*collect)(const s_platform_context* context, std::vector<s_game_candidate>* candidates);
    };

    void Collect_Steam_Candidates(const s_platform_context* context, std::vector<s_game_candidate>* candidates);
    void Collect_Gog_Candidates(const s_platform_context* context, std::vector<s_game_candidate>* candidates);
    void Collect_Heroic_Candidates(const s_platform_context* context, std::vector<s_game_candidate>* candidates);
    std::vector<s_detected_game> Discover_Games(const s_platform_context* context,
        const std::vector<s_game_detector>& detectors,
        const std::vector<s_game_fingerprint>& fingerprints = {});
    std::vector<s_game_detector> Default_Game_Detectors();

} // namespace startup
