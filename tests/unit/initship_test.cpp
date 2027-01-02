#include "pch.h"
#include "../fixtures/ship_rows.h"
#include "game/legacy_ship_location_codec.h"
#include "../fixtures/star_roster.h"

#include <array>
#include <cstring>

#include "doctest/doctest.h"
#include "game/ship_config.h"
#include "game/initship.h"
#include "game/shipstak.h"

namespace {
    constexpr int16_t kPlayer = 0;
    constexpr game::id_player kPlayerId{kPlayer};
    constexpr game::owner_slot kPlayerOwner{kPlayer};
    constexpr int16_t kDrive = DRIVE_NUCLEAR_DRIVE;
    constexpr int16_t kStrategicDrive = DRIVE_ANTI_MATTER_DRIVE;
    constexpr int16_t kMissileWeapon = 15;
    constexpr int16_t kStrategicMissileWeapon = 16;
    constexpr int16_t kTorpedoWeapon = 18;
    constexpr int16_t kTacticalBeamWeapon = 3;
    constexpr int16_t kStrategicBeamWeapon = 4;
    constexpr int16_t kTacticalBombWeapon = 21;
    constexpr int16_t kStrategicBombWeapon = 22;

    s_combat_data combat_data[1];
    int weapon_space_calls;
    int design_cost_calls;
    int32_t weapon_space_result = 25;
    int16_t design_cost_result = 137;
    int32_t tactical_design_world_date = 0;
    int16_t tactical_design_difficulty = 0;
    int16_t tactical_design_combat_x = 0;
    char guardian_name[] = "Guardian";
    char amoeba_name[] = "Amoeba";
    char crystal_name[] = "Crystal";
    char dragon_name[] = "Dragon";
    char eel_name[] = "Eel";
    char hydra_name[] = "Hydra";
    char doom_star_name[] = "Doom Star";

    struct s_design_fixture {
        std::unique_ptr<game::s_game> storage = std::make_unique<game::s_game>();
        game::s_game& game_owner = *storage;
        game::s_game_state& world = game_owner.world;
        decltype(world.players)& players = world.players;
        test_ships::s_rows ships{world};
        test_stars::Slots<1> stars{world};
    };

    void Reset_Initship_(game::s_combat_context& combat_state, game::s_game_state& world) {
        combat_state.combat_data = ::combat_data;
        auto& players = world.players;
        players = ::player_roster::Make_Roster();
        test_ships::Rows(world).assign(1, s_ship_data{});
        test_stars::Reset(world, 1);
        memset(TECHDATA::fuel, 0, sizeof(TECHDATA::fuel));
        ship_slots::Resize(world, 0);
        weapon_space_calls = 0;
        design_cost_calls = 0;
        weapon_space_result = 25;
        design_cost_result = 137;
        memset(combat_data, 0, sizeof(combat_data));
        memset(MOX::crew_data, 0, sizeof(MOX::crew_data));
        memset(TECHDATA::computers, 0, sizeof(TECHDATA::computers));
        memset(TECHDATA::drives, 0, sizeof(TECHDATA::drives));
        memset(TECHDATA::hull_data, 0, sizeof(TECHDATA::hull_data));
        memset(TECHDATA::specials, 0, sizeof(TECHDATA::specials));
        memset(TECHDATA::weapons, 0, sizeof(TECHDATA::weapons));
        memset(TECHDATA::weapon_modifications, 0, sizeof(TECHDATA::weapon_modifications));
        MOX::race_names[14] = guardian_name;
        MOX::race_names[15] = amoeba_name;
        MOX::race_names[16] = crystal_name;
        MOX::race_names[17] = dragon_name;
        MOX::race_names[18] = eel_name;
        MOX::race_names[19] = hydra_name;

        TECHDATA::drives[kDrive].tech_app_id = TECH_APP_NUCLEAR_DRIVE;
        TECHDATA::drives[kDrive].warp_speed = 2;
        players[kPlayer].tech_applications[TECH_APP_NUCLEAR_DRIVE] =
            TECH_RESEARCH_STATUS_RESEARCHED;

        TECHDATA::weapons[kMissileWeapon].tech_app_id =
            TECH_APP_NUCLEAR_MISSILE;
        TECHDATA::weapons[kMissileWeapon].type = WEAPON_TYPE_MISSILE;
        TECHDATA::weapons[kMissileWeapon].max_damage = 10;

        TECHDATA::weapons[kTorpedoWeapon].tech_app_id =
            TECH_APP_ANTI_MATTER_TORPEDOES;
        TECHDATA::weapons[kTorpedoWeapon].type = WEAPON_TYPE_TORPEDO;
        TECHDATA::weapons[kTorpedoWeapon].max_damage = 20;

        players[kPlayer].tech_applications[TECH_APP_NUCLEAR_MISSILE] =
            TECH_RESEARCH_STATUS_RESEARCHED;
        players[kPlayer].tech_applications[TECH_APP_ANTI_MATTER_TORPEDOES] =
            TECH_RESEARCH_STATUS_RESEARCHED;

        INITSHIP::satellite_uses_torpedoes = 0;
        INITSHIP::td_ftl_bonus = 2;
        INITSHIP::transport_ship_extended_range = 0;
        INITSHIP::landers_size_class = SHIP_SIZE_SMALL;
        INITSHIP::lander_ship_uses_stealth = {};
        INITSHIP::lander_tech = {};
        SHIP_CONFIG::monster.drives = {
            DRIVE_FUSION_DRIVE,
            DRIVE_ANTI_MATTER_DRIVE,
            DRIVE_ANTI_MATTER_DRIVE,
            DRIVE_INTERPHASED_DRIVE,
            DRIVE_INTERPHASED_DRIVE,
            DRIVE_FUSION_DRIVE,
        };
        DESIGN::megafluxers_strategic_bonus = 50;
        SHIPSTAK::stealth_bonus = {500, 500, 500, 500};
        MOX::settings = {};
        world.rules = {};
    }
} // namespace

namespace MOX {

    char* race_names[20] = {};
    int16_t cur_combat_x;
    int16_t in_nebula_flag;
    s_crew_data crew_data[CREW_QUALITY_COUNT];
    s_settings settings = {};
    const char ship_type_names[SHIP_TYPE_COUNT][6][16] = {};
} // namespace MOX

namespace global {
    const char s_Intruder_005576a0[] = "Intruder";
}

namespace TECHDATA {
    s_tech_fuel_data fuel[FUEL_COUNT];
    s_tech_armor_data armor[ARMOR_COUNT];
    s_tech_computer_data computers[COMPUTER_COUNT];
    s_tech_drive_data drives[DRIVE_COUNT];
    s_tech_hull_data hull_data[HULL_CLASS_COUNT];
    s_tech_shield_data shields[SHIELD_COUNT];
    s_tech_specials_data specials[SPECIAL_COUNT];
    s_tech_weapon_data weapons[WEAPON_COUNT];
    s_tech_weapon_mod_data weapon_modifications[WEAPON_MOD_COUNT];
} // namespace TECHDATA

namespace CMBTFIR2 {
    s_combat_bonus combat_bonus = {
        50,
        20,
        0,
        10,
        20,
        50,
        100,
        0,
        80,
        80,
        10,
        30,
        15,
    };

    void Init_Internal_Space(game::s_combat_context& combat_state, s_combat_data&, int16_t) {}

} // namespace CMBTFIR2

namespace OFFICER {
    int16_t Owned_Officer_Level(const s_leader_data& leader, bool warlord) {
        return leader.level + (warlord ? 1 : 0);
    }
}

namespace COMBINIT {
    int16_t Calc_Combat_Shield_Max(const s_combat_data& unit, int16_t, bool) {
        return unit.shield_type > SHIELD_NO_SHIELD ? 37 : 0;
    }
} // namespace COMBINIT

namespace DESIGN {
    static int16_t Test_Design_Cost(game::id_player player, s_ship_design* design);
    int16_t Calculate_Design(const game::s_game_state&, game::id_player player, s_ship_design* design, uint8_t*) { return Test_Design_Cost(player, design); }
    void __cdecl Apply_Government_Cost_Reduction(int8_t, int32_t*) {}
    int32_t Weapon_Space(const game::s_game_state&, game::owner_slot owner, int16_t weapon_idx,
        int16_t quantity, int16_t firing_arc, int16_t ammo, int16_t specials) {
        ++weapon_space_calls;
        DOCTEST_CHECK(owner == kPlayerOwner);
        DOCTEST_CHECK(weapon_idx == kTacticalBeamWeapon);
        DOCTEST_CHECK(quantity == 1);
        DOCTEST_CHECK(firing_arc == 1);
        DOCTEST_CHECK(ammo == 1);
        DOCTEST_CHECK(specials == 4);
        return weapon_space_result;
    }

    static int16_t Test_Design_Cost(game::id_player player, s_ship_design* design) {
        ++design_cost_calls;
        DOCTEST_CHECK(player == kPlayerId);
        DOCTEST_CHECK((design->ftl_type == kDrive));
        return design_cost_result;
    }

    int16_t Miniaturization_Level(const s_player&, int16_t) {
        return 0;
    }

    void __cdecl Get_Ship_Design_Name(int16_t, int16_t, int16_t, char*, int32_t) {
    }

    void Cost_Reduction_For_Govt_Type(const game::s_game_state&, game::id_player, int32_t*) {
    }
} // namespace DESIGN

namespace aidesign {
    void Auto_Design_Ship(game::s_game& owner, int16_t difficulty, int32_t stardate, int16_t combat_x,
        game::id_player, s_ship_design* design, int16_t hull_idx) {
        tactical_design_world_date = owner.world.stardate;
        tactical_design_difficulty = difficulty;
        tactical_design_combat_x = combat_x;
        memset(design, 0, sizeof(*design));
        design->size = static_cast<int8_t>(hull_idx);
        design->cost = static_cast<int16_t>(100 + hull_idx);
        design->date_of_design = static_cast<uint16_t>(stardate);
    }
} // namespace aidesign

namespace COLCALC {
    int32_t Ship_Type_Cost_For_Player(const game::s_game_state&, int32_t, game::id_player) {
        return 100;
    }
} // namespace COLCALC

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "point-defense damage per space uses the requested design space") {
    Reset_Initship_(game_owner.Combat(), world);
    TECHDATA::weapons[kTacticalBeamWeapon].max_damage = 10;
    DOCTEST_CHECK(INITSHIP::Point_Defense_Damage_Per_Space(world, kTacticalBeamWeapon, kPlayerId) == 50);
    DOCTEST_CHECK(weapon_space_calls == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "automatic equipment changes recalculate each design cost") {
    Reset_Initship_(game_owner.Combat(), world);
    INITSHIP::Update_Automatic_Design_Equipment(world, players[kPlayer].id);
    DOCTEST_CHECK(design_cost_calls == SHIP_SIZE_COUNT);
    for (const auto& design : players[kPlayer].ship_designs) {
        DOCTEST_CHECK((design.cost == design_cost_result));
        DOCTEST_CHECK((design.ftl_type == kDrive));
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "fuel selection ignores unresearched longer-range cells") {
    Reset_Initship_(game_owner.Combat(), world);
    TECHDATA::fuel[FUEL_STANDARD_FUEL_CELLS].tech_app_id = TECH_APP_STANDARD_FUEL_CELLS;
    TECHDATA::fuel[FUEL_STANDARD_FUEL_CELLS].ship_range = 4;
    TECHDATA::fuel[FUEL_DEUTERIUM_FUEL_CELLS].tech_app_id = TECH_APP_DEUTERIUM_FUEL_CELLS;
    TECHDATA::fuel[FUEL_DEUTERIUM_FUEL_CELLS].ship_range = 6;
    players[kPlayer].tech_applications[TECH_APP_STANDARD_FUEL_CELLS] = TECH_RESEARCH_STATUS_RESEARCHED;
    DOCTEST_CHECK(INITSHIP::Best_Ship_Fuel(world, kPlayerOwner) == FUEL_STANDARD_FUEL_CELLS);
    players[kPlayer].tech_applications[TECH_APP_DEUTERIUM_FUEL_CELLS] = TECH_RESEARCH_STATUS_RESEARCHED;
    DOCTEST_CHECK(INITSHIP::Best_Ship_Fuel(world, kPlayerOwner) == FUEL_DEUTERIUM_FUEL_CELLS);
    DOCTEST_CHECK(INITSHIP::Best_Ship_Fuel(world, game::owner_slot{MAX_PLAYERS}) == FUEL_THORIUM_FUEL_CELLS);
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "ships repair at an owned colony but not an empty star") {
    Reset_Initship_(game_owner.Combat(), world);
    ship_slots::Resize(world, 1);
    ships[0].owner = game::owner_slot{static_cast<int>(kPlayer)};
    ships[0].position = legacy_world::Location_From_Slot(game::e_ship_location::at_star, 0, -1);
    ships[0].status = 0;
    ships[0].d.ship_type = SHIP_TYPE_COMBAT;
    ships[0].structural_damage = 12;
    ships[0].d.ship_weapon[0].count = 4;
    ships[0].d.ship_weapon[0].current_count = 1;
    INITSHIP::Repair_Ships_At_Colonies(world);
    DOCTEST_CHECK((ships[0].structural_damage == 12));
    stars[0].has_colony = game::player_bitmap::From_Byte(1);
    INITSHIP::Repair_Ships_At_Colonies(world);
    DOCTEST_CHECK((ships[0].structural_damage == 0));
    DOCTEST_CHECK((ships[0].d.ship_weapon[0].current_count == 4));
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "repair uses the supplied roster and drive technology without touching spare rows") {
    Reset_Initship_(game_owner.Combat(), world);
    game::s_game_state state;
    state.next_star_id = 70000;
    const auto star = game::Create_Star(state, {.has_colony = game::player_bitmap::From_Byte(1)});
    DOCTEST_REQUIRE(star);
    ship_slots::Resize(state, 5);
    auto& owner = state.players[0];
    state.player_count = 1;
    owner.tech_applications[TECH_APP_NUCLEAR_DRIVE] = TECH_RESEARCH_STATUS_RESEARCHED;
    TECHDATA::drives[kStrategicDrive].tech_app_id = TECH_APP_NUCLEAR_DRIVE;
    TECHDATA::drives[kDrive].combat_speed_min[SHIP_SIZE_SMALL] = 2;
    TECHDATA::drives[kStrategicDrive].combat_speed_min[SHIP_SIZE_SMALL] = 6;
    world.player_count = 1;
    players[kPlayer].tech_applications[TECH_APP_NUCLEAR_DRIVE] = 0;

    s_ship_data ship{};
    ship.id = game::id_ship{90000};
    ship.position = {game::e_ship_location::at_star, *star};
    ship.d.ship_type = SHIP_TYPE_COMBAT;
    ship.d.ftl_type = kDrive;
    ship.d.combat_speed = 5;
    ship.structural_damage = ship.armor_damage = 12;
    ship.drive_damage_percent = ship.shield_damage_percent = ship.computer_damage = 20;
    ship.d.ship_weapon[7].count = 3;
    std::ranges::fill(ship.special_device_damage_flags, 0xff);
    test_ships::Rows(state).Replace_Row(3, ship);
    auto monster = ship;
    monster.id = game::id_ship{90001};
    monster.owner = game::owner_slot{NONPLAYER_SHIP_TYPE_GUARDIAN};
    monster.status = 1;
    test_ships::Rows(state).Replace_Row(1, monster);
    auto antaran = monster;
    antaran.id = game::id_ship{90002};
    antaran.owner = game::owner_slot{NONPLAYER_SHIP_TYPE_ANTARAN};
    test_ships::Rows(state).Replace_Row(4, antaran);
    state.spare_ship_owners[5] = game::owner_slot{1};
    ship_slots::Resize(world, 1);
    auto other_ship = ship;
    other_ship.position = {game::e_ship_location::at_star, game::id_star{0}};
    other_ship.structural_damage = 13;
    ships.Replace_Row(0, other_ship);

    INITSHIP::Repair_Ships_At_Colonies(state);

    const auto repaired_entry = state.ships.find(ship.id);
    const auto* repaired = repaired_entry == state.ships.end() ? nullptr : &repaired_entry->second;
    DOCTEST_REQUIRE(repaired);
    DOCTEST_CHECK((repaired->d.ftl_type == kStrategicDrive));
    DOCTEST_CHECK((repaired->d.combat_speed == 9));
    DOCTEST_CHECK((repaired->structural_damage == 0));
    DOCTEST_CHECK((repaired->armor_damage == 0));
    DOCTEST_CHECK((repaired->drive_damage_percent == 0));
    DOCTEST_CHECK((repaired->shield_damage_percent == 0));
    DOCTEST_CHECK((repaired->computer_damage == 0));
    DOCTEST_CHECK((repaired->d.ship_weapon[7].current_count == 3));
    DOCTEST_CHECK(std::ranges::all_of(repaired->special_device_damage_flags, [](auto flags) { return flags == 0; }));
    DOCTEST_CHECK((test_ships::Rows(state)[1].structural_damage == 0));
    DOCTEST_CHECK(test_ships::Rows(state)[4] == antaran);
    DOCTEST_CHECK(state.spare_ship_owners[5] == game::owner_slot{1});
    DOCTEST_CHECK((ships[0].structural_damage == 13));
    stars[0].has_colony = game::player_bitmap::From_Byte(1);
    INITSHIP::Repair_Ships_At_Colonies(world);
    DOCTEST_CHECK((ships[0].structural_damage == 0));
    DOCTEST_CHECK((ships[0].d.ftl_type == DRIVE_NO_DRIVE));
    DOCTEST_CHECK((repaired->d.ftl_type == kStrategicDrive));
}

DOCTEST_TEST_CASE("ship weapon detection recognizes an empty mount by type") {
    s_ship_data ship{};
    DOCTEST_CHECK_FALSE(INITSHIP::Ship_Has_Weapon(ship, WEAPON_STELLAR_CONVERTER));
    ship.d.ship_weapon[7].type = WEAPON_STELLAR_CONVERTER;
    DOCTEST_CHECK(INITSHIP::Ship_Has_Weapon(ship, WEAPON_STELLAR_CONVERTER));
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "tactical initialization fills all six persistent designs") {
    Reset_Initship_(game_owner.Combat(), world);
    players[kPlayer].objectives = PLAYER_OBJECTIVE_HUMAN;
    world.rules.starting_civilization_level = 2;

    INITSHIP::Init_Ship_Designs(game_owner, kPlayerId);

    for (int16_t design_idx = 0; design_idx < SHIP_SIZE_COUNT; ++design_idx) {
        DOCTEST_CHECK(players[kPlayer].ship_designs[design_idx].size == design_idx);
        DOCTEST_CHECK((players[kPlayer].ship_designs[design_idx].cost ==
            100 + design_idx));
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "monster drive selection uses independent settings") {
    Reset_Initship_(game_owner.Combat(), world);
    SHIP_CONFIG::monster.drives = {
        DRIVE_ION_DRIVE,
        DRIVE_HYPER_DRIVE,
        DRIVE_NUCLEAR_DRIVE,
        DRIVE_ANTI_MATTER_DRIVE,
        DRIVE_FUSION_DRIVE,
        DRIVE_INTERPHASED_DRIVE,
    };

    DOCTEST_CHECK(INITSHIP::Best_Warp_Drive(world, game::owner_slot{NONPLAYER_SHIP_TYPE_AMOEBA}) ==
        DRIVE_ION_DRIVE);
    DOCTEST_CHECK(INITSHIP::Best_Warp_Drive(world, game::owner_slot{NONPLAYER_SHIP_TYPE_HYDRA}) ==
        DRIVE_INTERPHASED_DRIVE);
    DOCTEST_CHECK(INITSHIP::Best_Warp_Drive(world, game::owner_slot{NONPLAYER_SHIP_TYPE_GUARDIAN}) ==
        DRIVE_HYPER_DRIVE);
    DOCTEST_CHECK(INITSHIP::Best_Warp_Drive(world, game::owner_slot{NONPLAYER_SHIP_TYPE_CRYSTAL}) ==
        DRIVE_NUCLEAR_DRIVE);
    DOCTEST_CHECK(INITSHIP::Best_Warp_Drive(world, game::owner_slot{NONPLAYER_SHIP_TYPE_DRAGON}) ==
        DRIVE_ANTI_MATTER_DRIVE);
    DOCTEST_CHECK(INITSHIP::Best_Warp_Drive(world, game::owner_slot{NONPLAYER_SHIP_TYPE_EEL}) ==
        DRIVE_FUSION_DRIVE);
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "Crystal loader applies one shared equipment selection") {
    Reset_Initship_(game_owner.Combat(), world);
    const SHIP_CONFIG::s_crystal_shared_equipment original =
        SHIP_CONFIG::crystal.shared;
    SHIP_CONFIG::crystal.shared = {
        SHIELD_CLASS_III_SHIELD,
        COMPUTER_POSITRONIC_COMPUTER,
        SPECIAL_BATTLE_SCANNER,
    };

    s_ship_design system = {};
    s_ship_design event = {};
    INITSHIP::Load_Crystal_Ship_Design(&system, 0);
    INITSHIP::Load_Crystal_Ship_Design(&event, 1);

    const int8_t expected_specials[5] = {0x20, 0, 0, 0, 0};
    DOCTEST_CHECK(system.shield_type == SHIELD_CLASS_III_SHIELD);
    DOCTEST_CHECK(event.shield_type == SHIELD_CLASS_III_SHIELD);
    DOCTEST_CHECK(system.computer_type == COMPUTER_POSITRONIC_COMPUTER);
    DOCTEST_CHECK(event.computer_type == COMPUTER_POSITRONIC_COMPUTER);
    DOCTEST_CHECK(std::memcmp(system.special_device_flags,
                      expected_specials,
                      sizeof(expected_specials)) == 0);
    DOCTEST_CHECK(std::memcmp(event.special_device_flags,
                      expected_specials,
                      sizeof(expected_specials)) == 0);
    DOCTEST_CHECK(system.picture_num != event.picture_num);
    DOCTEST_CHECK(system.size != event.size);
    DOCTEST_CHECK(system.ftl_type != event.ftl_type);

    SHIP_CONFIG::crystal.shared.special = 0;
    INITSHIP::Load_Crystal_Ship_Design(&system, 0);
    const int8_t no_specials[5] = {};
    DOCTEST_CHECK(std::memcmp(system.special_device_flags,
                      no_specials,
                      sizeof(no_specials)) == 0);

    SHIP_CONFIG::crystal.shared = original;
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "monster loaders apply independent configured drives") {
    Reset_Initship_(game_owner.Combat(), world);
    SHIP_CONFIG::monster.drives = {
        DRIVE_ION_DRIVE,
        DRIVE_HYPER_DRIVE,
        DRIVE_NUCLEAR_DRIVE,
        DRIVE_ANTI_MATTER_DRIVE,
        DRIVE_FUSION_DRIVE,
        DRIVE_INTERPHASED_DRIVE,
    };
    TECHDATA::drives[DRIVE_ION_DRIVE]
        .combat_speed_min[SHIP_SIZE_LARGE] = 11;
    TECHDATA::drives[DRIVE_ION_DRIVE]
        .combat_speed_min[SHIP_SIZE_HUGE] = 12;
    TECHDATA::drives[DRIVE_HYPER_DRIVE]
        .combat_speed_min[SHIP_SIZE_TITAN] = 13;
    TECHDATA::drives[DRIVE_NUCLEAR_DRIVE]
        .combat_speed_min[SHIP_SIZE_LARGE] = 14;
    TECHDATA::drives[DRIVE_NUCLEAR_DRIVE]
        .combat_speed_min[SHIP_SIZE_TITAN] = 15;
    TECHDATA::drives[DRIVE_ANTI_MATTER_DRIVE]
        .combat_speed_min[SHIP_SIZE_LARGE] = 16;
    TECHDATA::drives[DRIVE_ANTI_MATTER_DRIVE]
        .combat_speed_min[SHIP_SIZE_TITAN] = 17;
    TECHDATA::drives[DRIVE_FUSION_DRIVE]
        .combat_speed_min[SHIP_SIZE_LARGE] = 18;
    TECHDATA::drives[DRIVE_FUSION_DRIVE]
        .combat_speed_min[SHIP_SIZE_HUGE] = 19;
    TECHDATA::drives[DRIVE_INTERPHASED_DRIVE]
        .combat_speed_min[SHIP_SIZE_LARGE] = 20;
    TECHDATA::drives[DRIVE_INTERPHASED_DRIVE]
        .combat_speed_min[SHIP_SIZE_TITAN] = 21;
    TECHDATA::drives[DRIVE_INTERPHASED_DRIVE]
        .combat_speed_min[SHIP_SIZE_HUGE] = 22;
    TECHDATA::drives[DRIVE_FUSION_DRIVE]
        .combat_speed_min[SHIP_SIZE_TITAN] = 23;

    s_ship_design guardian = {};
    s_ship_design amoeba_system = {};
    s_ship_design amoeba_event = {};
    s_ship_design crystal_system = {};
    s_ship_design crystal_event = {};
    s_ship_design dragon_system = {};
    s_ship_design dragon_event = {};
    s_ship_design eel_system = {};
    s_ship_design eel_event = {};
    s_ship_design hydra_system = {};
    s_ship_design hydra_event = {};
    INITSHIP::Load_Guardian_Ship_Design(&guardian);
    INITSHIP::Load_Amoeba_Ship_Design(&amoeba_system, 0);
    INITSHIP::Load_Amoeba_Ship_Design(&amoeba_event, 1);
    INITSHIP::Load_Crystal_Ship_Design(&crystal_system, 0);
    INITSHIP::Load_Crystal_Ship_Design(&crystal_event, 1);
    INITSHIP::Load_Dragon_Ship_Design(&dragon_system, 0);
    INITSHIP::Load_Dragon_Ship_Design(&dragon_event, 1);
    INITSHIP::Load_Eel_Ship_Design(&eel_system, 0);
    INITSHIP::Load_Eel_Ship_Design(&eel_event, 1);
    INITSHIP::Load_Hydra_Ship_Design(&hydra_system, 0);
    INITSHIP::Load_Hydra_Ship_Design(&hydra_event, 1);

    DOCTEST_CHECK(guardian.ftl_type == DRIVE_NO_DRIVE);
    DOCTEST_CHECK(guardian.combat_speed == 13);
    DOCTEST_CHECK(amoeba_system.ftl_type == DRIVE_NO_DRIVE);
    DOCTEST_CHECK(amoeba_system.combat_speed == 11);
    DOCTEST_CHECK(amoeba_event.ftl_type == DRIVE_FUSION_DRIVE);
    DOCTEST_CHECK(amoeba_event.combat_speed == 19);
    DOCTEST_CHECK(crystal_system.ftl_type == DRIVE_NO_DRIVE);
    DOCTEST_CHECK(crystal_system.combat_speed == 14);
    DOCTEST_CHECK(crystal_event.ftl_type == DRIVE_ANTI_MATTER_DRIVE);
    DOCTEST_CHECK(crystal_event.combat_speed == 17);
    DOCTEST_CHECK(dragon_system.ftl_type == DRIVE_NO_DRIVE);
    DOCTEST_CHECK(dragon_system.combat_speed == 20);
    DOCTEST_CHECK(dragon_event.ftl_type == DRIVE_INTERPHASED_DRIVE);
    DOCTEST_CHECK(dragon_event.combat_speed == 25);
    DOCTEST_CHECK(eel_system.ftl_type == DRIVE_NO_DRIVE);
    DOCTEST_CHECK(eel_system.combat_speed == 26);
    DOCTEST_CHECK(eel_event.ftl_type == DRIVE_INTERPHASED_DRIVE);
    DOCTEST_CHECK(eel_event.combat_speed == 30);
    DOCTEST_CHECK(hydra_system.ftl_type == DRIVE_NO_DRIVE);
    DOCTEST_CHECK(hydra_system.combat_speed == 20);
    DOCTEST_CHECK(hydra_event.ftl_type == DRIVE_FUSION_DRIVE);
    DOCTEST_CHECK(hydra_event.combat_speed == 23);
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "monster templates own FTL and no-drive designs use fallback speed") {
    Reset_Initship_(game_owner.Combat(), world);
    const int8_t guardian_drive = SHIP_CONFIG::guardian_template.ftl_type;
    const int8_t eel_system_drive = SHIP_CONFIG::eel_templates[0].ftl_type;
    const int8_t eel_event_drive = SHIP_CONFIG::eel_templates[1].ftl_type;

    SHIP_CONFIG::guardian_template.ftl_type = DRIVE_ION_DRIVE;
    SHIP_CONFIG::eel_templates[0].ftl_type = DRIVE_NUCLEAR_DRIVE;
    SHIP_CONFIG::eel_templates[1].ftl_type = DRIVE_NO_DRIVE;
    SHIP_CONFIG::monster.drives.guardian = DRIVE_HYPER_DRIVE;
    SHIP_CONFIG::monster.drives.eel = DRIVE_FUSION_DRIVE;
    TECHDATA::drives[DRIVE_ION_DRIVE]
        .combat_speed_min[SHIP_SIZE_TITAN] = 30;
    TECHDATA::drives[DRIVE_NUCLEAR_DRIVE]
        .combat_speed_min[SHIP_SIZE_LARGE] = 31;
    TECHDATA::drives[DRIVE_FUSION_DRIVE]
        .combat_speed_min[SHIP_SIZE_HUGE] = 32;

    s_ship_design guardian = {};
    s_ship_design eel_system = {};
    s_ship_design eel_event = {};
    INITSHIP::Load_Guardian_Ship_Design(&guardian);
    INITSHIP::Load_Eel_Ship_Design(&eel_system, 0);
    INITSHIP::Load_Eel_Ship_Design(&eel_event, 1);

    DOCTEST_CHECK(guardian.ftl_type == DRIVE_ION_DRIVE);
    DOCTEST_CHECK(guardian.speed == 1);
    DOCTEST_CHECK(guardian.combat_speed == 30);
    DOCTEST_CHECK(eel_system.ftl_type == DRIVE_NUCLEAR_DRIVE);
    DOCTEST_CHECK(eel_system.speed == 1);
    DOCTEST_CHECK(eel_system.combat_speed == 39);
    DOCTEST_CHECK(eel_event.ftl_type == DRIVE_NO_DRIVE);
    DOCTEST_CHECK(eel_event.speed == 0);
    DOCTEST_CHECK(eel_event.combat_speed == 40);

    SHIP_CONFIG::guardian_template.ftl_type = guardian_drive;
    SHIP_CONFIG::eel_templates[0].ftl_type = eel_system_drive;
    SHIP_CONFIG::eel_templates[1].ftl_type = eel_event_drive;
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "Avenger loader preserves corrected design 360 arcs") {
    Reset_Initship_(game_owner.Combat(), world);
    s_ship_design avenger = {};

    INITSHIP::Load_Loknar_Ship_Design(world, &avenger);

    DOCTEST_CHECK(avenger.ship_weapon[3].firing_arc ==
        WEAPON_FIRING_ARC_360);
    DOCTEST_CHECK(avenger.ship_weapon[5].firing_arc ==
        WEAPON_FIRING_ARC_360);
    DOCTEST_CHECK(avenger.ftl_type == DRIVE_INTERPHASED_DRIVE);
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "monster structural hits use configured encounter values") {
    Reset_Initship_(game_owner.Combat(), world);
    const SHIP_CONFIG::s_monster_hit_points original =
        SHIP_CONFIG::monster.hit_points;
    SHIP_CONFIG::monster.hit_points = {
        301,
        401,
        501,
        751,
        1001,
        1501,
        2501,
        -1,
        -1,
        -1,
        -1,
        -1,
    };

    ships[0].d.previous_owner = game::owner_slot{NONPLAYER_SHIP_TYPE_AMOEBA};
    ships[0].d.ftl_type = DRIVE_NO_DRIVE;
    DOCTEST_CHECK(INITSHIP::Get_Ship_Structure(ships[0], false) == 401);
    ships[0].d.ftl_type = DRIVE_FUSION_DRIVE;
    DOCTEST_CHECK(INITSHIP::Get_Ship_Structure(ships[0], false) == 751);

    ships[0].d.previous_owner = game::owner_slot{NONPLAYER_SHIP_TYPE_EEL};
    ships[0].d.ftl_type = DRIVE_NO_DRIVE;
    DOCTEST_CHECK(INITSHIP::Get_Ship_Structure(ships[0], false) == 301);
    ships[0].d.ftl_type = DRIVE_INTERPHASED_DRIVE;
    DOCTEST_CHECK(INITSHIP::Get_Ship_Structure(ships[0], false) == 1001);

    ships[0].d.previous_owner = game::owner_slot{NONPLAYER_SHIP_TYPE_HYDRA};
    ships[0].d.ftl_type = DRIVE_NO_DRIVE;
    DOCTEST_CHECK(INITSHIP::Get_Ship_Structure(ships[0], false) == 501);
    ships[0].d.ftl_type = DRIVE_FUSION_DRIVE;
    DOCTEST_CHECK(INITSHIP::Get_Ship_Structure(ships[0], false) == 1501);

    const uint8_t builders[] = {
        NONPLAYER_SHIP_TYPE_CRYSTAL,
        NONPLAYER_SHIP_TYPE_HYDRA,
        NONPLAYER_SHIP_TYPE_DRAGON,
    };
    for (uint8_t builder : builders) {
        ships[0].d.previous_owner = game::owner_slot{static_cast<int>(builder)};
        ships[0].d.ftl_type = DRIVE_NO_DRIVE;
        DOCTEST_CHECK(INITSHIP::Get_Ship_Structure(ships[0], false) == 501);
        ships[0].d.ftl_type = DRIVE_FUSION_DRIVE;
        DOCTEST_CHECK(INITSHIP::Get_Ship_Structure(ships[0], false) ==
            (builder == NONPLAYER_SHIP_TYPE_HYDRA ? 1501 : 2501));
    }

    SHIP_CONFIG::monster.hit_points.system_crystal = 502;
    SHIP_CONFIG::monster.hit_points.system_hydra = 503;
    SHIP_CONFIG::monster.hit_points.system_dragon = 504;
    SHIP_CONFIG::monster.hit_points.event_crystal = 2502;
    SHIP_CONFIG::monster.hit_points.event_dragon = 2503;
    const int16_t system_hits[] = {502, 503, 504};
    const int16_t event_hits[] = {2502, 1501, 2503};
    for (int i = 0; i < 3; ++i) {
        ships[0].d.previous_owner = game::owner_slot{static_cast<int>(builders[i])};
        ships[0].d.ftl_type = DRIVE_NO_DRIVE;
        DOCTEST_CHECK(INITSHIP::Get_Ship_Structure(ships[0], false) == system_hits[i]);
        ships[0].d.ftl_type = DRIVE_FUSION_DRIVE;
        DOCTEST_CHECK(INITSHIP::Get_Ship_Structure(ships[0], false) == event_hits[i]);
    }

    ships[0].d.previous_owner = game::owner_slot{NONPLAYER_SHIP_TYPE_DRAGON};
    SHIP_CONFIG::monster.hit_points.event_dragon = 0;
    DOCTEST_CHECK(INITSHIP::Get_Ship_Structure(ships[0], false) == 0);
    SHIP_CONFIG::monster.hit_points.event_dragon = 32767;
    DOCTEST_CHECK(INITSHIP::Get_Ship_Structure(ships[0], false) == 32767);
    SHIP_CONFIG::monster.hit_points.event_dragon = -1;
    DOCTEST_CHECK(INITSHIP::Get_Ship_Structure(ships[0], false) == 2501);
    ships[0].d.ftl_type = DRIVE_NO_DRIVE;
    SHIP_CONFIG::monster.hit_points.system_dragon = 0;
    DOCTEST_CHECK(INITSHIP::Get_Ship_Structure(ships[0], false) == 0);
    SHIP_CONFIG::monster.hit_points.system_dragon = 32767;
    DOCTEST_CHECK(INITSHIP::Get_Ship_Structure(ships[0], false) == 32767);
    SHIP_CONFIG::monster.hit_points.system_dragon = -1;
    DOCTEST_CHECK(INITSHIP::Get_Ship_Structure(ships[0], false) == 501);

    SHIP_CONFIG::monster.hit_points = original;
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "defensive Antaran loaders preserve configured weapons and specials") {
    Reset_Initship_(game_owner.Combat(), world);
    world.rules.game_difficulty = GAME_DIFFICULTY_AVERAGE;

    INITSHIP::Load_Antaran_Combat_Ship(game_owner.Combat(), world, game_owner.Combat().combat_data[0], SHIP_SIZE_SMALL, MOX::in_nebula_flag != 0);
    DOCTEST_CHECK((combat_data[0].weapons[1].weapon_id == 24));
    DOCTEST_CHECK(combat_data[0].weapons[1].count == 1);
    DOCTEST_CHECK(combat_data[0].weapons[0].ammo == -1);

    INITSHIP::Load_Antaran_Combat_Ship(game_owner.Combat(), world, game_owner.Combat().combat_data[0], SHIP_SIZE_LARGE, MOX::in_nebula_flag != 0);
    DOCTEST_CHECK(combat_data[0].weapons[4].weapon_id == 31);
    DOCTEST_CHECK(combat_data[0].weapons[4].count == 3);

    INITSHIP::Load_Antaran_Combat_Ship(game_owner.Combat(), world, game_owner.Combat().combat_data[0], SHIP_SIZE_TITAN, MOX::in_nebula_flag != 0);
    DOCTEST_CHECK((combat_data[0].weapons[7].weapon_id == 31));
    DOCTEST_CHECK(combat_data[0].weapons[7].count == 6);

    s_ship_design& titan = SHIP_CONFIG::antaran_defensive_templates
        [GAME_DIFFICULTY_AVERAGE][SHIP_SIZE_TITAN];
    const int8_t original_special = titan.special_device_flags[1];
    const int8_t original_shield = titan.shield_type;
    titan.special_device_flags[1] = 0x04;
    titan.shield_type = SHIELD_CLASS_I_SHIELD;

    INITSHIP::Load_Antaran_Combat_Ship(game_owner.Combat(), world, game_owner.Combat().combat_data[0], SHIP_SIZE_TITAN, MOX::in_nebula_flag != 0);
    DOCTEST_CHECK(combat_data[0].special_device_flags[1] == 0x04);
    DOCTEST_CHECK((combat_data[0].shield_arc_max == 37));
    for (int i = 0; i < 4; ++i) {
        DOCTEST_CHECK((combat_data[0].shield_arc_current[i] == 37));
    }

    titan.special_device_flags[1] = original_special;
    titan.shield_type = original_shield;
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "Antaran loaders preserve configured picture indexes") {
    Reset_Initship_(game_owner.Combat(), world);
    s_ship_design& offensive_interdictor =
        SHIP_CONFIG::antaran_offensive_templates[GAME_DIFFICULTY_AVERAGE]
                                                [SHIP_SIZE_HUGE];
    s_ship_design& offensive_harbinger =
        SHIP_CONFIG::antaran_offensive_templates[GAME_DIFFICULTY_IMPOSSIBLE]
                                                [SHIP_SIZE_TITAN];
    s_ship_design& defensive_harbinger =
        SHIP_CONFIG::antaran_defensive_templates[GAME_DIFFICULTY_AVERAGE]
                                                [SHIP_SIZE_TITAN];
    const int8_t original_interdictor_picture = offensive_interdictor.picture_num;
    const int8_t original_offensive_harbinger_picture =
        offensive_harbinger.picture_num;
    const int8_t original_defensive_harbinger_picture =
        defensive_harbinger.picture_num;
    offensive_interdictor.picture_num = 0;
    offensive_harbinger.picture_num = 44;
    defensive_harbinger.picture_num = 44;

    world.rules.game_difficulty = GAME_DIFFICULTY_AVERAGE;
    s_ship_design design = {};
    INITSHIP::Load_Antaran_Ship_Design(world, &design, SHIP_SIZE_HUGE);
    DOCTEST_CHECK(design.picture_num == 0);
    INITSHIP::Load_Antaran_Combat_Ship(game_owner.Combat(), world, game_owner.Combat().combat_data[0], SHIP_SIZE_TITAN, MOX::in_nebula_flag != 0);
    DOCTEST_CHECK(combat_data[0].picture_num == 44);

    world.rules.game_difficulty = GAME_DIFFICULTY_IMPOSSIBLE;
    INITSHIP::Load_Antaran_Ship_Design(world, &design, SHIP_SIZE_TITAN);
    DOCTEST_CHECK(design.picture_num == 44);

    offensive_interdictor.picture_num = original_interdictor_picture;
    offensive_harbinger.picture_num = original_offensive_harbinger_picture;
    defensive_harbinger.picture_num = original_defensive_harbinger_picture;
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "default Interdictor loader preserves six weapons and difficulty special") {
    Reset_Initship_(game_owner.Combat(), world);
    for (int difficulty = GAME_DIFFICULTY_TUTOR;
         difficulty <= GAME_DIFFICULTY_IMPOSSIBLE;
         ++difficulty) {
        world.rules.game_difficulty = difficulty;
        s_ship_design design = {};
        INITSHIP::Load_Antaran_Ship_Design(world, &design, SHIP_SIZE_HUGE);

        DOCTEST_CHECK(design.ship_weapon[0].type == WEAPON_PARTICLE_BEAM);
        DOCTEST_CHECK(design.ship_weapon[0].count == 10);
        DOCTEST_CHECK(design.ship_weapon[5].type == WEAPON_DEATH_RAY);
        DOCTEST_CHECK(design.ship_weapon[5].count == 4);
        DOCTEST_CHECK(design.ship_weapon[6].type == 0);
        DOCTEST_CHECK(design.ship_weapon[6].count == 0);
        DOCTEST_CHECK(design.ship_weapon[7].type == 0);
        DOCTEST_CHECK(design.ship_weapon[7].count == 0);
        DOCTEST_CHECK(struct_::Test_Bit_Field(
            design.special_device_flags, SPECIAL_DAMPER_FIELD));
        if (difficulty == GAME_DIFFICULTY_TUTOR) {
            DOCTEST_CHECK_FALSE(struct_::Test_Bit_Field(
                design.special_device_flags, SPECIAL_ECM_JAMMER));
        } else if (difficulty == GAME_DIFFICULTY_EASY) {
            DOCTEST_CHECK(struct_::Test_Bit_Field(
                design.special_device_flags, SPECIAL_ECM_JAMMER));
        } else if (difficulty == GAME_DIFFICULTY_AVERAGE) {
            DOCTEST_CHECK(struct_::Test_Bit_Field(
                design.special_device_flags, SPECIAL_MULTI_WAVE_ECM_JAMMER));
        } else {
            DOCTEST_CHECK(struct_::Test_Bit_Field(
                design.special_device_flags, SPECIAL_WIDE_AREA_JAMMER));
        }
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "default defensive Harbinger loader preserves all tactical slots") {
    Reset_Initship_(game_owner.Combat(), world);
    for (int difficulty = GAME_DIFFICULTY_TUTOR;
         difficulty <= GAME_DIFFICULTY_IMPOSSIBLE;
         ++difficulty) {
        world.rules.game_difficulty = difficulty;
        INITSHIP::Load_Antaran_Combat_Ship(game_owner.Combat(), world, game_owner.Combat().combat_data[0], SHIP_SIZE_TITAN, MOX::in_nebula_flag != 0);

        DOCTEST_CHECK(combat_data[0].weapons[0].weapon_id == WEAPON_PARTICLE_BEAM);
        DOCTEST_CHECK(combat_data[0].weapons[0].ammo == -1);
        DOCTEST_CHECK(combat_data[0].weapons[2].weapon_id == WEAPON_NEUTRONIUM_BOMB);
        DOCTEST_CHECK(combat_data[0].weapons[2].ammo == 10);
        DOCTEST_CHECK(combat_data[0].weapons[6].weapon_id ==
            WEAPON_BLACK_HOLE_GENERATOR);
        DOCTEST_CHECK(combat_data[0].weapons[6].count == 1);
        DOCTEST_CHECK((combat_data[0].weapons[7].weapon_id == WEAPON_INTERCEPTOR));
        DOCTEST_CHECK(combat_data[0].weapons[7].count == 6);
        DOCTEST_CHECK((combat_data[0].weapons[7].ammo == 1));
        if (difficulty == GAME_DIFFICULTY_TUTOR) {
            DOCTEST_CHECK(struct_::Test_Bit_Field(
                combat_data[0].special_device_flags, SPECIAL_ECM_JAMMER));
        } else if (difficulty == GAME_DIFFICULTY_EASY) {
            DOCTEST_CHECK(struct_::Test_Bit_Field(
                combat_data[0].special_device_flags,
                SPECIAL_MULTI_WAVE_ECM_JAMMER));
        } else {
            DOCTEST_CHECK(struct_::Test_Bit_Field(
                combat_data[0].special_device_flags, SPECIAL_WIDE_AREA_JAMMER));
        }
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "offensive Antaran Harbinger preserves authoritative final slots") {
    Reset_Initship_(game_owner.Combat(), world);
    world.rules.game_difficulty = GAME_DIFFICULTY_IMPOSSIBLE;

    s_ship_design design = {};
    INITSHIP::Load_Antaran_Ship_Design(world, &design, SHIP_SIZE_TITAN);

    DOCTEST_CHECK(design.ship_weapon[6].type == WEAPON_BLACK_HOLE_GENERATOR);
    DOCTEST_CHECK(design.ship_weapon[6].count == 2);
    DOCTEST_CHECK(design.ship_weapon[6].current_count == 2);
    DOCTEST_CHECK(design.ship_weapon[6].firing_arc == WEAPON_FIRING_ARC_360);
    DOCTEST_CHECK(design.ship_weapon[7].type == WEAPON_INTERCEPTOR);
    DOCTEST_CHECK(design.ship_weapon[7].count == 12);
    DOCTEST_CHECK(design.ship_weapon[7].current_count == 12);
    DOCTEST_CHECK(design.ship_weapon[7].firing_arc == WEAPON_FIRING_ARC_360);
    DOCTEST_CHECK(struct_::Test_Bit_Field(
        design.special_device_flags, SPECIAL_WIDE_AREA_JAMMER));
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "Trans-Dimensional FTL speed uses the configured bonus") {
    Reset_Initship_(game_owner.Combat(), world);
    players[kPlayer].traits[TRAIT_TRANS_DIMENSIONAL] = 1;

    DOCTEST_CHECK(INITSHIP::Calc_Player_FTL_Speed(world, players[kPlayer].id) == 4);
    DOCTEST_CHECK(INITSHIP::Get_FTL_Speed(world, kPlayerOwner, kDrive) == 4);

    INITSHIP::td_ftl_bonus = 5;

    DOCTEST_CHECK(INITSHIP::Calc_Player_FTL_Speed(world, players[kPlayer].id) == 7);
    DOCTEST_CHECK(INITSHIP::Calc_Player_FTL_Speed(world, game::NO_PLAYER) == 1);
    DOCTEST_CHECK(INITSHIP::Get_FTL_Speed(world, kPlayerOwner, kDrive) == 7);

    players[kPlayer].traits[TRAIT_TRANS_DIMENSIONAL] = 0;
    DOCTEST_CHECK(INITSHIP::Get_FTL_Speed(world, kPlayerOwner, kDrive) == 2);
    DOCTEST_CHECK(INITSHIP::Get_FTL_Speed(world, game::owner_slot{MAX_PLAYERS}, kDrive) == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "planetary defenses select torpedoes only when enabled") {
    Reset_Initship_(game_owner.Combat(), world);

    DOCTEST_CHECK(INITSHIP::Best_Missile_Weapon_NT(world, kPlayerOwner) ==
        kMissileWeapon);

    INITSHIP::satellite_uses_torpedoes = 1;

    DOCTEST_CHECK(INITSHIP::Best_Missile_Weapon_NT(world, kPlayerOwner) ==
        kTorpedoWeapon);
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "strategic designs rank weapons by strategic damage") {
    Reset_Initship_(game_owner.Combat(), world);

    TECHDATA::weapons[kTacticalBeamWeapon].tech_app_id =
        TECH_APP_LASER_CANNON;
    TECHDATA::weapons[kTacticalBeamWeapon].type = WEAPON_TYPE_BEAM;
    TECHDATA::weapons[kTacticalBeamWeapon].max_damage = 30;
    TECHDATA::weapons[kTacticalBeamWeapon].strat_max_damage = 4;
    TECHDATA::weapons[kStrategicBeamWeapon].tech_app_id =
        TECH_APP_PARTICLE_BEAM;
    TECHDATA::weapons[kStrategicBeamWeapon].type = WEAPON_TYPE_BEAM;
    TECHDATA::weapons[kStrategicBeamWeapon].max_damage = 10;
    TECHDATA::weapons[kStrategicBeamWeapon].strat_max_damage = 25;

    TECHDATA::weapons[kMissileWeapon].max_damage = 30;
    TECHDATA::weapons[kMissileWeapon].strat_max_damage = 5;
    TECHDATA::weapons[kStrategicMissileWeapon].tech_app_id =
        TECH_APP_PULSON_MISSILE;
    TECHDATA::weapons[kStrategicMissileWeapon].type = WEAPON_TYPE_MISSILE;
    TECHDATA::weapons[kStrategicMissileWeapon].max_damage = 10;
    TECHDATA::weapons[kStrategicMissileWeapon].strat_max_damage = 25;
    TECHDATA::weapons[kTorpedoWeapon].max_damage = 10;
    TECHDATA::weapons[kTorpedoWeapon].strat_max_damage = 30;

    TECHDATA::weapons[kTacticalBombWeapon].tech_app_id =
        TECH_APP_NUCLEAR_BOMB;
    TECHDATA::weapons[kTacticalBombWeapon].type = WEAPON_TYPE_BOMB;
    TECHDATA::weapons[kTacticalBombWeapon].max_damage = 30;
    TECHDATA::weapons[kTacticalBombWeapon].strat_max_damage = 3;
    TECHDATA::weapons[kStrategicBombWeapon].tech_app_id =
        TECH_APP_FUSION_BOMB;
    TECHDATA::weapons[kStrategicBombWeapon].type = WEAPON_TYPE_BOMB;
    TECHDATA::weapons[kStrategicBombWeapon].max_damage = 10;
    TECHDATA::weapons[kStrategicBombWeapon].strat_max_damage = 24;

    players[kPlayer].tech_applications[TECH_APP_LASER_CANNON] =
        TECH_RESEARCH_STATUS_RESEARCHED;
    players[kPlayer].tech_applications[TECH_APP_PARTICLE_BEAM] =
        TECH_RESEARCH_STATUS_RESEARCHED;
    players[kPlayer].tech_applications[TECH_APP_PULSON_MISSILE] =
        TECH_RESEARCH_STATUS_RESEARCHED;
    players[kPlayer].tech_applications[TECH_APP_NUCLEAR_BOMB] =
        TECH_RESEARCH_STATUS_RESEARCHED;
    players[kPlayer].tech_applications[TECH_APP_FUSION_BOMB] =
        TECH_RESEARCH_STATUS_RESEARCHED;

    DOCTEST_CHECK(INITSHIP::Best_Beam_Weapon(world, kPlayerOwner) ==
        kTacticalBeamWeapon);
    DOCTEST_CHECK(INITSHIP::Best_Missile_Weapon(world, kPlayerOwner) ==
        kMissileWeapon);
    DOCTEST_CHECK(INITSHIP::Best_Bomb_Weapon(world, world.rules.strategic_combat_flag, kPlayerOwner) ==
        kTacticalBombWeapon);

    world.rules.strategic_combat_flag = 1;

    DOCTEST_CHECK(INITSHIP::Best_Beam_Weapon(world, kPlayerOwner) ==
        kStrategicBeamWeapon);
    DOCTEST_CHECK(INITSHIP::Best_Missile_Weapon(world, kPlayerOwner) ==
        kTorpedoWeapon);
    DOCTEST_CHECK(INITSHIP::Best_Bomb_Weapon(world, world.rules.strategic_combat_flag, kPlayerOwner) ==
        kStrategicBombWeapon);
    DOCTEST_CHECK(INITSHIP::Best_Missile_Weapon_NT(world, kPlayerOwner) ==
        kStrategicMissileWeapon);

    INITSHIP::satellite_uses_torpedoes = 1;
    DOCTEST_CHECK(INITSHIP::Best_Missile_Weapon_NT(world, kPlayerOwner) ==
        kTorpedoWeapon);
}

DOCTEST_TEST_CASE("strategic special selectors rank the complete unsigned word domain") {
    auto combat_storage = std::make_unique<game::s_combat_context>();
    auto& combat = *combat_storage;
    struct s_selector_case {
        int16_t (*selector)(const game::s_game_state&, game::owner_slot);
        int8_t category;
    };
    const s_selector_case cases[] = {
        {INITSHIP::Best_Beam_To_Hit_Special, SPECIAL_CATEGORY_BEAM_ACCURACY},
        {INITSHIP::Best_Beam_Damage_Special, SPECIAL_CATEGORY_BEAM_DAMAGE},
        {INITSHIP::Best_Beam_Defense_Special, SPECIAL_CATEGORY_BEAM_DEFENSE},
        {INITSHIP::Best_Missile_Defense_Special, SPECIAL_CATEGORY_MISSILE_DEFENSE},
        {INITSHIP::Best_Missile_Damage_Special, SPECIAL_CATEGORY_MISSILE_DAMAGE},
    };

    for (const s_selector_case& test_case : cases) {
        game::s_game_state world;
        Reset_Initship_(combat, world);
        s_tech_specials_data& first =
            TECHDATA::specials[SPECIAL_ACHILLES_TARGETING_UNIT];
        s_tech_specials_data& second =
            TECHDATA::specials[SPECIAL_BATTLE_SCANNER];
        first.tech_app_id = TECH_APP_ACHILLES_TARGETING_UNIT;
        second.tech_app_id = TECH_APP_BATTLE_SCANNER;
        first.category = test_case.category;
        second.category = test_case.category;
        world.players[kPlayer].tech_applications[first.tech_app_id] =
            TECH_RESEARCH_STATUS_RESEARCHED;
        world.players[kPlayer].tech_applications[second.tech_app_id] =
            TECH_RESEARCH_STATUS_RESEARCHED;

        first.strategic = 0x7FFF;
        second.strategic = 0x8000;
        DOCTEST_CHECK(test_case.selector(world, kPlayerOwner) == SPECIAL_BATTLE_SCANNER);

        first.strategic = 0xFFFF;
        DOCTEST_CHECK(test_case.selector(world, kPlayerOwner) ==
            SPECIAL_ACHILLES_TARGETING_UNIT);

        second.strategic = 0xFFFF;
        DOCTEST_CHECK(test_case.selector(world, kPlayerOwner) ==
            SPECIAL_ACHILLES_TARGETING_UNIT);
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "Doom Star loader follows the requested combat mode") {
    Reset_Initship_(game_owner.Combat(), world);
    TECHDATA::hull_data[HULL_DOOM_STAR].name = doom_star_name;
    TECHDATA::hull_data[HULL_DOOM_STAR].cost = 200;
    TECHDATA::hull_data[HULL_DOOM_STAR].strat_beam = 7;
    TECHDATA::weapons[kStrategicBeamWeapon].tech_app_id =
        TECH_APP_PARTICLE_BEAM;
    TECHDATA::weapons[kStrategicBeamWeapon].type = WEAPON_TYPE_BEAM;
    TECHDATA::weapons[kStrategicBeamWeapon].strat_max_damage = 25;
    players[kPlayer].tech_applications[TECH_APP_PARTICLE_BEAM] =
        TECH_RESEARCH_STATUS_RESEARCHED;

    s_ship_design tactical = {};
    const auto load_design = [&](s_ship_design& output, bool strategic) {
        INITSHIP::Load_Doom_Star_Ship_Design(game_owner, kPlayerId, &output, strategic,
            world.rules.game_difficulty, world.stardate, MOX::cur_combat_x);
    };
    load_design(tactical, false);
    DOCTEST_CHECK(tactical.size == HULL_DOOM_STAR);
    DOCTEST_CHECK((tactical.cost == 100 + HULL_DOOM_STAR));
    DOCTEST_CHECK(tactical.picture_num == 0);

    s_ship_design strategic = {};
    strategic.size = SHIP_SIZE_SMALL;
    load_design(strategic, true);
    DOCTEST_CHECK(strategic.ship_type == SHIP_TYPE_COMBAT);
    DOCTEST_CHECK(strategic.size == HULL_DOOM_STAR);
    DOCTEST_CHECK((strategic.cost == 300));
    DOCTEST_CHECK(strategic.picture_num == 0x2B);
    DOCTEST_CHECK(strategic.ship_weapon[0].type == kStrategicBeamWeapon);
    DOCTEST_CHECK(strategic.ship_weapon[0].count == 7);

    auto detached = std::make_unique<game::s_game>();
    detached->world = world;
    detached->world.stardate = 35220;
    s_ship_design first{}, second{};
    const auto original_combat_x = MOX::cur_combat_x;
    world.stardate = 35005;
    MOX::cur_combat_x = 19;
    INITSHIP::Load_Doom_Star_Ship_Design(*detached, kPlayerId, &first, false, GAME_DIFFICULTY_HARD, 35123, -1000);
    world.stardate = 35090;
    MOX::cur_combat_x = 42;
    INITSHIP::Load_Doom_Star_Ship_Design(*detached, kPlayerId, &second, false, GAME_DIFFICULTY_HARD, 35123, -1000);
    MOX::cur_combat_x = original_combat_x;
    DOCTEST_CHECK(tactical_design_world_date == 35220);
    DOCTEST_CHECK(tactical_design_difficulty == GAME_DIFFICULTY_HARD);
    DOCTEST_CHECK(tactical_design_combat_x == -1000);
    DOCTEST_CHECK(first.date_of_design == 35123);
    DOCTEST_CHECK(first == second);
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "heavy defense beams require Heavy Mount capability") {
    Reset_Initship_(game_owner.Combat(), world);

    TECHDATA::weapons[kTacticalBeamWeapon].tech_app_id =
        TECH_APP_LASER_CANNON;
    TECHDATA::weapons[kTacticalBeamWeapon].type = WEAPON_TYPE_BEAM;
    TECHDATA::weapons[kTacticalBeamWeapon].max_damage = 30;

    TECHDATA::weapons[kStrategicBeamWeapon].tech_app_id =
        TECH_APP_PARTICLE_BEAM;
    TECHDATA::weapons[kStrategicBeamWeapon].type = WEAPON_TYPE_BEAM;
    TECHDATA::weapons[kStrategicBeamWeapon].max_damage = 20;
    TECHDATA::weapons[kStrategicBeamWeapon].available_mods =
        WEAPON_MOD_FLAG_HEAVY_MOUNT;

    players[kPlayer].tech_applications[TECH_APP_LASER_CANNON] =
        TECH_RESEARCH_STATUS_RESEARCHED;
    players[kPlayer].tech_applications[TECH_APP_PARTICLE_BEAM] =
        TECH_RESEARCH_STATUS_RESEARCHED;

    DOCTEST_CHECK(INITSHIP::Best_Beam_Weapon(world, kPlayerOwner) ==
        kTacticalBeamWeapon);
    DOCTEST_CHECK(INITSHIP::Best_Beam_Weapon(world,
                      kPlayerOwner, WEAPON_MOD_FLAG_HEAVY_MOUNT) ==
        kStrategicBeamWeapon);
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "Megafluxers strategic beam bonus is configurable and rounds down") {
    Reset_Initship_(game_owner.Combat(), world);
    TECHDATA::hull_data[SHIP_SIZE_SMALL].strat_beam = 3;

    DOCTEST_CHECK(
        INITSHIP::Strat_Beam_Weapon_Count(world, kPlayerOwner, SHIP_SIZE_SMALL) == 3);

    players[kPlayer].tech_applications[TECH_APP_MEGAFLUXERS] =
        TECH_RESEARCH_STATUS_RESEARCHED;
    DOCTEST_CHECK(
        INITSHIP::Strat_Beam_Weapon_Count(world, kPlayerOwner, SHIP_SIZE_SMALL) == 4);

    DESIGN::megafluxers_strategic_bonus = 25;
    DOCTEST_CHECK(
        INITSHIP::Strat_Beam_Weapon_Count(world, kPlayerOwner, SHIP_SIZE_SMALL) == 3);

    DESIGN::megafluxers_strategic_bonus = 100;
    DOCTEST_CHECK(
        INITSHIP::Strat_Beam_Weapon_Count(world, kPlayerOwner, SHIP_SIZE_SMALL) == 6);
    DOCTEST_CHECK(
        INITSHIP::Strat_Beam_Weapon_Count(world, game::owner_slot{MAX_PLAYERS}, SHIP_SIZE_SMALL) == 3);
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "fighter point defense skips shield-only beams") {
    Reset_Initship_(game_owner.Combat(), world);

    TECHDATA::weapon_modifications[WEAPON_MOD_POINT_DEFENSE].level = 0;

    TECHDATA::weapons[kMissileWeapon].type = WEAPON_TYPE_BEAM;
    TECHDATA::weapons[kMissileWeapon].available_mods =
        WEAPON_MOD_FLAG_POINT_DEFENSE;
    TECHDATA::weapons[kMissileWeapon].max_damage = 10;

    TECHDATA::weapons[kTorpedoWeapon].type = WEAPON_TYPE_BEAM;
    TECHDATA::weapons[kTorpedoWeapon].available_mods =
        WEAPON_MOD_FLAG_POINT_DEFENSE;
    TECHDATA::weapons[kTorpedoWeapon].natural_mods =
        WEAPON_NATURAL_FLAG_ANTI_SHIELD;
    TECHDATA::weapons[kTorpedoWeapon].max_damage = 20;

    DOCTEST_CHECK(
        INITSHIP::Best_Point_Defense_Weapon(world, game::owner_slot{static_cast<int>(kPlayer)}) == kMissileWeapon);
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "strategic structure preserves the maximum supported hull hit count") {
    Reset_Initship_(game_owner.Combat(), world);
    ships[0].d.size = SHIP_SIZE_SMALL;
    TECHDATA::hull_data[SHIP_SIZE_SMALL].strat_hits = 32767;

    DOCTEST_CHECK(INITSHIP::Get_Ship_Structure(ships[0], true) == 32767);
}

DOCTEST_TEST_CASE("detached combat stats use the supplied owner, officer, and mode") {
    auto combat_storage = std::make_unique<game::s_combat_context>();
    auto& combat = *combat_storage;
    game::s_game_state state;
    Reset_Initship_(combat, state);
    auto& owners = state.players;
    s_settings settings{};
    state.player_count = 2;
    auto& world = state;
    auto& officer = state.leaders.at(0);
    officer.employer = game::id_player{0};
    officer.type = LEADER_TYPE_SHIP;
    officer.status = 1;
    officer.level = 2;
    officer.special_skills = LEADER_SHIP_SKILL_HELMSMAN2 | LEADER_SHIP_SKILL_WEAPONRY;
    owners[0].traits[TRAIT_WARLORD] = 1;
    owners[0].traits[TRAIT_SHIP_DEFENSE] = 12;
    owners[0].traits[TRAIT_SHIP_ATTACK] = 3;
    s_ship_data ship{};
    ship.owner = game::owner_slot{0};
    ship.officer_id = game::id_leader{0};
    ship.id = game::id_ship{90000};
    officer.ship_location = ship.id;
    ship.d.combat_speed = 4;
    ship.d.size = SHIP_SIZE_SMALL;
    ship.d.ship_type = SHIP_TYPE_COMBAT;
    ship.d.armor_type = ARMOR_TITANIUM_ARMOR;
    TECHDATA::armor[ARMOR_TITANIUM_ARMOR].ships_bonus = 25;
    TECHDATA::hull_data[SHIP_SIZE_SMALL].armor_hp = 10;
    TECHDATA::hull_data[SHIP_SIZE_SMALL].structure_hp = 20;
    TECHDATA::hull_data[SHIP_SIZE_SMALL].strat_hits = 90;
    struct_::Set_Bit_Field(ship.d.special_device_flags, SPECIAL_HEAVY_ARMOR);
    struct_::Set_Bit_Field(ship.d.special_device_flags, SPECIAL_REINFORCED_HULL);
    MOX::settings.strategic_combat_flag = 1;

    int16_t defense, missile_defense, attack;
    INITSHIP::Get_Ship_Combat_Bonuses(world, settings.strategic_combat_flag, ship, &defense, &missile_defense, &attack);
    DOCTEST_CHECK(defense == 62);
    DOCTEST_CHECK(missile_defense == 27);
    DOCTEST_CHECK(attack == 23);
    DOCTEST_CHECK(INITSHIP::Get_Ship_Armor_Hits(ship) == 36);
    DOCTEST_CHECK(INITSHIP::Get_Ship_Structure(ship, false) == 75);
    DOCTEST_CHECK(INITSHIP::Get_Ship_Structure(ship, true) == 90);
}

DOCTEST_TEST_CASE("strategic loadout updates a supplied ship with its supplied owner's technology") {
    auto combat_storage = std::make_unique<game::s_combat_context>();
    auto& combat = *combat_storage;
    game::s_game_state state;
    Reset_Initship_(combat, state);
    auto& owner = state.players[0];
    s_settings settings{};
    settings.strategic_combat_flag = 1;
    state.player_count = 1;
    auto& world = state;
    s_ship_data ship{};
    ship.d.size = SHIP_SIZE_SMALL;
    ship.d.previous_owner = game::owner_slot{NONPLAYER_SHIP_TYPE_GUARDIAN};
    TECHDATA::drives[kStrategicDrive].tech_app_id = TECH_APP_NUCLEAR_DRIVE;
    TECHDATA::drives[kStrategicDrive].warp_speed = 5;
    owner.tech_applications[TECH_APP_NUCLEAR_DRIVE] = TECH_RESEARCH_STATUS_RESEARCHED;
    owner.tech_applications[TECH_APP_MEGAFLUXERS] = TECH_RESEARCH_STATUS_RESEARCHED;
    owner.tech_applications[TECH_APP_HARD_SHIELDS] = TECH_RESEARCH_STATUS_RESEARCHED;
    owner.traits[TRAIT_TRANS_DIMENSIONAL] = 1;
    TECHDATA::hull_data[SHIP_SIZE_SMALL].strat_beam = 3;
    TECHDATA::weapons[kStrategicBeamWeapon].type = WEAPON_TYPE_BEAM;
    TECHDATA::weapons[kStrategicBeamWeapon].tech_app_id = TECH_APP_HARD_SHIELDS;
    TECHDATA::weapons[kStrategicBeamWeapon].strat_max_damage = 10;

    INITSHIP::Update_Strategic_Ship(world, settings.strategic_combat_flag, ship);

    DOCTEST_CHECK((ship.d.ftl_type == kStrategicDrive));
    DOCTEST_CHECK((ship.d.speed == 7));
    DOCTEST_CHECK((ship.d.ship_weapon[0].type == kStrategicBeamWeapon));
    DOCTEST_CHECK((ship.d.ship_weapon[0].count == 4));
    DOCTEST_CHECK(struct_::Read_Bit_Field(ship.d.special_device_flags, SPECIAL_HARD_SHIELDS));
    DOCTEST_CHECK(ship.d.previous_owner == game::owner_slot{NONPLAYER_SHIP_TYPE_GUARDIAN});
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "strategic ship bonuses use hull defense and suppress lander defense") {
    Reset_Initship_(game_owner.Combat(), world);
    s_ship_data& ship = ships[0];
    ship.owner = game::owner_slot{static_cast<int>(kPlayer)};
    ship.d.ship_type = SHIP_TYPE_COMBAT;
    ship.d.size = SHIP_SIZE_SMALL;
    ship.d.combat_speed = 4;
    ship.d.computer_type = COMPUTER_ELECTRONIC_COMPUTER;
    ship.crew_quality = CREW_QUALITY_GREEN;
    ship.officer_id = game::NO_LEADER;

    TECHDATA::drives[kStrategicDrive].tech_app_id =
        TECH_APP_NUCLEAR_DRIVE;
    TECHDATA::computers[COMPUTER_ELECTRONIC_COMPUTER].bonus = 10;
    TECHDATA::hull_data[SHIP_SIZE_SMALL].strat_def_bonus = 50;
    players[kPlayer].traits[TRAIT_TRANS_DIMENSIONAL] = 1;

    int16_t defense;
    int16_t missile_defense;
    int16_t attack;

    MOX::settings.strategic_combat_flag = 1;
    INITSHIP::Get_Ship_Combat_Bonuses(
        world, MOX::settings.strategic_combat_flag, ship, &defense, &missile_defense, &attack);
    DOCTEST_CHECK(defense == 100);
    DOCTEST_CHECK(missile_defense == 0);
    DOCTEST_CHECK(attack == 10);

    MOX::settings.strategic_combat_flag = 0;
    INITSHIP::Get_Ship_Combat_Bonuses(
        world, MOX::settings.strategic_combat_flag, ship, &defense, &missile_defense, &attack);
    DOCTEST_CHECK(defense == 40);

    MOX::settings.strategic_combat_flag = 1;
    ship.d.ship_type = SHIP_TYPE_COLONY;
    INITSHIP::Get_Ship_Combat_Bonuses(
        world, MOX::settings.strategic_combat_flag, ship, &defense, &missile_defense, &attack);
    DOCTEST_CHECK(defense == 0);
    DOCTEST_CHECK(missile_defense == 0);
    DOCTEST_CHECK(attack == 10);
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "racial ship defense contributes fully to missile defense") {
    Reset_Initship_(game_owner.Combat(), world);
    s_ship_data& ship = ships[0];
    ship.owner = game::owner_slot{static_cast<int>(kPlayer)};
    ship.d.ship_type = SHIP_TYPE_COMBAT;
    ship.d.size = SHIP_SIZE_SMALL;
    ship.crew_quality = CREW_QUALITY_GREEN;
    ship.officer_id = game::NO_LEADER;
    players[kPlayer].traits[TRAIT_SHIP_DEFENSE] = 20;

    int16_t defense;
    int16_t missile_defense;
    int16_t attack;
    INITSHIP::Get_Ship_Combat_Bonuses(
        world, MOX::settings.strategic_combat_flag, ship, &defense, &missile_defense, &attack);

    DOCTEST_CHECK(defense == 20);
    DOCTEST_CHECK(missile_defense == 20);
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "Battle Scanner design offense uses the configured bonus") {
    Reset_Initship_(game_owner.Combat(), world);
    s_ship_design design = {};
    design.computer_type = COMPUTER_ELECTRONIC_COMPUTER;
    TECHDATA::computers[design.computer_type].bonus = 10;
    struct_::Set_Bit_Field(
        design.special_device_flags, SPECIAL_BATTLE_SCANNER);

    int16_t attack;
    int16_t defense;
    int16_t missile_defense;
    INITSHIP::Get_Design_Combat_Bonuses(
        design, &attack, &defense, &missile_defense);
    DOCTEST_CHECK(attack == 60);

    CMBTFIR2::combat_bonus.battle_scanner_beam_offense = 37;
    INITSHIP::Get_Design_Combat_Bonuses(
        design, &attack, &defense, &missile_defense);
    DOCTEST_CHECK(attack == 47);

    CMBTFIR2::combat_bonus.battle_scanner_beam_offense = 50;
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "transport extended range follows its setting") {
    Reset_Initship_(game_owner.Combat(), world);

    s_ship_design design = {};
    INITSHIP::Load_Transport_Ship_Design(world, kPlayerId, &design);
    DOCTEST_CHECK_FALSE(struct_::Test_Bit_Field(
        design.special_device_flags, SPECIAL_EXTENDED_FUEL_TANKS));

    INITSHIP::transport_ship_extended_range = 1;
    INITSHIP::Load_Transport_Ship_Design(world, kPlayerId, &design);
    DOCTEST_CHECK(struct_::Test_Bit_Field(
        design.special_device_flags, SPECIAL_EXTENDED_FUEL_TANKS));
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "configured landing-ship size applies to every lander design") {
    Reset_Initship_(game_owner.Combat(), world);
    INITSHIP::landers_size_class = SHIP_SIZE_MEDIUM;

    s_ship_design colony = {};
    s_ship_design outpost = {};
    s_ship_design transport = {};
    INITSHIP::Load_Colony_Ship_Design(world, kPlayerId, &colony);
    INITSHIP::Load_Outpost_Ship_Design(world, kPlayerId, &outpost);
    INITSHIP::Load_Transport_Ship_Design(world, kPlayerId, &transport);

    DOCTEST_CHECK(colony.size == SHIP_SIZE_MEDIUM);
    DOCTEST_CHECK(outpost.size == SHIP_SIZE_MEDIUM);
    DOCTEST_CHECK(transport.size == SHIP_SIZE_MEDIUM);
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "landing ships preserve unsigned drive minimum-speed bytes") {
    Reset_Initship_(game_owner.Combat(), world);
    TECHDATA::drives[kDrive].combat_speed_min[SHIP_SIZE_SMALL] = 255;

    s_ship_design colony = {};
    INITSHIP::Load_Colony_Ship_Design(world, kPlayerId, &colony);

    DOCTEST_CHECK((uint8_t)colony.combat_speed == 255);
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "lander stealth remains disabled by default") {
    Reset_Initship_(game_owner.Combat(), world);
    players[kPlayer].tech_applications[TECH_APP_PHASING_CLOAK] =
        TECH_RESEARCH_STATUS_RESEARCHED;

    s_ship_design colony = {};
    s_ship_design outpost = {};
    s_ship_design transport = {};
    INITSHIP::Load_Colony_Ship_Design(world, kPlayerId, &colony);
    INITSHIP::Load_Outpost_Ship_Design(world, kPlayerId, &outpost);
    INITSHIP::Load_Transport_Ship_Design(world, kPlayerId, &transport);

    DOCTEST_CHECK(struct_::Test_Bit_Field(
        colony.special_device_flags, SPECIAL_EXTENDED_FUEL_TANKS));
    DOCTEST_CHECK(struct_::Test_Bit_Field(
        outpost.special_device_flags, SPECIAL_EXTENDED_FUEL_TANKS));
    DOCTEST_CHECK_FALSE(struct_::Test_Bit_Field(
        colony.special_device_flags, SPECIAL_PHASING_CLOAK));
    DOCTEST_CHECK_FALSE(struct_::Test_Bit_Field(
        outpost.special_device_flags, SPECIAL_PHASING_CLOAK));
    DOCTEST_CHECK_FALSE(struct_::Test_Bit_Field(
        transport.special_device_flags, SPECIAL_PHASING_CLOAK));
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "enabled landers install the best researched stealth device") {
    Reset_Initship_(game_owner.Combat(), world);
    players[kPlayer].tech_applications[TECH_APP_PHASING_CLOAK] =
        TECH_RESEARCH_STATUS_RESEARCHED;
    INITSHIP::lander_ship_uses_stealth = {1, 1, 1};

    s_ship_design colony = {};
    s_ship_design outpost = {};
    s_ship_design transport = {};
    INITSHIP::Load_Colony_Ship_Design(world, kPlayerId, &colony);
    INITSHIP::Load_Outpost_Ship_Design(world, kPlayerId, &outpost);
    INITSHIP::Load_Transport_Ship_Design(world, kPlayerId, &transport);

    DOCTEST_CHECK(struct_::Test_Bit_Field(
        colony.special_device_flags, SPECIAL_PHASING_CLOAK));
    DOCTEST_CHECK(struct_::Test_Bit_Field(
        outpost.special_device_flags, SPECIAL_PHASING_CLOAK));
    DOCTEST_CHECK(struct_::Test_Bit_Field(
        transport.special_device_flags, SPECIAL_PHASING_CLOAK));
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "lander stealth selection works for nonzero players") {
    Reset_Initship_(game_owner.Combat(), world);
    constexpr int16_t player_idx = 1;
    players[player_idx].tech_applications[TECH_APP_CLOAKING_DEVICE] =
        TECH_RESEARCH_STATUS_RESEARCHED;
    players[player_idx].tech_applications[TECH_APP_PHASING_CLOAK] =
        TECH_RESEARCH_STATUS_RESEARCHED;
    INITSHIP::lander_ship_uses_stealth.colony_ship = 1;
    SHIPSTAK::stealth_bonus.cloaking_device = 600;

    s_ship_design design = {};
    INITSHIP::Load_Colony_Ship_Design(world, players[player_idx].id, &design);

    DOCTEST_CHECK(struct_::Test_Bit_Field(
        design.special_device_flags, SPECIAL_CLOAKING_DEVICE));
    DOCTEST_CHECK_FALSE(struct_::Test_Bit_Field(
        design.special_device_flags, SPECIAL_PHASING_CLOAK));

    SHIPSTAK::stealth_bonus.phasing_cloak = 600;
    INITSHIP::Load_Colony_Ship_Design(world, players[player_idx].id, &design);

    DOCTEST_CHECK_FALSE(struct_::Test_Bit_Field(
        design.special_device_flags, SPECIAL_CLOAKING_DEVICE));
    DOCTEST_CHECK(struct_::Test_Bit_Field(
        design.special_device_flags, SPECIAL_PHASING_CLOAK));
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "all lander designs install Phase Shifter only after their owner researches it") {
    Reset_Initship_(game_owner.Combat(), world);
    INITSHIP::lander_tech = {{TECH_APP_PHASE_SHIFTER},
        {TECH_APP_PHASE_SHIFTER}, {TECH_APP_PHASE_SHIFTER}};
    TECHDATA::drives[kDrive].combat_speed_min[SHIP_SIZE_SMALL] = 5;

    const std::array<void (*)(const game::s_game_state&, game::id_player, s_ship_design*), 3> load_designs{INITSHIP::Load_Colony_Ship_Design,
        INITSHIP::Load_Outpost_Ship_Design, INITSHIP::Load_Transport_Ship_Design};
    for (const auto load_design : load_designs) {
        players[kPlayer].tech_applications[TECH_APP_PHASE_SHIFTER] = 0;
        players[1].tech_applications[TECH_APP_PHASE_SHIFTER] = TECH_RESEARCH_STATUS_RESEARCHED;
        s_ship_design design = {};
        load_design(world, kPlayerId, &design);
        DOCTEST_CHECK_FALSE(struct_::Test_Bit_Field(design.special_device_flags, SPECIAL_PHASE_SHIFTER));

        players[kPlayer].tech_applications[TECH_APP_PHASE_SHIFTER] = TECH_RESEARCH_STATUS_RESEARCHED;
        load_design(world, kPlayerId, &design);
        DOCTEST_CHECK(struct_::Test_Bit_Field(design.special_device_flags, SPECIAL_PHASE_SHIFTER));
        DOCTEST_CHECK(design.combat_speed == 5);
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "lander tech lists override legacy stealth per ship type and do not stack stealth devices") {
    Reset_Initship_(game_owner.Combat(), world);
    INITSHIP::lander_ship_uses_stealth = {1, 1, 1};
    INITSHIP::lander_tech = {
        {TECH_APP_PHASE_SHIFTER, TECH_APP_STEALTH_FIELD, TECH_APP_CLOAKING_DEVICE},
        {INITSHIP::LANDER_TECH_LEGACY},
        {INITSHIP::LANDER_TECH_NONE},
    };
    for (const auto tech : {TECH_APP_PHASE_SHIFTER, TECH_APP_STEALTH_FIELD,
             TECH_APP_CLOAKING_DEVICE, TECH_APP_PHASING_CLOAK}) {
        players[kPlayer].tech_applications[tech] = TECH_RESEARCH_STATUS_RESEARCHED;
    }
    SHIPSTAK::stealth_bonus.cloaking_device = 600;
    SHIPSTAK::stealth_bonus.phasing_cloak = 700;

    s_ship_design design = {};
    INITSHIP::Load_Colony_Ship_Design(world, kPlayerId, &design);
    DOCTEST_CHECK(struct_::Test_Bit_Field(design.special_device_flags, SPECIAL_PHASE_SHIFTER));
    DOCTEST_CHECK(struct_::Test_Bit_Field(design.special_device_flags, SPECIAL_CLOAKING_DEVICE));
    DOCTEST_CHECK_FALSE(struct_::Test_Bit_Field(design.special_device_flags, SPECIAL_STEALTH_FIELD));
    DOCTEST_CHECK_FALSE(struct_::Test_Bit_Field(design.special_device_flags, SPECIAL_PHASING_CLOAK));

    INITSHIP::Load_Outpost_Ship_Design(world, kPlayerId, &design);
    DOCTEST_CHECK(struct_::Test_Bit_Field(design.special_device_flags, SPECIAL_PHASING_CLOAK));
    DOCTEST_CHECK_FALSE(struct_::Test_Bit_Field(design.special_device_flags, SPECIAL_PHASE_SHIFTER));

    INITSHIP::Load_Transport_Ship_Design(world, kPlayerId, &design);
    for (const auto special : {SPECIAL_PHASE_SHIFTER, SPECIAL_STEALTH_FIELD,
             SPECIAL_CLOAKING_DEVICE, SPECIAL_PHASING_CLOAK}) {
        DOCTEST_CHECK_FALSE(struct_::Test_Bit_Field(design.special_device_flags, special));
    }
}
