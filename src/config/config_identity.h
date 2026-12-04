#ifndef ORION2RE_CONFIG_IDENTITY_H
#define ORION2RE_CONFIG_IDENTITY_H

#include <cstdint>
#include <string>
#include <vector>

#include "config/config_runtime.h"

namespace config {

    inline constexpr std::uint32_t CONFIG_IDENTITY_FORMAT_VERSION = 1;
    inline constexpr std::uint32_t CONFIG_LEGACY_SPARSE_IDENTITY_FORMAT_VERSION = 2;
    inline constexpr std::uint32_t CONFIG_SPARSE_IDENTITY_FORMAT_VERSION = 3;

    bool Build_Canonical_Config_Identity(
        const s_config_snapshot_descriptor* descriptor, const s_config_state* state, std::vector<std::uint8_t>* serialization, std::string* diagnostic);

    // Version 3 binds sparse overrides to the descriptor's path-ordered baseline.
    // Version 2 can still be reconstructed for exact restore of older saves.
    bool Build_Sparse_Config_Identity(const s_config_snapshot_descriptor* descriptor,
        const s_config_state* state, std::vector<uint8_t>* serialization, std::string* diagnostic,
        uint32_t format_version = CONFIG_SPARSE_IDENTITY_FORMAT_VERSION);

} // namespace config

#endif