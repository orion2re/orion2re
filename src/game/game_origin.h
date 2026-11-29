#pragma once

#include <cstdint>

struct s_player;
namespace SERIAL {
    class Reader_;
    class Writer_;
} // namespace SERIAL

namespace game_origin {
    struct s_date {
        uint16_t year = 0;
        uint8_t month = 0;
        uint8_t day = 0;
    };

    inline constexpr uint32_t PLAYER_NAMES_CAPACITY = 161;
    inline constexpr uint32_t SERIALIZED_SIZE = 4 + PLAYER_NAMES_CAPACITY;

    struct s_origin {
        s_date date;
        char player_names[PLAYER_NAMES_CAPACITY] = {};
    };

    extern s_origin state;

    bool Valid_Date(s_date date);
    s_date Local_Date();
    s_origin Capture(const s_player* players, int count, s_date date);
    void Write(SERIAL::Writer_* writer, const s_origin* origin);
    bool Read(SERIAL::Reader_* reader, s_origin* origin);
} // namespace game_origin
