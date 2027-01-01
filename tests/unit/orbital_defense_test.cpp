#include "pch.h"
#include "game/game_runtime.h"
#include "../fixtures/ship_rows.h"
#include "../fixtures/colony_roster.h"

#include <string>
#include <memory>
#include <vector>

#include "doctest/doctest.h"

namespace TEST_ORBITAL_DEFENSE {
    AIDATA::s_state& State_();
    void Reset_(game::s_game_state& world, int16_t preferred, bool large_ships);
    extern std::vector<std::string> printed;
    extern uint16_t station_weights[3];
    extern int choice_calls;
    extern std::vector<const s_colony*> priced_colonies;
} // namespace TEST_ORBITAL_DEFENSE

namespace {
    const int16_t stations[] = {BUILDING_STAR_BASE, BUILDING_BATTLESTATION, BUILDING_STAR_FORTRESS};
    const char* station_names[] = {"Star Base", "Battlestation", "Star Fortress"};

    void Check_Popup(const s_colony& record, const std::vector<std::string>& expected) {
        TEST_ORBITAL_DEFENSE::printed.clear();
        int16_t line = 0, width = 0, height = 0;
        int16_t measured_count = SYS::Print_Special_Building_Data(record, 0, &line, &width, &height, 10, false);
        DOCTEST_CHECK(TEST_ORBITAL_DEFENSE::printed.empty());
        DOCTEST_CHECK(measured_count == expected.size());
        const int16_t measured_line = line;
        line = 0;
        int16_t drawn_count = SYS::Print_Special_Building_Data(record, 0, &line, &width, &height, 10, true);
        DOCTEST_CHECK(drawn_count == measured_count);
        DOCTEST_CHECK(line == measured_line);
        DOCTEST_CHECK(TEST_ORBITAL_DEFENSE::printed == expected);
    }
} // namespace

DOCTEST_TEST_CASE("system summaries count visible ship roles and clamp oversized hulls") {
    game::s_game_state world;
    TEST_ORBITAL_DEFENSE::Reset_(world, 7, true);
    auto rows = test_ships::Rows(world);
    const uint8_t types[] = {SHIP_TYPE_COMBAT, SHIP_TYPE_COLONY, SHIP_TYPE_OUTPOST, SHIP_TYPE_TRANSPORT, SHIP_TYPE_COMBAT};
    for (int16_t i = 0; i < 5; ++i) {
        rows[i].d.ship_type = types[i];
    }
    test_ships::Add_Visible_Stack(world, {0, 1, 2, 3, 4});
    rows[0].d.size = SHIP_SIZE_LARGE;
    rows[4].d.size = INT8_MAX;
    int16_t total, colonies, outposts, transports;
    int16_t sizes[SHIP_SIZE_DOOM_STAR + 1];
    SYS::N_Ships_By_Type_In_Stack(world, 0, &total, &colonies, &outposts, &transports, sizes);
    DOCTEST_CHECK(total == 5);
    DOCTEST_CHECK(colonies == 1);
    DOCTEST_CHECK(outposts == 1);
    DOCTEST_CHECK(transports == 1);
    DOCTEST_CHECK(sizes[SHIP_SIZE_LARGE] == 1);
    DOCTEST_CHECK(sizes[SHIP_SIZE_DOOM_STAR] == 1);
}

DOCTEST_TEST_CASE("AI defense pricing uses classic roster row zero, not the candidate or smallest key") {
    game::s_game owner;
    auto& state = owner.world;
    TEST_ORBITAL_DEFENSE::Reset_(state, 7, false);
    const auto candidate = state.colonies.at(game::id_colony{0});
    state.colonies.erase(game::id_colony{0});
    auto& other = test_colonies::Record(1, state);
    other.owner = legacy_world::Decode_Player_Slot(1);
    other.buildings[BUILDING_STAR_BASE] = 1;
    const auto& evaluated = test_colonies::Set(70000, candidate, state);
    const auto& first_row = test_colonies::Set(80000, other, state);
    state.colony_slots = {game::id_colony{80000}, game::id_colony{1}, game::id_colony{70000}};
    const s_colony* expected_price_colony = &first_row;
    DOCTEST_SUBCASE("occupied first row") {}
    DOCTEST_SUBCASE("vacant first row uses the evaluated colony") {
        state.colonies.erase(game::id_colony{80000});
        state.colony_slots[0] = game::NO_COLONY;
        expected_price_colony = &evaluated;
    }

    game::Ensure_Game_Runtime(owner).ai = TEST_ORBITAL_DEFENSE::State_();
    aidudes::Assign_Empire_Building(owner, MOX::settings.game_difficulty, MOX::settings.strategic_combat_flag, 35000, 0, game::id_player{0});

    const auto& priced = TEST_ORBITAL_DEFENSE::priced_colonies;
    DOCTEST_REQUIRE_FALSE(priced.empty());
    DOCTEST_CHECK(std::all_of(priced.begin(), priced.end(), [&](auto* colony) { return colony == expected_price_colony; }));
}

DOCTEST_TEST_CASE("system summary display records sort by vertical position") {
    s_sys_disp rows[3] = {};
    rows[0].y = 20;
    rows[1].y = 4;
    rows[2].y = 12;
    Legacy_Qsort(rows, 3, sizeof(rows[0]), SYS::qsort_sys_disp);
    DOCTEST_CHECK((rows[0].y == 4));
    DOCTEST_CHECK((rows[1].y == 12));
    DOCTEST_CHECK((rows[2].y == 20));
}

DOCTEST_TEST_CASE("AI refits pool the captain in the supplied world") {
    auto base = std::make_unique<game::s_game>();
    auto& live = base->world;
    TEST_ORBITAL_DEFENSE::Reset_(live, 7, false);
    live.player_count = 2;
    test_ships::Rows(live).resize(0);
    test_ships::Rows(live).Set_Key_At_Row(0, game::id_ship{70000});
    const auto ship = live.ship_slots.front();
    constexpr game::id_leader captain{0};
    auto& hull = live.ships.at(ship);
    hull.owner = factions::From_Player(game::id_player{0});
    hull.d.size = SHIP_SIZE_SMALL;
    hull.position = {game::e_ship_location::at_star, live.star_order.front()};
    hull.officer_id = captain;
    auto& leader = live.leaders[captain.id];
    leader.id = captain;
    leader.status = 1;
    leader.ship_location = ship;
    auto owner = std::make_unique<game::s_game>();
    auto* candidate = &owner->world;
    *candidate = live;
    candidate->players[0].ship_designs[SHIP_SIZE_SMALL].cost = 200;
    auto& ai = game::Ensure_Game_Runtime(*owner).ai;
    ai = TEST_ORBITAL_DEFENSE::State_();
    auto& refit = ai.players[0].refits.emplace_back();
    refit.ship_id = ship;
    auto& allocations = AIBUILD::rules.strategic.allocation.candidates;
    allocations[0].enabled = false;
    allocations[AIBUILD::ALLOCATION_REFITS] = allocations[0];
    allocations[AIBUILD::ALLOCATION_REFITS].enabled = true;

    aidudes::Assign_Empire_Building(*owner, 0, 0, 35000, 0, game::id_player{0});
    DOCTEST_CHECK(candidate->ships.at(ship).status == 4);
    DOCTEST_CHECK(candidate->ships.at(ship).officer_id == game::NO_LEADER);
    DOCTEST_CHECK(candidate->leaders[captain.id].status == 0);
    DOCTEST_CHECK(candidate->leaders[captain.id].ship_location == game::NO_SHIP);
    DOCTEST_CHECK(hull.officer_id == captain);
    DOCTEST_CHECK(leader.ship_location == ship);
    DOCTEST_CHECK(leader.status == 1);

    const auto refitted = std::make_unique<game::s_game_state>(*candidate);
    auto& base_ai = game::Ensure_Game_Runtime(*base).ai;
    base_ai = TEST_ORBITAL_DEFENSE::State_();
    base_ai.players[0].refits = {{ship, 0}};
    aidudes::Assign_Empire_Building(*base, 0, 0, 35000, 0, game::id_player{0});
    DOCTEST_CHECK(*candidate == *refitted);
}

DOCTEST_TEST_CASE("AI station orders cannot create doubled defenses in the attack popup") {
    for (int existing = -1; existing < 3; ++existing) {
        for (int candidate = 0; candidate < 3; ++candidate) {
            for (bool large_ships : {false, true}) {
                DOCTEST_CAPTURE(existing);
                DOCTEST_CAPTURE(candidate);
                DOCTEST_CAPTURE(large_ships);
                game::s_game owner;
                auto& world = owner.world;
                TEST_ORBITAL_DEFENSE::Reset_(world, candidate + 6, large_ships);
                if (existing >= 0) ERICNET::Add_Building(world, game::id_colony{0}, stations[existing]);

                game::Ensure_Game_Runtime(owner).ai = TEST_ORBITAL_DEFENSE::State_();
                aidudes::Assign_Empire_Building(owner, MOX::settings.game_difficulty, MOX::settings.strategic_combat_flag, 35000, 0, game::id_player{0});

                DOCTEST_REQUIRE(TEST_ORBITAL_DEFENSE::choice_calls == 1);
                const bool eligible = candidate > existing;
                DOCTEST_CHECK((TEST_ORBITAL_DEFENSE::station_weights[candidate] != 0) == eligible);
                auto& colony = test_colonies::Record(0, world);
                game::colony_product ordered = colony.producing[0];
                if (eligible) {
                    DOCTEST_CHECK(ordered == stations[candidate]);
                } else {
                    DOCTEST_CHECK(ordered == COLONY_PRODUCTION_AI_UNASSIGNED);
                }
                // Complete the selected station using the same addition routine as production.
                for (int16_t station : stations) {
                    if (ordered == station) ERICNET::Add_Building(world, game::id_colony{0}, station);
                }
                const int expected_tier = eligible ? candidate : existing;
                for (int tier = 0; tier < 3; ++tier) {
                    DOCTEST_CHECK((colony.buildings[stations[tier]] != 0) == (tier == expected_tier));
                }
                Check_Popup(colony, {station_names[expected_tier]});
            }
        }
    }
}

DOCTEST_TEST_CASE("attack popup text follows the selected colony without duplicating measurement output") {
    game::s_game_state world;
    TEST_ORBITAL_DEFENSE::Reset_(world, 7, true);
    ERICNET::Add_Building(world, game::id_colony{0}, BUILDING_STAR_FORTRESS);
    ERICNET::Add_Building(world, game::id_colony{0}, BUILDING_MISSILE_BASE);
    ERICNET::Add_Building(world, game::id_colony{1}, BUILDING_BATTLESTATION);
    const auto& first = world.colonies.at(game::id_colony{0});
    const auto& second = world.colonies.at(game::id_colony{1});
    Check_Popup(first, {"Star Fortress", "Missile Base"});
    Check_Popup(second, {"Battlestation"});
    Check_Popup(first, {"Star Fortress", "Missile Base"});
}
