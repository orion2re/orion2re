#pragma once

#include <array>
#include <cstdint>
#include <variant>

#include "object_ids.h"
#include "consts.h"
#include "player_bitmap.h"

enum class e_report_type : uint8_t {
    none, own_spy_theft, own_spy_sabotage, enemy_spy_theft,
    enemy_spy_sabotage, artifact_discovery, unrecognized,
};

struct s_report_steal {
    static constexpr auto kind = e_report_type::own_spy_theft;
    game::id_player framed = game::NO_PLAYER;
    game::id_player victim = game::NO_PLAYER;
    int16_t tech_app_id = -1;
    bool operator==(const s_report_steal&) const = default;
};

struct s_report_sabotage {
    static constexpr auto kind = e_report_type::own_spy_sabotage;
    game::id_player framed = game::NO_PLAYER;
    game::id_player victim = game::NO_PLAYER;
    game::id_planet planet_id = game::NO_PLANET;
    uint8_t building_id = 0;
    bool operator==(const s_report_sabotage&) const = default;
};

struct s_report_enemy_steal {
    static constexpr auto kind = e_report_type::enemy_spy_theft;
    game::id_player enemy = game::NO_PLAYER;
    int16_t tech_app_id = -1;
    bool operator==(const s_report_enemy_steal&) const = default;
};

struct s_report_enemy_sabotage {
    static constexpr auto kind = e_report_type::enemy_spy_sabotage;
    game::id_player enemy = game::NO_PLAYER;
    game::id_planet planet_id = game::NO_PLANET;
    uint8_t building_id = 0;
    bool operator==(const s_report_enemy_sabotage&) const = default;
};

struct s_report_artifacts {
    static constexpr auto kind = e_report_type::artifact_discovery;
    game::id_planet planet_id = game::NO_PLANET;
    int16_t tech_app_id = -1;
    bool operator==(const s_report_artifacts&) const = default;
};

struct s_unrecognized_report {
    static constexpr auto kind = e_report_type::unrecognized;
    uint8_t wire_type = 0;
    uint8_t wire_action = 0;
    std::array<uint8_t, 5> wire_payload{};
    bool operator==(const s_unrecognized_report&) const = default;
};

struct s_report {
    // Never-used slots historically serialize a zero recipient word.
    game::id_player recipient{0};
    e_report_type type = e_report_type::none;
    std::variant<std::monostate, s_report_steal, s_report_sabotage, s_report_enemy_steal,
        s_report_enemy_sabotage, s_report_artifacts, s_unrecognized_report> payload;

    bool operator==(const s_report&) const = default;
};

template<class Payload>
s_report Make_Report(game::id_player recipient, Payload payload) {
    return {recipient, Payload::kind, payload};
}

struct s_report_progress {
    game::player_bitmap done_player_reports{};
    game::player_bitmap displayed_msgs{};
    game::player_bitmap displayed_gnn{};
    uint8_t done_colonize_check[BITMAP(MAX_STARS)]{};
    uint8_t something_interesting_happened[MAX_PLAYERS]{};

    bool operator==(const s_report_progress&) const = default;
};
