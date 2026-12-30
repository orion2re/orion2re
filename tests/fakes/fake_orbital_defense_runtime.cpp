#include "pch.h"
#include "../fixtures/star_roster.h"
#include "../fixtures/colony_roster.h"
#include "../fixtures/planet_roster.h"

#include <string>
#include <vector>

#include "doctest/doctest.h"

namespace {
    AIDATA::s_state ai;
    int16_t preferred_station;
    bool can_build_large_ships;
} // namespace

namespace MOX {
    s_ship_node ship_node[MAX_SHIPS];
}

namespace AIBUILD {

    int16_t Player_War_Level(game::s_game_state*, game::id_player) {
        return 1;
    }
    int16_t __cdecl Industry_Worth(const s_colony&) {
        return 100;
    }
    bool __cdecl Colony_Is_Conquered(game::s_game_state*, s_colony*) {
        return false;
    }
    s_opponent_view Opponents(const game::s_game_state&, int16_t) { return {}; }

    int16_t __cdecl Mean_Ship_Strength(const s_opponent_view*, const AIDATA::s_ship_assessment*, const AIDATA::s_empire_assessment*, const s_ship_data*) {
        return 1;
    }
    int16_t __cdecl Refit_Cost(const s_player*, const s_ship_design*, const s_ship_design*) {
        return 100;
    }

    void Build_Production_Context(AIDATA::s_state*, game::s_game_state*, game::id_colony, const s_colony*, int32_t, production_rules::s_context* context) {
        *context = {};
    }

    void __cdecl Force_Produce(game::s_game_state* state, game::id_colony* queue, uint32_t index, int32_t* count, game::colony_product product) {
        DOCTEST_REQUIRE(*count == 1);
        DOCTEST_REQUIRE(index == 0);
        state->colonies.at(queue[index]).producing[0] = product;
        --*count;
    }
} // namespace AIBUILD

namespace DESIGN {
    int16_t Calculate_Design(const game::s_game_state&, game::id_player, s_ship_design* design, uint8_t*) {
        return design->cost;
    }
}

namespace TEST_ORBITAL_DEFENSE {
    game::s_game_state* World_() {
        return &game::current_state;
    }
    AIDATA::s_state* State_() {
        return &ai;
    }
    std::vector<std::string> printed;
    uint16_t station_weights[3];
    int choice_calls;
    std::vector<const s_colony*> priced_colonies;

    void Reset_(int16_t preferred, bool large_ships) {
        memset(MOX::ship_node, 0xff, sizeof(MOX::ship_node));
        test_colonies::Reset(2);
        test_planets::Reset(2);
        test_stars::Reset(1);
        memset(game::current_state.players.data(), 0, sizeof(s_player) * MAX_PLAYERS);
        ai = {};
        memset(station_weights, 0, sizeof(station_weights));
        preferred_station = preferred;
        can_build_large_ships = large_ships;
        choice_calls = 0;
        priced_colonies.clear();
        printed.clear();
        test_colonies::Record(0).owner = legacy_world::Decode_Player_Slot(0);
        test_colonies::Record(0).planet_id = game::id_planet{0};
        test_colonies::Record(0).n_pops = 10;
        test_colonies::Record(0).producing[0] = COLONY_PRODUCTION_NONE;
        test_colonies::Record(1).planet_id = game::id_planet{1};
        game::current_state.players[0].ship_range = 4;
        game::current_state.players[0].ship_speed = 2;
        game::current_state.players[0].tech_applications[TECH_APP_STAR_BASE] = TECH_RESEARCH_STATUS_RESEARCHED;
        game::current_state.players[0].tech_applications[TECH_APP_BATTLESTATION] = TECH_RESEARCH_STATUS_RESEARCHED;
        game::current_state.players[0].tech_applications[TECH_APP_STAR_FORTRESS] = TECH_RESEARCH_STATUS_RESEARCHED;
        ai.players[0].build.combat_strength.total = 0;
        ai.players[0].build.combat_strength.additional_wanted = 100;
        AIBUILD::rules.strategic.emergency_defense.enabled = false;
        AIBUILD::rules.strategic.expansion.enabled = false;
        AIBUILD::rules.strategic.economic_emergency.enabled = false;
        AIBUILD::rules.strategic.allocation = {};
        AIBUILD::rules.strategic.allocation.candidates[0].enabled = true;
        AIBUILD::rules.strategic.allocation.candidates[0].weight.base = 1;
        AIBUILD::rules.strategic.allocation.candidates[0].weight.clamp.maximum = INT32_MAX;
        TECHDATA::buildings[BUILDING_STAR_BASE].name = const_cast<char*>("Star Base");
        TECHDATA::buildings[BUILDING_BATTLESTATION].name = const_cast<char*>("Battlestation");
        TECHDATA::buildings[BUILDING_STAR_FORTRESS].name = const_cast<char*>("Star Fortress");
        TECHDATA::buildings[BUILDING_MISSILE_BASE].name = const_cast<char*>("Missile Base");
    }
} // namespace TEST_ORBITAL_DEFENSE

namespace RUSS {
    std::optional<uint32_t> Choose_Weighted_Index_U32(game::s_game_state& world, const uint32_t* weights, uint32_t count) {
        int16_t choice = Get_Weighted_Choice_Int(world, weights, (int16_t)count);
        return choice < 0 ? std::nullopt : std::optional<uint32_t>{(uint32_t)choice};
    }

    std::optional<uint32_t> Choose_Weighted_Index_U16(game::s_game_state& world, const uint16_t* weights, uint32_t count) {
        int16_t choice = Get_Weighted_Choice_Short(world, weights, (int16_t)count);
        return choice < 0 ? std::nullopt : std::optional<uint32_t>{(uint32_t)choice};
    }

    void __cdecl Mox_Update() {}

    int16_t Get_Weighted_Choice_Int(game::s_game_state&, const uint32_t* weights, int16_t count) {
        DOCTEST_REQUIRE(count == 6);
        for (int16_t i = 0; i < count; ++i) if (weights[i] != 0) return i;
        return -1;
    }

    int16_t Get_Weighted_Choice_Short(game::s_game_state&, const uint16_t* weights, int16_t count) {
        DOCTEST_REQUIRE(count == 9);
        ++TEST_ORBITAL_DEFENSE::choice_calls;
        for (int i = 0; i < 3; ++i) TEST_ORBITAL_DEFENSE::station_weights[i] = weights[i + 6];
        // Never force an ineligible outcome: defer if the preferred station has no weight.
        return weights[preferred_station] != 0 ? preferred_station : -1;
    }
} // namespace RUSS

namespace COLCALC {
    bool Colony_Is_Blockaded(const game::s_game_state&, const s_colony*) {
        return false;
    }
    bool __cdecl Colony_Can_Build_Large_Ships(s_colony*) {
        return can_build_large_ships;
    }
    int32_t Colony_Product_Cost(const game::s_game_state&, const s_colony* colony, game::colony_product) {
        TEST_ORBITAL_DEFENSE::priced_colonies.push_back(colony);
        return 100;
    }
    void Do_Player_Colony_Calculations(game::s_game&, game::id_player, int16_t) {}

    void Recalculate_Colony_And_Player(game::s_game&, game::id_colony, int16_t) {}
} // namespace COLCALC

namespace EVENTS {
    int16_t Event_Check_Space_Anomaly(const game::s_game_state&, game::id_colony) {
        return 0;
    }
} // namespace EVENTS

namespace AIMOVE {
    std::optional<game::id_planet> Best_Uncolonized_Undestined_Planet(AIDATA::s_state*, game::s_game_state&, int16_t, int16_t, game::id_player) {
        return std::nullopt;
    }
} // namespace AIMOVE

namespace INITSHIP {
    void Load_Doom_Star_Ship_Design(game::s_game_state&, game::id_player, s_ship_design*, bool, int16_t, int32_t, int16_t) {
        DOCTEST_FAIL("Unexpected Doom Star design request");
    }
    void Load_Transport_Ship_Design(const game::s_game_state&, game::id_player, s_ship_design*) {
        DOCTEST_FAIL("Unexpected transport design request");
    }
} // namespace INITSHIP

namespace OFFICER {
    void __cdecl Move_Officer_To_Pool(game::id_leader) {
        DOCTEST_FAIL("Unexpected officer transfer");
    }
    void Move_Officer_To_Pool(game::s_game_state& world, game::id_leader leader) {
        auto& officer = world.leaders.at(leader.id);
        officer.status = 0;
        officer.Clear_Location();
    }
} // namespace OFFICER

namespace fonts {
    void __cdecl Print(int16_t, int16_t, const char* text) {
        TEST_ORBITAL_DEFENSE::printed.emplace_back(text);
    }
    int16_t __cdecl Get_String_Width(const char* text) {
        return static_cast<int16_t>(strlen(text));
    }
} // namespace fonts

namespace MISC {
    int16_t __cdecl Get_Font_Style() {
        return 1;
    }
} // namespace MISC
