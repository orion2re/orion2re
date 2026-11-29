#include "pch.h"

#include "game/game_origin.h"
#include "game/serialization.h"

#include <ctime>

namespace game_origin {
    s_origin state;

    bool Valid_Date(s_date date) {
        if (date.year == 0 || date.year > 9999 || date.month < 1 || date.month > 12) return false;
        constexpr uint8_t days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
        const bool leap = date.year % 4 == 0 && (date.year % 100 != 0 || date.year % 400 == 0);
        return date.day >= 1 && date.day <= days[date.month - 1] + (date.month == 2 && leap ? 1 : 0);
    }

    s_date Local_Date() {
        const std::time_t now = std::time(nullptr);
        const std::tm* local = std::localtime(&now);
        if (local == nullptr || local->tm_year < -1899 || local->tm_year > 8099) return {};
        return {static_cast<uint16_t>(local->tm_year + 1900),
            static_cast<uint8_t>(local->tm_mon + 1),
            static_cast<uint8_t>(local->tm_mday)};
    }

    s_origin Capture(const s_player* players, int count, s_date date) {
        static_assert(PLAYER_NAMES_CAPACITY == MAX_PLAYERS * sizeof(s_player::name) + 1);
        s_origin origin;
        origin.date = date;
        if (players == nullptr) return origin;
        size_t length = 0;
        for (int i = 0; i < std::clamp(count, 0, MAX_PLAYERS); ++i) {
            if (players[i].objectives != PLAYER_OBJECTIVE_HUMAN) continue;
            origin.player_names[length++] = '_';
            const size_t start = length;
            for (size_t n = 0; n < sizeof(players[i].name) - 1 && players[i].name[n] != '\0'; ++n) {
                char c = players[i].name[n];
                if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
                if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_') {
                    origin.player_names[length++] = c;
                }
            }
            if (length == start) {
                length += static_cast<size_t>(snprintf(origin.player_names + length,
                    sizeof(origin.player_names) - length,
                    "player%d",
                    i + 1));
            }
        }
        return origin;
    }

    void Write(SERIAL::Writer_* writer, const s_origin* origin) {
        writer->Write_Uint16(origin->date.year);
        writer->Write_Uint8(origin->date.month);
        writer->Write_Uint8(origin->date.day);
        writer->Write_Bytes(origin->player_names, sizeof(origin->player_names));
    }

    bool Read(SERIAL::Reader_* reader, s_origin* origin) {
        s_origin parsed;
        parsed.date.year = reader->Read_Uint16();
        parsed.date.month = reader->Read_Uint8();
        parsed.date.day = reader->Read_Uint8();
        reader->Read_Bytes(parsed.player_names, sizeof(parsed.player_names));
        const bool unknown = parsed.date.year == 0 && parsed.date.month == 0 && parsed.date.day == 0;
        if (reader->Failed() || (!unknown && !Valid_Date(parsed.date)) ||
            parsed.player_names[sizeof(parsed.player_names) - 1] != '\0') return false;
        bool ended = false;
        for (char c : parsed.player_names) {
            if (c == '\0') {
                ended = true;
            } else if (ended || !((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) {
                return false;
            }
        }
        if (parsed.player_names[0] != '\0' && parsed.player_names[0] != '_') return false;
        *origin = parsed;
        return true;
    }
} // namespace game_origin
