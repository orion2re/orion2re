#pragma once

#include <cstddef>
#include <array>
#include <string>

#include "game/serialization.h"

namespace game { struct s_game; struct s_session_state; }
namespace game_origin { struct s_origin; }

namespace SAVEGAME {
    inline constexpr uint32_t LEGACY_HEADER = 0xE0;
    inline constexpr uint32_t VERSIONED_HEADER = 0xE1;
    inline constexpr uint16_t GAME_ORIGIN_VERSION = 8;
    inline constexpr uint16_t CURRENT_VERSION = SERIAL::KEYED_STATE_VERSION;
    inline constexpr std::size_t LEGACY_UNUSED_ANTARAN_BYTES = 2 * sizeof(uint16_t);
    inline constexpr uint32_t BUFFER_CAPACITY = 4 * 1024 * 1024;
    inline constexpr size_t SETTINGS_BYTES = 0x229;
    inline constexpr size_t SESSION_SETTINGS_PREFIX_BYTES = 211;
    using t_settings_bytes = std::array<uint8_t, SETTINGS_BYTES>;

    t_settings_bytes Encode_Settings(const s_settings& settings);
    void Decode_Settings(const t_settings_bytes& bytes, s_settings& settings);
    extern bool loaded_config_prompt;
    extern bool auto_backup;
    extern bool auto_backup_player_names;

    struct s_metadata {
        uint32_t header;
        uint16_t version;
        char description[37];
        int32_t stardate;
        int8_t game_type;
        bool has_ship_slot_reservations = false;
    };

    bool Write_Game(SERIAL::Writer_* writer, const char* description, uint32_t random_seed, std::string* error_text = nullptr);
    bool Write_Game(const game::s_game& game, const game::s_session_state& session,
        const s_settings& settings, const game_origin::s_origin& origin,
        SERIAL::Writer_* writer, const char* description, uint32_t random_seed, std::string* error_text = nullptr);
    bool Read_Game(SERIAL::Reader_* reader, s_metadata* metadata, s_settings* saved_settings, uint32_t* random_seed, std::string* error_text = nullptr);
    std::string Consume_Loaded_Config_Message();
    int16_t Convert_Legacy_Ship_Location(int16_t location);
} // namespace SAVEGAME