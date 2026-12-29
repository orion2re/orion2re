#include "pch.h"
#include "doctest/doctest.h"
#include <memory>

DOCTEST_TEST_CASE("Orion replacement consumes the retired Guardian credit and gets a fresh key") {
    auto world = std::make_unique<game::s_game_state>();
    world->player_count = 2;
    const auto star = game::Create_Star(*world);
    DOCTEST_REQUIRE(star);
    const game::id_player winner{1};
    std::ranges::fill(world->players[winner.id].tech_applications, TECH_RESEARCH_STATUS_RESEARCHED);
    const game::id_ship guardian{0};
    ship_slots::Resize(*world, MAX_SHIPS);
    for (uint32_t row = 0; row < MAX_SHIPS; ++row) {
        s_ship_data ship{};
        ship.id = game::id_ship{row};
        ship.owner = row == 0 ? game::owner_slot{NONPLAYER_SHIP_TYPE_GUARDIAN} : game::owner_slot{0};
        ship_slots::Put(*world, row, ship);
    }
    world->next_ship_id = MAX_SHIPS;
    world->creation_budget.enabled = true;
    world->creation_budget.peer = game::id_player{0};
    world->creation_budget.ship_id_floor = MAX_SHIPS;
    entity_allocation::Retire_Ship(*world, world->ships.at(guardian));
    DOCTEST_REQUIRE(world->creation_budget.nonplayer_ships == 1);
    int16_t techs[7]{};
    int16_t count = 0;
    OFFICER::Give_Player_Loknar_Special(*world, winner, 0, techs, &count, {});
    const auto avenger = world->ship_slots[0];
    DOCTEST_REQUIRE(avenger != guardian);
    DOCTEST_CHECK_FALSE(world->ships.contains(guardian));
    DOCTEST_CHECK(world->ships.at(avenger).owner == factions::From_Player(winner));
    DOCTEST_CHECK(world->creation_budget.nonplayer_ships == 0);
    DOCTEST_CHECK(world->creation_budget.ships[winner.id] == 0);
    DOCTEST_CHECK(entity_allocation::Ship_Count(*world) == MAX_SHIPS);
}
#include "../fixtures/ship_rows.h"

static_assert(game::player_bitmap::From_Byte(0x81).test(game::id_player{7}));
static_assert(game::player_bitmap::From_Byte(0x81).To_Byte() == 0x81);
static_assert(game::player_bitmap::Only(game::NO_PLAYER).none());
static_assert(game::player_bitmap::Only(game::id_player{65536}).none());
#include "../fixtures/star_roster.h"

#include "game/legacy_ids.h"
#include "game/fleet_movement.h"
#include "game/dip_scrn.h"
#include "game/ship_ids.h"
#include "game/ship_location_queries.h"
#include "game/nextturn.h"
#include "game/officer_orders.h"
#include "game/player_orders.h"
#include "game/refit_order.h"
#include "game/ship_scrap.h"
#include "../fixtures/game_state.h"
#include "../fixtures/planet_roster.h"

namespace {
    struct s_saved_rng {
        uint32_t seed = game_random::Get_Random_Seed();
        ~s_saved_rng() { game_random::Set_Random_Seed(seed); }
    };

    template<class T>
    struct s_saved_table {
        T& target;
        std::array<uint8_t, sizeof(T)> bytes;
        explicit s_saved_table(T& table) : target(table) { memcpy(bytes.data(), &table, sizeof(T)); }
        ~s_saved_table() { memcpy(&target, bytes.data(), sizeof(T)); }
    };
}

DOCTEST_TEST_CASE("opportunity and threat scoring use the same supplied events and geometry as ordinary scoring") {
    test::s_game_state fixture;
    s_saved_rng rng;
    auto world = std::make_unique<game::s_game_state>();
    world->player_count = 2;
    world->players[0].ship_range = 100;
    world->players[0].ship_speed = 2;
    const auto source = game::Create_Star(*world);
    const auto target = game::Create_Star(*world);
    DOCTEST_REQUIRE(source);
    DOCTEST_REQUIRE(target);
    world->stars.at(*target).x = 120;
    world->stars.at(*source).has_colony.set_slot(0);
    world->stars.at(*target).has_colony.set_slot(1);
    world->players[0].offensive_stagepoint = *source;
    const auto planet = game::Create_Planet(*world, {.star_id = *target});
    DOCTEST_REQUIRE(planet);
    const auto colony = game::Create_Colony(*world, {.owner = 1, .planet_id = *planet, .n_pops = 2});
    DOCTEST_REQUIRE(colony);
    world->planets.at(*planet).colony_id = *colony;
    world->stars.at(*target).orbit_planet_ids[0] = *planet;
    constexpr game::id_ship key{90000};
    s_ship_data ship{.id = key};
    ship.owner = game::owner_slot{0};
    ship.position.Set({game::e_ship_location::at_star, *source});
    world->ships.emplace(key, ship);
    AIDATA::s_state ai{};
    ai.initialized = true;
    ai.combat_ships.push_back(key);
    ai.players[0].combat_ship_groups.emplace(*source, AIDATA::s_combat_ship_group{0, 1});
    ai.ships[key].strengths[1] = 100;
    std::ranges::fill(ai.ships[key].bomb_strengths, 100);
    ai.stars[*target].in_range.set_slot(0);
    ai.planets[*planet].base_values[0] = ai.planets[*planet].base_values[1] = 1000;
    struct Animation { s_animation_header header{}; uint32_t offset = offsetof(Animation, pixel); uint8_t pixel = 6; } animation;
    animation.header.width = animation.header.height = animation.header.frame_count = 1;
    test::s_saved_value picture{MOX::nebula_pict_seg[0][3]};
    MOX::nebula_pict_seg[0][3] = &animation.header;
    const s_nebula geometry[]{{30, 0, 0}};
    const auto compare = [&](bool expected) {
        AIDATA::s_movement_workspace work;
        AIMOVE::s_ai_movement_context ctx{game::id_player{0}, &world->players[0], &work, world.get(), GAME_DIFFICULTY_AVERAGE, 0, ai.planning};
        AIMOVE::s_attack_info ordinary{};
        ordinary.target_player = game::id_player{1};
        ordinary.minimum_strength_ratio_percent = 150;
        AIMOVE::Find_Best_Attack_From_Star(ai, ctx, *source, &ordinary, 1, 2);
        const auto opportunity = AIMOVE::Find_Opportunity_Attack(ai, *world, GAME_DIFFICULTY_AVERAGE, 0, game::id_player{0}, game::id_player{1}, 150);
        const auto threat = AIMOVE::Player_Threatens_Player(ai, *world, GAME_DIFFICULTY_AVERAGE, 0, game::id_player{0}, game::id_player{1});
        DOCTEST_CHECK(ordinary.target_planet.has_value() == expected);
        DOCTEST_CHECK(opportunity.has_value() == expected);
        DOCTEST_CHECK(threat.has_value() == expected);
        if (ordinary.target_planet && opportunity) {
            DOCTEST_CHECK(opportunity->planet_id == *ordinary.target_planet);
            DOCTEST_CHECK(opportunity->colony_value == ordinary.colony_value);
            DOCTEST_CHECK(opportunity->strength_ratio_percent == ordinary.strength_ratio_percent);
        }
        if (ordinary.target_planet && threat) DOCTEST_CHECK(threat->attack.planet_id == *ordinary.target_planet);
    };
    game::current_state.events.records[EVENT_HYPERSPACE_FLUX].status = 0;
    compare(true);
    ai.planning.hyperspace_flux = true;
    compare(false);
    ai.planning.hyperspace_flux = false;
    game::current_state.events.records[EVENT_HYPERSPACE_FLUX].status = 2;
    compare(true);
    ai.planning.nebulas = geometry;
    ai.stars[*target].possible_strengths[1][0][3] = 1000;
    s_ship_move_info movement{};
    const game::id_ship fleet[]{key};
    DOCTEST_REQUIRE(SHIPMOVE::Evaluate_Fleet_Move(*world, fleet, {game::e_star_destination::star, *target}, &movement, ai.planning) == SHIPMOVE::e_fleet_evaluation::can_move);
    DOCTEST_CHECK(movement.turns_left == 3);
    compare(false);
    game::current_state.events.records[EVENT_HYPERSPACE_FLUX].status = 0;
    compare(false);
}

DOCTEST_TEST_CASE("prepared diplomacy forecasts attacks before issuing world-local fleet orders") {
    test::s_game_state fixture;
    constexpr game::id_player attacker{0}, defender{1}, eliminated{2};
    constexpr game::id_ship hull{90000};
    auto world = std::make_unique<game::s_game_state>();
    auto& state = *world;
    state.player_count = 3;
    state.rules.game_difficulty = GAME_DIFFICULTY_HARD;
    state.next_star_id = 70000;
    state.next_planet_id = 71000;
    state.next_colony_id = 72000;
    state.next_ship_id = 90001;
    const auto source = game::Create_Star(state);
    const auto target = game::Create_Star(state, {.x = 120});
    DOCTEST_REQUIRE(source);
    DOCTEST_REQUIRE(target);
    const auto planet = game::Create_Planet(state, {.star_id = *target});
    DOCTEST_REQUIRE(planet);
    const auto colony = game::Create_Colony(state, {.owner = defender, .planet_id = *planet, .n_pops = 2});
    DOCTEST_REQUIRE(colony);
    state.planets.at(*planet).colony_id = *colony;
    state.stars.at(*target).orbit_planet_ids[0] = *planet;
    state.stars.at(*target).has_colony.set(defender);
    state.stars.at(*source).has_colony.set(attacker);

    for (auto& player : state.players) {
        std::ranges::fill(player.delayed_diplomacy_orders, -1);
        std::ranges::fill(player.treaty_modifier, 50);
        std::ranges::fill(player.trade_modifier, 50);
        std::ranges::fill(player.tech_exchange_modifier, 50);
        std::ranges::fill(player.peace_modifier, 50);
    }
    auto& player = state.players[attacker.id];
    player.offensive_stagepoint = *source;
    player.ship_range = 100;
    player.ship_speed = 2;
    player.contact[defender.id] = player.within_range[defender.id] = 1;
    player.delayed_diplomacy_orders[defender.id] = 0;
    player.delayed_diplomacy_orders[eliminated.id] = 2;
    player.diplomacy_severity[defender.id] = 7;
    player.opportunity_planet_id[eliminated.id] = *planet;
    state.players[defender.id].objectives = PLAYER_OBJECTIVE_HUMAN;
    state.players[eliminated.id].eliminated = 1;

    ship_slots::Resize(state, 1);
    s_ship_data ship{.id = hull};
    ship.owner = factions::From_Player(attacker);
    ship.officer_id = game::NO_LEADER;
    ship.position.Set({game::e_ship_location::at_star, *source});
    ship_slots::Put(state, 0, ship);
    AIDATA::s_state assessment{};
    assessment.initialized = true;
    assessment.combat_ships.push_back(hull);
    assessment.players[attacker.id].combat_ship_groups.emplace(*source, AIDATA::s_combat_ship_group{0, 1});
    assessment.ships[hull].strengths[defender.id] = 100;
    std::ranges::fill(assessment.ships[hull].bomb_strengths, 100);
    assessment.stars[*target].in_range.set(attacker);
    assessment.planets[*planet].base_values[attacker.id] = assessment.planets[*planet].base_values[defender.id] = 1000;

    auto blocked = std::make_unique<game::s_game_state>(state);
    blocked->events.records[EVENT_HYPERSPACE_FLUX].status = 2;
    blocked->players[attacker.id].delayed_diplomacy_orders[defender.id] = 1;
    blocked->players[attacker.id].opportunity_planet_id[defender.id] = *planet;
    auto sneak = std::make_unique<game::s_game_state>(state);
    const auto blocked_before = std::make_unique<game::s_game_state>(*blocked);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);
    auto blocked_ai = assessment;
    auto sneak_ai = assessment;

    diplomac::Prepare_Turn_Diplomacy(state, assessment);
    DOCTEST_CHECK(player.treaty[defender.id] == 6);
    DOCTEST_CHECK(player.delayed_diplomacy_orders[defender.id] == -1);
    DOCTEST_CHECK(player.delayed_diplomacy_orders[eliminated.id] == 2);
    DOCTEST_CHECK(player.last_turn_diplomacy_severity[defender.id] == 7);
    DOCTEST_CHECK(player.opportunity_planet_id[defender.id] == *planet);
    DOCTEST_CHECK(int(player.opportunity_actual_attacker_ratio[defender.id]) == 900);
    DOCTEST_CHECK(player.opportunity_planet_id[eliminated.id] == game::NO_PLANET);
    DOCTEST_CHECK(state.ships.at(hull) == ship);
    DOCTEST_CHECK(assessment.players[attacker.id].Find_Combat_Ships(*source) != nullptr);
    DOCTEST_CHECK(state.random_seed == 12345u); // War declaration only.
    DOCTEST_CHECK(*blocked == *blocked_before);

    AIDATA::s_movement_workspace work;
    AIMOVE::s_ai_movement_context context{attacker, &player, &work, &state, GAME_DIFFICULTY_HARD, 0, assessment.planning};
    AIMOVE::Launch_Attacks(assessment, context, 6, 2);
    const auto& launched = state.ships.at(hull);
    DOCTEST_CHECK(ships::Destination(launched.position.Get()) == game::s_star_destination{game::e_star_destination::star, *target});
    DOCTEST_CHECK(int(launched.status) == 2);
    DOCTEST_CHECK(launched.position.kind == game::e_ship_location::in_wormhole);
    DOCTEST_CHECK(int(launched.mission) == 6);
    DOCTEST_CHECK(assessment.players[attacker.id].Find_Combat_Ships(*source) == nullptr);
    DOCTEST_CHECK(state.random_seed == 3554416254u); // One weighted launch draw.

    diplomac::Prepare_Turn_Diplomacy(*blocked, blocked_ai);
    DOCTEST_CHECK(blocked->players[attacker.id].treaty[defender.id] == 3);
    DOCTEST_CHECK(blocked->players[attacker.id].opportunity_planet_id[defender.id] == game::NO_PLANET);
    DOCTEST_CHECK(blocked->ships.at(hull) == ship);
    DOCTEST_CHECK(blocked->random_seed == 0);

    auto& sneak_player = sneak->players[attacker.id];
    sneak_player.sneak_attack_planet = *planet;
    sneak_player.sneak_attack_player = defender;
    sneak_ai.stars[*target].enroute_strengths[attacker.id][defender.id][1] = 100;
    AIMOVE::s_ai_movement_context sneak_context{attacker, &sneak_player, &work, sneak.get(), GAME_DIFFICULTY_HARD, 0, sneak_ai.planning};
    AIMOVE::Launch_Sneak_Attack(sneak_ai, sneak_context);
    DOCTEST_CHECK(sneak_player.treaty[defender.id] == 6);
    DOCTEST_CHECK(int(sneak->ships.at(hull).mission) == 6);
    DOCTEST_CHECK(sneak->random_seed == 12345u);
    DOCTEST_CHECK(game::current_state == *live_before);
}

DOCTEST_TEST_CASE("planet generation links only the supplied world and uses its resolved star") {
    test::s_game_state fixture;
    s_saved_rng rng;
    test::s_saved_value settings{MOX::settings};
    test::s_saved_array farms{MOX::planet_max_farms};
    test::s_saved_array food{MOX::food_per_farmer_table};
    s_saved_table types{MOX::orbit_to_satellite_type};
    for (auto& row : MOX::orbit_to_satellite_type) std::ranges::fill(row, MAPGEN_SATELLITE_PLANET);
    MOX::settings.galaxy_age = 0;
    std::ranges::fill(MOX::planet_max_farms, 7);
    std::ranges::fill(MOX::food_per_farmer_table, 3);
    auto& live = game::current_state;
    const auto star = game::Create_Star(live);
    DOCTEST_REQUIRE(star);
    live.stars.at(*star).spectral_class = STAR_CLASS_BLACK_HOLE;
    auto world = std::make_unique<game::s_game_state>(live);
    world->stars.at(*star).spectral_class = STAR_CLASS_F;
    const auto initial = std::make_unique<game::s_game_state>(*world);
    const auto original_live = live.stars;
    game_random::Set_Random_Seed(1);
    MAPGEN::Planet_Generation(*world, *star);
    DOCTEST_REQUIRE(world->planets.size() == 1);
    const auto& planet = world->planets.begin()->second;
    DOCTEST_CHECK(planet.star_id == *star);
    DOCTEST_CHECK(world->stars.at(*star).orbit_planet_ids[planet.orbit] == planet.id);
    DOCTEST_CHECK(planet.max_farms == 7);
    DOCTEST_CHECK(planet.food_per_farmer == 3);
    DOCTEST_CHECK(live.stars == original_live);
    DOCTEST_CHECK(live.planets.empty());
    live.stars.at(*star).spectral_class = STAR_CLASS_B;
    for (auto& orbit : live.stars.at(*star).orbit_planet_ids) orbit = game::id_planet{80000};
    const auto changed_live = live.stars;
    game_random::Set_Random_Seed(1);
    MAPGEN::Planet_Generation(*initial, *star);
    DOCTEST_CHECK(initial->planets == world->planets);
    DOCTEST_CHECK(initial->stars == world->stars);
    DOCTEST_CHECK(live.stars == changed_live);
}

DOCTEST_TEST_CASE("planetary population and pruning use the supplied layout, age and random stream") {
    test::s_game_state fixture;
    s_saved_table counts{MOX::class_to_num_satellites};
    s_saved_table types{MOX::orbit_to_satellite_type};
    s_saved_table orbits{MAPGEN::satellite_orbit_weight};
    s_saved_table normal{MOX::normal_gal_climate_roll_table};
    s_saved_table old{MOX::old_gal_climate_roll_table};
    test::s_saved_array sizes{MOX::planet_size_table};
    test::s_saved_array specials{MOX::planet_special_weighted_chance};
    test::s_saved_value gate{MOX::planet_special};
    test::s_saved_value monsters{MAPGEN::monster_generation_config};
    test::s_saved_value generation{MAPGEN::special_generation_config};
    for (auto& row : MOX::class_to_num_satellites) std::ranges::fill(row, 1);
    for (auto& row : MOX::orbit_to_satellite_type) std::ranges::fill(row, MAPGEN_SATELLITE_PLANET);
    for (auto& row : MAPGEN::satellite_orbit_weight) std::ranges::fill(row, 0);
    MAPGEN::satellite_orbit_weight[1][GALAXY_AGE_YOUNG] = 1;
    MAPGEN::satellite_orbit_weight[3][GALAXY_AGE_OLD] = 1;
    for (auto& row : MOX::normal_gal_climate_roll_table) std::ranges::fill(row, 0);
    for (auto& row : MOX::old_gal_climate_roll_table) std::ranges::fill(row, 0);
    std::ranges::fill(MOX::normal_gal_climate_roll_table[PLANET_CLIMATE_TERRAN], 1);
    std::ranges::fill(MOX::old_gal_climate_roll_table[PLANET_CLIMATE_BARREN], 1);
    std::ranges::fill(MOX::planet_size_table, 0);
    MOX::planet_size_table[PLANET_SIZE_MEDIUM] = 10;
    std::ranges::fill(MOX::planet_special_weighted_chance, 0);
    MOX::planet_special_weighted_chance[SYSTEM_SPECIAL_SPACE_DEBRIS] = 1;
    MOX::planet_special = 0;
    MAPGEN::monster_generation_config.natural_chance[GAME_DIFFICULTY_AVERAGE] = 0;
    MAPGEN::special_generation_config.generate_orion = 0;

    auto young = std::make_unique<game::s_game_state>();
    young->player_count = 1;
    young->rules.game_difficulty = GAME_DIFFICULTY_AVERAGE;
    young->rules.galaxy_age = GALAXY_AGE_YOUNG;
    young->next_star_id = 70000;
    young->next_planet_id = 71000;
    for (int i = 0; i < 3; ++i) DOCTEST_REQUIRE(game::Create_Star(*young, {.spectral_class = STAR_CLASS_G}));
    auto aged = std::make_unique<game::s_game_state>(*young);
    aged->rules.galaxy_age = GALAXY_AGE_OLD;
    const auto aged_before = std::make_unique<game::s_game_state>(*aged);
    game::current_state = *young;
    game_random::Set_Random_Seed(17);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);

    const auto populate = [](game::s_game_state& world, int orbit, int climate) {
        MAPGEN::s_generation_rolls rolls{};
        for (int16_t row = 0; row < 3; ++row) {
            MAPGEN::Populate_Planetary_System(world, row, rolls, false, false);
            const auto& star = world.stars.at(world.star_order[row]);
            const auto key = star.orbit_planet_ids[orbit];
            DOCTEST_REQUIRE(key == game::id_planet{71000u + static_cast<unsigned>(row)});
            DOCTEST_CHECK(world.planets.at(key).climate == climate);
            DOCTEST_CHECK(world.planets.at(key).star_id == star.id);
            DOCTEST_CHECK(star.system_special == (row == 0 ? SYSTEM_SPECIAL_NO_SPECIAL : SYSTEM_SPECIAL_SPACE_DEBRIS));
        }
        DOCTEST_CHECK(world.random_seed == 88489753u);
    };
    populate(*young, 1, PLANET_CLIMATE_TERRAN);
    DOCTEST_CHECK(*aged == *aged_before);
    populate(*aged, 3, PLANET_CLIMATE_BARREN);

    young->players[0].home_planet_id = game::id_planet{71000};
    aged->players[0].home_planet_id = game::id_planet{71002};
    const int16_t food_worlds[]{1};
    MAPGEN::Enforce_Planet_Max(*young, 3, food_worlds);
    MAPGEN::Enforce_Planet_Max(*aged, 3, food_worlds);
    DOCTEST_CHECK(young->planet_order == std::vector{game::id_planet{71000}, game::id_planet{71001}});
    DOCTEST_CHECK(aged->planet_order == std::vector{game::id_planet{71001}, game::id_planet{71002}});
    DOCTEST_CHECK(young->stars.at(game::id_star{70002}).orbit_planet_ids[1] == game::NO_PLANET);
    DOCTEST_CHECK(aged->stars.at(game::id_star{70000}).orbit_planet_ids[3] == game::NO_PLANET);
    DOCTEST_CHECK(young->next_planet_id == 71003);
    DOCTEST_CHECK(aged->next_planet_id == 71003);
    DOCTEST_CHECK(young->random_seed == 3430460382u);
    DOCTEST_CHECK(aged->random_seed == young->random_seed);
    DOCTEST_CHECK(game::current_state == *live_before);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == 17);
}

DOCTEST_TEST_CASE("native galaxy preparation shuffles names and places preset nebulas without binding live state") {
    test::s_game_state fixture;
    s_saved_table masks{MOX::nebula_pict_seg};
    test::s_saved_array counts{MAPGEN::nebula_count};
    test::s_saved_value enabled{MAPGEN::special_generation_config.generate_nebulas};
    test::s_saved_value maximum{MAPGEN::maximum_star_count};
    test::s_saved_value auto_layout{MAPGEN::layout[GALAXY_SIZE_MAXIMUM].automatic};
    test::s_saved_value live_scale{MOX::cur_map_scale};
    MAPGEN::special_generation_config.generate_nebulas = 1;
    MAPGEN::maximum_star_count = 80;
    MAPGEN::layout[GALAXY_SIZE_MAXIMUM].automatic = 1;
    MOX::cur_map_scale = 20;
    // Only preparation is exercised here; the mask pointers are not sampled until layout.
    s_animation_header mask{};
    for (auto& frames : MOX::nebula_pict_seg) frames[3] = &mask;

    auto draft = std::make_unique<game::s_game_state>();
    draft->rules.galaxy_size = GALAXY_SIZE_SMALL;
    draft->random_seed = 141;
    DOCTEST_SUBCASE("classic candidate-point placement") {}
    DOCTEST_SUBCASE("extended placement uses the automatic grid and the planned star count") {
        draft->rules.galaxy_size = GALAXY_SIZE_MAXIMUM;
    }
    const bool extended = draft->rules.galaxy_size == GALAXY_SIZE_MAXIMUM;
    MAPGEN::nebula_count[draft->rules.galaxy_size] = {2, 2, static_cast<uint8_t>(extended)};
    auto twin = std::make_unique<game::s_game_state>(*draft);
    auto vocabulary = std::make_unique<MAPGEN::s_star_vocabulary>();
    for (int i = 0; i < MAPGEN::STAR_NAME_COUNT; ++i) {
        snprintf((*vocabulary)[i].data(), (*vocabulary)[i].size(), "Name %d", i);
    }
    auto generation = std::make_unique<MAPGEN::s_map_generation>();
    auto repeated = std::make_unique<MAPGEN::s_map_generation>();
    auto live_before = std::make_unique<game::s_game_state>(game::current_state);
    const MAPGEN::s_nebula_extent extent{55, 43};

    MOX::nebula_pict_seg[11][3] = nullptr;
    DOCTEST_CHECK_FALSE(MAPGEN::Prepare_Native_Galaxy(*draft, *generation, *vocabulary, extent));
    DOCTEST_CHECK(*draft == *twin);
    DOCTEST_CHECK_FALSE(generation->names_ready);
    MOX::nebula_pict_seg[11][3] = &mask;
    const auto preset = MAPGEN::Prepare_Native_Galaxy(*draft, *generation, *vocabulary, extent);
    DOCTEST_REQUIRE(preset);
    DOCTEST_REQUIRE(MAPGEN::Prepare_Native_Galaxy(*twin, *repeated, *vocabulary, extent));
    DOCTEST_CHECK(*draft == *twin);
    DOCTEST_CHECK(generation->names == repeated->names);
    DOCTEST_CHECK(generation->names_ready);
    DOCTEST_CHECK(generation->names.front() != vocabulary->front());
    DOCTEST_CHECK(draft->random_seed != 141);
    DOCTEST_CHECK(draft->stars.empty());
    DOCTEST_CHECK(preset->layout.star_count == (extended ? 80 : 20));
    DOCTEST_CHECK(preset->layout.columns == (extended ? 10 : 5));
    DOCTEST_CHECK(preset->layout.rows == (extended ? 8 : 4));
    DOCTEST_CHECK(draft->geometry.max_x == (extended ? 1500 : 506));
    DOCTEST_CHECK(draft->geometry.max_y == (extended ? 1200 : 400));
    DOCTEST_REQUIRE(draft->geometry.nebula_count == 2);
    const auto nebulas = GEO::Session_Nebulas_For(*draft);
    DOCTEST_CHECK((nebulas[0].x != nebulas[1].x || nebulas[0].y != nebulas[1].y));
    for (const auto& nebula : nebulas) {
        DOCTEST_CHECK(nebula.x > 0);
        DOCTEST_CHECK(nebula.x < draft->geometry.max_x);
        DOCTEST_CHECK(nebula.y > 0);
        DOCTEST_CHECK(nebula.y < draft->geometry.max_y);
        DOCTEST_CHECK(nebula.type >= 0);
        DOCTEST_CHECK(nebula.type < 12);
    }
    DOCTEST_CHECK(game::current_state == *live_before);
    DOCTEST_CHECK(MOX::cur_map_scale == 20);
}

DOCTEST_TEST_CASE("native layout builds a connected planetary map without binding the live world") {
    test::s_game_state fixture;
    s_saved_table counts{MOX::class_to_num_satellites};
    s_saved_table types{MOX::orbit_to_satellite_type};
    test::s_saved_value black_holes{MAPGEN::special_generation_config.generate_black_holes};
    test::s_saved_value scale{MOX::cur_map_scale};
    for (auto& row : MOX::class_to_num_satellites) std::ranges::fill(row, 1);
    for (auto& row : MOX::orbit_to_satellite_type) std::ranges::fill(row, MAPGEN_SATELLITE_PLANET);
    MAPGEN::special_generation_config.generate_black_holes = 0;
    MOX::cur_map_scale = 30; // Different from the detached layout's scale.

    auto draft = std::make_unique<game::s_game_state>();
    draft->geometry.max_x = 640;
    draft->geometry.max_y = 300;
    draft->rules.galaxy_age = GALAXY_AGE_AVERAGE;
    draft->rules.game_difficulty = GAME_DIFFICULTY_AVERAGE;
    draft->random_seed = 141;
    auto repeat = std::make_unique<game::s_game_state>(*draft);
    auto too_small = std::make_unique<game::s_game_state>(*draft);
    too_small->geometry.max_x = 30;
    MAPGEN::s_map_generation generation{};
    for (int i = 0; i < 4; ++i) snprintf(generation.names[i].data(), generation.names[i].size(), "System %d", i);
    generation.names_ready = true;
    auto repeat_generation = generation;
    const MAPGEN::s_layout_parameters parameters{.star_count = 4, .columns = 4, .rows = 1, .scale = 15,
        .name_width = 31, .allow_monster_specials = false};

    game_random::Set_Random_Seed(17);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);
    DOCTEST_CHECK_FALSE(MAPGEN::Generate_Galaxy_Layout(game::current_state, generation, parameters));
    DOCTEST_CHECK_FALSE(MAPGEN::Generate_Galaxy_Layout(*too_small, generation, parameters));
    DOCTEST_CHECK(too_small->random_seed == 141);
    DOCTEST_REQUIRE(MAPGEN::Generate_Galaxy_Layout(*draft, generation, parameters));
    DOCTEST_REQUIRE(MAPGEN::Generate_Galaxy_Layout(*repeat, repeat_generation, parameters));
    DOCTEST_CHECK(*repeat == *draft);
    DOCTEST_CHECK(draft->random_seed != 141);
    DOCTEST_REQUIRE(draft->star_order.size() == 4);
    DOCTEST_REQUIRE(draft->planets.size() == 4);
    for (size_t row = 0; row < draft->star_order.size(); ++row) {
        const auto& star = draft->stars.at(draft->star_order[row]);
        DOCTEST_CHECK(std::string_view(star.name) == generation.names[row].data());
        DOCTEST_CHECK(star.x > 0);
        DOCTEST_CHECK(star.y > 0);
        DOCTEST_CHECK(star.x < draft->geometry.max_x);
        DOCTEST_CHECK(star.y < draft->geometry.max_y);
        DOCTEST_CHECK(HAROLD::N_Planets_In_System(*draft, static_cast<int16_t>(row)) == 1);
    }
    const auto before_connectivity = draft->random_seed;
    DOCTEST_CHECK(GEO::Map_Is_Connected(*draft));
    DOCTEST_CHECK(draft->random_seed != before_connectivity);
    DOCTEST_CHECK(game::current_state == *live_before);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == 17);
    DOCTEST_CHECK(MOX::cur_map_scale == 30);
}

DOCTEST_TEST_CASE("layout connectivity recomputes lane blocks and draws only for new component joins") {
    test::s_game_state fixture;
    auto draft = std::make_unique<game::s_game_state>();
    draft->next_star_id = 70000;
    const auto left = game::Create_Star(*draft, {.x = 100, .y = 100, .spectral_class = STAR_CLASS_G});
    const auto right = game::Create_Star(*draft, {.x = 300, .y = 100, .spectral_class = STAR_CLASS_G});
    const auto hole = game::Create_Star(*draft, {.x = 200, .y = 100, .spectral_class = STAR_CLASS_BLACK_HOLE});
    DOCTEST_REQUIRE((left && right && hole));
    game::current_state = *draft;
    game_random::Set_Random_Seed(17);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);

    GEO::Initialize_Black_Hole_Blocks(*draft, 45);
    DOCTEST_CHECK(struct_::Read_Bit_Field(draft->stars.at(*left).black_hole_blocks, 1));
    DOCTEST_CHECK(struct_::Read_Bit_Field(draft->stars.at(*right).black_hole_blocks, 0));
    DOCTEST_CHECK_FALSE(GEO::Map_Is_Connected(*draft));
    DOCTEST_CHECK(draft->random_seed == 0);

    draft->stars.at(*hole).y = 200;
    GEO::Initialize_Black_Hole_Blocks(*draft, 45);
    DOCTEST_CHECK_FALSE(struct_::Read_Bit_Field(draft->stars.at(*left).black_hole_blocks, 1));
    DOCTEST_CHECK(GEO::Map_Is_Connected(*draft));
    DOCTEST_CHECK(draft->random_seed == 12345u);
    DOCTEST_CHECK(game::current_state == *live_before);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == 17);
}

DOCTEST_TEST_CASE("native homeworld generation founds separated empires and reserves food systems in its own world") {
    test::s_game_state fixture;
    test::s_saved_value orion{MAPGEN::special_generation_config.generate_orion};
    test::s_saved_value minimum{MAPGEN::home_system_config.minimum_planets};
    test::s_saved_value fleet{ERICNET::starting_ships};
    test::s_saved_value outposts{ERICNET::starting_outpost_ship};
    MAPGEN::special_generation_config.generate_orion = 1;
    MAPGEN::home_system_config.minimum_planets = 3;
    ERICNET::starting_ships = ERICNET::starting_outpost_ship = 1;

    auto world = std::make_unique<game::s_game_state>();
    world->player_count = 2;
    world->stardate = 35000;
    world->rules.galaxy_size = GALAXY_SIZE_SMALL;
    world->rules.galaxy_age = GALAXY_AGE_AVERAGE;
    world->rules.starting_civilization_level = STARTING_CIVILIZATION_LEVEL_AVERAGE;
    world->geometry.max_x = 1200;
    world->geometry.max_y = 200;
    world->next_star_id = 70000;
    world->next_planet_id = 71000;
    world->next_colony_id = 72000;
    world->next_ship_id = 90000;
    world->players[0].traits[TRAIT_AQUATIC] = 1;
    world->players[0].traits[TRAIT_LARGE_HOME_WORLD] = 1;
    world->players[1].traits[TRAIT_LOW_G_WORLD] = 1;
    world->players[1].traits[TRAIT_ANCIENT_HOME_WORLD] = 1;
    for (int i = 0; i < 2; ++i) {
        auto& player = world->players[i];
        player.home_planet_id = game::NO_PLANET;
        player.ship_designs[0].ship_type = SHIP_TYPE_COMBAT;
        player.ship_designs[0].size = HULL_FRIGATE;
    }
    for (const int16_t x : {0, 240, 360, 1000, 1120}) {
        const auto star = game::Create_Star(*world, {.x = x, .spectral_class = STAR_CLASS_G});
        DOCTEST_REQUIRE(star);
        if (x == 0) continue; // The reserved Orion system is prepared after food worlds.
        for (int8_t orbit = 1; orbit <= 2; ++orbit) {
            const auto planet = game::Create_Planet(*world, {.star_id = *star, .orbit = orbit,
                .planet_type = PLANET_TYPE_PLANET, .size = PLANET_SIZE_MEDIUM,
                .gravity_class = PLANET_GRAVITY_NORMAL_G,
                .climate = static_cast<int8_t>(orbit == 1 ? PLANET_CLIMATE_TERRAN : PLANET_CLIMATE_OCEAN),
                .food_per_farmer = 4});
            DOCTEST_REQUIRE(planet);
            world->stars.at(*star).orbit_planet_ids[orbit] = *planet;
        }
    }

    auto repeated = std::make_unique<game::s_game_state>(*world);
    auto crowded = std::make_unique<game::s_game_state>(*world);
    for (auto& [id, star] : crowded->stars) star.x = 0;
    game::current_state = *world;
    game_random::Set_Random_Seed(17);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);

    std::array<int16_t, MAX_PLAYERS> food{}, repeated_food{};
    DOCTEST_CHECK(HOMEGEN::Generate_Home_Worlds(*crowded, 30, food) == 0);
    DOCTEST_CHECK(crowded->colonies.empty());
    DOCTEST_CHECK(crowded->ships.empty());
    DOCTEST_CHECK(crowded->random_seed == 0);
    DOCTEST_REQUIRE(HOMEGEN::Generate_Home_Worlds(*world, 30, food) == 1);
    DOCTEST_REQUIRE(HOMEGEN::Generate_Home_Worlds(*repeated, 30, repeated_food) == 1);
    DOCTEST_CHECK(food == repeated_food);
    DOCTEST_CHECK(*world == *repeated);
    DOCTEST_REQUIRE(world->colonies.size() == 2);
    DOCTEST_REQUIRE(world->ships.size() == 8);

    const auto& first = world->planets.at(world->players[0].home_planet_id);
    const auto& second = world->planets.at(world->players[1].home_planet_id);
    DOCTEST_CHECK(first.climate == PLANET_CLIMATE_OCEAN);
    DOCTEST_CHECK(first.size == PLANET_SIZE_LARGE);
    DOCTEST_CHECK(second.climate == PLANET_CLIMATE_TERRAN);
    DOCTEST_CHECK(second.gravity_class == PLANET_GRAVITY_LOW_G);
    DOCTEST_CHECK(second.planet_special == SYSTEM_SPECIAL_ANCIENT_ARTIFACTS);
    DOCTEST_CHECK(world->colonies.at(first.colony_id).owner == game::id_player{0});
    DOCTEST_CHECK(world->colonies.at(second.colony_id).owner == game::id_player{1});
    const auto first_row = game::Star_Row(*world, first.star_id);
    const auto second_row = game::Star_Row(*world, second.star_id);
    DOCTEST_CHECK(GEO::Parsecs_Between_Stars(*world, first_row, second_row) > 20);
    for (int i = 0; i < 2; ++i) {
        DOCTEST_REQUIRE(food[i] > 0);
        DOCTEST_CHECK(HAROLD::N_Food_Planets_In_System(*world, food[i]) > 0);
        DOCTEST_CHECK(GEO::Parsecs_Between_Stars(*world, i == 0 ? first_row : second_row, food[i]) <= 6);
    }
    const auto& orion_star = world->stars.at(game::id_star{70000});
    DOCTEST_CHECK(orion_star.system_special == SYSTEM_SPECIAL_ORION_STAR);
    DOCTEST_CHECK(std::ranges::any_of(orion_star.orbit_planet_ids, [&](game::id_planet planet) {
        const auto it = world->planets.find(planet);
        return it != world->planets.end() && it->second.climate == PLANET_CLIMATE_GAIA && it->second.star_id == orion_star.id;
    }));
    DOCTEST_CHECK(game::current_state == *live_before);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == 17);
}

DOCTEST_TEST_CASE("black hole repair uses the supplied roster and nebula probes") {
    test::s_game_state fixture;
    s_saved_rng rng;
    test::s_saved_value settings{MOX::settings};
    s_saved_table satellites{MOX::class_to_num_satellites};
    s_saved_table types{MOX::orbit_to_satellite_type};
    for (auto& row : MOX::orbit_to_satellite_type) std::ranges::fill(row, MAPGEN_SATELLITE_PLANET);
    for (auto& row : MOX::class_to_num_satellites) std::ranges::fill(row, 1);
    MOX::settings.galaxy_age = 0;
    const auto star = game::Create_Star(game::current_state);
    DOCTEST_REQUIRE(star);
    const auto live_stars = game::current_state.stars;
    struct Animation { s_animation_header header{}; uint32_t offset = offsetof(Animation, pixel); uint8_t pixel = 6; } animation;
    animation.header.width = animation.header.height = animation.header.frame_count = 1;
    test::s_saved_value picture{MOX::nebula_pict_seg[0][3]};
    MOX::nebula_pict_seg[0][3] = &animation.header;
    for (const auto [dx, dy] : {std::pair{0, 0}, {24, 0}, {0, 24}, {24, 24}, {12, 0}, {24, 12}, {12, 24}, {0, 12}}) {
        auto world = std::make_unique<game::s_game_state>(game::current_state);
        auto& system = world->stars.at(*star);
        system.spectral_class = STAR_CLASS_BLACK_HOLE;
        system.x = 100;
        system.y = 200;
        system.visited.set_slot(0);
        const s_nebula geometry[]{{static_cast<int16_t>(100 + dx), static_cast<int16_t>(200 + dy), 0}};
        game_random::Set_Random_Seed(1);
        world->random_seed = 1;
        MAPGEN::Black_Hole_Fix(*world, 0, geometry);
        DOCTEST_CHECK(system.spectral_class < STAR_CLASS_BLACK_HOLE);
        DOCTEST_REQUIRE(world->planets.size() == 1);
        const auto& planet = world->planets.begin()->second;
        DOCTEST_CHECK(planet.star_id == *star);
        DOCTEST_CHECK(system.orbit_planet_ids[planet.orbit] == planet.id);
        DOCTEST_CHECK(system.visited.none());
        DOCTEST_CHECK(game::current_state.stars == live_stars);
        DOCTEST_CHECK(game::current_state.planets.empty());
        DOCTEST_CHECK(game_random::Get_Random_Seed() == 1);
    }
    game::current_state.geometry.nebulas[0] = {100, 200, 0};
    game::current_state.geometry.nebula_count = 1;
    auto world = std::make_unique<game::s_game_state>(game::current_state);
    world->stars.at(*star).spectral_class = STAR_CLASS_BLACK_HOLE;
    world->stars.at(*star).x = 100;
    world->stars.at(*star).y = 200;
    MAPGEN::Black_Hole_Fix(*world, 0, {});
    DOCTEST_CHECK(world->stars.at(*star).spectral_class == STAR_CLASS_BLACK_HOLE);
    DOCTEST_CHECK(world->planets.empty());
}

DOCTEST_TEST_CASE("monster setup assigns RNG draws and allocations in draft roster order") {
    test::s_game_state fixture;
    s_saved_rng rng;
    test::s_saved_array names{MOX::race_names};
    for (int i = 14; i < 20; ++i) MOX::race_names[i] = const_cast<char*>("Monster");
    auto& world = game::current_state;
    for (int i = 0; i < 3; ++i) DOCTEST_REQUIRE(game::Create_Star(world));
    const auto replaced = game::Replace_Draft_Star(world, 0);
    DOCTEST_REQUIRE(replaced);
    for (const auto key : world.star_order) {
        auto& star = world.stars.at(key);
        star.system_special = SYSTEM_SPECIAL_SPACE_MONSTER;
        star.twinkling1 = SYSTEM_SPECIAL_NO_SPECIAL;
        for (int orbit = 0; orbit < 2; ++orbit) {
            const auto planet = game::Create_Planet(world, {.star_id = key, .orbit = static_cast<int8_t>(orbit), .planet_type = PLANET_TYPE_PLANET});
            DOCTEST_REQUIRE(planet);
            star.orbit_planet_ids[orbit] = *planet;
        }
    }
    const auto original = std::make_unique<game::s_game_state>(world);
    game_random::Set_Random_Seed(1);
    int row = 0;
    for (const auto key : world.star_order) {
        auto& star = world.stars.at(key);
        const auto type = game_random::Random(5) + 9;
        if (row == 0) DOCTEST_CHECK(type == 11);
        const auto planet = HOMEGEN::Random_Planet(world, key);
        ship_slots::Reserve(world, static_cast<int16_t>(world.ship_slots.size()), game::owner_slot{MAX_PLAYERS});
        DOCTEST_REQUIRE(SHIPS::Build_Nonplayer_Ship(static_cast<int16_t>(type), static_cast<int16_t>(row), 0) != game::NO_SHIP);
        star.system_special = star.twinkling1;
        star.twinkling1 = 0;
        HOMEGEN::Upgrade_Planet_Guarded_By_Monster(&world.planets.at(planet), static_cast<int16_t>(type));
        ++row;
    }
    const auto expected = std::make_unique<game::s_game_state>(world);
    const auto expected_seed = game_random::Get_Random_Seed();
    world = *original;
    game_random::Set_Random_Seed(1);
    INITGAME::Make_System_Monsters_Into_Ships();
    DOCTEST_CHECK(world.ship_slots == expected->ship_slots);
    DOCTEST_CHECK(world.ships == expected->ships);
    DOCTEST_CHECK(world.planets == expected->planets);
    DOCTEST_CHECK(world.stars == expected->stars);
    DOCTEST_CHECK(world.next_ship_id == expected->next_ship_id);
    DOCTEST_CHECK(world.ship_generations == expected->ship_generations);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == expected_seed);
}

DOCTEST_TEST_CASE("native galaxy finishing seeds guards, paired wormholes and distinct officers in the supplied draft") {
    test::s_game_state fixture;
    test::s_saved_array names{MOX::race_names};
    for (int i = 14; i < 20; ++i) MOX::race_names[i] = const_cast<char*>("Monster");
    test::s_saved_value wormholes{MAPGEN::special_generation_config.generate_wormholes};
    test::s_saved_value preference{MOX2::user_wants_n_space_monsters};
    MAPGEN::special_generation_config.generate_wormholes = 1;
    MOX2::user_wants_n_space_monsters = 0;
    auto draft = std::make_unique<game::s_game_state>();
    auto& state = *draft;
    state.player_count = 2;
    state.rules.galaxy_size = GALAXY_SIZE_SMALL;
    state.rules.starting_civilization_level = STARTING_CIVILIZATION_LEVEL_ADVANCED;
    state.rules.strategic_combat_flag = 1;
    state.geometry.max_x = 1500;
    state.geometry.max_y = 600;
    state.next_star_id = 70000;
    state.next_planet_id = 71000;
    state.next_ship_id = 90000;
    state.random_seed = 1;
    state.players[0].traits[TRAIT_REPULSIVE] = 1;
    for (auto& leader : state.leaders) leader.status = -1;

    for (int16_t row = 0; row < 8; ++row) {
        const auto star = game::Create_Star(state, {.x = static_cast<int16_t>(row * 180), .y = 100,
            .spectral_class = STAR_CLASS_G});
        DOCTEST_REQUIRE(star);
        const auto planet = game::Create_Planet(state, {.star_id = *star, .planet_type = PLANET_TYPE_PLANET,
            .size = PLANET_SIZE_TINY, .mineral_class = MINERAL_RESOURCE_POOR});
        DOCTEST_REQUIRE(planet);
        state.stars.at(*star).orbit_planet_ids[0] = *planet;
        if (row == 1 || row == 2) state.players[row - 1].home_planet_id = *planet;
    }
    auto& orion = state.stars.at(state.star_order[0]);
    strlcpy(orion.name, "Orion", sizeof(orion.name));
    orion.system_special = SYSTEM_SPECIAL_ORION_STAR;
    auto& guarded = state.stars.at(state.star_order[3]);
    guarded.system_special = SYSTEM_SPECIAL_GEM_DEPOSITS;
    state.planets.at(guarded.orbit_planet_ids[0]).planet_special = SYSTEM_SPECIAL_GEM_DEPOSITS;
    state.stars.at(state.star_order[6]).system_special = SYSTEM_SPECIAL_MAROONED_HERO;
    state.stars.at(state.star_order[7]).spectral_class = STAR_CLASS_BLACK_HOLE;

    const int16_t protected_food_rows[]{4, 5, 6};
    MAPGEN::s_generation_rolls rolls{.wormholes = 1};
    auto twin_rolls = rolls;
    auto twin = std::make_unique<game::s_game_state>(state);
    game::current_state = state;
    game_random::Set_Random_Seed(17);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);

    const SHIPS::s_nonplayer_placement placement{30, 37, 37};
    INITGAME::Seed_Galaxy_Encounters(state, protected_food_rows, rolls, 3, 30, placement);
    INITGAME::Seed_Galaxy_Encounters(*twin, protected_food_rows, twin_rolls, 3, 30, placement);
    DOCTEST_CHECK(state == *twin);
    DOCTEST_REQUIRE(state.ship_slots.size() == 2);
    DOCTEST_CHECK(state.ships.at(state.ship_slots[0]).position.star_id == guarded.id);
    const auto& guardian = state.ships.at(state.ship_slots[1]);
    DOCTEST_CHECK(guardian.position.star_id == orion.id);
    DOCTEST_CHECK(factions::Legacy_Code(guardian.owner) == NONPLAYER_SHIP_TYPE_GUARDIAN);
    DOCTEST_CHECK(guarded.system_special == SYSTEM_SPECIAL_GEM_DEPOSITS);
    DOCTEST_CHECK(guarded.twinkling1 == 0);
    DOCTEST_CHECK(state.planets.at(guarded.orbit_planet_ids[0]).mineral_class >= MINERAL_RESOURCE_RICH);
    DOCTEST_CHECK(state.stars.at(state.star_order[4]).wormhole_star_id == state.star_order[5]);
    DOCTEST_CHECK(state.stars.at(state.star_order[5]).wormhole_star_id == state.star_order[4]);
    for (const int row : {0, 1, 2, 3, 6, 7}) {
        DOCTEST_CHECK(state.stars.at(state.star_order[row]).wormhole_star_id == game::NO_STAR);
    }
    int employed[MAX_PLAYERS]{};
    int marooned = 0;
    for (const auto& leader : state.leaders) {
        if (leader.status == 4) ++employed[leader.employer.id];
        if (leader.status == 5) {
            ++marooned;
            DOCTEST_CHECK(leader.star_location == state.star_order[6]);
        }
    }
    DOCTEST_CHECK(employed[0] == 1);
    DOCTEST_CHECK(employed[1] == 2);
    DOCTEST_CHECK(marooned == 1);
    DOCTEST_CHECK(state.random_seed != 1);
    DOCTEST_CHECK(game::current_state == *live_before);
    DOCTEST_CHECK(MOX2::user_wants_n_space_monsters == 0);
}

DOCTEST_TEST_CASE("system demand choice and acceptance retain identity across modal changes") {
    test::s_game_state fixture;
    auto& world = game::current_state;
    world.player_count = 2;
    world.next_star_id = 70000;
    world.players[0].home_planet_id = world.players[1].home_planet_id = game::NO_PLANET;
    world.players[1].ship_range = 100;
    const auto selected = game::Create_Star(world);
    const auto keeper = game::Create_Star(world);
    const auto receiver = game::Create_Star(world);
    DOCTEST_REQUIRE(selected);
    DOCTEST_REQUIRE(keeper);
    DOCTEST_REQUIRE(receiver);
    for (const auto key : world.star_order) std::ranges::fill(world.stars.at(key).surrender_to, game::star_surrender_order::None());
    world.stars.at(*selected).has_colony.set_slot(0);
    world.stars.at(*keeper).has_colony.set_slot(0);
    world.stars.at(*receiver).has_colony.set_slot(1);
    const auto original = std::make_unique<game::s_game_state>(world);
    test::s_saved_value prompt{DIP_SCRN::system_demand_prompt};
    static int action;
    DIP_SCRN::system_demand_prompt = +[](game::id_star key, game::id_player giver, game::id_player asker) -> int16_t {
        DOCTEST_CHECK(giver == game::id_player{0});
        DOCTEST_CHECK(asker == game::id_player{1});
        if (action == 3) return -1;
        auto& state = game::current_state;
        if (action == 0) {
            std::swap(state.star_order[0], state.star_order[1]);
            state.star_order_sorted = false;
        } else if (action == 1) {
            state.stars.erase(key);
            std::erase(state.star_order, key);
        } else {
            const auto replacement = game::Replace_Draft_Star(state, static_cast<size_t>(game::Star_Slot(state, key)));
            if (!replacement) return -1;
            auto& star = state.stars.at(*replacement);
            star.has_colony.set_slot(0);
            std::ranges::fill(star.surrender_to, game::star_surrender_order::None());
        }
        return 0;
    };
    for (action = 0; action < 4; ++action) {
        world = *original;
        const auto choice = DIP_SCRN::Get_Human_Demand_Choice(game::id_player{0}, game::id_player{1}, 7, *selected);
        DOCTEST_CHECK(choice == (action == 0 ? 1 : 0));
        if (choice == 1) DIP_SCRN::Diplomacy_Give_In_To_Demand(game::id_player{1}, game::id_player{0}, 7, 0, *selected);
        for (const auto& [key, star] : world.stars) {
            if (action == 0 && key == *selected) DOCTEST_CHECK(star.surrender_to[0].Ordered_Recipient() == game::id_player{1});
            else DOCTEST_CHECK(star.surrender_to[0].Is_None());
        }
    }
}

DOCTEST_TEST_CASE("government grants leave existing templates, builds and refits priced as before") {
    test::s_game_state fixture;
    test::s_saved_array saved_hulls{TECHDATA::hull_data};
    test::s_saved_array saved_drives{TECHDATA::drives};
    test::s_saved_array saved_armor{TECHDATA::armor};
    test::s_saved_array saved_computers{TECHDATA::computers};
    test::s_saved_array saved_shields{TECHDATA::shields};
    test::s_saved_array saved_governments{COLCALC::government_bonuses};
    std::ranges::fill(TECHDATA::drives, s_tech_drive_data{});
    std::ranges::fill(TECHDATA::armor, s_tech_armor_data{});
    std::ranges::fill(TECHDATA::computers, s_tech_computer_data{});
    std::ranges::fill(TECHDATA::shields, s_tech_shield_data{});
    TECHDATA::hull_data[SHIP_SIZE_SMALL].cost = 200;
    TECHDATA::hull_data[SHIP_SIZE_SMALL].size = 100;
    for (const auto [app, government] : {std::pair{TECH_APP_CONFEDERATION, GOVERNMENT_CONFEDERATION},
        std::pair{TECH_APP_FEDERATION, GOVERNMENT_FEDERATION},
        std::pair{TECH_APP_GALACTIC_UNIFICATION, GOVERNMENT_GALACTIC_UNIFICATION},
        std::pair{TECH_APP_IMPERIUM, GOVERNMENT_IMPERIUM}}) {
        COLCALC::government_bonuses[government].cost_reduction = {1, 2};
        for (const bool strategic : {false, true}) {
            DOCTEST_CAPTURE(app);
            DOCTEST_CAPTURE(strategic);
            auto world = std::make_unique<game::s_game_state>();
            world->player_count = 1;
            world->rules.game_difficulty = GAME_DIFFICULTY_TUTOR;
            world->rules.strategic_combat_flag = strategic;
            world->rules.xenons_exist = 1;
            world->stardate = 35123;
            auto& player = world->players[0];
            player.objectives = PLAYER_OBJECTIVE_HUMAN;
            auto& design = player.ship_designs[0];
            strlcpy(design.name, "Keep this design", sizeof(design.name));
            design.cost = strategic ? 300 : 200;
            design.previous_owner = game::owner_slot{0};
            design.date_of_design = 35001;
            const auto before = design;
            constexpr game::id_ship building{90000}, refitting{90001};
            world->ships.emplace(building, s_ship_data{.d = design, .owner = game::owner_slot{0}, .status = 6, .id = building});
            world->ships.emplace(refitting, s_ship_data{.d = design, .owner = game::owner_slot{0}, .status = 4, .id = refitting});
            world->ships.at(refitting).d.cost = 17;
            const auto seed = game_random::Get_Random_Seed();
            const auto live_player = game::current_state.players[0];
            COLCALC::Player_Gets_Tech_App(*world, &player, app, {.combat_x = -1000});
            DOCTEST_CHECK(design == before);
            DOCTEST_CHECK(world->ships.at(building).d == before);
            DOCTEST_CHECK(world->ships.at(refitting).d.cost == 17);
            DOCTEST_CHECK(player.ship_designs[1] == s_ship_design{});
            DOCTEST_CHECK(player.traits[TRAIT_CURRENT_GOVERNMENT] == government);
            DOCTEST_CHECK(game_random::Get_Random_Seed() == seed);
            DOCTEST_CHECK(game::current_state.players[0] == live_player);
        }
    }
}

DOCTEST_TEST_CASE("system offers and strategic queries retain sparse star keys across confirmation changes") {
    test::s_game_state fixture;
    auto& world = game::current_state;
    world.player_count = 2;
    world.next_star_id = 70000;
    world.players[0].home_planet_id = world.players[1].home_planet_id = game::NO_PLANET;
    const auto offered = game::Create_Star(world);
    const auto keeper = game::Create_Star(world);
    const auto receiver = game::Create_Star(world);
    DOCTEST_REQUIRE(offered);
    DOCTEST_REQUIRE(keeper);
    DOCTEST_REQUIRE(receiver);
    for (auto key : {*offered, *keeper, *receiver}) std::ranges::fill(world.stars.at(key).surrender_to, game::star_surrender_order::None());
    world.stars.at(*keeper).x = 30;
    for (auto key : {*offered, *keeper}) world.stars.at(key).has_colony.set_slot(0);
    world.stars.at(*receiver).has_colony.set_slot(1);
    world.players[1].ship_range = 100;
    for (const auto [star, owner] : {std::pair{*offered, 0}, std::pair{*keeper, 0}, std::pair{*receiver, 1}}) {
        const auto planet = game::Create_Planet(world, {.star_id = star});
        DOCTEST_REQUIRE(planet);
        const auto colony = game::Create_Colony(world, {.owner = game::id_player{static_cast<uint32_t>(owner)}, .planet_id = *planet});
        DOCTEST_REQUIRE(colony);
        world.stars.at(star).orbit_planet_ids[0] = *planet;
        world.planets.at(*planet).colony_id = *colony;
    }
    const auto selection = game::Star_Key_At_Slot(world, 0);
    std::swap(world.star_order[0], world.star_order[1]);
    world.star_order_sorted = false;
    DOCTEST_CHECK(COMBFIND::Closest_Other_Colony_Star(world, game::id_player{0}, selection) == *keeper);
    DOCTEST_CHECK(COMBFIND::Closest_Other_Colony_Star(world, game::id_player{0}, game::NO_STAR) == game::NO_STAR);
    DOCTEST_CHECK(HACCESS::Player_Has_Colony_In_System(world, game::id_player{0}, selection));
    DOCTEST_CHECK_FALSE(HACCESS::Player_Has_Colony_In_System(world, game::id_player{0}, game::NO_STAR));
    DOCTEST_REQUIRE(DIP_SCRN::Commit_System_Offer(selection, game::id_player{0}, game::id_player{1}));
    DOCTEST_CHECK(world.stars.at(selection).surrender_to[0].Ordered_Recipient() == game::id_player{1});
    DOCTEST_CHECK(world.stars.at(*keeper).surrender_to[0].Is_None());
    const auto selected_slot = game::Star_Slot(world, selection);
    const auto replacement = game::Replace_Draft_Star(world, static_cast<size_t>(selected_slot));
    DOCTEST_REQUIRE(replacement);
    std::ranges::fill(world.stars.at(*replacement).surrender_to, game::star_surrender_order::None());
    world.stars.at(*replacement).has_colony.set_slot(0);
    DOCTEST_REQUIRE(COLCALC::May_Surrender_Star(world, *replacement, game::id_player{0}, game::id_player{1}));
    DOCTEST_CHECK_FALSE(DIP_SCRN::Commit_System_Offer(selection, game::id_player{0}, game::id_player{1}));
    DOCTEST_CHECK(world.stars.at(*replacement).surrender_to[0].Is_None());

    game::owner_bitmap pending[MAX_STARS + 1]{};
    pending[game::Star_Slot(world, *keeper)].set(0);
    pending[game::ANTARES_POSITION].set(NONPLAYER_SHIP_TYPE_ANTARAN);
    DOCTEST_CHECK(COMBFIND::Pick_Attacker_At_Star({game::e_star_destination::star, *keeper}, pending) == game::owner_slot{0});
    DOCTEST_CHECK(COMBFIND::Pick_Attacker_At_Star({game::e_star_destination::antares, game::NO_STAR}, pending) == game::owner_slot{NONPLAYER_SHIP_TYPE_ANTARAN});
    DOCTEST_CHECK(COMBFIND::Pick_Attacker_At_Star({}, pending) == game::NO_OWNER);
}

DOCTEST_TEST_CASE("combat presence packets keep the legacy fields and decode only into the selected row") {
    const auto session = std::make_unique<NETMOX::s_network_session>();
    auto& client = session->received_combat_presence.emplace();
    client.players[0].transport_count = 3;
    COMBFIND::s_star_presence incoming;
    incoming.players[0] = {{-1, 2, 3, 4, 5}, 6, 7, 8, 0x1234, 9};
    incoming.players[MAX_PLAYERS - 1].transport_count = -2;
    incoming.nonplayer = 0x12;
    std::array<uint8_t, 11 * MAX_PLAYERS + 1> expected{0xff, 2, 3, 4, 5, 6, 7, 8, 0x34, 0x12, 9};
    expected[11 * (MAX_PLAYERS - 1) + 8] = 0xfe;
    expected[11 * (MAX_PLAYERS - 1) + 9] = 0xff;
    expected.back() = 0x12;
    decltype(expected) payload{};
    NETPROTO::Packet_Writer_ writer(payload.data(), payload.size(), "test presence overflow");
    COMBFIND::Send_Star_Player_Presence(&writer, incoming);
    DOCTEST_CHECK(writer.Length() == payload.size());
    DOCTEST_CHECK(payload == expected);

    DOCTEST_CHECK(session->Combat_Presence(-1) == &client);
    NETPROTO::Packet_Reader_ ignored(payload.data(), payload.size(), "test presence underflow");
    COMBFIND::Decode_Star_Player_Presence(&ignored, session->Combat_Presence(1));
    DOCTEST_CHECK(ignored.Remaining() == 0);
    DOCTEST_CHECK((client.players[0].transport_count == 3));

    auto& search = session->combat_search.emplace();
    search.current_row = 1;
    NETPROTO::Packet_Reader_ reader(expected.data(), expected.size(), "test presence underflow");
    COMBFIND::Decode_Star_Player_Presence(&reader, session->Combat_Presence(-1));
    DOCTEST_CHECK(reader.Remaining() == 0);
    const auto& row = search.stars[1];
    const auto& player = row.players[0];
    DOCTEST_CHECK(std::ranges::equal(player.ship_sizes, std::array<int8_t, 5>{-1, 2, 3, 4, 5}));
    DOCTEST_CHECK(player.has_transport == 6);
    DOCTEST_CHECK(player.has_player == 7);
    DOCTEST_CHECK(player.colony_count == 8);
    DOCTEST_CHECK(player.transport_count == 0x1234);
    DOCTEST_CHECK(player.transport_unk == 9);
    DOCTEST_CHECK(row.players[MAX_PLAYERS - 1].transport_count == -2);
    DOCTEST_CHECK(search.stars[1].nonplayer == 0x12);
    DOCTEST_CHECK((search.stars[0].players[0].transport_count == 0));
    DOCTEST_CHECK((client.players[0].transport_count == 3));
}

DOCTEST_TEST_CASE("detached AI buying charges only its own budget once and uses its own hull price") {
    test::s_game_state fixture;
    auto& live = game::current_state;
    live.player_count = 1;
    const auto star = game::Create_Star(live);
    DOCTEST_REQUIRE(star);
    const auto planet = game::Create_Planet(live, {.star_id = *star});
    DOCTEST_REQUIRE(planet);
    const auto colony = game::Create_Colony(live, {.owner = 0, .planet_id = *planet});
    DOCTEST_REQUIRE(colony);
    live.players[0].bc = 9000;
    auto world = std::make_unique<game::s_game_state>(live);
    constexpr game::id_ship hull{90000};
    world->ships.emplace(hull, s_ship_data{.id = hull});
    world->ships.at(hull).d.cost = 100;
    auto& order = world->colonies.at(*colony);
    order.producing[0] = game::Queued_Ship_Product(hull);
    order.production_spent = 50;
    order.production[ECON_INDUSTRY] = 5;
    world->players[0].bc = 1000;
    const auto expected_cost = COLCALC::Production_Cost_To_Buy(100, 50);
    AIDATA::s_state ai{};
    ai.colonies[*colony].other_player_arrivals = 1;
    DOCTEST_SUBCASE("the live colony has the same key") {}
    DOCTEST_SUBCASE("the colony key exists only in the supplied world") { live.colonies.clear(); }
    const auto live_colonies = live.colonies;
    const auto live_player = live.players[0];
    const auto live_seed = game_random::Get_Random_Seed();
    world->random_seed = 0;
    AIBUILD::Empire_Buy_Outright(&ai, world.get(), game::id_player{0});
    DOCTEST_CHECK(world->players[0].bc == 1000 - expected_cost);
    DOCTEST_CHECK(static_cast<int>(order.bought_outright) == 50);
    DOCTEST_CHECK(COLCALC::Colony_N_Turns_To_Produce(*world, &order) == 10);
    AIBUILD::Empire_Buy_Outright(&ai, world.get(), game::id_player{0});
    DOCTEST_CHECK(world->players[0].bc == 1000 - expected_cost);
    DOCTEST_CHECK(live.players[0] == live_player);
    DOCTEST_CHECK(live.colonies == live_colonies);
    DOCTEST_CHECK(world->random_seed == 12345u);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == live_seed);
}

DOCTEST_TEST_CASE("detached autobuild eligibility uses its own tech and system queues") {
    test::s_game_state fixture;
    auto& live = game::current_state;
    live.player_count = 1;
    const auto star = game::Create_Star(live);
    DOCTEST_REQUIRE(star);
    const auto planet = game::Create_Planet(live, {.star_id = *star});
    DOCTEST_REQUIRE(planet);
    const auto colony = game::Create_Colony(live, {.owner = 0, .planet_id = *planet, .n_pops = 1});
    DOCTEST_REQUIRE(colony);
    live.stars.at(*star).orbit_planet_ids[0] = *planet;
    live.planets.at(*planet).colony_id = *colony;
    auto world = std::make_unique<game::s_game_state>(live);
    auto& target = world->colonies.at(*colony);
    auto& building = TECHDATA::buildings[BUILDING_ARTEMIS_SYSTEM_NET];
    test::s_saved_value saved_building{building};
    building.tech_app = TECH_APP_ARTEMIS_SYSTEM_NET;
    world->players[0].tech_applications[building.tech_app] = TECH_RESEARCH_STATUS_RESEARCHED;
    world->colonies.at(*colony).producing[0] = BUILDING_ARTEMIS_SYSTEM_NET;
    DOCTEST_CHECK(COLCALC::Colony_Can_Build_Product(*world, &target, BUILDING_ARTEMIS_SYSTEM_NET) == 2);
    world->colonies.at(*colony).producing[0] = COLONY_PRODUCTION_NONE;
    uint16_t buildable[BUILDING_COUNT]{};
    AIBUILD::Find_Buildable_Buildings(*world, &target, buildable);
    DOCTEST_CHECK(buildable[BUILDING_ARTEMIS_SYSTEM_NET] == 1);
    DOCTEST_CHECK(COLCALC::Colony_Can_Build_Product(&live.colonies.at(*colony), BUILDING_ARTEMIS_SYSTEM_NET) == 0);
    test::s_saved_value saved_rules{AIBUILD::rules};
    for (auto& candidate : AIBUILD::rules.autobuild.candidates) candidate.enabled = false;
    auto& choice = AIBUILD::rules.autobuild.candidates[BUILDING_ARTEMIS_SYSTEM_NET];
    choice = {.enabled = true};
    choice.weight.base = choice.weight.clamp.maximum = 100;
    AIBUILD::rules.autobuild.cutoff.mode = production_rules::CUTOFF_DISABLED;
    AIDATA::s_state ai{};
    AIBUILD::Assign_Colony_New_Building(&ai, world.get(), GAME_DIFFICULTY_TUTOR, *colony, &target);
    DOCTEST_CHECK(target.producing[0] == BUILDING_ARTEMIS_SYSTEM_NET);
    DOCTEST_CHECK(live.colonies.at(*colony).producing[0] != BUILDING_ARTEMIS_SYSTEM_NET);
    auto& terraforming = TECHDATA::buildings[BUILDING_TERRAFORMING];
    test::s_saved_value saved_terraforming{terraforming};
    terraforming.cost = 100;
    world->planets.at(*planet).n_terraforms = 2;
    DOCTEST_CHECK(COLCALC::Colony_Product_Cost(*world, &target, BUILDING_TERRAFORMING) == 100 + 2 * COLCALC::misc_costs.terraforming_step);
    DOCTEST_CHECK(live.planets.at(*planet).n_terraforms == 0);
}

DOCTEST_TEST_CASE("tech grants use the supplied world's difficulty for production, taxes, upkeep and growth") {
    test::s_game_state fixture;
    test::s_saved_value settings{MOX::settings};
    auto base = std::make_unique<game::s_game_state>();
    base->player_count = 1;
    base->players[0].objectives = PLAYER_OBJECTIVE_INDUSTRIALIST;
    const auto star = game::Create_Star(*base);
    DOCTEST_REQUIRE(star);
    const auto planet = game::Create_Planet(*base, {.star_id = *star, .size = PLANET_SIZE_HUGE, .climate = PLANET_CLIMATE_TERRAN, .food_per_farmer = 4});
    DOCTEST_REQUIRE(planet);
    const auto colony = game::Create_Colony(*base, {.owner = 0, .planet_id = *planet, .n_pops = 8});
    DOCTEST_REQUIRE(colony);
    base->stars.at(*star).orbit_planet_ids[0] = *planet;
    base->planets.at(*planet).colony_id = *colony;
    for (auto& pop : base->colonies.at(*colony).pop) { pop.group = 0; pop.profession = POP::PROF_WORKER; }
    ship_slots::Resize(*base, 1);
    s_ship_data hull{.id = game::id_ship{90000}};
    hull.owner = game::owner_slot{0};
    hull.d.size = SHIP_SIZE_DOOM_STAR;
    hull.position.Set({game::e_ship_location::at_star, *star});
    ship_slots::Put(*base, 0, hull);
    auto first = std::make_unique<game::s_game_state>(*base);
    auto second = std::make_unique<game::s_game_state>(*base);
    first->rules.game_difficulty = second->rules.game_difficulty = GAME_DIFFICULTY_IMPOSSIBLE;
    const game::s_tech_grant_context context{};
    MOX::settings.game_difficulty = GAME_DIFFICULTY_TUTOR;
    COLCALC::Player_Gets_Tech_App(*first, &first->players[0], TECH_APP_JUMP_GATE, context);
    MOX::settings.game_difficulty = GAME_DIFFICULTY_AVERAGE;
    COLCALC::Player_Gets_Tech_App(*second, &second->players[0], TECH_APP_JUMP_GATE, context);
    DOCTEST_CHECK(first->colonies.at(*colony) == second->colonies.at(*colony));
    DOCTEST_CHECK(first->players[0] == second->players[0]);
    DOCTEST_CHECK(static_cast<int>(first->colonies.at(*colony).n_industry_recyclers) == GAME_DIFFICULTY_IMPOSSIBLE);
    const auto& empire = first->players[0];
    DOCTEST_REQUIRE(empire.command_points_used > empire.command_points);
    DOCTEST_CHECK(empire.maintenance[2] == (12 - GAME_DIFFICULTY_IMPOSSIBLE) * (empire.command_points_used - empire.command_points));
}

DOCTEST_TEST_CASE("Doom Star refresh and instant upgrade use the detached player's equipment and cost") {
    test::s_game_state fixture;
    auto& live = game::current_state;
    live.player_count = 1;
    constexpr game::id_player player_id{0};
    const auto live_player = live.players[0];
    auto world = std::make_unique<game::s_game_state>(live);
    auto& player = world->players[0];
    player.traits[TRAIT_CURRENT_GOVERNMENT] = GOVERNMENT_DEMOCRACY;
    player.tech_applications[TECH_APP_TRITANIUM_ARMOR] = TECH_RESEARCH_STATUS_RESEARCHED;
    player.total_pop = 100;
    auto& template_hull = TECHDATA::hull_data[HULL_DOOM_STAR];
    test::s_saved_value saved_hull{template_hull};
    char name[] = "Doom Star";
    template_hull.name = name;
    template_hull.cost = 200;
    auto& armor = TECHDATA::armor[ARMOR_TRITANIUM_ARMOR];
    test::s_saved_value saved_armor{armor};
    armor.tech_app_id = TECH_APP_TRITANIUM_ARMOR;
    auto& reduction = COLCALC::government_bonuses[GOVERNMENT_DEMOCRACY].cost_reduction;
    test::s_saved_value saved_reduction{reduction};
    reduction = {1, 4};
    test::s_saved_value saved_date{game::current_state.stardate};
    game::current_state.stardate = 35000;

    const auto star = game::Create_Star(*world);
    DOCTEST_REQUIRE(star);
    const auto planet = game::Create_Planet(*world, {.star_id = *star});
    DOCTEST_REQUIRE(planet);
    const auto colony = game::Create_Colony(*world, {.owner = player_id, .planet_id = *planet});
    DOCTEST_REQUIRE(colony);
    constexpr game::id_ship key{90000};
    s_ship_data ship{.id = key};
    ship.owner = factions::From_Player(player_id);
    ship.position.Set({game::e_ship_location::at_star, *star});
    ship.d.ship_type = SHIP_TYPE_COMBAT;
    ship.d.size = SHIP_SIZE_DOOM_STAR;
    ship_slots::Resize(*world, 1);
    AIDATA::s_state ai{};
    auto& work = ai.players[0].colony_work;
    aidudes::s_ai_colony_context ctx{player_id, &player, &work, world.get(), GAME_DIFFICULTY_AVERAGE, 1, 35123, -1000};
    DOCTEST_SUBCASE("queued refresh") {
        ship.status = 6;
        ship_slots::Put(*world, 0, ship);
        world->colonies.at(*colony).producing[0] = game::Queued_Ship_Product(key);
        work.colonies.push_back({.colony_id = *colony});
        aidudes::Keep_Ship_Designs_Up_To_Date(&ctx);
    }
    DOCTEST_SUBCASE("instant upgrade") {
        ship_slots::Put(*world, 0, ship);
        ai.players[0].empire.colony_count = 2;
        ai.players[0].refits.push_back({key, 500});
        const auto seed = game_random::Get_Random_Seed();
        world->random_seed = 1;
        aidudes::Do_Ship_Upgrade_Cheats(&ai, &ctx);
        DOCTEST_CHECK(world->random_seed == 2524885223u);
        DOCTEST_CHECK(game_random::Get_Random_Seed() == seed);
        DOCTEST_CHECK(ai.players[0].refits.empty());
    }
    const auto& installed = world->ships.at(key).d;
    DOCTEST_CHECK(installed.armor_type == ARMOR_TRITANIUM_ARMOR);
    DOCTEST_CHECK(installed.cost == 225);
    DOCTEST_CHECK(installed.date_of_design == 35123);
    DOCTEST_CHECK(live.players[0] == live_player);
    DOCTEST_CHECK(live.ships.empty());
}

DOCTEST_TEST_CASE("ground-tech assessment uses the supplied player's researched equipment") {
    test::s_game_state fixture;
    auto& live = game::current_state;
    live.player_count = 1;
    auto world = std::make_unique<game::s_game_state>(live);
    live.players[0].tech_applications[TECH_APP_POWERED_ARMOR] = TECH_RESEARCH_STATUS_RESEARCHED;
    world->players[0].tech_applications[TECH_APP_BATTLEOIDS] = TECH_RESEARCH_STATUS_RESEARCHED;
    AIDATA::s_state ai{};
    aitech::Compute_AI_Tech_Info(&ai, live, GAME_DIFFICULTY_AVERAGE, 0);
    DOCTEST_CHECK(ai.players[0].technology.ground_tech_score == 8);
    aitech::Compute_AI_Tech_Info(&ai, *world, GAME_DIFFICULTY_AVERAGE, 0);
    DOCTEST_CHECK(ai.players[0].technology.ground_tech_score == 5);
    DOCTEST_CHECK(live.players[0].tech_applications[TECH_APP_BATTLEOIDS] != TECH_RESEARCH_STATUS_RESEARCHED);
}

DOCTEST_TEST_CASE("home climate and planet selection use the supplied orbits and spectral class") {
    test::s_game_state fixture;
    auto& live = game::current_state;
    const auto star = game::Create_Star(live);
    DOCTEST_REQUIRE(star);
    const auto live_planet = game::Create_Planet(live, {.star_id = *star});
    DOCTEST_REQUIRE(live_planet);
    live.stars.at(*star).orbit_planet_ids[0] = *live_planet;
    live.stars.at(*star).spectral_class = STAR_CLASS_F;

    auto detached = std::make_unique<game::s_game_state>(live);
    const auto planet = game::Create_Planet(*detached, {.star_id = *star, .planet_type = PLANET_TYPE_PLANET});
    DOCTEST_REQUIRE(planet);
    auto& system = detached->stars.at(*star);
    system.orbit_planet_ids[0] = *planet;
    system.spectral_class = STAR_CLASS_BLACK_HOLE;
    auto& home = detached->planets.at(*planet);
    home.climate = PLANET_CLIMATE_TERRAN;
    DOCTEST_CHECK(HOMEGEN::Random_Planet(*detached, *star) == *planet);
    DOCTEST_CHECK(HOMEGEN::Enforce_Climate(*detached, *star, PLANET_CLIMATE_TERRAN) == *planet);
    DOCTEST_CHECK(home.food_per_farmer == 0);

    test::s_saved_array saved_weights{MOX::climate_roll_table[PLANET_CLIMATE_TERRAN]};
    std::ranges::fill(MOX::climate_roll_table[PLANET_CLIMATE_TERRAN], 1);
    const auto original_star = live.stars.at(*star);
    const auto original_planet = live.planets.at(*live_planet);
    home.climate = PLANET_CLIMATE_BARREN;
    DOCTEST_CHECK(HOMEGEN::Enforce_Climate(*detached, *star, PLANET_CLIMATE_TERRAN) == *planet);
    DOCTEST_CHECK(home.climate == PLANET_CLIMATE_TERRAN);
    DOCTEST_CHECK(system.spectral_class < STAR_CLASS_BLACK_HOLE);
    DOCTEST_CHECK(home.food_per_farmer == MOX::food_per_farmer_table[PLANET_CLIMATE_TERRAN]);
    DOCTEST_CHECK(live.stars.at(*star) == original_star);
    DOCTEST_CHECK(live.planets.at(*live_planet) == original_planet);
}

DOCTEST_TEST_CASE("colony AI classifies, sorts and recalculates the supplied colonies") {
    test::s_game_state fixture;
    auto& live = game::current_state;
    live.player_count = 1;
    const game::id_player owner{0};
    live.players[0].objectives = PLAYER_OBJECTIVE_INDUSTRIALIST;
    live.players[0].do_not_research = 1;
    live.players[0].traits[TRAIT_CURRENT_GOVERNMENT] = GOVERNMENT_UNIFICATION;
    std::array<game::id_star, 2> stars;
    std::array<game::id_planet, 2> planets;
    std::array<game::id_colony, 2> colonies;
    for (int i = 0; i < 2; ++i) {
        const auto star = game::Create_Star(live);
        DOCTEST_REQUIRE(star);
        stars[i] = *star;
        const auto planet = game::Create_Planet(live, {.star_id = *star, .gravity_class = PLANET_GRAVITY_NORMAL_G});
        DOCTEST_REQUIRE(planet);
        planets[i] = *planet;
        const auto id = game::Create_Colony(live, {.owner = 0, .planet_id = *planet, .n_pops = 3});
        DOCTEST_REQUIRE(id);
        colonies[i] = *id;
        live.planets.at(*planet).colony_id = *id;
        live.planets.at(*planet).food_per_farmer = 2;
        live.stars.at(*star).orbit_planet_ids[0] = *planet;
        auto& colony = live.colonies.at(*id);
        std::ranges::fill(colony.producing, COLONY_PRODUCTION_NONE);
        colony.producing[0] = BUILDING_AUTOMATED_FACTORY;
        colony.bought_outright = 1;
        colony.food2_per_farmer = 2;
    }
    live.stars.at(stars[0]).blockaded.set(owner);
    auto world = std::make_unique<game::s_game_state>(live);
    world->stars.at(stars[0]).blockaded.reset(owner);
    world->stars.at(stars[1]).blockaded.set(owner);
    world->planets.at(planets[0]).food_per_farmer = 16;
    world->planets.at(planets[1]).food_per_farmer = 20;
    const auto old_colonies = live.colonies;
    const auto old_player = live.players[0];

    AIDATA::s_state ai{};
    aidudes::All_Colony_AI(&ai, *world, GAME_DIFFICULTY_TUTOR, 0, 35000, 0);
    const auto& work = ai.players[0].colony_work;
    DOCTEST_CHECK(work.complete);
    DOCTEST_REQUIRE(work.colonies.size() == 2);
    DOCTEST_CHECK(work.blockaded_count == 1);
    DOCTEST_CHECK(work.colonies[0].colony_id == colonies[1]);
    DOCTEST_CHECK(work.colonies[1].colony_id == colonies[0]);
    DOCTEST_CHECK(work.colonies[1].n_workers >= 1);
    DOCTEST_CHECK(world->colonies.at(colonies[0]).food2_per_farmer == 16);
    DOCTEST_CHECK(world->colonies.at(colonies[1]).food2_per_farmer == 20);
    DOCTEST_CHECK(live.colonies == old_colonies);
    DOCTEST_CHECK(live.players[0] == old_player);
}

DOCTEST_TEST_CASE("the AI colony pass assesses spies and rushes orders in the supplied empire") {
    test::s_game_state fixture;
    constexpr game::id_player owner{0}, rival{1};
    constexpr game::id_ship escort{90000};
    auto world = std::make_unique<game::s_game_state>();
    auto& state = *world;
    state.player_count = 2;
    state.stardate = 35000;
    state.rules.game_difficulty = GAME_DIFFICULTY_TUTOR;
    state.next_star_id = 70000;
    state.next_planet_id = 71000;
    state.next_colony_id = 72000;
    const auto star = game::Create_Star(state);
    DOCTEST_REQUIRE(star);
    const auto planet = game::Create_Planet(state, {.star_id = *star,
        .gravity_class = PLANET_GRAVITY_NORMAL_G, .food_per_farmer = 16});
    DOCTEST_REQUIRE(planet);
    const auto colony = game::Create_Colony(state, {.owner = owner, .planet_id = *planet, .n_pops = 3});
    DOCTEST_REQUIRE(colony);
    state.planets.at(*planet).colony_id = *colony;
    state.stars.at(*star).orbit_planet_ids[0] = *planet;
    state.stars.at(*star).has_colony.set(owner);

    auto& player = state.players[owner.id];
    player.objectives = PLAYER_OBJECTIVE_INDUSTRIALIST;
    player.do_not_research = 1;
    player.bc = 1000;
    player.home_planet_id = *planet;
    player.traits[TRAIT_SPYING_BONUS] = 100;
    state.players[rival.id].objectives = PLAYER_OBJECTIVE_HUMAN;
    state.players[rival.id].home_planet_id = game::NO_PLANET;
    BILL::Set_Their_Spy_Number(state, owner, owner, 2);
    BILL::Set_Their_Spy_Number(state, rival, owner, 4);
    auto& order = state.colonies.at(*colony);
    std::ranges::fill(order.producing, COLONY_PRODUCTION_NONE);
    order.producing[0] = BUILDING_AUTOMATED_FACTORY;
    order.production_spent = 50;
    order.production[ECON_INDUSTRY] = 5;
    for (int i = 0; i < order.n_pops; ++i) {
        order.pop[i] = {.group = 0, .profession = POP::PROF_WORKER, .assigned = true, .original_owner = owner};
    }
    test::s_saved_value saved_factory_cost{TECHDATA::buildings[BUILDING_AUTOMATED_FACTORY].cost};
    TECHDATA::buildings[BUILDING_AUTOMATED_FACTORY].cost = 100;
    const auto price = COLCALC::Colony_Cost_To_Buy_Producing_Product(state, &order);
    DOCTEST_REQUIRE(price > 0);

    s_ship_data ship{.id = escort};
    ship.owner = factions::From_Player(owner);
    ship.officer_id = game::NO_LEADER;
    ship.position.Set({game::e_ship_location::at_star, *star});
    ship.d.ship_type = SHIP_TYPE_COMBAT;
    ship_slots::Resize(state, 1);
    ship_slots::Put(state, 0, ship);
    AIDATA::s_state ai{};
    ai.players[owner.id].empire.contact_count = 1;
    ai.ships[escort].strengths[rival.id] = 100;
    ai.colonies[*colony].other_player_arrivals = 1;

    auto poor = std::make_unique<game::s_game_state>(state);
    poor->players[owner.id].bc = 0;
    BILL::Set_Their_Spy_Number(*poor, owner, owner, spy::MAX_SPIES_PER_TARGET);
    auto poor_ai = ai;
    game::current_state = state;
    BILL::Set_Their_Spy_Number(game::current_state, owner, owner, 25);
    game_random::Set_Random_Seed(17);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);

    aidudes::Run_Colony_AI(state, ai, 0);
    DOCTEST_CHECK(ai.players[owner.id].build.spies.current == 2);
    DOCTEST_CHECK(ai.players[owner.id].build.spies.additional_wanted == 3);
    DOCTEST_CHECK(ai.players[owner.id].colony_work.complete);
    DOCTEST_CHECK(order.producing[0] == BUILDING_AUTOMATED_FACTORY);
    DOCTEST_CHECK(order.bought_outright == 50);
    DOCTEST_CHECK(player.bc == 1000 - price);
    DOCTEST_CHECK(state.random_seed == 229283573u); // Three needs rolls, rush buy, freighter check.

    aidudes::Run_Colony_AI(*poor, poor_ai, 0);
    DOCTEST_CHECK(poor_ai.players[owner.id].build.spies.current == spy::MAX_SPIES_PER_TARGET);
    DOCTEST_CHECK(poor_ai.players[owner.id].build.spies.additional_wanted == 0);
    DOCTEST_CHECK(poor_ai.players[owner.id].colony_work.complete);
    DOCTEST_CHECK(poor->colonies.at(*colony).bought_outright == 0);
    DOCTEST_CHECK(poor->players[owner.id].bc == 0);
    DOCTEST_CHECK(poor->random_seed == 2802067423u); // Two needs rolls and freighter check.
    DOCTEST_CHECK(game::current_state == *live_before);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == 17);
}

DOCTEST_TEST_CASE("detached empire production recalculates the world whose order changed") {
    test::s_game_state fixture;
    auto& live = game::current_state;
    live.player_count = 1;
    const auto star = game::Create_Star(live);
    DOCTEST_REQUIRE(star);
    const auto planet = game::Create_Planet(live, {.star_id = *star});
    DOCTEST_REQUIRE(planet);
    const auto colony = game::Create_Colony(live, {.owner = 0, .planet_id = *planet, .n_pops = 1});
    DOCTEST_REQUIRE(colony);
    live.planets.at(*planet).food_per_farmer = 2;
    live.colonies.at(*colony).food2_per_farmer = 22;
    auto world = std::make_unique<game::s_game_state>(live);
    auto& draft = world->colonies.at(*colony);
    world->planets.at(*planet).food_per_farmer = 8;
    std::ranges::fill(draft.producing, COLONY_PRODUCTION_NONE);
    test::s_saved_value saved_rules{AIBUILD::rules};
    AIBUILD::rules.strategic.expansion.enabled = false;
    AIBUILD::rules.strategic.emergency_defense.enabled = false;
    AIBUILD::rules.strategic.economic_emergency.enabled = false;
    DOCTEST_SUBCASE("trade goods") {
        draft.producing[0] = COLONY_PRODUCTION_TRADE_GOODS;
    }
    DOCTEST_SUBCASE("economic emergency") {
        world->players[0].surplus_bc = -10;
        world->players[0].total_maintenance = 10;
        draft.production[ECON_INDUSTRY] = 5;
        AIBUILD::rules.strategic.economic_emergency.enabled = true;
        AIBUILD::rules.strategic.economic_emergency.product = COLONY_PRODUCTION_TRADE_GOODS;
    }
    const auto live_colony = live.colonies.at(*colony);
    const auto live_player = live.players[0];
    AIDATA::s_state ai{};
    aidudes::Assign_Empire_Building(&ai, world.get(), 0, 0, 35000, 0, game::id_player{0});
    DOCTEST_CHECK(draft.food2_per_farmer == 8);
    DOCTEST_CHECK(live.colonies.at(*colony) == live_colony);
    DOCTEST_CHECK(live.players[0] == live_player);
}

DOCTEST_TEST_CASE("detached empire production queues a new hull without allocating in the live roster") {
    test::s_game_state fixture;
    auto& live = game::current_state;
    live.player_count = 1;
    const auto star = game::Create_Star(live);
    DOCTEST_REQUIRE(star);
    const auto planet = game::Create_Planet(live, {.star_id = *star});
    DOCTEST_REQUIRE(planet);
    const auto colony = game::Create_Colony(live, {.owner = 0, .planet_id = *planet, .n_pops = 1});
    DOCTEST_REQUIRE(colony);
    auto world = std::make_unique<game::s_game_state>(live);
    world->next_ship_id = 90000;
    auto& player = world->players[0];
    player.ship_speed = player.ship_range = 5;
    player.ship_designs[SHIP_SIZE_SMALL].size = SHIP_SIZE_SMALL;
    player.ship_designs[SHIP_SIZE_SMALL].ship_type = SHIP_TYPE_COMBAT;
    strlcpy(player.ship_designs[SHIP_SIZE_SMALL].name, "Candidate", sizeof(player.ship_designs[SHIP_SIZE_SMALL].name));
    player.ship_designs[SHIP_SIZE_MEDIUM].cost = INT16_MAX;
    auto& order = world->colonies.at(*colony);
    std::ranges::fill(order.producing, COLONY_PRODUCTION_NONE);
    order.production[ECON_INDUSTRY] = 20;
    test::s_saved_value saved_rules{AIBUILD::rules};
    AIBUILD::rules.strategic.expansion.enabled = false;
    AIBUILD::rules.strategic.emergency_defense.enabled = false;
    AIBUILD::rules.strategic.economic_emergency.enabled = false;
    for (auto& choice : AIBUILD::rules.strategic.allocation.candidates) choice.enabled = false;
    auto& combat = AIBUILD::rules.strategic.allocation.candidates[AIBUILD::ALLOCATION_COMBAT_SHIPS];
    combat = {.enabled = true};
    combat.weight.base = 100;
    combat.weight.clamp.maximum = 100;
    AIDATA::s_state ai{};
    ai.players[0].build.combat_strength.additional_wanted = 10;

    char name_format[] = "%s %d";
    test::s_saved_value saved_format{ESTRINGS::strings[0x2a]};
    ESTRINGS::strings[0x2a] = name_format;
    DOCTEST_SUBCASE("matching live colony key") {}
    DOCTEST_SUBCASE("missing live colony key") { live.colonies.clear(); }

    const auto live_player = live.players[0];
    const auto live_next_id = live.next_ship_id;
    const auto live_seed = game_random::Get_Random_Seed();
    world->random_seed = 0;
    aidudes::Assign_Empire_Building(&ai, world.get(), 0, 1, 35000, 0, game::id_player{0});
    const auto key = game::Queued_Ship_Key(order.producing[0]);
    DOCTEST_REQUIRE(key == game::id_ship{90000});
    DOCTEST_REQUIRE(world->ships.contains(key));
    DOCTEST_CHECK(world->ships.at(key).status == 6);
    DOCTEST_CHECK(world->ships.at(key).position.star_id == *star);
    DOCTEST_CHECK(static_cast<int>(player.ships_built[SHIP_SIZE_SMALL]) == 1);
    DOCTEST_CHECK(world->ship_generations[0] == 1);
    DOCTEST_CHECK(live.ships.empty());
    DOCTEST_CHECK(live.ship_slots.empty());
    DOCTEST_CHECK(live.ship_generations[0] == 0);
    DOCTEST_CHECK(live.next_ship_id == live_next_id);
    DOCTEST_CHECK(live.players[0] == live_player);
    DOCTEST_CHECK(world->random_seed == 3554416254u);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == live_seed);
}

DOCTEST_TEST_CASE("blockaded colonists farm according to their own planet's food output") {
    test::s_game_state fixture;
    auto& live = game::current_state;
    live.player_count = 1;
    live.players[0].objectives = PLAYER_OBJECTIVE_HUMAN;
    live.players[0].traits[TRAIT_CURRENT_GOVERNMENT] = GOVERNMENT_UNIFICATION;
    auto& government = COLCALC::government_bonuses[GOVERNMENT_UNIFICATION];
    test::s_saved_value saved_government{government};
    government.food = 0;
    const auto star = game::Create_Star(live);
    DOCTEST_REQUIRE(star);
    const auto planet = game::Create_Planet(live, {.star_id = *star, .gravity_class = PLANET_GRAVITY_NORMAL_G});
    DOCTEST_REQUIRE(planet);
    live.planets.at(*planet).food_per_farmer = 2;
    live.stars.at(*star).blockaded.set(game::id_player{0});
    const auto colony = game::Create_Colony(live, {.owner = 0, .planet_id = *planet, .n_pops = 3});
    DOCTEST_REQUIRE(colony);
    live.colonies.at(*colony).food2_per_farmer = 2;
    const auto original = live.colonies.at(*colony);
    auto rich_world = std::make_unique<game::s_game_state>(live);
    auto poor_world = std::make_unique<game::s_game_state>(live);
    rich_world->planets.at(*planet).food_per_farmer = 16;
    AIDATA::s_colony_assignment rich{.colony_id = *colony}, poor{.colony_id = *colony};
    aidudes::Do_Blockaded_Colony(rich_world.get(), &rich);
    aidudes::Do_Blockaded_Colony(poor_world.get(), &poor);
    DOCTEST_CHECK(rich_world->colonies.at(*colony).food2_per_farmer == 16);
    DOCTEST_CHECK(poor_world->colonies.at(*colony).food2_per_farmer == 2);
    DOCTEST_CHECK(rich.n_farmers < poor.n_farmers);
    DOCTEST_CHECK(live.colonies.at(*colony) == original);
}

DOCTEST_TEST_CASE("Dragon popup captures a star key at selection before roster order changes") {
    test::s_game_state fixture;
    auto& world = game::current_state;
    world.next_star_id = 90000;
    const auto origin = game::Create_Star(world);
    const auto target = game::Create_Star(world);
    DOCTEST_REQUIRE(origin);
    DOCTEST_REQUIRE(target);
    test::s_saved_array saved_map_fields{MOX::galaxy_map_star_field};
    test::s_saved_array saved_popup_fields{MAINPUPS::mp_fields};
    test::s_saved_value saved_mode{MAINPUPS::field_mode};
    MAINPUPS::mp_fields[2] = 4;
    MAINPUPS::mp_fields[25] = 5;
    MAINPUPS::field_mode = 1;
    MOX::galaxy_map_star_field[0] = 6;
    MOX::galaxy_map_star_field[1] = 7;
    int16_t accepted = 0;
    const auto selected = MAINPUPS::Evaluate_Dragon_New_Star_Input(7, -1, &accepted, *origin);
    DOCTEST_REQUIRE(accepted == 1);
    DOCTEST_CHECK(selected == *target);
    std::swap(world.star_order[0], world.star_order[1]);
    DOCTEST_CHECK(game::Star_Key_At_Row(world, 1) == *origin);
    DOCTEST_CHECK(selected == game::Star_Key_At_Row(world, 0));
    accepted = 0;
    DOCTEST_CHECK(MAINPUPS::Evaluate_Dragon_New_Star_Input(4, -1, &accepted, *origin) == game::NO_STAR);
    DOCTEST_CHECK(accepted == 1);
}

DOCTEST_TEST_CASE("detached ship prices use the priced hull without a live editor") {
    test::s_game_state fixture;
    auto world = std::make_unique<game::s_game_state>();
    world->player_count = 1;
    const auto player = world->players[0].id;
    world->players[0].traits[TRAIT_CURRENT_GOVERNMENT] = -1;
    auto& small = TECHDATA::hull_data[SHIP_SIZE_SMALL];
    auto& shield = TECHDATA::shields[SHIELD_CLASS_I_SHIELD];
    auto& computer = TECHDATA::computers[COMPUTER_ELECTRONIC_COMPUTER];
    auto& drive = TECHDATA::drives[DRIVE_NO_DRIVE];
    auto& armor = TECHDATA::armor[ARMOR_NO_ARMOR];
    test::s_saved_value saved_small{small};
    test::s_saved_value saved_shield{shield};
    test::s_saved_value saved_computer{computer};
    test::s_saved_value saved_drive{drive};
    test::s_saved_value saved_armor{armor};
    small.size = 100;
    small.cost = 100;
    drive.cost_per_ship_type[SHIP_SIZE_SMALL] = 0;
    armor.cost_percent = 0;
    shield.tech_app_id = computer.tech_app_id = TECH_APP_NO_TECH;
    shield.cost_per_ship_type[SHIP_SIZE_SMALL] = 12;
    shield.cost_per_ship_type[SHIP_SIZE_LARGE] = 90;
    computer.cost_by_ship_type[SHIP_SIZE_SMALL] = 9;
    computer.cost_by_ship_type[SHIP_SIZE_LARGE] = 60;
    s_ship_design design{};
    design.size = SHIP_SIZE_SMALL;
    design.shield_type = SHIELD_CLASS_I_SHIELD;
    design.computer_type = COMPUTER_ELECTRONIC_COMPUTER;
    MOX::design->ship_size = SHIP_SIZE_LARGE;

    const auto price = DESIGN::Calculate_Design(*world, player, &design, nullptr);
    DOCTEST_REQUIRE(price == 121);
    DOCTEST_CHECK(static_cast<int>(MOX::design->ship_size) == SHIP_SIZE_LARGE);
    MOX::design = nullptr;
    DOCTEST_CHECK(DESIGN::Calculate_Design(*world, player, &design, nullptr) == price);
    DOCTEST_CHECK(MOX::design == nullptr);
}

DOCTEST_TEST_CASE("attack forecast buys queued reinforcements at the supplied ship's price") {
    test::s_game_state fixture;
    auto world = std::make_unique<game::s_game_state>();
    world->player_count = 2;
    const auto star = game::Create_Star(*world);
    DOCTEST_REQUIRE(star);
    const auto planet = game::Create_Planet(*world, {.star_id = *star});
    DOCTEST_REQUIRE(planet);
    const auto colony = game::Create_Colony(*world, {.owner = 1, .planet_id = *planet});
    DOCTEST_REQUIRE(colony);
    constexpr game::id_ship attacker{70000}, queued{70001};
    s_ship_data attacking{};
    attacking.id = attacker;
    attacking.owner = game::owner_slot{0};
    world->ships.emplace(attacker, attacking);
    s_ship_data reinforcement{};
    reinforcement.id = queued;
    reinforcement.owner = game::owner_slot{1};
    reinforcement.d.ship_type = SHIP_TYPE_COMBAT;
    reinforcement.d.cost = 100;
    reinforcement.d.ship_weapon[0] = {.type = WEAPON_LASER_CANNON, .count = 1, .current_count = 1, .specials = WEAPON_MOD_FLAG_SHIELD_PIERCING};
    auto& weapon = TECHDATA::weapons[WEAPON_LASER_CANNON];
    test::s_saved_value saved_weapon{weapon};
    weapon.max_damage = 100;
    weapon.type = WEAPON_TYPE_BEAM;
    world->ships.emplace(queued, reinforcement);
    reinforcement.d.cost = 10;
    game::current_state.ships.emplace(queued, reinforcement);
    world->colonies.at(*colony).producing[0] = game::Queued_Ship_Product(queued);
    const auto cheap = COLCALC::Production_Cost_To_Buy(10, 0);
    const auto expensive = COLCALC::Production_Cost_To_Buy(100, 0);
    DOCTEST_REQUIRE(cheap > 0);
    DOCTEST_REQUIRE(cheap < expensive);
    AIDATA::s_state ai{};
    AIDATA::s_movement_workspace work{};
    AIMOVE::s_ai_movement_context ctx{game::id_player{0}, &world->players[0], &work, world.get(), 0, 0};
    ai.ships[attacker].strengths[1] = 8;
    ai.stars[*star].possible_strengths[1][0][1] = 1;
    DOCTEST_REQUIRE(AIPOWER::Ship_Strength_Vs_Ships(world.get(), 0, queued, game::owner_slot{0}) > 6);
    const auto would_flee = [&](int32_t budget) {
        world->players[1].bc = budget;
        int8_t attack_type = 0;
        uint8_t flee = 0;
        AIMOVE::Compute_Attack_Worthiness(&ai, &ctx, *colony, std::span{&attacker, 1}, 1, &attack_type, &flee, nullptr, 0);
        return flee != 0;
    };
    DOCTEST_CHECK_FALSE(would_flee(cheap));
    DOCTEST_CHECK(would_flee(expensive));
    game::current_state.ships.erase(queued);
    DOCTEST_CHECK_FALSE(would_flee(cheap));
}

DOCTEST_TEST_CASE("detached leader tech grants refresh designs, fleet range, and colony production") {
    test::s_game_state fixture;
    auto& fuel = TECHDATA::fuel[FUEL_COUNT - 1];
    test::s_saved_value saved_fuel{fuel};
    fuel.tech_app_id = TECH_APP_DEUTERIUM_FUEL_CELLS;
    fuel.ship_range = 9;
    auto& armor = TECHDATA::armor[ARMOR_TRITANIUM_ARMOR];
    test::s_saved_value saved_armor{armor};
    armor.tech_app_id = TECH_APP_TRITANIUM_ARMOR;
    test::s_saved_value hull_space{TECHDATA::hull_data[SHIP_SIZE_SMALL].size};
    TECHDATA::hull_data[SHIP_SIZE_SMALL].size = 100;
    test::s_saved_value microlite{COLCALC::production_worker_bonus.microlite_construction};
    COLCALC::production_worker_bonus.microlite_construction = 2;
    auto world = std::make_unique<game::s_game_state>();
    world->player_count = 1;
    auto& player = world->players[0];
    player.objectives = PLAYER_OBJECTIVE_HUMAN;
    player.ship_range = -1;
    const auto star = game::Create_Star(*world);
    DOCTEST_REQUIRE(star);
    const auto planet = game::Create_Planet(*world, {.star_id = *star});
    DOCTEST_REQUIRE(planet);
    const auto colony_id = game::Create_Colony(*world, {.owner = 0, .planet_id = *planet, .n_pops = 1});
    DOCTEST_REQUIRE(colony_id);
    auto& colony = world->colonies.at(*colony_id);
    colony.pop[0].profession = POP::PROF_WORKER;
    test_ships::Rows(*world).Set_Key_At_Row(0, game::id_ship{70000});
    auto& ship = world->ships.at(game::id_ship{70000});
    ship.owner = factions::From_Player(player.id);
    ship.status = 6;
    ship.d.armor_type = ARMOR_TITANIUM_ARMOR;
    game::current_state.player_count = 1;
    game::current_state.players[0].ship_range = 2;
    const auto live = game::current_state.players[0];

    world->rules.game_difficulty = GAME_DIFFICULTY_TUTOR;
    world->rules.xenons_exist = 1;
    world->stardate = 35123;
    constexpr game::s_tech_grant_context design_context{.combat_x = -1000};
    test::s_saved_value saved_mode{MOX::settings.strategic_combat_flag};
    MOX::settings.strategic_combat_flag = 1;
    COLCALC::Player_Gets_Tech_App(*world, &player, fuel.tech_app_id, design_context);
    DOCTEST_CHECK(player.tech_applications[fuel.tech_app_id] == TECH_RESEARCH_STATUS_RESEARCHED);
    DOCTEST_CHECK(player.ship_range == fuel.ship_range);
    const auto industry = colony.industry_per_worker;
    COLCALC::Player_Gets_Tech_App(*world, &player, TECH_APP_MICROLITE_CONSTRUCTION, design_context);
    DOCTEST_CHECK(colony.industry_per_worker == industry + 2);
    DOCTEST_CHECK(player.industry_produced == colony.production[ECON_INDUSTRY]);
    COLCALC::Player_Gets_Tech_App(*world, &player, TECH_APP_TRITANIUM_ARMOR, design_context);
    DOCTEST_CHECK(player.ship_designs[0].armor_type == ARMOR_TRITANIUM_ARMOR);
    DOCTEST_CHECK(ship.d.armor_type == ARMOR_TRITANIUM_ARMOR);
    world->rules.strategic_combat_flag = 1;
    MOX::settings.strategic_combat_flag = 0;
    test::s_saved_array saved_hulls{TECHDATA::hull_data};
    char hull_name[] = "Hull";
    for (auto& hull : TECHDATA::hull_data) hull.name = hull_name;
    COLCALC::Player_Gets_Tech_App(*world, &player, TECH_APP_TRITANIUM_ARMOR, design_context);
    DOCTEST_CHECK(player.ship_designs[SHIP_SIZE_SMALL].armor_type == ARMOR_TRITANIUM_ARMOR);
    DOCTEST_CHECK(player.ship_designs[SHIP_SIZE_SMALL].date_of_design == 35123);
    DOCTEST_CHECK(game::current_state.players[0] == live);
}

DOCTEST_TEST_CASE("detached uncreative tech grants repair both research paths with supplied eligibility") {
    test::s_game_state fixture;
    auto world = std::make_unique<game::s_game_state>();
    world->player_count = 1;
    auto& player = world->players[0];
    player.traits[TRAIT_UNCREATIVE] = 1;
    constexpr int field = 7;
    constexpr int successor = 75;
    constexpr auto granted = TECH_APP_JUMP_GATE;
    constexpr auto remaining = TECH_APP_DIMENSIONAL_PORTAL;
    auto& field_data = TECHDATA::technology_fields[field];
    test::s_saved_value saved_field{field_data};
    field_data = {};
    field_data.tech[0] = granted;
    field_data.tech[1] = remaining;
    field_data.next_field_id = successor;
    auto& grant_data = TECHDATA::technology_applications[granted];
    auto& candidate_data = TECHDATA::technology_applications[remaining];
    test::s_saved_value saved_grant{grant_data};
    test::s_saved_value saved_candidate{candidate_data};
    grant_data.tech_field_id = field;
    candidate_data.in_strategic = 0;
    player.tech_fields[field] = 2;
    player.tech_applications[remaining] = TECH_RESEARCH_STATUS_UNAVAILABLE;
    test::s_saved_value saved_policy{COLCALC::keep_research_on_finds};
    COLCALC::keep_research_on_finds = 1;
    test::s_saved_value saved_settings{MOX::settings};
    MOX::settings.strategic_combat_flag = 1;
    MOX::settings.xenons_exist = 0;
    DOCTEST_SUBCASE("the current application was granted") {
        player.current_research_field = field;
        player.current_research_application = granted;
    }
    DOCTEST_SUBCASE("a different application was granted") {
        player.current_research_application = TECH_APP_NO_TECH;
    }
    const auto live = game::current_state.players[0];
    world->rules.game_difficulty = GAME_DIFFICULTY_TUTOR;
    world->rules.xenons_exist = 1;
    world->stardate = 35000;
    COLCALC::Player_Gets_Tech_App(*world, &player, granted, {});
    DOCTEST_CHECK(player.tech_applications[remaining] == TECH_RESEARCH_STATUS_AVAILABLE);
    DOCTEST_CHECK(player.tech_fields[field] == 2);
    DOCTEST_CHECK(player.tech_fields[successor] != 2);
    if (player.current_research_field == field) DOCTEST_CHECK(player.current_research_application == remaining);
    DOCTEST_CHECK(game::current_state.players[0] == live);
}

DOCTEST_TEST_CASE("detached ETA uses the world's nebula geometry, not the live geometry") {
    test::s_game_state fixture;
    auto world = std::make_unique<game::s_game_state>();
    const auto destination = game::Create_Star(*world);
    DOCTEST_REQUIRE(destination);
    world->stars.at(*destination).x = 120;
    constexpr game::id_ship key{90000};
    s_ship_data ship{.status = 1, .id = key};
    ship.owner = game::owner_slot{0};
    ship.position.Set({game::e_ship_location::in_flight, *destination});
    ship.travelling_speed = 2;
    ship_slots::Resize(*world, 1);
    ship_slots::Put(*world, 0, ship);

    struct Animation {
        s_animation_header header{};
        uint32_t offset = offsetof(Animation, pixel);
        uint8_t pixel = 6;
    } animation;
    animation.header.width = animation.header.height = animation.header.frame_count = 1;
    test::s_saved_value picture{MOX::nebula_pict_seg[0][3]};
    MOX::nebula_pict_seg[0][3] = &animation.header;
    auto& live_geometry = game::current_state.geometry;
    live_geometry.nebulas[0] = {30, 0, 0};
    live_geometry.nebula_count = 1;

    SHIPMOVE::Update_Ship_ETAs(*world, game::NO_PLAYER);
    DOCTEST_CHECK(world->ships.at(key).turns_left == 2);
    world->geometry.nebulas[0] = {30, 0, 0};
    world->geometry.nebula_count = 1;
    SHIPMOVE::Update_Ship_ETAs(*world, game::NO_PLAYER);
    DOCTEST_CHECK(world->ships.at(key).turns_left == 3);
    const auto planet = game::Create_Planet(*world, {.star_id = *destination});
    DOCTEST_REQUIRE(planet);
    const auto colony = game::Create_Colony(*world, {.owner = 1, .planet_id = *planet});
    DOCTEST_REQUIRE(colony);
    world->stars.at(*destination).orbit_planet_ids[0] = *planet;
    world->planets.at(*planet).colony_id = *colony;
    world->player_count = 2;
    world->colonies.at(*colony).buildings[BUILDING_WARP_INTERDICTOR] = 1;
    world->stars.at(*destination).has_warp_field_interdictor.set_slot(1);
    ERICNET::Remove_Building(*world, *colony, BUILDING_WARP_INTERDICTOR);
    DOCTEST_CHECK(world->colonies.at(*colony).buildings[BUILDING_WARP_INTERDICTOR] == 0);
    s_ship_move_info info{};
    const game::id_ship fleet[]{key};
    const game::s_star_destination target{game::e_star_destination::star, *destination};
    const auto nebulas = GEO::Session_Nebulas_For(*world);
    DOCTEST_REQUIRE(SHIPMOVE::Evaluate_Fleet_Move(*world, fleet, target, &info, std::nullopt, nebulas) == SHIPMOVE::e_fleet_evaluation::can_move);
    DOCTEST_CHECK(info.turns_left == 3);
    DOCTEST_CHECK(world->ships.at(key).turns_left == 3);
    live_geometry.nebulas[0].x = 300;
    world->colonies.at(*colony).buildings[BUILDING_WARP_INTERDICTOR] = 1;
    world->stars.at(*destination).has_warp_field_interdictor.set_slot(1);
    ERICNET::Remove_Building(*world, *colony, BUILDING_WARP_INTERDICTOR);
    DOCTEST_REQUIRE(SHIPMOVE::Evaluate_Fleet_Move(*world, fleet, target, &info, std::nullopt, nebulas) == SHIPMOVE::e_fleet_evaluation::can_move);
    DOCTEST_CHECK(info.turns_left == 3);
    DOCTEST_CHECK(world->ships.at(key).turns_left == 3);
    DOCTEST_CHECK(game::current_state.ships.empty());
}

DOCTEST_TEST_CASE("detached route caches and high-level planning share supplied geometry including in-flight alternatives") {
    test::s_game_state fixture;
    auto world = std::make_unique<game::s_game_state>();
    world->player_count = 1;
    auto& player = world->players[0];
    player.objectives = PLAYER_OBJECTIVE_HUMAN;
    player.ship_speed = 2;
    player.ship_range = 100;
    player.tech_applications[TECH_APP_HYPERSPACE_COMMUNICATIONS] = TECH_RESEARCH_STATUS_RESEARCHED;
    const auto source = game::Create_Star(*world);
    const auto target = game::Create_Star(*world);
    const auto alternate = game::Create_Star(*world);
    DOCTEST_REQUIRE(source);
    DOCTEST_REQUIRE(target);
    DOCTEST_REQUIRE(alternate);
    world->stars.at(*target).x = 120;
    world->stars.at(*alternate).x = 90;
    for (auto key : {*source, *target, *alternate}) world->stars.at(key).has_colony.set_slot(0);
    const auto planet = game::Create_Planet(*world, {.star_id = *source, .food_per_farmer = 4});
    DOCTEST_REQUIRE(planet);
    const auto colony = game::Create_Colony(*world, {.owner = 0, .planet_id = *planet, .n_pops = 1});
    DOCTEST_REQUIRE(colony);
    world->stars.at(*source).orbit_planet_ids[0] = *planet;
    world->planets.at(*planet).colony_id = *colony;
    constexpr game::id_ship ship_key{90000};
    ship_slots::Resize(*world, 1);
    s_ship_data ship{.status = 1, .id = ship_key};
    ship.owner = game::owner_slot{0};
    ship.position.Set({game::e_ship_location::in_flight, *target});
    ship.travelling_speed = 2;
    ship.turns_left = 3;
    ship_slots::Put(*world, 0, ship);
    struct Animation { s_animation_header header{}; uint32_t offset = offsetof(Animation, pixel); uint8_t pixel = 6; } animation;
    animation.header.width = animation.header.height = animation.header.frame_count = 1;
    test::s_saved_value picture{MOX::nebula_pict_seg[0][3]};
    MOX::nebula_pict_seg[0][3] = &animation.header;
    world->geometry.nebulas[0] = {30, 0, 0};
    world->geometry.nebula_count = 1;
    auto& live_geometry = game::current_state.geometry;
    live_geometry.nebulas[0] = {300, 0, 0};
    live_geometry.nebula_count = 1;
    AIDATA::s_state ai{};
    DOCTEST_REQUIRE(AIDATA::Compute_AI_Data(&ai, *world, GAME_DIFFICULTY_TUTOR, 0, 35000));
    DOCTEST_CHECK(AIDATA::N_Turns_From_To(&ai.routes, *source, *target, player.id).value_or(0) == 3);
    DOCTEST_CHECK(ai.routes.ship_direct.Find(ship_key, *alternate).value_or(0) == 2);
    AIMOVE::s_ai_movement_context ctx{player.id, &player, nullptr, world.get(), 0, 0, ai.planning};
    const game::id_ship fleet[]{ship_key};
    auto route = AIMOVE::Move_Ships_With_Possible_Intermediate(&ctx, fleet, *target);
    DOCTEST_REQUIRE(route);
    DOCTEST_CHECK(route->turns == 3);
    live_geometry.nebulas[0].x = 30;
    route = AIMOVE::Move_Ships_With_Possible_Intermediate(&ctx, fleet, *target);
    DOCTEST_REQUIRE(route);
    DOCTEST_CHECK(route->turns == 3);
    DOCTEST_CHECK(game::current_state.ships.empty());
}

DOCTEST_TEST_CASE("detached settlement and fleet preflight consult their own event records") {
    test::s_game_state fixture;
    auto world = std::make_unique<game::s_game_state>();
    world->player_count = 1;
    world->next_colony_id = 70000;
    const auto from = game::Create_Star(*world);
    const auto to = game::Create_Star(*world);
    DOCTEST_REQUIRE(from);
    DOCTEST_REQUIRE(to);
    world->stars.at(*to).x = 120;
    const auto p1 = game::Create_Planet(*world, {.star_id = *from, .size = PLANET_SIZE_HUGE, .climate = PLANET_CLIMATE_TERRAN});
    const auto p2 = game::Create_Planet(*world, {.star_id = *to, .size = PLANET_SIZE_HUGE, .climate = PLANET_CLIMATE_TERRAN});
    DOCTEST_REQUIRE(p1);
    DOCTEST_REQUIRE(p2);
    const auto c1 = game::Create_Colony(*world, {.owner = 0, .planet_id = *p1, .n_pops = 2});
    const auto c2 = game::Create_Colony(*world, {.owner = 0, .planet_id = *p2, .n_pops = 1});
    DOCTEST_REQUIRE(c1);
    DOCTEST_REQUIRE(c2);
    world->players[0].n_freighters = 5;
    world->players[0].ship_range = 100;
    world->players[0].ship_speed = 2;
    world->stars.at(*from).has_colony.set_slot(0);
    world->stars.at(*to).has_colony.set_slot(0);
    auto& live_events = game::current_state.events.records;
    live_events[EVENT_TIME_SPACE_ANOMALY] = {.status = 2, .star_target = *from};
    live_events[EVENT_PLAGUE] = {.status = 2, .colony_target = *c1};
    live_events[EVENT_HYPERSPACE_FLUX].status = 2;
    s_settler_settle_result result{};
    SETTLER::Pop_Tries_To_Settle(*world, *c1, 0, *c2, &result);
    DOCTEST_CHECK(result.source_space_anomaly == 0);
    DOCTEST_CHECK(result.source_plague == 0);
    DOCTEST_CHECK(result.can_settle == 1);
    world->events.records[EVENT_TIME_SPACE_ANOMALY] = live_events[EVENT_TIME_SPACE_ANOMALY];
    SETTLER::Pop_Tries_To_Settle(*world, *c1, 0, *c2, &result);
    DOCTEST_CHECK(result.source_space_anomaly == 1);
    world->events.records[EVENT_TIME_SPACE_ANOMALY].star_target = *to;
    world->events.records[EVENT_PLAGUE] = live_events[EVENT_PLAGUE];
    SETTLER::Pop_Tries_To_Settle(*world, *c1, 0, *c2, &result);
    DOCTEST_CHECK(result.source_space_anomaly == 0);
    DOCTEST_CHECK(result.source_plague == 1);
    ship_slots::Resize(*world, 1);
    s_ship_data ship{.id = game::id_ship{90000}};
    ship.owner = game::owner_slot{0};
    ship.position.Set({game::e_ship_location::at_star, *from});
    ship_slots::Put(*world, 0, ship);
    const game::id_ship fleet[]{ship.id};
    s_ship_move_info move{};
    const game::s_star_destination dest{game::e_star_destination::star, *to};
    DOCTEST_CHECK(SHIPMOVE::Evaluate_Fleet_Move(*world, fleet, dest, &move) == SHIPMOVE::e_fleet_evaluation::can_move);
    world->events.records[EVENT_HYPERSPACE_FLUX].status = 2;
    DOCTEST_CHECK(SHIPMOVE::Evaluate_Fleet_Move(*world, fleet, dest, &move) == SHIPMOVE::e_fleet_evaluation::blocked);
    DOCTEST_CHECK(move.hyperspace_flux == 1);
}

DOCTEST_TEST_CASE("AI hiring and rescue change only the supplied roster") {
    test::s_game_state fixture;
    auto storage = std::make_unique<game::s_game_state>();
    auto& world = *storage;
    world.player_count = 1;
    world.players[0].objectives = PLAYER_OBJECTIVE_MILITARIST;
    world.players[0].bc = 1000;
    world.players[0].officer_for_hire = game::id_leader{0};
    world.leaders[0].id = game::id_leader{0};
    world.leaders[0].type = LEADER_TYPE_SHIP;
    world.leaders[0].special_skills = LEADER_SHIP_SKILL_HELMSMAN;
    world.leaders[0].skill_value = 10;
    game::current_state.leaders[0].skill_value = 1000;
    const auto rescue = game::Create_Star(world, {.system_special = 80});
    DOCTEST_REQUIRE(rescue);
    world.leaders[1].id = game::id_leader{1};
    world.leaders[1].type = LEADER_TYPE_SHIP;
    world.leaders[1].status = 5;
    world.leaders[1].Set_Star_Location(*rescue);

    const auto expected_cost = OFFICER::Officer_Cost(world, game::id_player{0}, world.leaders[0].id);
    DOCTEST_REQUIRE(expected_cost > 0);
    AIDATA::s_state ai{};
    aileader::Do_AI_Leaders(&ai, world, {});
    DOCTEST_CHECK(world.players[0].bc == 1000 - expected_cost);
    DOCTEST_CHECK(world.players[0].officer_for_hire == game::NO_LEADER);
    DOCTEST_CHECK(world.leaders[0].employer == game::id_player{0});
    DOCTEST_CHECK(world.leaders[0].status == 0);
    DOCTEST_CHECK(world.leaders[1].employer == game::id_player{0});
    DOCTEST_CHECK(world.leaders[1].star_location == game::NO_STAR);
    DOCTEST_CHECK(game::current_state.leaders[0].employer == game::NO_PLAYER);
    DOCTEST_CHECK(game::current_state.leaders[1].employer == game::NO_PLAYER);
}

DOCTEST_TEST_CASE("destroying a detached colony clears its own officer and system flags") {
    test::s_game_state fixture;
    auto storage = std::make_unique<game::s_game_state>();
    auto& world = *storage;
    world.player_count = 1;
    const auto star = game::Create_Star(world);
    DOCTEST_REQUIRE(star);
    const auto planet = game::Create_Planet(world, {.star_id = *star});
    DOCTEST_REQUIRE(planet);
    const auto colony = game::Create_Colony(world, {.owner = 0, .planet_id = *planet});
    DOCTEST_REQUIRE(colony);
    world.stars.at(*star).orbit_planet_ids[0] = *planet;
    world.stars.at(*star).officer_id[0] = game::id_leader{0};
    world.stars.at(*star).has_colony.set(game::id_player{0});
    world.leaders[0].id = game::id_leader{0};
    world.leaders[0].employer = game::id_player{0};
    world.leaders[0].type = LEADER_TYPE_COLONY;
    world.leaders[0].status = 1;
    world.leaders[0].Set_Star_Location(*star);
    world.colonies.at(*colony).bought_outright = 20;
    const auto live_cash = game::current_state.players[0].bc;

    BOMB::Destroy_Colony(world, *colony, -1);
    DOCTEST_CHECK_FALSE(world.colonies.contains(*colony));
    DOCTEST_CHECK(world.planets.at(*planet).colony_id == game::NO_COLONY);
    DOCTEST_CHECK_FALSE(world.stars.at(*star).has_colony.any());
    DOCTEST_CHECK(world.stars.at(*star).officer_id[0] == game::NO_LEADER);
    DOCTEST_CHECK(world.leaders[0].status == -2);
    DOCTEST_CHECK(world.players[0].bc > 0);
    DOCTEST_CHECK(game::current_state.players[0].bc == live_cash);
    DOCTEST_CHECK(game::current_state.leaders[0].status == -1);
}

using game::id_ship;
using legacy_world::Ship_Id;
using legacy_world::Star_Id;
using legacy_world::Player_Id;

DOCTEST_TEST_CASE("AI ship order uses the supplied roster rows for orbiting ships") {
    auto state_storage = std::make_unique<game::s_game_state>();
    auto& state = *state_storage;
    DOCTEST_REQUIRE(game::Create_Star(state));
    const auto second = game::Create_Star(state);
    state.next_star_id = 90000;
    const auto first = game::Replace_Draft_Star(state, 0);
    DOCTEST_REQUIRE(first);
    DOCTEST_REQUIRE(second);

    s_ship_data ships[4]{};
    const game::id_ship keys[] = {{90003}, {90001}, {90000}, {90002}};
    for (int row = 0; row < 4; ++row) ships[row].id = keys[row];
    ships[0].position.Set({game::e_ship_location::at_star, *first});
    ships[1].position.Set({game::e_ship_location::at_star, *second});
    ships[2].position.Set({game::e_ship_location::at_star, game::NO_STAR, game::e_ship_target::antares});
    ships[3].position.Set({game::e_ship_location::in_flight, *first});
    test_ships::Rows(state).assign(std::begin(ships), std::end(ships));
    ship_slots::Resize(state, 4);
    state.next_ship_id = 90004;
    auto& world = state;

    DOCTEST_CHECK(AIDATA::Compare_Combat_Ships(world, keys[0], keys[1]) < 0);
    DOCTEST_CHECK(AIDATA::Compare_Combat_Ships(world, keys[1], keys[2]) < 0);
    DOCTEST_CHECK(AIDATA::Compare_Combat_Ships(world, keys[2], keys[3]) < 0);
    test_ships::Rows(state)[1].owner = factions::From_Legacy(1);
    DOCTEST_CHECK(AIDATA::Compare_Combat_Ships(world, keys[1], keys[3]) > 0);
}

DOCTEST_TEST_CASE("advanced start ranking keeps planet identities attached to scores") {
    s_adv_civ_player_planet candidates[] = {
        {.worth = 20, .planet_id = game::id_planet{90001}},
        {.worth = 5, .planet_id = game::id_planet{12}},
        {.worth = 30, .planet_id = game::id_planet{70000}},
    };
    Legacy_Qsort(candidates, std::size(candidates), sizeof(candidates[0]), ADVCIV::qsort_planet_worth);
    DOCTEST_CHECK(candidates[0].planet_id == game::id_planet{70000});
    DOCTEST_CHECK(candidates[1].planet_id == game::id_planet{90001});
    DOCTEST_CHECK(candidates[2].planet_id == game::id_planet{12});
}

DOCTEST_TEST_CASE("advanced start candidates resolve sparse orbit IDs in orbit order") {
    auto state_storage = std::make_unique<game::s_game_state>();
    auto& state = *state_storage;
    state.player_count = 1;
    DOCTEST_REQUIRE(game::Create_Star(state));
    state.next_star_id = 90000;
    const auto system = *game::Create_Star(state);
    const s_planet_data unoccupied{.star_id = system, .planet_type = PLANET_TYPE_PLANET};
    state.planets.emplace(game::id_planet{17}, unoccupied);
    state.planets.emplace(game::id_planet{70000}, unoccupied);
    auto& star = state.stars.at(system);
    star.orbit_planet_ids[0] = game::id_planet{70000};
    star.orbit_planet_ids[1] = game::id_planet{18}; // A missing key must not resolve to another record.
    star.orbit_planet_ids[2] = game::id_planet{17};

    s_adv_civ_player candidates{};
    candidates.stars[1].star_slot = 1;
    std::unordered_set<game::id_planet> seen;
    ADVCIV::Build_Adv_Civ_Planet_List(state, candidates, seen);
    ADVCIV::Build_Adv_Civ_Planet_List(state, candidates, seen);

    DOCTEST_REQUIRE(candidates.candidate_planet_count == 2);
    DOCTEST_CHECK(candidates.planets[0].planet_id == game::id_planet{70000});
    DOCTEST_CHECK(candidates.planets[1].planet_id == game::id_planet{17});
}

DOCTEST_TEST_CASE("advanced start reservations follow star IDs rather than slots or live colony flags") {
    auto state_storage = std::make_unique<game::s_game_state>();
    auto& state = *state_storage;
    const auto empty = *game::Create_Star(state);
    state.next_star_id = 90000;
    const auto reserved = *game::Create_Star(state);
    const game::id_player owner{1};
    const ADVCIV::planned_colony_owners owners{{reserved, owner}};

    DOCTEST_CHECK_FALSE(state.stars.at(reserved).has_colony.test(owner));
    DOCTEST_CHECK(game::Star_Slot(state, reserved) == 1);
    DOCTEST_CHECK(ADVCIV::Planned_Colony_Owner(owners, reserved) == owner);

    std::swap(state.star_order[0], state.star_order[1]);
    state.star_order_sorted = false;
    DOCTEST_CHECK(game::Star_Slot(state, reserved) == 0);
    DOCTEST_CHECK(game::Star_Key_At_Slot(state, 1) == empty);
    DOCTEST_CHECK(ADVCIV::Planned_Colony_Owner(owners, reserved) == owner);
    DOCTEST_CHECK(ADVCIV::Planned_Colony_Owner(owners, empty) == game::NO_PLAYER);
    DOCTEST_CHECK(ADVCIV::Planned_Colony_Owner(owners, game::NO_STAR) == game::NO_PLAYER);

    // The scoring path also consults the plan, not the live system bitmap.
    s_planet_data planet{.star_id = reserved, .planet_type = PLANET_TYPE_PLANET};
    auto& player = state.players[owner.id];
    int32_t worth = 0;
    int8_t has_colony = 0;
    int16_t proximity_bonus = 0;
    ADVCIV::Get_Adv_Civ_Planet_Worthiness(state, owners, planet, player, 0, &worth, &has_colony, &proximity_bonus);
    DOCTEST_CHECK(has_colony == 1);
    ADVCIV::Get_Adv_Civ_Planet_Worthiness(state, {}, planet, player, 0, &worth, &has_colony, &proximity_bonus);
    DOCTEST_CHECK(has_colony == 0);
}

DOCTEST_TEST_CASE("tactical fleets and ground defenses load from the supplied world into caller storage") {
    test::s_game_state fixture;
    test::s_saved_value slots{COMBINIT::ground_defense.garrison_slots};
    test::s_saved_value limit{COMBINIT::max_ships_per_side};
    COMBINIT::ground_defense.garrison_slots = 1;
    COMBINIT::max_ships_per_side = 2;
    auto draft = std::make_unique<game::s_game_state>();
    auto& world = *draft;
    world.player_count = 2;
    const game::id_player attacker{0}, defender{1};
    const auto attacking = factions::From_Player(attacker), defending = factions::From_Player(defender);
    const auto star = game::Create_Star(world);
    DOCTEST_REQUIRE(star);
    const auto planet = game::Create_Planet(world, {.star_id = *star, .planet_type = PLANET_TYPE_PLANET});
    DOCTEST_REQUIRE(planet);
    world.stars.at(*star).orbit_planet_ids[0] = *planet;
    const auto colony = INITGAME::Init_Colony(world, game::NO_COLONY, *planet, defender);
    DOCTEST_REQUIRE(colony != game::NO_COLONY);
    auto& buildings = world.colonies.at(colony).buildings;
    buildings[BUILDING_GROUND_BATTERIES] = buildings[BUILDING_FIGHTER_GARRISON] = 1;
    buildings[BUILDING_STELLAR_CONVERTER] = buildings[BUILDING_MISSILE_BASE] = 1;
    buildings[BUILDING_RADIATION_SHIELD] = 1;
    auto& tech = world.players[defender.id].tech_applications;
    tech[TECH_APP_LASER_CANNON] = tech[TECH_APP_NUCLEAR_MISSILE] = tech[TECH_APP_BOMBER_BAYS] = TECH_RESEARCH_STATUS_RESEARCHED;

    constexpr game::id_ship small{90000}, flagship{90001}, transport{90002}, retired{90003}, guard{90004};
    const game::s_star_destination destination{game::e_star_destination::star, *star};
    ship_slots::Resize(world, 5);
    const auto add_ship = [&](size_t slot, game::id_ship id, game::owner_slot owner, int8_t hull) {
        s_ship_data ship{.id = id};
        ship.owner = owner;
        ship.d.ship_type = SHIP_TYPE_COMBAT;
        ship.d.size = hull;
        ship.d.armor_type = ARMOR_TITANIUM_ARMOR;
        ship.d.shield_type = SHIELD_CLASS_I_SHIELD;
        ship.d.ftl_type = DRIVE_NUCLEAR_DRIVE;
        ship.position.Set({game::e_ship_location::at_star, *star});
        ship_slots::Put(world, slot, ship);
    };
    add_ship(0, small, attacking, HULL_FRIGATE);
    add_ship(1, guard, defending, HULL_FRIGATE);
    add_ship(2, transport, attacking, HULL_CRUISER);
    add_ship(3, retired, attacking, HULL_CRUISER);
    add_ship(4, flagship, attacking, HULL_CRUISER);
    world.ships.at(transport).d.ship_type = SHIP_TYPE_TRANSPORT;
    world.ships.at(retired).status = 5;
    auto& ship = world.ships.at(flagship);
    ship.drive_damage_percent = 25;
    ship.d.ship_weapon[0].type = WEAPON_TRACTOR_BEAM;
    struct_::Set_Bit_Field(ship.d.special_device_flags, SPECIAL_REFLECTION_FIELD);
    const auto captain = leader_slots::Decode(0);
    ship.officer_id = captain;
    auto& leader = world.leaders.at(captain.id);
    leader.type = LEADER_TYPE_SHIP;
    leader.employer = attacker;
    leader.status = 1;
    game::Set_Leader_Ship(leader, ship, 0);

    auto second = std::make_unique<game::s_game_state>(world);
    second->leaders.at(captain.id).eta = 2;
    second->players[defender.id].tech_applications[TECH_APP_HEAVY_FIGHTER_BAYS] = TECH_RESEARCH_STATUS_RESEARCHED;
    struct_::Set_Bit_Field(second->ships.at(flagship).d.special_device_flags, SPECIAL_HARD_SHIELDS);
    game::current_state = world;
    game_random::Set_Random_Seed(17);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);

    for (const auto* state : {draft.get(), second.get()}) {
        std::array attacking_keys{small, retired, transport, flagship, game::id_ship{90005}};
        std::array defending_keys{guard};
        std::array<s_combat_data, 4> units{};
        int16_t count = 1;
        COMBINIT::s_tactical_fleet_features features;
        COMBINIT::Append_Tactical_Fleet(*state, attacking_keys, destination, attacking, true, true, units, count, features);
        DOCTEST_REQUIRE(count == 3);
        COMBINIT::Append_Tactical_Fleet(*state, defending_keys, destination, defending, false, true, units, count, features);
        COMBINIT::Load_Ground_Defenses(*state, colony, defending, units[0]);
        DOCTEST_REQUIRE(count == 4);
        DOCTEST_CHECK(units[1].ship_id == flagship);
        DOCTEST_CHECK(units[2].ship_id == small);
        DOCTEST_CHECK(units[3].ship_id == guard);
        DOCTEST_CHECK(features.tractor_beam);
        DOCTEST_CHECK(features.reflection);
        DOCTEST_CHECK(features.real_attack);
        DOCTEST_CHECK(units[1].drive_current_hits == units[1].drive_max_hits * 75 / 100);
        const bool upgraded = state == second.get();
        DOCTEST_CHECK(units[1].officer_id == (upgraded ? game::NO_LEADER : captain));
        DOCTEST_CHECK(units[1].shield_arc_max == (upgraded ? TECHDATA::Shield_Strength(HULL_CRUISER, SHIELD_CLASS_I_SHIELD) : 0));
        DOCTEST_CHECK(units[0].owner == defending);
        DOCTEST_CHECK(units[0].shield_arc_max == TECHDATA::planetary_shields[PLANETARY_RADIATION_SHIELD].absorption);
        DOCTEST_CHECK(units[0].weapons[0].weapon_id == WEAPON_LASER_CANNON);
        DOCTEST_CHECK(units[0].weapons[2].weapon_id == (upgraded ? WEAPON_HEAVY_FIGHTER : WEAPON_BOMBER));
        DOCTEST_CHECK(units[0].weapons[3].weapon_id == WEAPON_STELLAR_CONVERTER);
        DOCTEST_CHECK(units[0].weapons[4].weapon_id == WEAPON_NUCLEAR_MISSILE);
    }
    DOCTEST_CHECK(game::current_state == *live_before);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == 17);
}

DOCTEST_TEST_CASE("officer offers accept, decline and release only against the approved world") {
    test::s_game_state fixture;
    test::s_saved_value keep_timer{OFFICER::rejected_offer_keeps_timer};
    OFFICER::rejected_offer_keeps_timer = 1;
    auto world = std::make_unique<game::s_game_state>();
    constexpr game::id_player owner{0};
    constexpr game::id_leader captain{1};
    world->player_count = 2;
    world->stardate = 35012;
    auto& player = world->players[owner.id];
    auto& leader = world->leaders[captain.id];
    leader.id = captain;
    leader.type = LEADER_TYPE_SHIP;
    leader.status = -1;
    player.bc = 10000;
    player.officer_for_hire = captain;
    player.stardate_last_offered_hero = 35004;
    const auto live = std::make_unique<game::s_game_state>(game::current_state);
    const auto quote = OFFICER::Plan_Hire(*world, owner, captain, true);
    DOCTEST_REQUIRE(quote);
    const game::s_tech_grant_context context{};
    auto declined = std::make_unique<game::s_game_state>(*world);
    DOCTEST_REQUIRE(OFFICER::Apply_Hire(*declined, *quote, false, context));
    DOCTEST_CHECK(declined->players[owner.id].bc == 10000);
    DOCTEST_CHECK(declined->leaders[captain.id].status == 4);
    DOCTEST_CHECK((declined->players[owner.id].stardate_last_offered_hero == 35004));
    auto legacy_accept = std::make_unique<game::s_game_state>(*world);
    OFFICER::rejected_offer_keeps_timer = 0;
    DOCTEST_REQUIRE(OFFICER::Apply_Hire(*legacy_accept, *quote, true, context));
    DOCTEST_CHECK((legacy_accept->players[owner.id].stardate_last_offered_hero == 35004));
    OFFICER::rejected_offer_keeps_timer = 1;
    ++leader.xp;
    DOCTEST_CHECK_FALSE(OFFICER::Apply_Hire(*world, *quote, true, context));
    DOCTEST_CHECK(player.officer_for_hire == captain);
    --leader.xp;
    DOCTEST_REQUIRE(OFFICER::Apply_Hire(*world, *quote, true, context));
    DOCTEST_CHECK(player.bc == 10000 - quote->cost);
    DOCTEST_CHECK(player.officer_for_hire == game::NO_LEADER);
    DOCTEST_CHECK((player.stardate_last_offered_hero == 35011));
    const auto release = OFFICER::Plan_Release(*world, captain);
    DOCTEST_REQUIRE(release);
    DOCTEST_REQUIRE(OFFICER::Apply_Release(*world, *release, true, false));
    DOCTEST_CHECK(leader.employer == game::NO_PLAYER);
    DOCTEST_CHECK(leader.status == -1);
    DOCTEST_CHECK(game::current_state == *live);
}

DOCTEST_TEST_CASE("player choices leave the unrelated live campaign unchanged") {
    test::s_game_state fixture;
    auto world = std::make_unique<game::s_game_state>();
    constexpr game::id_player owner{0}, rival{1};
    world->player_count = 2;
    world->stardate = 35001;
    world->players[owner.id].bc = 30;
    const auto star = game::Create_Star(*world);
    DOCTEST_REQUIRE(star);
    auto& name = world->stars.at(*star).name;
    strlcpy(name, "Vega", sizeof(name));
    const auto colony = game::Create_Colony(*world, {.owner = owner});
    DOCTEST_REQUIRE(colony);
    const auto live = std::make_unique<game::s_game_state>(game::current_state);
    DOCTEST_CHECK_FALSE(player_orders::Transfer_Credits(*world, owner, rival, 31));
    DOCTEST_REQUIRE(player_orders::Transfer_Credits(*world, owner, rival, 10));
    DOCTEST_CHECK(world->players[owner.id].bc == 20);
    DOCTEST_CHECK(world->players[rival.id].bc == 10);
    DOCTEST_REQUIRE(player_orders::Set_Tribute(*world, owner, rival, 2));
    DOCTEST_CHECK(world->players[owner.id].tribute_treaty[rival.id] == 2);
    DOCTEST_REQUIRE(player_orders::Set_Tax(*world, owner, 12));
    DOCTEST_CHECK(world->players[owner.id].tax_rate == 12);
    const auto government = static_cast<uint8_t>(world->players[owner.id].traits[TRAIT_CURRENT_GOVERNMENT]);
    DOCTEST_CHECK_FALSE(player_orders::Set_Occupation(*world, *colony, game::NO_PLANET, rival, government, 3));
    DOCTEST_REQUIRE(player_orders::Set_Occupation(*world, *colony, game::NO_PLANET, owner, government, 3));
    DOCTEST_CHECK(world->colonies.at(*colony).occupation_policy == 3);
    DOCTEST_CHECK_FALSE(player_orders::Rename_Star(*world, *star, 35000, "Vega", "Vega II"));
    DOCTEST_REQUIRE(player_orders::Rename_Star(*world, *star, 35001, "Vega", "Vega II"));
    DOCTEST_CHECK(std::string_view(name) == "Vega II");
    DOCTEST_REQUIRE(player_orders::Select_Research(*world, owner, TECH_FIELD_CHEMISTRY, TECH_APP_LASER_CANNON));
    DOCTEST_CHECK(world->players[owner.id].current_research_field == TECH_FIELD_CHEMISTRY);
    auto& player = world->players[owner.id];
    const auto old_traits = std::to_array(player.traits);
    auto choices = old_traits;
    choices[TRAIT_AQUATIC] = 1;
    player.tech_applications[TECH_APP_EVOLUTIONARY_MUTATION] = TECH_RESEARCH_STATUS_RESEARCHED;
    DOCTEST_REQUIRE(player_orders::Select_Evolution(*world, owner, 35001, old_traits, choices));
    DOCTEST_CHECK(player.evolutionary_upgrade_traits[TRAIT_AQUATIC] == 1);
    DOCTEST_CHECK(player.traits[TRAIT_AQUATIC] == old_traits[TRAIT_AQUATIC]);
    DOCTEST_CHECK(game::current_state == *live);
}

DOCTEST_TEST_CASE("officer assignments preview and commit captain and governor changes in the supplied world") {
    test::s_game_state fixture;
    auto draft = std::make_unique<game::s_game_state>();
    auto& world = *draft;
    constexpr game::id_player owner{0}, foreign{1};
    constexpr game::id_leader navigator{0}, captain{1}, governor{2}, incumbent{3};
    constexpr game::id_ship source{90000}, target{90001};
    world.player_count = 2;
    world.stardate = 35000;
    world.random_seed = 141;
    world.next_ship_id = 90002;
    world.players[owner.id].ship_speed = 3;
    world.players[owner.id].ship_range = 30;
    const auto home = game::Create_Star(world);
    const auto colony = game::Create_Star(world);
    const auto rival = game::Create_Star(world);
    DOCTEST_REQUIRE((home && colony && rival));
    world.stars.at(*home).has_colony.set(owner);
    world.stars.at(*colony).has_colony.set(owner);
    world.stars.at(*colony).x = 300;
    world.stars.at(*rival).has_colony.set(foreign);

    ship_slots::Resize(world, 2);
    const auto assign_fixture = [&](game::id_leader officer, int type) -> s_leader_data& {
        auto& entry = world.leaders[officer.id];
        entry.id = officer;
        entry.employer = owner;
        entry.type = type;
        entry.status = 1;
        return entry;
    };
    s_ship_data hull{.id = source};
    hull.owner = factions::From_Player(owner);
    hull.d.ship_type = SHIP_TYPE_COMBAT;
    hull.position.Set({game::e_ship_location::in_flight, *colony});
    hull.status = 1;
    hull.x = 30;
    hull.travelling_speed = 4;
    hull.group_has_navigator = 1;
    hull.turns_left = 1;
    hull.officer_id = navigator;
    ship_slots::Put(world, 0, hull);
    auto& first = assign_fixture(navigator, LEADER_TYPE_SHIP);
    first.special_skills = LEADER_SHIP_SKILL_NAVIGATOR;
    game::Set_Leader_Ship(first, hull, 0);

    hull.id = target;
    hull.status = 0;
    hull.x = 300;
    hull.position.Set({game::e_ship_location::at_star, *colony});
    hull.officer_id = captain;
    ship_slots::Put(world, 1, hull);
    game::Set_Leader_Ship(assign_fixture(captain, LEADER_TYPE_SHIP), hull, 1);
    assign_fixture(governor, LEADER_TYPE_COLONY).Set_Star_Location(*home);
    assign_fixture(incumbent, LEADER_TYPE_COLONY).Set_Star_Location(*colony);
    world.stars.at(*home).officer_id[owner.id] = governor;
    world.stars.at(*colony).officer_id[owner.id] = incumbent;

    game::current_state = world;
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);
    DOCTEST_CHECK_FALSE(OFFICER::Plan_Assignment(world, foreign, navigator, target, 5));
    DOCTEST_CHECK_FALSE(OFFICER::Plan_Assignment(world, owner, navigator, *home, 5));
    DOCTEST_CHECK_FALSE(OFFICER::Plan_Assignment(world, owner, governor, *rival, 5));
    const auto ship_order = OFFICER::Plan_Assignment(world, owner, navigator, target, 5);
    const auto star_order = OFFICER::Plan_Assignment(world, owner, governor, *colony, 0);
    DOCTEST_REQUIRE((ship_order && star_order));
    DOCTEST_CHECK(ship_order->incumbent == captain);
    DOCTEST_CHECK(ship_order->routes.source.reason == SHIPMOVE::e_fleet_warning::delayed);
    DOCTEST_CHECK(ship_order->routes.source.delay > 0);
    DOCTEST_CHECK(star_order->incumbent == incumbent);
    DOCTEST_CHECK(world == *live_before);
    DOCTEST_CHECK_FALSE(OFFICER::Apply_Assignment(world, *ship_order, {.replace_incumbent = true}));
    DOCTEST_CHECK_FALSE(OFFICER::Apply_Assignment(world, *star_order));
    DOCTEST_CHECK(world == *live_before);

    auto stale = std::make_unique<game::s_game_state>(world);
    stale->leaders[incumbent.id].eta = 2;
    DOCTEST_CHECK_FALSE(OFFICER::Apply_Assignment(*stale, *star_order, {.replace_incumbent = true}));
    DOCTEST_CHECK(stale->stars.at(*colony).officer_id[owner.id] == incumbent);
    const auto old_eta = world.ships.at(source).turns_left;
    DOCTEST_REQUIRE(OFFICER::Apply_Assignment(world, *ship_order, {.replace_incumbent = true, .accept_route_warnings = true}));
    DOCTEST_CHECK(world.ships.at(source).officer_id == game::NO_LEADER);
    DOCTEST_CHECK(world.ships.at(source).group_has_navigator == 0);
    DOCTEST_CHECK(world.ships.at(source).turns_left > old_eta);
    DOCTEST_CHECK(world.ships.at(target).officer_id == navigator);
    DOCTEST_CHECK(world.leaders[navigator.id].eta == 5);
    DOCTEST_CHECK(world.leaders[navigator.id].ship_location == target);
    DOCTEST_CHECK(world.leaders[captain.id].status == 0);
    DOCTEST_CHECK(world.leaders[captain.id].ship_location == game::NO_SHIP);
    DOCTEST_REQUIRE(OFFICER::Apply_Assignment(world, *star_order, {.replace_incumbent = true}));
    DOCTEST_CHECK(world.stars.at(*home).officer_id[owner.id] == game::NO_LEADER);
    DOCTEST_CHECK(world.stars.at(*colony).officer_id[owner.id] == governor);
    DOCTEST_CHECK(world.leaders[governor.id].star_location == *colony);
    DOCTEST_CHECK(world.leaders[incumbent.id].status == 0);
    DOCTEST_CHECK(world.leaders[incumbent.id].star_location == game::NO_STAR);
    DOCTEST_CHECK(world.random_seed == 141);
    DOCTEST_CHECK(game::current_state == *live_before);
}

DOCTEST_TEST_CASE("lost moving fleets do not return arrived captains to the pool") {
    auto world = std::make_unique<game::s_game_state>();
    world->player_count = 1;
    const game::id_ship key{90000};
    const game::id_leader captain{0};
    ship_slots::Resize(*world, 1);
    s_ship_data hull{};
    hull.id = key;
    hull.owner = game::owner_slot{0};
    hull.status = 8;
    hull.officer_id = captain;
    ship_slots::Put(*world, 0, hull);
    auto& leader = world->leaders.at(captain.id);
    leader.id = captain;
    leader.type = LEADER_TYPE_SHIP;
    leader.employer = game::id_player{0};
    leader.status = 1;
    leader.eta = 0;
    game::Set_Leader_Ship(leader, hull, 0);

    maintain::Make_Scrap_Ships_Dead(*world);

    DOCTEST_CHECK(world->ships.at(key).status == 5);
    DOCTEST_CHECK(world->ships.at(key).officer_id == game::NO_LEADER);
    DOCTEST_CHECK(leader.ship_location == game::NO_SHIP);
    DOCTEST_CHECK(leader.status == 1);
    DOCTEST_CHECK(leader.employer == game::id_player{0});
}

DOCTEST_TEST_CASE("scrap orders refund, salvage and retire only the approved hulls in the supplied world") {
    test::s_game_state fixture;
    test::s_saved_value percent{maintain::ship_scrap_refund_percent};
    maintain::ship_scrap_refund_percent = 25;
    auto draft = std::make_unique<game::s_game_state>();
    auto& world = *draft;
    constexpr game::id_player owner{0};
    constexpr game::id_ship captured{90000}, ordinary{90001}, spared{90002};
    constexpr game::id_leader captain{0};
    world.player_count = 2;
    world.stardate = 35000;
    world.random_seed = 141;
    world.next_ship_id = 90003;
    const auto star = game::Create_Star(world);
    DOCTEST_REQUIRE(star);
    world.stars.at(*star).has_colony.set(owner);
    ship_slots::Resize(world, 3);
    auto& player = world.players[owner.id];
    player.objectives = PLAYER_OBJECTIVE_HUMAN;
    player.bc = 12;
    const auto fuel = INITSHIP::Best_Ship_Fuel(world, factions::From_Player(owner));
    player.tech_applications[TECHDATA::fuel[fuel].tech_app_id] = TECH_RESEARCH_STATUS_RESEARCHED;
    for (const auto key : {captured, ordinary, spared}) {
        s_ship_data ship{.id = key};
        ship.owner = ship.d.previous_owner = factions::From_Player(owner);
        ship.d.cost = 60;
        ship.position.Set({game::e_ship_location::at_star, *star});
        ship_slots::Put(world, int(key.id - captured.id), ship);
    }
    auto& hull = world.ships.at(captured);
    hull.d.previous_owner = factions::From_Player(game::id_player{1});
    hull.d.ship_weapon[0].type = WEAPON_LASER_CANNON;
    hull.officer_id = captain;
    strlcpy(hull.d.name, "Captured hull", sizeof(hull.d.name));
    auto& leader = world.leaders.at(captain.id);
    leader.type = LEADER_TYPE_SHIP;
    leader.employer = owner;
    leader.status = 1;
    game::Set_Leader_Ship(leader, hull, 0);
    const auto tech = TECHDATA::weapons[WEAPON_LASER_CANNON].tech_app_id;
    DOCTEST_REQUIRE((tech > 0 && tech < TECH_APP_COUNT));
    const game::s_tech_grant_context passed_context{};

    game::current_state = world;
    game_random::Set_Random_Seed(17);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);
    const auto before = std::make_unique<game::s_game_state>(world);
    DOCTEST_CHECK_FALSE(ship_scrap::Prepare(world, owner, std::array{captured, captured}));
    const auto plan = ship_scrap::Prepare(world, owner, std::array{captured, ordinary});
    DOCTEST_REQUIRE(plan);
    DOCTEST_CHECK(plan->quoted_refund == 30);
    DOCTEST_CHECK(world == *before);

    // A changed refund invalidates the approval even if the hull records are unchanged.
    maintain::ship_scrap_refund_percent = 40;
    DOCTEST_CHECK_FALSE(ship_scrap::Apply(world, *plan, ship_scrap::e_recovery::refund_and_salvage, passed_context));
    DOCTEST_CHECK(world == *before);
    maintain::ship_scrap_refund_percent = 25;
    auto no_recovery = std::make_unique<game::s_game_state>(world);
    const auto retired = ship_scrap::Apply(*no_recovery, *plan, ship_scrap::e_recovery::none, passed_context);
    DOCTEST_REQUIRE(retired);
    DOCTEST_CHECK(retired->refund == 0);
    DOCTEST_CHECK(retired->salvaged.empty());
    DOCTEST_CHECK(no_recovery->random_seed == 141);
    DOCTEST_CHECK(no_recovery->ships.at(captured).status == 5);

    const auto result = ship_scrap::Apply(world, *plan, ship_scrap::e_recovery::refund_and_salvage, passed_context);
    DOCTEST_REQUIRE(result);
    DOCTEST_CHECK(result->refund == 30);
    DOCTEST_CHECK(player.bc == 42);
    DOCTEST_REQUIRE(result->salvaged.size() == 1);
    DOCTEST_CHECK(result->salvaged[0].hull_name == "Captured hull");
    DOCTEST_CHECK((result->salvaged[0].applications == std::vector<int16_t>{static_cast<int16_t>(tech)}));
    DOCTEST_CHECK(player.tech_applications[tech] == TECH_RESEARCH_STATUS_RESEARCHED);
    uint32_t expected_seed = 141;
    game_random::Random_From_Seed(expected_seed, 1);
    DOCTEST_CHECK(world.random_seed == expected_seed);
    DOCTEST_CHECK(world.ships.at(captured).status == 5);
    DOCTEST_CHECK(world.ships.at(ordinary).status == 5);
    DOCTEST_CHECK(world.ships.at(spared).status == 0);
    DOCTEST_CHECK(leader.status == 0);
    DOCTEST_CHECK(leader.ship_location == game::NO_SHIP);
    DOCTEST_CHECK(game::current_state == *live_before);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == 17);
}

DOCTEST_TEST_CASE("refit orders validate, price, queue and cancel the keyed hull in the supplied world") {
    test::s_game_state fixture;
    auto draft = std::make_unique<game::s_game_state>();
    auto& world = *draft;
    constexpr game::id_player owner{0};
    constexpr game::id_ship key{90000};
    constexpr game::id_leader captain{0};
    world.player_count = 2;
    world.stardate = 35000;
    world.next_ship_id = 90001;
    world.players[owner.id].ship_range = 4;
    world.players[owner.id].ship_speed = 2;
    const auto star = game::Create_Star(world);
    const auto remote = game::Create_Star(world);
    DOCTEST_REQUIRE((star && remote));
    const auto planet = game::Create_Planet(world, {.star_id = *star, .planet_type = PLANET_TYPE_PLANET});
    DOCTEST_REQUIRE(planet);
    world.stars.at(*star).orbit_planet_ids[0] = *planet;
    const auto colony = INITGAME::Init_Colony(world, game::NO_COLONY, *planet, owner);
    DOCTEST_REQUIRE(colony != game::NO_COLONY);

    ship_slots::Resize(world, 1);
    s_ship_data initial{.id = key};
    initial.owner = initial.d.previous_owner = factions::From_Player(owner);
    initial.position.Set({game::e_ship_location::at_star, *star});
    initial.d.size = SHIP_SIZE_SMALL;
    initial.d.ship_type = SHIP_TYPE_COMBAT;
    initial.d.cost = 20;
    initial.d.ftl_type = DRIVE_NUCLEAR_DRIVE;
    initial.officer_id = captain;
    initial.crew_experience = 19;
    ship_slots::Put(world, 0, initial);
    auto& officer = world.leaders.at(captain.id);
    officer.type = LEADER_TYPE_SHIP;
    officer.employer = owner;
    officer.status = 1;
    game::Set_Leader_Ship(officer, world.ships.at(key), 0);

    auto replacement = initial.d;
    strlcpy(replacement.name, "Refitted hull", sizeof(replacement.name));
    replacement.ship_weapon[0].type = WEAPON_LASER_CANNON;
    replacement.ship_weapon[0].count = 2;
    auto& yard = world.colonies.at(colony);
    std::ranges::fill(yard.producing, COLONY_PRODUCTION_NONE);
    yard.producing[0] = BUILDING_BIOSPHERES;
    yard.bought_outright = 1;
    game::current_state = world;
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);
    const auto original = world.ships.at(key);
    using refit_order::e_captain;
    using refit_order::e_enqueue;

    const auto quote = refit_order::Quote(world, colony, key, replacement, refit_order::e_source::player);
    DOCTEST_REQUIRE(quote);
    DOCTEST_CHECK(world == *live_before);
    DOCTEST_CHECK(quote->cost == AIBUILD::Refit_Cost(&world.players[owner.id], &original.d, &quote->replacement));

    DOCTEST_SUBCASE("the detached order appends without replacing the bought head") {
        DOCTEST_REQUIRE(refit_order::Enqueue(world, colony, key, replacement, e_captain::return_to_pool) == e_enqueue::queued);
        DOCTEST_CHECK(yard.producing[0] == BUILDING_BIOSPHERES);
        DOCTEST_CHECK(yard.bought_outright == 1);
        DOCTEST_CHECK(yard.producing[1] == game::Queued_Ship_Product(key));
        const auto& ship = world.ships.at(key);
        DOCTEST_CHECK(ship.status == 4);
        DOCTEST_CHECK(ship.d.cost == quote->cost);
        DOCTEST_CHECK(ship.crew_experience == 19);
        DOCTEST_CHECK(ship.officer_id == game::NO_LEADER);
        DOCTEST_CHECK(officer.ship_location == game::NO_SHIP);
        DOCTEST_CHECK(officer.status == 0);
        DOCTEST_CHECK(refit_order::Enqueue(world, colony, key, replacement, e_captain::keep) == e_enqueue::ineligible);
        COLBLDG::Delete_From_Colony_Queue(world, colony, 1);
        DOCTEST_CHECK(ship.status == 5);
        DOCTEST_CHECK(yard.producing[1] == COLONY_PRODUCTION_NONE);
        DOCTEST_CHECK(yard.producing[0] == BUILDING_BIOSPHERES);
    }
    DOCTEST_SUBCASE("full queues and stale ship locations don't modify the hull or captain") {
        std::ranges::fill(yard.producing, BUILDING_BIOSPHERES);
        const auto before = std::make_unique<game::s_game_state>(world);
        DOCTEST_CHECK(refit_order::Enqueue(world, colony, key, replacement, e_captain::return_to_pool) == e_enqueue::queue_full);
        DOCTEST_CHECK(world == *before);
        world.ships.at(key).position.Set({game::e_ship_location::at_star, *remote});
        DOCTEST_CHECK_FALSE(refit_order::Install(world, *quote, e_captain::return_to_pool));
        DOCTEST_CHECK(world.ships.at(key).d == original.d);
        DOCTEST_CHECK(officer.ship_location == key);
        DOCTEST_CHECK(refit_order::Enqueue(world, colony, key, replacement, e_captain::keep) == e_enqueue::ineligible);
    }
    DOCTEST_CHECK(game::current_state == *live_before);
}

DOCTEST_TEST_CASE("population orders apply jobs, arrivals and partial freight to the supplied world") {
    test::s_game_state fixture;
    test::s_saved_value limit{SETTLER::max_pop_freighted};
    SETTLER::max_pop_freighted = 2;
    auto initial = std::make_unique<game::s_game_state>();
    initial->player_count = 2;
    initial->stardate = 35000;
    initial->random_seed = 141;
    initial->next_star_id = 70000;
    initial->next_planet_id = 71000;
    initial->next_colony_id = 72000;
    constexpr game::id_player owner{0};
    auto& player = initial->players[owner.id];
    player.ship_speed = 3;
    player.n_freighters = 10;
    const auto home = game::Create_Star(*initial);
    const auto remote = game::Create_Star(*initial);
    DOCTEST_REQUIRE((home && remote));
    initial->stars.at(*remote).x = 300;
    const auto add_colony = [&](game::id_star star, int8_t orbit) {
        const auto planet = game::Create_Planet(*initial, {.star_id = star, .size = PLANET_SIZE_HUGE,
            .climate = PLANET_CLIMATE_TERRAN, .planet_type = PLANET_TYPE_PLANET});
        DOCTEST_REQUIRE(planet);
        initial->stars.at(star).orbit_planet_ids[orbit] = *planet;
        initial->planets.at(*planet).orbit = orbit;
        const auto id = INITGAME::Init_Colony(*initial, game::NO_COLONY, *planet, owner);
        DOCTEST_REQUIRE(id != game::NO_COLONY);
        auto& record = initial->colonies.at(id);
        record.climate = PLANET_CLIMATE_TERRAN;
        record.n_pops = 1;
        record.pop[0] = {.profession = POP::PROF_WORKER, .assigned = true};
        return id;
    };
    const auto source = add_colony(*home, 0);
    const auto neighbor = add_colony(*home, 1);
    const auto destination = add_colony(*remote, 0);
    auto& residents = initial->colonies.at(source);
    residents.n_pops = 3;
    residents.max_farms = 1;
    residents.pop[1] = {.profession = POP::PROF_FARMER, .assigned = true};
    residents.pop[2] = {.group = 1, .profession = POP::PROF_SCIENTIST, .assigned = true};
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);
    using stop = COLMOVE::e_population_order_stop;
    s_settler_settle_result route{};

    DOCTEST_SUBCASE("reassignment uses colony farm capacity, while local settlement bypasses the source cap") {
        constexpr std::array<int16_t, 1> pick{0};
        const auto blocked = COLMOVE::Apply_Population_Order(*initial, source, source, pick, ECON_FOOD, route);
        DOCTEST_CHECK(blocked.stop == stop::job_full);
        DOCTEST_CHECK(residents.pop[0].profession == POP::PROF_WORKER);
        DOCTEST_REQUIRE(COLMOVE::Apply_Population_Order(*initial, source, source, pick, ECON_RESEARCH, route).processed == 1);
        DOCTEST_CHECK(residents.pop[0].profession == POP::PROF_SCIENTIST);
        initial->colonies.at(neighbor).max_farms = 2;
        const auto moved = COLMOVE::Apply_Population_Order(*initial, source, neighbor, pick, ECON_FOOD, route);
        DOCTEST_REQUIRE(moved.processed == 1);
        DOCTEST_CHECK(residents.n_pops == 2);
        DOCTEST_CHECK(initial->colonies.at(neighbor).pop[1].profession == POP::PROF_FARMER);
        DOCTEST_CHECK(player.settlers_freighted == 0);
    }

    DOCTEST_SUBCASE("freight is charged in row order after compaction and can stop partway through") {
        auto limited = std::make_unique<game::s_game_state>(*initial);
        limited->players[owner.id].n_freighters = 5;
        constexpr std::array<int16_t, 3> pick{2, 0, 2};
        const auto approve = [](const s_settler_settle_result& result, int16_t, int16_t, void*) { return result.eta_turns > 0; };
        const auto partial = COLMOVE::Apply_Population_Order(*limited, source, destination, pick, ECON_FOOD, route, approve);
        DOCTEST_CHECK(partial.stop == stop::transfer_blocked);
        DOCTEST_CHECK(partial.processed == 1);
        DOCTEST_CHECK(route.insufficient_freighters);
        DOCTEST_CHECK(limited->colonies.at(source).pop[0].group == 1);
        DOCTEST_REQUIRE(limited->players[owner.id].settlers_freighted == 1);
        DOCTEST_CHECK(limited->players[owner.id].settlers[0].race == 0);
        DOCTEST_CHECK(residents.n_pops == 3);

        const auto complete = COLMOVE::Apply_Population_Order(*initial, source, destination, pick, ECON_FOOD, route, approve);
        DOCTEST_CHECK(complete.stop == stop::complete);
        DOCTEST_REQUIRE(complete.processed == 2);
        DOCTEST_CHECK(residents.n_pops == 1);
        DOCTEST_CHECK(residents.pop[0].profession == POP::PROF_FARMER);
        DOCTEST_REQUIRE(player.settlers_freighted == 2);
        DOCTEST_CHECK(player.settlers[0].race == 0);
        DOCTEST_CHECK(player.settlers[1].race == 1);
        for (const auto& settler : std::span(player.settlers).first(2)) {
            DOCTEST_CHECK(settler.source_colony == source);
            DOCTEST_CHECK(settler.destination == initial->colonies.at(destination).planet_id);
            DOCTEST_CHECK(settler.profession == POP::PROF_FARMER);
            DOCTEST_CHECK(settler.eta > 0);
        }
    }

    DOCTEST_SUBCASE("an unapproved order or a changed world cannot commit the pending transfer") {
        constexpr std::array<int16_t, 1> pick{0};
        DOCTEST_CHECK(COLMOVE::Apply_Population_Order(*initial, source, destination, pick, -1, route).stop == stop::declined);
        const auto advance_date = [](const s_settler_settle_result&, int16_t, int16_t, void* arg) {
            ++static_cast<game::s_game_state*>(arg)->stardate;
            return true;
        };
        DOCTEST_CHECK(COLMOVE::Apply_Population_Order(*initial, source, destination, pick, -1, route, advance_date, initial.get()).stop == stop::changed);
        DOCTEST_CHECK(residents.n_pops == 3);
        DOCTEST_CHECK(player.settlers_freighted == 0);
    }
    DOCTEST_CHECK(initial->random_seed == 141);
    DOCTEST_CHECK(game::current_state == *live_before);
}

DOCTEST_TEST_CASE("orbital stations and Antares defenses build from the supplied world") {
    test::s_game_state fixture;
    test::s_saved_value cap{COMBINIT::max_ships_per_side};
    test::s_saved_value average{SHIP_CONFIG::antaran_defensive_templates[GAME_DIFFICULTY_AVERAGE][HULL_TITAN]};
    test::s_saved_value hard{SHIP_CONFIG::antaran_defensive_templates[GAME_DIFFICULTY_HARD][HULL_TITAN]};
    COMBINIT::max_ships_per_side = 2;
    const auto shield = TECHDATA::shields[SHIELD_CLASS_I_SHIELD].tech_app_id;
    DOCTEST_REQUIRE((shield > 0 && shield < TECH_APP_COUNT));
    average.target.ship_weapon[0].current_count = 11;
    hard.target.ship_weapon[0].current_count = 17;

    auto first = std::make_unique<game::s_game_state>();
    first->player_count = 2;
    first->random_seed = 141;
    first->rules.game_difficulty = GAME_DIFFICULTY_AVERAGE;
    first->next_colony_id = 72000;
    const game::id_player defender{1};
    const auto colony = game::Create_Colony(*first, {.owner = defender});
    DOCTEST_REQUIRE(colony);
    auto& buildings = first->colonies.at(*colony).buildings;
    buildings[BUILDING_STAR_BASE] = buildings[BUILDING_STAR_FORTRESS] = 1;
    auto& tech = first->players[defender.id].tech_applications;
    tech[TECH_APP_LASER_CANNON] = tech[TECH_APP_NUCLEAR_MISSILE] = TECH_RESEARCH_STATUS_RESEARCHED;
    tech[shield] = TECH_RESEARCH_STATUS_RESEARCHED;
    first->antarans.defensive_ships[HULL_CRUISER] = 1;
    first->antarans.defensive_ships[HULL_FRIGATE] = 3;
    auto second = std::make_unique<game::s_game_state>(*first);
    second->rules.game_difficulty = GAME_DIFFICULTY_HARD;
    second->colonies.at(*colony).buildings[BUILDING_STAR_BASE] = 0;
    second->players[defender.id].tech_applications[shield] = 0;
    game_random::Set_Random_Seed(17);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);

    std::array<s_combat_data, 2> orbit{};
    int16_t count = 1;
    DOCTEST_CHECK_FALSE(COMBINIT::Append_Orbital_Defense(*first, *colony, false, std::span(orbit).first(1), count));
    DOCTEST_REQUIRE(count == 1);
    DOCTEST_REQUIRE(COMBINIT::Append_Orbital_Defense(*first, *colony, false, orbit, count));
    DOCTEST_CHECK(count == 2);
    DOCTEST_CHECK(orbit[1].picture_num == 40);
    DOCTEST_CHECK(orbit[1].owner == factions::From_Player(defender));
    DOCTEST_CHECK(orbit[1].ship_id == game::NO_SHIP);
    DOCTEST_CHECK(orbit[1].shield_arc_max == TECHDATA::Shield_Strength(HULL_STAR_BASE, SHIELD_CLASS_I_SHIELD));
    DOCTEST_CHECK(orbit[1].weapons[0].weapon_id == WEAPON_LASER_CANNON);
    DOCTEST_CHECK((orbit[1].weapons[0].specials & WEAPON_MOD_FLAG_HEAVY_MOUNT) != 0);
    count = 1;
    DOCTEST_REQUIRE(COMBINIT::Append_Orbital_Defense(*first, *colony, true, orbit, count));
    DOCTEST_CHECK(orbit[1].shield_arc_max == 0);
    count = 1;
    DOCTEST_REQUIRE(COMBINIT::Append_Orbital_Defense(*second, *colony, false, orbit, count));
    DOCTEST_CHECK(orbit[1].picture_num == 42);
    DOCTEST_CHECK(orbit[1].shield_type == SHIELD_NO_SHIELD);

    for (auto* world : {first.get(), second.get()}) {
        std::array<s_combat_data, 5> units{};
        const game::id_ship attacker{90000};
        units[1].ship_id = attacker;
        const auto before = std::make_unique<game::s_game_state>(*world);
        count = 2;
        DOCTEST_CHECK_FALSE(COMBINIT::Load_Antares_Defenses(*world, std::span(units).first(4), count));
        DOCTEST_CHECK(*world == *before);
        DOCTEST_CHECK(count == 2);
        DOCTEST_CHECK(units[0].name[0] == '\0');
        DOCTEST_REQUIRE(COMBINIT::Load_Antares_Defenses(*world, units, count));
        DOCTEST_CHECK(count == 5);
        DOCTEST_CHECK(std::string_view(units[0].name) == "Antares");
        DOCTEST_CHECK(units[1].ship_id == attacker);
        DOCTEST_CHECK(units[2].size_class == SHIP_SIZE_TITAN);
        DOCTEST_CHECK(units[2].weapons[0].count == (world == first.get() ? 11 : 17));
        DOCTEST_CHECK(units[3].size_class == SHIP_SIZE_LARGE);
        DOCTEST_CHECK(units[4].ftl_type == DRIVE_NO_DRIVE);
        DOCTEST_CHECK(units[4].officer_id == game::id_leader{0x42});
        DOCTEST_CHECK(world->antarans.defensive_ships[HULL_TITAN] == 1);
        DOCTEST_CHECK(world->antarans.defensive_ships[HULL_FRIGATE] == 3);
        DOCTEST_CHECK(world->random_seed == 141);
    }
    DOCTEST_CHECK(game::current_state == *live_before);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == 17);
}

DOCTEST_TEST_CASE("resolved tactical outcomes settle ships, officers and satellites in the supplied world") {
    test::s_game_state fixture;
    constexpr game::id_player attacker{0}, defender{1};
    constexpr game::id_ship lost{90000}, survivor{90001}, enemy{90002};
    const auto captain = leader_slots::Decode(0);
    const auto attacking = factions::From_Player(attacker);
    const auto defending = factions::From_Player(defender);
    auto draft = std::make_unique<game::s_game_state>();
    auto& state = *draft;
    state.player_count = 2;
    state.stardate = 35000;
    state.random_seed = 141;
    state.next_star_id = 70000;
    state.next_planet_id = 71000;
    state.next_colony_id = 72000;
    state.next_ship_id = 90003;
    state.players[attacker.id].objectives = PLAYER_OBJECTIVE_HUMAN;
    state.players[defender.id].objectives = PLAYER_OBJECTIVE_INDUSTRIALIST;
    state.players[attacker.id].contact[defender.id] = state.players[defender.id].contact[attacker.id] = 1;
    state.players[attacker.id].tech_applications[TECH_APP_SURVIVAL_PODS] = TECH_RESEARCH_STATUS_RESEARCHED;
    const auto star = game::Create_Star(state);
    DOCTEST_REQUIRE(star);
    const auto planet = game::Create_Planet(state, {.star_id = *star, .planet_type = PLANET_TYPE_PLANET});
    DOCTEST_REQUIRE(planet);
    state.stars.at(*star).orbit_planet_ids[0] = *planet;
    const auto colony = INITGAME::Init_Colony(state, game::NO_COLONY, *planet, defender);
    DOCTEST_REQUIRE(colony != game::NO_COLONY);
    state.colonies.at(colony).n_pops = 1;
    state.colonies.at(colony).buildings[BUILDING_STAR_BASE] = 1;

    ship_slots::Resize(state, 3);
    const auto add_ship = [&](int row, game::id_ship key, game::owner_slot owner, int8_t hull) {
        s_ship_data ship{.id = key};
        ship.owner = owner;
        ship.officer_id = game::NO_LEADER;
        ship.d.size = hull;
        ship.d.armor_type = ARMOR_TITANIUM_ARMOR;
        ship.d.combat_speed = 4;
        ship.position.Set({game::e_ship_location::at_star, *star});
        ship_slots::Put(state, row, ship);
    };
    add_ship(0, survivor, attacking, HULL_FRIGATE);
    add_ship(1, enemy, defending, HULL_CRUISER);
    add_ship(2, lost, attacking, HULL_FRIGATE);
    auto& officer = state.leaders.at(captain.id);
    officer.type = LEADER_TYPE_SHIP;
    officer.employer = attacker;
    state.ships.at(lost).officer_id = captain;
    game::Set_Leader_Ship(officer, state.ships.at(lost), -1);

    std::array<s_combat_data, 4> units{};
    for (auto& unit : units) unit.officer_id = game::NO_LEADER;
    units[0].ship_id = lost;
    units[0].owner = units[0].previous_owner = attacking;
    units[0].unit_status = 5;
    units[0].officer_id = captain;
    units[1].ship_id = survivor;
    units[1].owner = units[1].previous_owner = attacking;
    units[1].structure_damage = 3;
    units[1].armor_remaining = INITSHIP::Get_Ship_Armor_Hits(state.ships.at(survivor));
    units[1].current_speed = 1;
    units[1].drive_max_hits = units[1].shield_max_hits = 20;
    units[1].drive_current_hits = 15;
    units[1].shield_current_hits = 10;
    int expected_drive_damage = 25;
    DOCTEST_SUBCASE("detached writeback preserves immobilizing drive damage") {
        units[1].ftl_type = DRIVE_NUCLEAR_DRIVE;
        units[1].combat_speed_base = 4;
        units[1].current_speed = 0;
        units[1].drive_current_hits = 10;
        expected_drive_damage = 50;
    }
    units[2].ship_id = enemy;
    units[2].owner = units[2].previous_owner = defending;
    units[2].unit_status = 5;
    units[2].size_class = HULL_CRUISER;
    units[3].ship_id = game::NO_SHIP;
    units[3].owner = attacking;
    units[3].previous_owner = defending;
    units[3].ftl_type = DRIVE_NO_DRIVE;

    auto repaired = std::make_unique<game::s_game_state>(state);
    repaired->players[attacker.id].tech_applications[TECH_APP_ADVANCED_DAMAGE_CONTROL] = TECH_RESEARCH_STATUS_RESEARCHED;
    auto repaired_units = units;
    game::current_state = state;
    game_random::Set_Random_Seed(17);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);
    const COMBINIT::s_tactical_aftermath aftermath{
        .destination = {game::e_star_destination::star, *star}, .colony = colony,
        .attacker = attacking, .defender = defending, .winner = 1, .biological_weapons = true,
        .capture_satellites = true,
    };
    const auto captured = COMBINIT::Apply_Tactical_Aftermath(state, units, aftermath);
    const auto repaired_capture = COMBINIT::Apply_Tactical_Aftermath(*repaired, repaired_units, aftermath);

    DOCTEST_CHECK(captured.colony_idx == colony);
    DOCTEST_CHECK(captured.building_idx == BUILDING_STAR_BASE);
    DOCTEST_CHECK(repaired_capture.building_idx == captured.building_idx);
    DOCTEST_CHECK(state.colonies.at(colony).buildings[BUILDING_STAR_BASE] == 0);
    DOCTEST_CHECK(int(state.ships.at(lost).status) == 5);
    DOCTEST_CHECK(int(state.ships.at(enemy).status) == 5);
    DOCTEST_CHECK(officer.ship_location == survivor);
    DOCTEST_CHECK(state.ships.at(survivor).officer_id == captain);
    DOCTEST_CHECK(units[1].officer_id == captain);
    DOCTEST_CHECK(officer.xp == 1);
    DOCTEST_CHECK(state.ships.at(survivor).crew_experience == 1);
    DOCTEST_CHECK(state.players[attacker.id].ship_war_losses[defender.id] == 2);
    DOCTEST_CHECK(state.players[defender.id].ship_war_losses[attacker.id] == 8);
    DOCTEST_CHECK(state.ships.at(survivor).structural_damage == 3);
    DOCTEST_CHECK(state.ships.at(survivor).drive_damage_percent == expected_drive_damage);
    DOCTEST_CHECK(state.ships.at(survivor).shield_damage_percent == 50);
    DOCTEST_CHECK(repaired->ships.at(survivor).structural_damage == 0);
    DOCTEST_CHECK(repaired->ships.at(survivor).drive_damage_percent == 0);
    DOCTEST_CHECK(repaired->ships.at(survivor).shield_damage_percent == 0);
    DOCTEST_CHECK(state.random_seed != 141);
    DOCTEST_CHECK(state.random_seed == repaired->random_seed);
    DOCTEST_CHECK(state.players[defender.id].relations[attacker.id] < 0);
    DOCTEST_CHECK(game::current_state == *live_before);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == 17);
}

DOCTEST_TEST_CASE("native campaign presets publish atomically and support interleaved strategic turns") {
    test::s_game_state fixture;
    test::s_saved_array stock{RACESEL::race_specials};
    s_saved_table hulls{TECHDATA::hull_data};
    s_saved_table counts{MOX::class_to_num_satellites};
    s_saved_table types{MOX::orbit_to_satellite_type};
    test::s_saved_value specials{MAPGEN::special_generation_config};
    test::s_saved_value planets{MAPGEN::planet_generation_config};
    test::s_saved_value homes{MAPGEN::home_system_config};
    test::s_saved_value reveal{MAPGEN::starting_reveal_radius};
    test::s_saved_value gate{MOX::planet_special};
    test::s_saved_value ships{ERICNET::starting_ships};
    test::s_saved_value name_format{ESTRINGS::strings[0x2a]};
    char format[] = "%s %d";
    ESTRINGS::strings[0x2a] = format;
    uint8_t stock_traits[TRAIT_COUNT]{};
    stock_traits[TRAIT_CURRENT_GOVERNMENT] = GOVERNMENT_DICTATORSHIP;
    for (int i = 0; i < STOCK_RACE_COUNT; ++i) RACESEL::race_specials[i] = stock_traits;
    for (auto& hull : TECHDATA::hull_data) hull.name = const_cast<char*>("Hull");
    for (auto& row : MOX::class_to_num_satellites) std::ranges::fill(row, 3);
    for (auto& row : MOX::orbit_to_satellite_type) std::ranges::fill(row, MAPGEN_SATELLITE_PLANET);
    MAPGEN::special_generation_config = {};
    MAPGEN::planet_generation_config = {};
    MAPGEN::home_system_config = {3};
    MAPGEN::home_system_config.improve_first_unoccupied_planet = 1;
    MAPGEN::starting_reveal_radius = 6;
    MOX::planet_special = 100;
    ERICNET::starting_ships = 0;

    auto first = std::make_unique<game::s_game_state>();
    first->player_count = 2;
    first->rules.number_of_players = 2;
    first->rules.galaxy_size = GALAXY_SIZE_SMALL;
    first->rules.galaxy_age = GALAXY_AGE_AVERAGE;
    first->rules.game_difficulty = GAME_DIFFICULTY_AVERAGE;
    first->rules.strategic_combat_flag = 1;
    first->rules.start_of_game_seed = 141;
    first->rules.starting_civilization_level = STARTING_CIVILIZATION_LEVEL_AVERAGE;
    first->geometry.max_x = 759;
    first->geometry.max_y = 600;
    first->players[0].objectives = PLAYER_OBJECTIVE_HUMAN;
    first->players[0].race = STOCK_RACE_HUMAN;
    first->players[0].traits[TRAIT_CURRENT_GOVERNMENT] = GOVERNMENT_DICTATORSHIP;
    strlcpy(first->players[0].name, "Human ruler", sizeof(first->players[0].name));
    for (auto& leader : first->leaders) leader.status = -1;

    std::array<std::string_view, STOCK_RACE_COUNT> races;
    std::array<std::string_view, STOCK_RACE_COUNT * 8> rulers;
    races.fill("Native race");
    rulers.fill("Native ruler");
    const INITGAME::s_starting_player_names player_names{races, rulers};
    auto star_names = std::make_unique<MAPGEN::s_map_generation>();
    star_names->names_ready = true;
    for (int i = 0; i < 20; ++i) snprintf(star_names->names[i].data(), star_names->names[i].size(), "System %d", i);
    const MAPGEN::s_layout_parameters layout{.star_count = 20, .columns = 5, .rows = 4, .scale = 15, .name_width = 28};
    const SHIPS::s_nonplayer_placement placement{15, 37, 37};
    const INITGAME::s_native_campaign_setup setup{player_names, *star_names, layout, placement, game::id_player{0}, 0};

    game_random::Set_Random_Seed(17);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);
    auto second = std::make_unique<game::s_game_state>(*first);
    auto vocabulary = std::make_unique<MAPGEN::s_star_vocabulary>();
    for (int i = 0; i < MAPGEN::STAR_NAME_COUNT; ++i) {
        snprintf((*vocabulary)[i].data(), (*vocabulary)[i].size(), "System %d", i);
    }
    const INITGAME::s_native_campaign_preset from_preset{
        .player_names = player_names, .vocabulary = *vocabulary, .viewer = game::id_player{0},
        .requested_monsters = 0, .name_width = layout.name_width};
    DOCTEST_CHECK_FALSE(INITGAME::Generate_Native_Campaign(game::current_state, setup));
    DOCTEST_CHECK_FALSE(INITGAME::Generate_Native_Campaign_From_Preset(game::current_state, from_preset));

    DOCTEST_SUBCASE("failed home placement does not publish a partial draft") {
        for (auto& row : MOX::class_to_num_satellites) std::ranges::fill(row, 0);
        MAPGEN::home_system_config.minimum_planets = 0;
        auto bounded = setup;
        bounded.max_attempts = 2;
        DOCTEST_CHECK_FALSE(INITGAME::Generate_Native_Campaign(*first, bounded));
        DOCTEST_CHECK(*first == *second);
        auto preset_bounded = from_preset;
        preset_bounded.max_attempts = 2;
        DOCTEST_CHECK_FALSE(INITGAME::Generate_Native_Campaign_From_Preset(*first, preset_bounded));
        DOCTEST_CHECK(*first == *second);
    }
    DOCTEST_SUBCASE("successful campaigns advance without a live binding or encounter callback") {
        auto different = std::make_unique<game::s_game_state>(*first);
        different->rules.start_of_game_seed = 150;
        const auto placement_a = INITGAME::Generate_Native_Campaign_From_Preset(*first, from_preset);
        const auto placement_b = INITGAME::Generate_Native_Campaign_From_Preset(*different, from_preset);
        DOCTEST_REQUIRE(placement_a);
        DOCTEST_REQUIRE(placement_b);
        DOCTEST_CHECK(different->random_seed == 150);
        second->random_seed = second->rules.start_of_game_seed;
        auto other_names = std::make_unique<MAPGEN::s_map_generation>();
        const auto preset = MAPGEN::Prepare_Native_Galaxy(*second, *other_names, *vocabulary);
        DOCTEST_REQUIRE(preset);
        auto prepared_layout = preset->layout;
        prepared_layout.name_width = layout.name_width;
        const SHIPS::s_nonplayer_placement prepared_placement{preset->maximum_display_scale,
            prepared_layout.star_width, prepared_layout.star_height};
        DOCTEST_REQUIRE(INITGAME::Generate_Native_Campaign(*second,
            {player_names, *other_names, prepared_layout, prepared_placement, game::id_player{0}, 0}));
        DOCTEST_CHECK(*first == *second);
        DOCTEST_CHECK(first->random_seed == 141);
        DOCTEST_CHECK(first->stardate == 35000);
        DOCTEST_CHECK(first->stars.size() == 20);
        DOCTEST_CHECK(first->colonies.size() == 2);
        for (const auto& player : std::span(first->players).first(first->player_count)) {
            const auto& planet = first->planets.at(player.home_planet_id);
            const auto& star = first->stars.at(planet.star_id);
            DOCTEST_CHECK(star.has_colony.test(player.id));
            DOCTEST_CHECK(first->colonies.at(planet.colony_id).owner == player.id);
            DOCTEST_CHECK(std::ranges::any_of(star.orbit_planet_ids, [&](game::id_planet id) {
                return id != game::NO_PLANET && id != planet.id && first->planets.at(id).size == PLANET_SIZE_HUGE &&
                    first->planets.at(id).mineral_class == MINERAL_RESOURCE_RICH;
            }));
        }
        const auto research = newtech::Installed_Research_Context();
        const NEXTTURN::s_detached_turn_context turn{.placement = *placement_a, .research = research, .viewer = game::id_player{0}};
        const NEXTTURN::s_detached_turn_context other_turn{.placement = *placement_b, .research = research, .viewer = game::id_player{0}};
        auto ai = std::make_unique<AIDATA::s_state>();
        auto twin_ai = std::make_unique<AIDATA::s_state>();
        auto other_ai = std::make_unique<AIDATA::s_state>();
        for (auto* world : {first.get(), second.get(), different.get()}) {
            const auto home = world->players[0].home_planet_id;
            auto& colony = world->colonies.at(world->planets.at(home).colony_id);
            colony.producing[0] = COLONY_PRODUCTION_TRADE_GOODS;
            world->events.records[EVENT_DONATION] = {.player = game::id_player{0}, .status = 1, .target_id = 30};
        }
        different->events.records[EVENT_DONATION].target_id = 60;
        for (int n = 1; n <= 3; ++n) {
            const auto other_before = std::make_unique<game::s_game_state>(*different);
            DOCTEST_REQUIRE(NEXTTURN::Run_Detached_Turn(*first, *ai, turn));
            DOCTEST_CHECK(*different == *other_before);
            const auto first_after = std::make_unique<game::s_game_state>(*first);
            DOCTEST_REQUIRE(NEXTTURN::Run_Detached_Turn(*different, *other_ai, other_turn));
            DOCTEST_CHECK(*first == *first_after);
            DOCTEST_REQUIRE(NEXTTURN::Run_Detached_Turn(*second, *twin_ai, turn));
            DOCTEST_CHECK(first->stardate == 35000 + n);
            DOCTEST_CHECK(different->stardate == first->stardate);
            DOCTEST_CHECK(first->history_metadata.next_sample == n);
            DOCTEST_CHECK(different->history_metadata.next_sample == n);
            DOCTEST_CHECK(*first == *second);
            DOCTEST_CHECK(game::current_state == *live_before);
            if (n == 1) {
                DOCTEST_CHECK(first->events.records[EVENT_DONATION].status == 5);
                DOCTEST_CHECK(different->events.records[EVENT_DONATION].status == 5);
            }
        }
    }
    DOCTEST_CHECK(game::current_state == *live_before);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == 17);
}

DOCTEST_TEST_CASE("native starting player setup keeps identity, technology and diplomacy in the supplied world") {
    test::s_game_state fixture;
    test::s_saved_array race_specials{RACESEL::race_specials};
    test::s_saved_array treasury{INITGAME::tech_start};
    s_saved_table hulls{TECHDATA::hull_data};
    uint8_t stock_traits[TRAIT_COUNT]{};
    stock_traits[TRAIT_CURRENT_GOVERNMENT] = GOVERNMENT_DICTATORSHIP;
    for (int i = 0; i < STOCK_RACE_COUNT; ++i) RACESEL::race_specials[i] = stock_traits;
    for (auto& hull : TECHDATA::hull_data) hull.name = const_cast<char*>("Starting hull");
    INITGAME::tech_start[STARTING_CIVILIZATION_LEVEL_PRE_WARP].money = 135;
    INITGAME::tech_start[STARTING_CIVILIZATION_LEVEL_AVERAGE].money = 275;

    auto first = std::make_unique<game::s_game_state>();
    first->player_count = 3;
    first->stardate = 35005;
    first->random_seed = 141;
    first->rules.game_difficulty = GAME_DIFFICULTY_AVERAGE;
    first->rules.strategic_combat_flag = 1;
    first->rules.starting_civilization_level = STARTING_CIVILIZATION_LEVEL_PRE_WARP;
    auto& human = first->players[0];
    human.objectives = PLAYER_OBJECTIVE_HUMAN;
    human.race = STOCK_RACE_HUMAN;
    human.color = 7;
    human.traits[TRAIT_CURRENT_GOVERNMENT] = GOVERNMENT_DEMOCRACY;
    strlcpy(human.name, "Human ruler", sizeof(human.name));
    human.last_diplomacy_proposal_turn[1] = 99;
    human.trade_treaty[1] = 1;
    first->next_star_id = 70000;
    const auto first_star = game::Create_Star(*first);
    DOCTEST_REQUIRE(first_star);

    auto second = std::make_unique<game::s_game_state>(*first);
    second->rules.starting_civilization_level = STARTING_CIVILIZATION_LEVEL_AVERAGE;
    second->stardate = 35007;
    auto repeated = std::make_unique<game::s_game_state>(*first);
    const auto second_before = std::make_unique<game::s_game_state>(*second);
    game::current_state = *first;
    game_random::Set_Random_Seed(17);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);

    std::array<std::string_view, STOCK_RACE_COUNT> races;
    std::array<std::string_view, STOCK_RACE_COUNT * 8> rulers;
    races.fill("Draft race");
    rulers.fill("Draft ruler");
    const INITGAME::s_starting_player_names names{races, rulers};
    DOCTEST_CHECK_FALSE(INITGAME::Init_Players(game::current_state, names));
    DOCTEST_CHECK_FALSE(INITGAME::Init_Players(*first, {}));
    DOCTEST_REQUIRE(INITGAME::Init_Players(*first, names));
    DOCTEST_CHECK(*second == *second_before);
    DOCTEST_REQUIRE(INITGAME::Init_Players(*second, names));
    DOCTEST_REQUIRE(INITGAME::Init_Players(*repeated, names));
    DOCTEST_CHECK(*first == *repeated);
    DOCTEST_CHECK(human.objectives == PLAYER_OBJECTIVE_HUMAN);
    DOCTEST_CHECK(std::string_view(human.name) == "Human ruler");
    DOCTEST_CHECK(human.evolutionary_upgrade_traits[TRAIT_CURRENT_GOVERNMENT] == GOVERNMENT_DEMOCRACY);
    DOCTEST_CHECK(first->players[1].race != first->players[2].race);
    DOCTEST_CHECK(first->players[1].color != first->players[2].color);
    const auto later_field = TECHDATA::starting_tech_field_ids[1];
    DOCTEST_CHECK(first->players[0].tech_fields[later_field] != 3);
    DOCTEST_CHECK(second->players[0].tech_fields[later_field] == 3);
    for (const auto* draft : {first.get(), second.get()}) {
        for (int i = 0; i < draft->player_count; ++i) {
            const auto& player = draft->players[i];
            if (i != 0) {
                DOCTEST_CHECK(std::string_view(player.race_name) == "Draft race");
                DOCTEST_CHECK(std::string_view(player.name) == "Draft ruler");
                DOCTEST_CHECK(player.race != STOCK_RACE_HUMAN);
                DOCTEST_CHECK(player.color != 7);
                DOCTEST_CHECK(player.objectives != PLAYER_OBJECTIVE_HUMAN);
            }
            DOCTEST_CHECK(player.bc == (draft == first.get() ? 135 : 275));
            DOCTEST_CHECK(player.contact[i] == 1);
            DOCTEST_CHECK(player.last_tech_report_date[0] == draft->stardate);
            DOCTEST_CHECK(player.diplomacy_system[0] == *first_star);
            DOCTEST_CHECK(player.ship_designs[0].date_of_design == draft->stardate);
            const auto fuel = INITSHIP::Best_Ship_Fuel(*draft, factions::From_Player(player.id));
            DOCTEST_CHECK(player.ship_range == TECHDATA::fuel[fuel].ship_range);
        }
        DOCTEST_CHECK(draft->players[0].trade_treaty[1] == 0);
        DOCTEST_CHECK(draft->players[0].last_diplomacy_proposal_turn[1] == 0);
        DOCTEST_CHECK(draft->council.next_meeting_turn == 25);
        DOCTEST_CHECK(draft->random_seed != 141);
    }
    DOCTEST_CHECK(game::current_state == *live_before);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == 17);
}

DOCTEST_TEST_CASE("generated world bootstrap settles starting colonies, fleets and bookkeeping without touching the live world") {
    test::s_game_state fixture;
    test::s_saved_value base_command{COLCALC::command_points.starting};
    s_saved_table hulls{TECHDATA::hull_data};
    char name_format[] = "%s %d";
    test::s_saved_value saved_format{ESTRINGS::strings[0x2a]};
    ESTRINGS::strings[0x2a] = name_format;
    COLCALC::command_points.starting = 4;
    for (auto& hull : TECHDATA::hull_data) hull.name = const_cast<char*>("Hull");

    auto draft = std::make_unique<game::s_game_state>();
    auto& state = *draft;
    state.player_count = 2;
    state.stardate = 35000;
    state.rules.strategic_combat_flag = 1;
    state.rules.game_difficulty = GAME_DIFFICULTY_AVERAGE;
    state.rules.starting_civilization_level = STARTING_CIVILIZATION_LEVEL_ADVANCED;
    state.next_star_id = 70000;
    state.next_planet_id = 71000;
    state.next_colony_id = 72000;
    state.next_ship_id = 90000;
    state.random_seed = 141;
    state.report_count = 8;
    state.report_progress.something_interesting_happened[0] = 1;
    state.history_metadata.population_scale = 9;
    for (auto& leader : state.leaders) leader.status = -1;

    for (int i = 0; i < state.player_count; ++i) {
        auto& player = state.players[i];
        player.traits[TRAIT_CURRENT_GOVERNMENT] = GOVERNMENT_DICTATORSHIP;
        player.traits[TRAIT_TAX_BONUS] = i;
        player.surrender_to = game::id_player{static_cast<uint32_t>(1 - i)};
        const auto star = game::Create_Star(state, {.x = static_cast<int16_t>(150 + i * 360), .y = 150,
            .spectral_class = STAR_CLASS_G, .system_special = SYSTEM_SPECIAL_SPLINTER_COLONY});
        DOCTEST_REQUIRE(star);
        auto& system = state.stars.at(*star);
        system.surrender_to[i] = game::star_surrender_order::To(player.surrender_to);
        const auto planet = game::Create_Planet(state, {.star_id = *star, .planet_type = PLANET_TYPE_PLANET,
            .size = PLANET_SIZE_MEDIUM, .gravity_class = PLANET_GRAVITY_NORMAL_G, .climate = PLANET_CLIMATE_TERRAN,
            .mineral_class = MINERAL_RESOURCE_ABUNDANT, .planet_special = SYSTEM_SPECIAL_SPLINTER_COLONY,
            .food_per_farmer = 3, .max_farms = 8});
        DOCTEST_REQUIRE(planet);
        system.orbit_planet_ids[0] = *planet;
        player.home_planet_id = *planet;
        const auto expansion = game::Create_Planet(state, {.star_id = *star, .orbit = 1,
            .planet_type = PLANET_TYPE_PLANET, .size = PLANET_SIZE_MEDIUM, .gravity_class = PLANET_GRAVITY_NORMAL_G,
            .climate = PLANET_CLIMATE_TERRAN, .mineral_class = MINERAL_RESOURCE_ABUNDANT});
        DOCTEST_REQUIRE(expansion);
        system.orbit_planet_ids[1] = *expansion;
        const auto colony_id = INITGAME::Init_Colony(state, game::NO_COLONY, *planet, player.id);
        DOCTEST_REQUIRE(colony_id != game::NO_COLONY);
        auto& colony = state.colonies.at(colony_id);
        colony.climate = PLANET_CLIMATE_TERRAN;
        colony.max_farms = 8;
        colony.food2_per_farmer = 3;
        colony.buildings[BUILDING_COLONY_BASE] = 1;
        colony.n_pops = 4;
        for (int pop = 0; pop < colony.n_pops; ++pop) {
            colony.pop[pop] = {.group = static_cast<uint8_t>(i), .profession = POP::PROF_FARMER,
                .assigned = true, .original_owner = player.id};
        }
        INITSHIP::Init_Ship_Designs(state, player.id);
    }

    auto repeated = std::make_unique<game::s_game_state>(state);
    game::current_state = state;
    game_random::Set_Random_Seed(17);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);
    INITGAME::Bootstrap_Generated_World(state, game::id_player{0});
    INITGAME::Bootstrap_Generated_World(*repeated, game::id_player{0});
    DOCTEST_CHECK(state == *repeated);
    DOCTEST_CHECK(state.history_metadata.population_scale == 1);
    DOCTEST_CHECK(state.report_count == 0);
    DOCTEST_CHECK(state.report_progress.something_interesting_happened[0] == 0);
    DOCTEST_REQUIRE(state.ships.size() == 4);
    for (const auto& player : std::span(state.players).first(state.player_count)) {
        const auto owner = factions::From_Player(player.id);
        const auto& planet = state.planets.at(player.home_planet_id);
        const auto& star = state.stars.at(planet.star_id);
        const auto& colony = state.colonies.at(planet.colony_id);
        DOCTEST_CHECK(star.owner == owner);
        DOCTEST_CHECK(star.colonize_player == owner);
        DOCTEST_CHECK(star.has_colony.test(player.id));
        DOCTEST_CHECK(star.ignore_colony_ships.test(player.id));
        DOCTEST_CHECK(star.surrender_to[player.id.id].Is_None());
        DOCTEST_CHECK(star.system_special == SYSTEM_SPECIAL_NO_SPECIAL);
        DOCTEST_CHECK(planet.planet_special == SYSTEM_SPECIAL_NO_SPECIAL);
        const auto population = std::span(colony.pop).first(colony.n_pops);
        DOCTEST_CHECK(std::ranges::any_of(population, [](const auto& pop) { return pop.profession == POP::PROF_SCIENTIST; }));
        DOCTEST_CHECK(player.surrender_to == game::NO_PLAYER);
        DOCTEST_CHECK(player.bc == 200 + 100 * static_cast<int>(player.id.id));
        // Two destroyers count as four in the hull-weighted fleet statistic.
        DOCTEST_CHECK(player.total_ships == 4);
        DOCTEST_CHECK(std::ranges::count_if(state.ships, [&](const auto& ship) {
            return ship.second.owner == owner && ship.second.position.star_id == star.id && ship.second.d.size == HULL_DESTROYER;
        }) == 2);
        DOCTEST_CHECK(ship_slots::First_Available_Reservation(state, owner) >= 0);
        DOCTEST_CHECK_FALSE(state.colony_reservations[player.id.id].empty());
    }
    DOCTEST_CHECK(game::current_state == *live_before);
    DOCTEST_CHECK(game_random::Get_Random_Seed() == 17);
}

DOCTEST_TEST_CASE("advanced start balances and founds only complete settlement rounds in the supplied world") {
    test::s_game_state fixture;
    test::s_saved_value trace{MAPGEN::MAPGEN_TRACE};
    MAPGEN::MAPGEN_TRACE = 1;
    auto draft = std::make_unique<game::s_game_state>();
    draft->player_count = 2;
    draft->rules.galaxy_size = GALAXY_SIZE_SMALL;
    draft->rules.starting_civilization_level = STARTING_CIVILIZATION_LEVEL_ADVANCED;
    draft->rules.start_of_game_seed = 141;
    draft->next_star_id = 70000;
    draft->next_planet_id = 71000;
    draft->next_colony_id = 72000;
    constexpr int16_t coordinates[]{0, 100, 160, 220, 1000, 1060, 1120, 1800, 1900, 2000, 2100, 2200};
    game::id_planet planets[7]{};
    for (int row = 0; row < std::ssize(coordinates); ++row) {
        const auto star = game::Create_Star(*draft, {.x = coordinates[row], .spectral_class = STAR_CLASS_G});
        DOCTEST_REQUIRE(star);
        if (row == 0 || row >= 7) continue;
        const auto planet = game::Create_Planet(*draft, {.star_id = *star,
            .planet_type = PLANET_TYPE_PLANET, .size = PLANET_SIZE_MEDIUM,
            .mineral_class = MINERAL_RESOURCE_ABUNDANT, .gravity_class = PLANET_GRAVITY_NORMAL_G,
            .climate = static_cast<int8_t>(row < 4 ? PLANET_CLIMATE_GAIA : PLANET_CLIMATE_BARREN)});
        DOCTEST_REQUIRE(planet);
        planets[row] = *planet;
        draft->stars.at(*star).orbit_planet_ids[0] = *planet;
        if (row == 1 || row == 4) {
            const game::id_player owner{static_cast<uint32_t>(row == 4)};
            draft->players[owner.id].home_planet_id = *planet;
            DOCTEST_REQUIRE(INITGAME::Init_Colony(*draft, game::NO_COLONY, *planet, owner) != game::NO_COLONY);
        }
    }

    auto limited = std::make_unique<game::s_game_state>(*draft);
    limited->planets.at(planets[6]).planet_type = PLANET_TYPE_ASTEROID;
    game::current_state = *draft;
    game_random::Set_Random_Seed(17);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);
    const auto limited_before = std::make_unique<game::s_game_state>(*limited);

    MAPGEN::s_generation_rolls rolls{};
    ADVCIV::Advanced_Civilization_Colonies(*draft, rolls, false);
    DOCTEST_REQUIRE(draft->colonies.size() == 6);
    for (const int row : {2, 3, 5, 6}) {
        const auto& planet = draft->planets.at(planets[row]);
        DOCTEST_REQUIRE(draft->colonies.contains(planet.colony_id));
        const auto& colony = draft->colonies.at(planet.colony_id);
        DOCTEST_CHECK(colony.owner == game::id_player{static_cast<uint32_t>(row > 3)});
        DOCTEST_CHECK(colony.planet_id == planets[row]);
        DOCTEST_CHECK(colony.climate == planet.climate);
        DOCTEST_CHECK(colony.n_pops > 0);
    }
    DOCTEST_CHECK(draft->planets.at(planets[5]).climate > PLANET_CLIMATE_BARREN);
    DOCTEST_CHECK(*limited == *limited_before);

    MAPGEN::s_generation_rolls limited_rolls{};
    ADVCIV::Advanced_Civilization_Colonies(*limited, limited_rolls, false);
    DOCTEST_REQUIRE(limited->colonies.size() == 4);
    DOCTEST_CHECK(limited->planets.at(planets[5]).colony_id != game::NO_COLONY);
    DOCTEST_CHECK(limited->planets.at(planets[6]).colony_id == game::NO_COLONY);
    const int first_empire_colonies = (limited->planets.at(planets[2]).colony_id != game::NO_COLONY) +
        (limited->planets.at(planets[3]).colony_id != game::NO_COLONY);
    DOCTEST_CHECK(first_empire_colonies == 1);
    DOCTEST_CHECK(game::current_state == *live_before);
    DOCTEST_CHECK(MAPGEN::MAPGEN_TRACE == 1);
}

DOCTEST_TEST_CASE("nested game-state fixtures restore the outer roster") {
    test::s_game_state outer;
    outer.ships.resize(2);
    ship_slots::Resize(game::current_state, 2);
    game::current_state.player_count = 3;
    {
        test::s_game_state inner;
        DOCTEST_CHECK(game::current_state.ship_slots.size() == 0);
        DOCTEST_CHECK(game::current_state.player_count == 0);
    }
    DOCTEST_CHECK(game::current_state.ship_slots.size() == 2);
    DOCTEST_CHECK(game::current_state.player_count == 3);
}

DOCTEST_TEST_CASE("technology defaults bind to canonical starting fields") {
    test::s_saved_array fields{MOX::first_field_in_group};
    DOCTEST_CHECK(&TECHDATA::starting_techfield.biology == &MOX::first_field_in_group[1]);
    DOCTEST_CHECK(&TECHDATA::starting_techfield.xenon == &MOX::first_field_in_group[9]);
    MOX::first_field_in_group[1] = 17;
    MOX::first_field_in_group[9] = 75;
    DOCTEST_CHECK(TECHDATA::starting_techfield.biology == 17);
    DOCTEST_CHECK(TECHDATA::starting_techfield.xenon == 75);
}

DOCTEST_TEST_CASE("refit desirability uses the supplied owner and assessment") {
    s_player owner{};
    s_ship_data ship{};
    AIDATA::s_technology_assessment assessment;
    assessment.best_armor = 2;
    owner.ship_designs[SHIP_SIZE_SMALL] = ship.d;
    DOCTEST_CHECK(AIDATA::Refit_Desirability(&owner, &assessment, &ship) == 0);
    owner.ship_designs[SHIP_SIZE_SMALL].cost = 1;
    DOCTEST_CHECK(AIDATA::Refit_Desirability(&owner, &assessment, &ship) > 0);
}

DOCTEST_TEST_CASE("AI strength and technology leaves read supplied records instead of world globals") {
    s_player players[3] = {};
    players[1].objectives = PLAYER_OBJECTIVE_HUMAN;
    players[2].objectives = PLAYER_OBJECTIVE_MILITARIST;
    AIDATA::s_ship_assessment ship_assessment;
    ship_assessment.strengths[1] = 10;
    ship_assessment.strengths[2] = 40;
    AIDATA::s_empire_assessment empire;
    empire.reachable_player_count = 2;
    empire.reachable_players[1] = empire.reachable_players[2] = true;
    s_ship_data ship{};
    AIBUILD::s_opponent_view opponents{players, 3, 1};
    DOCTEST_CHECK(AIBUILD::Mean_Ship_Strength(&opponents, &ship_assessment, &empire, &ship) == 25);
    opponents.human_opponent_bias = 3;
    DOCTEST_CHECK(AIBUILD::Mean_Ship_Strength(&opponents, &ship_assessment, &empire, &ship) == 17);

    s_tech_armor_data armor[ARMOR_COUNT] = {};
    armor[ARMOR_TRITANIUM_ARMOR].tech_app_id = TECH_APP_TRITANIUM_ARMOR;
    players[0].tech_applications[TECH_APP_TRITANIUM_ARMOR] = TECH_RESEARCH_STATUS_RESEARCHED;
    DOCTEST_CHECK(aitech::Player_Best_Armor(armor, &players[0]) == ARMOR_TRITANIUM_ARMOR);

    s_tech_weapon_mod_data modifications[WEAPON_MOD_COUNT] = {};
    modifications[WEAPON_MOD_HEAVY_MOUNT].space = 20;
    DOCTEST_CHECK(AIPOWER::Modified_Weapon_Strength(modifications, 100, WEAPON_MOD_FLAG_HEAVY_MOUNT) == 120);
}

DOCTEST_TEST_CASE("star assessments name treaty partners and hostile players by actual treaty state") {
    test::s_game_state game_state;
    auto& players = game::current_state.players;
    s_colony colonies[3] = {};
    test_planets::Resize_Dense(3);
    s_star_data stars[1] = {};
    game::current_state.player_count = 3;
    int16_t colony_count = 3;
    int16_t star_count = 1;
    stars[0].has_colony = game::player_bitmap::From_Byte(7);
    stars[0].wormhole_star_id = game::NO_STAR;
    test_stars::Set(0, stars[0]);
    for (uint32_t i = 0; i < 3; ++i) {
        players[i].ship_range = 6;
        colonies[i].owner = legacy_world::Decode_Player_Slot((int8_t)i);
        colonies[i].planet_id = SERIAL::Decode_Legacy_Planet_Reference((int16_t)i);
        game::current_state.colonies.insert_or_assign(game::id_colony{static_cast<uint32_t>(i)}, colonies[i]);
    }
    players[0].treaty[1] = 1;
    players[0].treaty[2] = 4;
    AIDATA::s_state ai;
    auto& world = game::current_state;
    AIDATA::Compute_Star_Player_Range_Info(&ai, &world);
    const auto& assessment = ai.stars.at(Star_Id(0)).neighborhood.per_player[0];
    DOCTEST_CHECK(assessment.treaty_partners_in_range == 1);
    DOCTEST_CHECK(assessment.hostile_players_in_range == 1);
    DOCTEST_CHECK(assessment.neutral_players_in_range == 0);
    DOCTEST_CHECK(assessment.covering_colony_count == 1);
}

DOCTEST_TEST_CASE("queued hull exchange at the ship cap uses a fresh key without extra credit") {
    auto world = std::make_unique<game::s_game_state>();
    world->player_count = 2;
    const game::id_player owner{0};
    const auto star = game::Create_Star(*world);
    DOCTEST_REQUIRE(star);
    const auto planet = game::Create_Planet(*world, {.star_id = *star});
    DOCTEST_REQUIRE(planet);
    const auto colony = game::Create_Colony(*world, {.owner = owner, .planet_id = *planet});
    DOCTEST_REQUIRE(colony);
    ship_slots::Resize(*world, MAX_SHIPS);
    for (uint32_t row = 0; row < MAX_SHIPS; ++row) {
        s_ship_data hull{};
        hull.id = game::id_ship{row};
        hull.owner = factions::From_Player(owner);
        hull.status = row == 0 ? 6 : 0;
        hull.position.Set({game::e_ship_location::at_star, *star});
        ship_slots::Put(*world, row, hull);
    }
    world->creation_budget.enabled = true;
    world->creation_budget.peer = owner;
    world->creation_budget.ship_id_floor = world->next_ship_id = MAX_SHIPS;
    const game::id_ship old{0};
    const s_ship_design design{};
    DOCTEST_CHECK(COLBLDG::Create_Ship_From_Design(*world, owner, &design, *colony, false) == game::NO_SHIP);
    const auto replacement = COLBLDG::Create_Ship_From_Design(*world, owner, &design, *colony, false, old);
    DOCTEST_REQUIRE(replacement != game::NO_SHIP);
    DOCTEST_CHECK(replacement != old);
    DOCTEST_CHECK(world->ship_slots.front() == replacement);
    DOCTEST_CHECK_FALSE(world->ships.contains(old));
    DOCTEST_CHECK(entity_allocation::Ship_Count(*world) == MAX_SHIPS);
    DOCTEST_CHECK(world->creation_budget.ships[owner.id] == 0);
    DOCTEST_CHECK(entity_allocation::Valid(*world, world->creation_budget));
}

DOCTEST_TEST_CASE("AI strength lookup does not narrow a ship identity to a legacy index") {
    test::s_game_state fixture;
    AIDATA::s_state ai;
    constexpr id_ship ship_id = Ship_Id(0x12345678u);
    ai.ships[ship_id].strengths[1] = 123;
    ai.ships[ship_id].strengths_in_nebula[1] = 277;
    ai.ships[Ship_Id(0)].strengths[1] = 7;
    s_star_data stars[1] = {};
    game::current_state.player_count = 2;
    test_stars::Set(0, stars[0]);
    auto& world = game::current_state;
    const auto faction = game::owner_bitmap{}.set(1);
    DOCTEST_CHECK(AIMOVE::Ship_Min_Strength_Versus_Players_At_Star(&ai, &world, 0, ship_id, faction, Star_Id(0)) == 123);
    test_stars::Record(0).in_nebula = 1;
    DOCTEST_CHECK(AIMOVE::Ship_Min_Strength_Versus_Players_At_Star(&ai, &world, 0, ship_id, faction, Star_Id(0)) == 277);
    DOCTEST_CHECK(ai.ships.size() == 2);
}

DOCTEST_TEST_CASE("range assessments use the supplied star keys, parents, and coordinates") {
    test::s_game_state fixture;
    auto state_storage = std::make_unique<game::s_game_state>();
    auto& state = *state_storage;
    state.next_star_id = 90000;
    const auto home = *game::Create_Star(state, {.x = 0, .has_colony = game::player_bitmap::From_Byte(1)});
    const auto far = *game::Create_Star(state, {.x = 300});
    const auto via = *game::Create_Star(state, {.x = 330});
    state.stars.at(home).wormhole_star_id = via;
    const auto planet = *game::Create_Planet(state, {.star_id = home});
    DOCTEST_REQUIRE(game::Create_Colony(state, {.owner = 0, .planet_id = planet}));

    test_stars::Set(far.id, {.x = 0});
    test_stars::Set(home.id, {.x = 0});
    test_stars::Set(via.id, {.x = 0});
    game::current_state.star_order = {far, home, via};
    game::current_state.star_order_sorted = false;

    auto& player = state.players[0];
    player.ship_range = 1;
    state.player_count = 1;
    auto& world = state;
    AIDATA::s_state ai;
    AIDATA::Compute_Star_Player_Range_Info(&ai, &world);
    DOCTEST_CHECK(ai.stars.at(home).neighborhood.per_player[0].covering_colony_count == 1);
    DOCTEST_CHECK(ai.stars.at(far).neighborhood.per_player[0].covering_colony_count == 1);

    int8_t normal[MAX_PLAYERS], extended[MAX_PLAYERS];
    AIDATA::Find_Players_In_Range(&world, far, normal, extended);
    DOCTEST_CHECK(normal[0] == 0);
    DOCTEST_CHECK(extended[0] == 0);
    DOCTEST_CHECK_FALSE(AIDATA::Star_In_Range_Of_Given_Star(&world, home, far, 1));
}

DOCTEST_TEST_CASE("AI staging and officer assignment ignore the singleton roster and player array") {
    test::s_game_state fixture;
    test_stars::Reset(2);
    auto state_storage = std::make_unique<game::s_game_state>();
    auto& state = *state_storage;
    state.next_star_id = 90000;
    const auto home = *game::Create_Star(state, {.has_colony = game::player_bitmap::From_Byte(1)});
    const auto other = *game::Create_Star(state, {.x = 30, .has_colony = game::player_bitmap::From_Byte(1)});
    for (auto& [key, star] : state.stars) star.officer_id[0] = game::NO_LEADER;
    const auto planet = *game::Create_Planet(state, {.star_id = home});
    DOCTEST_REQUIRE(game::Create_Colony(state, {.owner = 0, .planet_id = planet, .n_pops = 4}));
    auto& player = state.players[0];
    player.home_planet_id = planet;
    state.player_count = 1;
    auto& world = state;
    AIDATA::s_state ai;
    ai.stars[home].stage_weights[0] = 5;
    ai.stars[other].stage_weights[0] = 10;
    AISTAGE::Compute_Defensive_Stage_Points(&ai, &world, Player_Id(0));
    DOCTEST_CHECK(player.offensive_stagepoint == other);
    std::reverse(state.star_order.begin(), state.star_order.end());
    state.star_order_sorted = false;
    DOCTEST_CHECK(player.offensive_stagepoint == other);
    DOCTEST_CHECK(state.stars.at(other).is_stagepoint.test(game::id_player{0}));
    DOCTEST_CHECK_FALSE(ai.stars.contains(Star_Id(0)));

    auto& leader = state.leaders[0];
    leader.type = LEADER_TYPE_COLONY;
    leader.status = 0;
    leader.special_skills = LEADER_COLONY_SKILL_FINANCIAL_LEADER;
    aileader::Assign_Star_Officer(world, &ai, Player_Id(0), game::id_leader{0});
    DOCTEST_CHECK(leader.star_location == home);
    DOCTEST_CHECK(leader.eta == 0);
    DOCTEST_CHECK(state.stars.at(home).officer_id[0] == game::id_leader{0});
    DOCTEST_CHECK(state.stars.at(other).officer_id[0] == game::NO_LEADER);
}

DOCTEST_TEST_CASE("colony proximity scores do not depend on star rows") {
    test::s_game_state fixture;
    auto state_storage = std::make_unique<game::s_game_state>();
    auto& state = *state_storage;
    state.next_star_id = 90000;
    const auto home = *game::Create_Star(state, {.x = 0, .has_colony = game::player_bitmap::From_Byte(1)});
    const auto near = *game::Create_Star(state, {.x = 60, .has_colony = game::player_bitmap::From_Byte(2)});
    const auto distant = *game::Create_Star(state, {.x = 240, .has_colony = game::player_bitmap::From_Byte(2)});
    const auto hole = *game::Create_Star(state, {.x = 30, .spectral_class = STAR_CLASS_BLACK_HOLE});
    const auto planet = *game::Create_Planet(state, {.star_id = home});
    s_colony colony{.owner = 0, .planet_id = planet};
    auto& players = state.players;
    players[0].ship_range = 2;
    s_settings settings{};
    settings.game_difficulty = GAME_DIFFICULTY_AVERAGE;
    state.player_count = 2;
    auto& world = state;
    AIDATA::s_state ai;
    ai.stars[home].neighborhood.per_player[0].covering_colony_count = 1;
    ai.stars[near].neighborhood.per_player[0].covering_colony_count = 2;
    ai.stars[distant].neighborhood.per_player[0].covering_colony_count = 1;
    ai.stars[hole].neighborhood.per_player[0].covering_colony_count = 1;
    const auto check_scores = [&] {
        DOCTEST_CHECK(AIDATA::Proximity_Worth_To_Player(&ai, &world, settings.game_difficulty, &colony, &players[0]) == 140);
        DOCTEST_CHECK(AIDATA::Proximity_Worth_To_Player(&ai, &world, settings.game_difficulty, &colony, &players[1]) == 250);
    };
    check_scores();
    state.star_order = {hole, distant, near, home};
    state.star_order_sorted = false;
    check_scores();
}
