#include "pch.h"

#include "doctest/doctest.h"
#include "game/aidesign.h"
#include "game/desbox.h"
#include "game/ship_serialization.h"

#include <array>

namespace {
    constexpr int16_t kPlayer = 0;

    bool ship_name_requested;
    int16_t requested_race;
    int16_t requested_design;
    int16_t requested_variant;
    uint32_t ship_class_roll = 20;

    struct s_beam_choices {
        int16_t normal_mods;
        int16_t heavy_type;
        int16_t heavy_mods;
    };

    struct s_design_fixture {
        std::unique_ptr<game::s_game> storage = std::make_unique<game::s_game>();
        game::s_game& owner = *storage;
        game::s_game_state& world = owner.world;
        std::array<s_player, MAX_PLAYERS>& players = world.players;

        void Reset_Aidesign_();
        void Add_Beam_(int16_t weapon_id, int16_t tech_app_id, int16_t damage,
                       uint16_t available_mods, uint16_t natural_mods = 0);
        s_beam_choices Determine_Beams_();
    };

    void s_design_fixture::Reset_Aidesign_() {
        players = ::player_roster::Make_Roster();
        memset(TECHDATA::technology_applications, 0, sizeof(TECHDATA::technology_applications));
        memset(TECHDATA::technology_fields, 0, sizeof(TECHDATA::technology_fields));
        memset(TECHDATA::computers, 0, sizeof(TECHDATA::computers));
        memset(TECHDATA::drives, 0, sizeof(TECHDATA::drives));
        memset(TECHDATA::hull_data, 0, sizeof(TECHDATA::hull_data));
        memset(TECHDATA::specials, 0, sizeof(TECHDATA::specials));
        memset(TECHDATA::weapons, 0, sizeof(TECHDATA::weapons));
        memset(TECHDATA::weapon_modifications, 0, sizeof(TECHDATA::weapon_modifications));
        memset(&aidesign::rules.priorities, 0, sizeof(aidesign::rules.priorities));
        aidesign::rules.black_hole_generator_chance = 3;
        aidesign::rules.stellar_converter_chance = 3;

        ship_name_requested = false;
        requested_race = -1;
        requested_design = -1;
        requested_variant = -1;
        ship_class_roll = 20;
        MOX::settings = {};
        MOX::settings.game_difficulty = GAME_DIFFICULTY_AVERAGE;
        players[kPlayer].objectives = PLAYER_OBJECTIVE_HUMAN;
    }

    void s_design_fixture::Add_Beam_(int16_t weapon_id, int16_t tech_app_id, int16_t damage,
                   uint16_t available_mods, uint16_t natural_mods) {
        TECHDATA::weapons[weapon_id].tech_app_id = tech_app_id;
        TECHDATA::weapons[weapon_id].type = WEAPON_TYPE_BEAM;
        TECHDATA::weapons[weapon_id].max_damage = damage;
        TECHDATA::weapons[weapon_id].available_mods = available_mods;
        TECHDATA::weapons[weapon_id].natural_mods = natural_mods;
        players[kPlayer].tech_applications[tech_app_id] = TECH_RESEARCH_STATUS_RESEARCHED;
    }

    s_beam_choices s_design_fixture::Determine_Beams_() {
        int16_t types[3] = {};
        int16_t specials[3] = {};
        int16_t arcs[3] = {};

        aidesign::Determine_Beam_Weapon_Modifications(
            world, MOX::settings.game_difficulty,
            game::id_player{static_cast<uint32_t>(kPlayer)}, SHIP_SIZE_SMALL,
            &types[0], &specials[0], &arcs[0],
            &types[1], &specials[1], &arcs[1],
            &types[2], &specials[2], &arcs[2]);

        return {specials[1], types[2], specials[2]};
    }
}

namespace MOX {

    s_settings settings = {};
    s_current_design* design = nullptr;
    int16_t design_screen_replacement_slot = 0;
    int16_t cur_combat_x = 0;
}

namespace TECHDATA {
    s_tech_app_data technology_applications[TECH_APP_COUNT];
    s_tech_field_data technology_fields[TECH_FIELD_COUNT];
    s_tech_computer_data computers[COMPUTER_COUNT];
    s_tech_drive_data drives[DRIVE_COUNT];
    s_tech_hull_data hull_data[HULL_CLASS_COUNT];
    s_tech_shield_data shields[SHIELD_COUNT];
    s_tech_specials_data specials[SPECIAL_COUNT];
    s_tech_weapon_data weapons[WEAPON_COUNT];
    s_tech_weapon_mod_data weapon_modifications[WEAPON_MOD_COUNT];

    int32_t Extra_Structural_Damage(int32_t damage) {
        return damage / 2;
    }
}

namespace DESIGN {
    int16_t Miniaturization_Level(const s_player&, int16_t) { return 0; }
    int16_t Tech_Level(const game::s_game_state&, game::id_player, int16_t) { return 0; }
    int16_t __cdecl Shield_Space(int16_t, int16_t) { return 0; }
    int32_t Weapon_Space(const game::s_game_state&, game::owner_slot, int16_t, int16_t, int16_t, int16_t, int16_t) { return 10; }
    uint8_t missile_x3_shot = 0;

    void __cdecl Get_Ship_Design_Name(int16_t race_idx, int16_t design_idx,
                                       int16_t variant_idx, char* out_name,
                                       int32_t out_name_size) {
        ship_name_requested = true;
        requested_race = race_idx;
        requested_design = design_idx;
        requested_variant = variant_idx;
        strlcpy(out_name, "Race Doom Star", out_name_size);
    }

    int16_t Calculate_Design(const game::s_game_state&, game::id_player, s_ship_design*, uint8_t* combat_speed) {
        *combat_speed = 0;
        return 0;
    }

    int16_t __cdecl Miniaturization_Level(game::id_player, int16_t) {
        return 0;
    }

    int16_t __cdecl Tech_Level(game::id_player, int16_t) {
        return 0;
    }

    int8_t __cdecl Miniaturization_Category(int16_t) {
        return 0;
    }

    int32_t __cdecl Space_Given_M_Level(int16_t amount, int16_t, int8_t) {
        return amount;
    }

    int32_t __cdecl Shield_Space_Given_M_Level(int16_t, int16_t, game::id_player) {
        return 0;
    }

    int32_t __cdecl Weapon_Space(game::owner_slot, int16_t, int16_t, int16_t, int16_t,
                                  int16_t) {
        return 10;
    }

    bool Should_Autodesign_Use_X3_Rack(int16_t, int16_t, int16_t) {
        return false;
    }

    int16_t Missile_Rack_Quantity(int16_t quantity) {
        return quantity;
    }
}

namespace INITSHIP {
    int16_t Best_Computer(const game::s_game_state&, game::owner_slot) { return 0; }
    int16_t Best_Warp_Drive(const game::s_game_state&, game::owner_slot) { return 0; }
    int16_t Best_Armor(const game::s_game_state&, game::owner_slot) { return 0; }
    int16_t Best_Ship_Shield(const game::s_game_state&, game::owner_slot) { return 0; }
    int16_t Get_FTL_Speed(const game::s_game_state&, game::owner_slot, int16_t) { return 0; }
    int16_t Best_Point_Defense_Weapon_By_Size(const game::s_game_state&, game::owner_slot) { return 0; }
    int16_t Best_Computer(game::owner_slot) {
        return 0;
    }

    int16_t Best_Warp_Drive(game::owner_slot) {
        return 0;
    }

    int16_t Best_Armor(game::owner_slot) {
        return 0;
    }

    int16_t Best_Ship_Shield(game::owner_slot) {
        return 0;
    }

    int16_t __cdecl Get_FTL_Speed(game::owner_slot, int16_t) {
        return 0;
    }

    int16_t __cdecl Best_Point_Defense_Weapon_By_Size(game::owner_slot) {
        return 0;
    }
}

namespace struct_ {
    void __cdecl Clear_Structure(void* dest, uint32_t size) {
        memset(dest, 0, size);
    }

    int16_t __cdecl Test_Bit_Field(void* bit_field, uint16_t bit_index) {
        uint8_t* bytes = static_cast<uint8_t*>(bit_field);
        return (bytes[bit_index / 8] & (1 << (bit_index % 8))) != 0;
    }

    void __cdecl Set_Bit_Field(void* bit_field, uint16_t bit_index) {
        uint8_t* bytes = static_cast<uint8_t*>(bit_field);
        bytes[bit_index / 8] |= (1 << (bit_index % 8));
    }
}

namespace KEN {
    void Ken_Get_Text_Message(game::s_game&, int32_t, char* buffer, int16_t) {
        buffer[0] = '\0';
    }
}

namespace AIPOWER {
    int16_t Get_Best_Ship_Shield_Value(game::s_game_state& world, const s_tech_shield_data*, game::owner_slot owner) {
        const auto player = factions::Player(owner);
        return player.id < MAX_PLAYERS && world.players[player.id].tech_applications[TECH_APP_CLASS_X_SHIELD] ==
            TECH_RESEARCH_STATUS_RESEARCHED ? 10 : 1;
    }
}

namespace game_random {
    uint32_t Random(game::s_game_state&, uint32_t max_val) {
        return max_val == 20 ? ship_class_roll : max_val;
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "Missile frigate autodesign rejects Improved missiles against Class X shields") {
    Reset_Aidesign_();
    constexpr int16_t kDesigner = 1;
    constexpr int16_t kHull = SHIP_SIZE_SMALL;
    players[kPlayer].tech_applications[TECH_APP_CLASS_X_SHIELD] = TECH_RESEARCH_STATUS_RESEARCHED;
    players[kDesigner].ship_design_theme = AI_SHIP_DESIGN_THEME_MISSILE;
    ship_class_roll = 2;
    MOX::cur_combat_x = 0;
    TECHDATA::hull_data[kHull].size = 100;
    // Improved's standard_missile_x10 allocation for a frigate.
    aidesign::rules.allocations.profiles[aidesign::SHIP_DESIGN_ALLOCATION_STANDARD_MISSILE_X10][kHull] = {
        -1, -1, -1, 10, -1, -1, -1, 85, -1, -1, 5, 0,
    };

    auto research_missile = [&players = players](int16_t weapon_id, int16_t tech_app_id, int16_t tech_field_id,
                               uint16_t damage, uint8_t ai_tier) {
        auto& weapon = TECHDATA::weapons[weapon_id];
        weapon.type = WEAPON_TYPE_MISSILE;
        weapon.tech_app_id = tech_app_id;
        weapon.max_damage = damage;
        players[kDesigner].tech_applications[tech_app_id] = TECH_RESEARCH_STATUS_RESEARCHED;
        TECHDATA::technology_applications[tech_app_id].tech_field_id = tech_field_id;
        TECHDATA::technology_fields[tech_field_id].ai_tier = ai_tier;
    };
    research_missile(WEAPON_NUCLEAR_MISSILE, TECH_APP_NUCLEAR_MISSILE, TECH_FIELD_CHEMISTRY, 6, 1);
    research_missile(WEAPON_MERCULITE_MISSILE, TECH_APP_MERCULITE_MISSILE, TECH_FIELD_ADVANCED_CHEMISTRY, 12, 6);

    s_ship_design design{};
    const auto designer_id = game::id_player{static_cast<uint32_t>(kDesigner)};
    aidesign::Auto_Design_Ship(owner, MOX::settings.game_difficulty, world.stardate, MOX::cur_combat_x, designer_id, &design, kHull);
    for (const auto& weapon : design.ship_weapon) {
        DOCTEST_CHECK(weapon.type == WEAPON_NO_WEAPONS);
    }

    TECHDATA::weapons[WEAPON_MERCULITE_MISSILE].max_damage = 14;
    aidesign::Auto_Design_Ship(owner, MOX::settings.game_difficulty, world.stardate, MOX::cur_combat_x, designer_id, &design, kHull);
    DOCTEST_CHECK(design.ship_weapon[0].type == WEAPON_MERCULITE_MISSILE);
    DOCTEST_CHECK(design.ship_weapon[0].count > 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "heavy autodesign ignores beams without Heavy Mount") {
    Reset_Aidesign_();
    Add_Beam_(WEAPON_LASER_CANNON, TECH_APP_LASER_CANNON, 10,
              WEAPON_MOD_FLAG_HEAVY_MOUNT);
    Add_Beam_(WEAPON_PARTICLE_BEAM, TECH_APP_PARTICLE_BEAM, 100, 0);

    const s_beam_choices choices = Determine_Beams_();

    DOCTEST_CHECK(choices.heavy_type == WEAPON_LASER_CANNON);
    DOCTEST_CHECK((choices.heavy_mods & WEAPON_MOD_FLAG_HEAVY_MOUNT) != 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "heavy autodesign retains one legal beam") {
    Reset_Aidesign_();
    Add_Beam_(WEAPON_LASER_CANNON, TECH_APP_LASER_CANNON, 10,
              WEAPON_MOD_FLAG_HEAVY_MOUNT);

    const s_beam_choices choices = Determine_Beams_();

    DOCTEST_CHECK(choices.heavy_type == WEAPON_LASER_CANNON);
    DOCTEST_CHECK((choices.heavy_mods & WEAPON_MOD_FLAG_HEAVY_MOUNT) != 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "heavy autodesign rejects one legal beam at the score sentinel") {
    Reset_Aidesign_();
    Add_Beam_(WEAPON_LASER_CANNON, TECH_APP_LASER_CANNON, 0,
              WEAPON_MOD_FLAG_HEAVY_MOUNT);

    const s_beam_choices choices = Determine_Beams_();

    DOCTEST_CHECK(choices.heavy_type == 0);
    DOCTEST_CHECK(choices.heavy_mods == 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "heavy autodesign clears output when no beam supports Heavy Mount") {
    Reset_Aidesign_();
    Add_Beam_(WEAPON_LASER_CANNON, TECH_APP_LASER_CANNON, 10, 0);
    Add_Beam_(WEAPON_PARTICLE_BEAM, TECH_APP_PARTICLE_BEAM, 20, 0);

    const s_beam_choices choices = Determine_Beams_();

    DOCTEST_CHECK(choices.heavy_type == 0);
    DOCTEST_CHECK(choices.heavy_mods == 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "Capture autodesign values marine-killing heavy beams") {
    Reset_Aidesign_();
    players[kPlayer].ship_special_theme = AI_SHIP_SPECIAL_THEME_CAPTURE;
    Add_Beam_(WEAPON_LASER_CANNON, TECH_APP_LASER_CANNON, 10,
              WEAPON_MOD_FLAG_HEAVY_MOUNT,
              WEAPON_NATURAL_FLAG_KILLS_MARINES);
    Add_Beam_(WEAPON_PARTICLE_BEAM, TECH_APP_PARTICLE_BEAM, 15,
              WEAPON_MOD_FLAG_HEAVY_MOUNT);

    const s_beam_choices choices = Determine_Beams_();

    DOCTEST_CHECK(choices.heavy_type == WEAPON_LASER_CANNON);
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "beam autodesign compares modification levels as unsigned bytes") {
    struct s_case {
        uint8_t level;
        bool expected_auto_fire;
    };
    const s_case cases[] = {
        {0, true},
        {127, false},
        {128, false},
        {255, false},
    };

    for (const s_case& test_case : cases) {
        Reset_Aidesign_();
        TECHDATA::computers[0].bonus = 100;
        TECHDATA::weapon_modifications[WEAPON_MOD_AUTO_FIRE].level =
            test_case.level;
        Add_Beam_(
            WEAPON_LASER_CANNON, TECH_APP_LASER_CANNON, 10,
            WEAPON_MOD_FLAG_HEAVY_MOUNT | WEAPON_MOD_FLAG_AUTO_FIRE);

        const s_beam_choices choices = Determine_Beams_();

        DOCTEST_CHECK(
            ((choices.normal_mods & WEAPON_MOD_FLAG_AUTO_FIRE) != 0) ==
            test_case.expected_auto_fire);
        DOCTEST_CHECK(
            ((choices.heavy_mods & WEAPON_MOD_FLAG_AUTO_FIRE) != 0) ==
            test_case.expected_auto_fire);
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "AI special themes use source-owned priority lists") {
    Reset_Aidesign_();
    players[kPlayer].ship_special_theme = AI_SHIP_SPECIAL_THEME_BIO_WEAPON;
    aidesign::rules.priorities.special_priority.bio_weapon[0] = {
        SPECIAL_TRANSPORTERS,
        AI_SPECIAL_ITEM_SPECIAL,
    };
    TECHDATA::specials[SPECIAL_TRANSPORTERS].tech_app_id = TECH_APP_TRANSPORTERS;
    players[kPlayer].tech_applications[TECH_APP_TRANSPORTERS] =
        TECH_RESEARCH_STATUS_RESEARCHED;

    s_ship_design design = {};
    int16_t weapon_slot = 0;
    aidesign::Add_Theme_Special_To_Design(
        world,
        game::id_player{static_cast<uint32_t>(kPlayer)}, &design, 100, &weapon_slot);

    DOCTEST_CHECK(struct_::Test_Bit_Field(
        design.special_device_flags, SPECIAL_TRANSPORTERS) != 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "AI armor and shield themes use configured priority lists") {
    Reset_Aidesign_();
    aidesign::rules.priorities.special_priority.armor[0] = {
        SPECIAL_TRANSPORTERS,
        AI_SPECIAL_ITEM_SPECIAL,
    };
    aidesign::rules.priorities.special_priority.shield[0] = {
        SPECIAL_AUGMENTED_ENGINES,
        AI_SPECIAL_ITEM_SPECIAL,
    };
    TECHDATA::specials[SPECIAL_TRANSPORTERS].tech_app_id = TECH_APP_TRANSPORTERS;
    TECHDATA::specials[SPECIAL_AUGMENTED_ENGINES].tech_app_id =
        TECH_APP_AUGMENTED_ENGINES;
    players[kPlayer].tech_applications[TECH_APP_TRANSPORTERS] =
        TECH_RESEARCH_STATUS_RESEARCHED;
    players[kPlayer].tech_applications[TECH_APP_AUGMENTED_ENGINES] =
        TECH_RESEARCH_STATUS_RESEARCHED;

    s_ship_design design = {};
    int16_t weapon_slot = 0;
    players[kPlayer].ship_special_theme = AI_SHIP_SPECIAL_THEME_ARMOR;
    aidesign::Add_Theme_Special_To_Design(
        world,
        game::id_player{static_cast<uint32_t>(kPlayer)}, &design, 100, &weapon_slot);
    DOCTEST_CHECK(struct_::Test_Bit_Field(
        design.special_device_flags, SPECIAL_TRANSPORTERS) != 0);

    design = {};
    design.shield_type = 1;
    players[kPlayer].ship_special_theme = AI_SHIP_SPECIAL_THEME_SHIELD;
    aidesign::Add_Theme_Special_To_Design(
        world,
        game::id_player{static_cast<uint32_t>(kPlayer)}, &design, 100, &weapon_slot);
    DOCTEST_CHECK(struct_::Test_Bit_Field(
        design.special_device_flags, SPECIAL_AUGMENTED_ENGINES) != 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "AI special-device and defense priorities use source-owned lists") {
    Reset_Aidesign_();
    aidesign::rules.priorities.special_device_priority[0] = {
        SPECIAL_TRANSPORTERS,
        AI_SPECIAL_ITEM_SPECIAL,
    };
    TECHDATA::specials[SPECIAL_TRANSPORTERS].tech_app_id = TECH_APP_TRANSPORTERS;
    players[kPlayer].tech_applications[TECH_APP_TRANSPORTERS] =
        TECH_RESEARCH_STATUS_RESEARCHED;

    DOCTEST_CHECK(aidesign::Special_Devices_Available(&aidesign::rules.priorities, &players[kPlayer]) == 1);

    aidesign::rules.priorities.special_device_priority[0] = {
        SPECIAL_TRANSPORTERS,
        AI_SPECIAL_ITEM_WEAPON,
    };
    TECHDATA::weapons[SPECIAL_TRANSPORTERS].tech_app_id = TECH_APP_TRANSPORTERS;
    DOCTEST_CHECK(aidesign::Special_Devices_Available(&aidesign::rules.priorities, &players[kPlayer]) == 1);
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "AI design legality enforces every stealth and cloak pairing") {
    struct s_exclusion_pair {
        int16_t installed;
        int16_t candidate;
    };
    const s_exclusion_pair pairs[] = {
        {SPECIAL_CLOAKING_DEVICE, SPECIAL_PHASING_CLOAK},
        {SPECIAL_CLOAKING_DEVICE, SPECIAL_STEALTH_FIELD},
        {SPECIAL_PHASING_CLOAK, SPECIAL_STEALTH_FIELD},
    };

    for (const s_exclusion_pair& pair : pairs) {
        Reset_Aidesign_();
        s_ship_design design = {};
        design.shield_type = 1;
        struct_::Set_Bit_Field(design.special_device_flags, pair.installed);
        TECHDATA::specials[pair.installed].exclude[0] = pair.candidate;

        DOCTEST_CHECK_FALSE(aidesign::Special_Legal_For_Design(
            TECHDATA::specials,
            &design, pair.candidate));
    }

    Reset_Aidesign_();
    s_ship_design design = {};
    design.shield_type = 1;
    struct_::Set_Bit_Field(
        design.special_device_flags, SPECIAL_CLOAKING_DEVICE);
    TECHDATA::specials[SPECIAL_CLOAKING_DEVICE].exclude[0] = -1;
    DOCTEST_CHECK(aidesign::Special_Legal_For_Design(
        TECHDATA::specials,
        &design, SPECIAL_STEALTH_FIELD));
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "human design legality enforces stealth and cloak exclusions") {
    struct s_exclusion_pair {
        int16_t installed;
        int16_t candidate;
    };
    const s_exclusion_pair pairs[] = {
        {SPECIAL_CLOAKING_DEVICE, SPECIAL_PHASING_CLOAK},
        {SPECIAL_CLOAKING_DEVICE, SPECIAL_STEALTH_FIELD},
        {SPECIAL_PHASING_CLOAK, SPECIAL_STEALTH_FIELD},
    };

    for (const s_exclusion_pair& pair : pairs) {
        Reset_Aidesign_();
        s_current_design design = {};
        design.special_devices[0] = pair.installed;
        MOX::design = &design;
        MOX::design_screen_replacement_slot = 7;
        TECHDATA::specials[pair.candidate].exclude[0] = pair.installed;

        int16_t conflict = 0;
        DOCTEST_CHECK(DESBOX::Special_System_Exclusion(
            pair.candidate, &conflict) == 1);
        DOCTEST_CHECK(conflict == pair.installed);

        MOX::design_screen_replacement_slot = 0;
        conflict = 0;
        DOCTEST_CHECK(DESBOX::Special_System_Exclusion(
            pair.candidate, &conflict) == 0);
    }

    Reset_Aidesign_();
    s_current_design design = {};
    design.special_devices[0] = SPECIAL_CLOAKING_DEVICE;
    MOX::design = &design;
    MOX::design_screen_replacement_slot = 7;
    TECHDATA::specials[SPECIAL_STEALTH_FIELD].exclude[0] = -1;
    int16_t conflict = 0;
    DOCTEST_CHECK(DESBOX::Special_System_Exclusion(
        SPECIAL_STEALTH_FIELD, &conflict) == 0);
    MOX::design = nullptr;
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "Doom Star autodesign uses a race-specific name") {
    Reset_Aidesign_();
    players[kPlayer].race = 4;
    players[kPlayer].tech_applications[TECH_APP_LASER_CANNON] =
        TECH_RESEARCH_STATUS_RESEARCHED;
    TECHDATA::hull_data[SHIP_SIZE_DOOM_STAR].size = 100;

    s_ship_design design{};
    aidesign::Auto_Design_Ship(owner, MOX::settings.game_difficulty, world.stardate, MOX::cur_combat_x, game::id_player{static_cast<uint32_t>(kPlayer)}, &design, SHIP_SIZE_DOOM_STAR);

    DOCTEST_CHECK(design.picture_num == 0x2b);
    DOCTEST_CHECK(ship_name_requested);
    DOCTEST_CHECK(requested_race == 4);
    DOCTEST_CHECK(requested_design == SHIP_SIZE_DOOM_STAR);
    DOCTEST_CHECK(requested_variant == 3);
    DOCTEST_CHECK(strcmp(design.name, "Race Doom Star") == 0);
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "tactical autodesign clears the unused eighth weapon slot before serialization") {
    Reset_Aidesign_();
    auto& profile = aidesign::rules.allocations.profiles[0][SHIP_SIZE_SMALL];
    const auto saved_profile = profile;
    memset(&profile, -1, sizeof(profile)); // No weapon allocation for combat class 7.
    s_ship_design design{};
    design.ship_weapon[7] = {WEAPON_LASER_CANNON, 4, 3, 1, 2, 6};
    aidesign::Auto_Design_Ship(owner, GAME_DIFFICULTY_AVERAGE, 35000, -1000,
        game::id_player{kPlayer}, &design, SHIP_SIZE_SMALL);
    profile = saved_profile;
    DOCTEST_CHECK(design.ship_weapon[7] == s_ship_weapons{});

    std::array<uint8_t, SERIAL::LEGACY_SHIP_DESIGN_BYTES> bytes{};
    SERIAL::Writer_ writer(bytes.data(), static_cast<uint32_t>(bytes.size()), "test design overflow");
    SERIAL::Write_Ship_Design(&writer, &design);
    DOCTEST_REQUIRE(writer.Length() == bytes.size());
    SERIAL::Reader_ reader(bytes.data(), writer.Length(), "test design underflow");
    s_ship_design restored{};
    SERIAL::Read_Ship_Design(&reader, &restored);
    DOCTEST_CHECK(restored == design);
    DOCTEST_CHECK(restored.ship_weapon[7] == s_ship_weapons{});
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "Megafluxers keeps the Auto Design budget wide through Battle Pods") {
    Reset_Aidesign_();
    players[kPlayer].tech_applications[TECH_APP_MEGAFLUXERS] =
        TECH_RESEARCH_STATUS_RESEARCHED;
    players[kPlayer].tech_applications[TECH_APP_BATTLE_PODS] =
        TECH_RESEARCH_STATUS_RESEARCHED;
    Add_Beam_(WEAPON_LASER_CANNON, TECH_APP_LASER_CANNON, 10, 0);
    TECHDATA::hull_data[SHIP_SIZE_SMALL].size = 100;
    TECHDATA::specials[SPECIAL_BATTLE_PODS]
        .space_per_ship_type[SHIP_SIZE_SMALL] = 10;
    memset(aidesign::rules.allocations.profiles, -1,
           sizeof(aidesign::rules.allocations));
    aidesign::rules.allocations.profiles[0][SHIP_SIZE_SMALL].beams = 1;
    DESIGN::megafluxers_tactical_bonus = 32768;
    MOX::cur_combat_x = -1000;

    s_ship_design design = {};
    aidesign::Auto_Design_Ship(owner, MOX::settings.game_difficulty, world.stardate, MOX::cur_combat_x, game::id_player{static_cast<uint32_t>(kPlayer)}, &design, SHIP_SIZE_SMALL);

    DOCTEST_CHECK(struct_::Test_Bit_Field(
        design.special_device_flags, SPECIAL_BATTLE_PODS));
    DOCTEST_CHECK(design.ship_weapon[0].type == WEAPON_LASER_CANNON);
    DOCTEST_CHECK(design.ship_weapon[0].count == 32);

    DESIGN::megafluxers_tactical_bonus = 25;
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "Black Hole Generator chance selects the special-weapon design class") {
    Reset_Aidesign_();
    players[kPlayer].tech_applications[TECH_APP_LASER_CANNON] =
        TECH_RESEARCH_STATUS_RESEARCHED;
    players[kPlayer].tech_applications[TECH_APP_BLACK_HOLE_GENERATOR] =
        TECH_RESEARCH_STATUS_RESEARCHED;
    TECHDATA::hull_data[SHIP_SIZE_TITAN].size = 100;
    TECHDATA::weapons[WEAPON_BLACK_HOLE_GENERATOR].tech_app_id =
        TECH_APP_BLACK_HOLE_GENERATOR;
    memset(aidesign::rules.allocations.profiles, -1,
           sizeof(aidesign::rules.allocations));
    aidesign::rules.allocations.profiles[6][SHIP_SIZE_TITAN].special_weapon = 100;
    aidesign::rules.priorities.special_priority.special_weapon[0] = {
        WEAPON_BLACK_HOLE_GENERATOR,
        AI_SPECIAL_ITEM_WEAPON,
    };
    MOX::cur_combat_x = -1000;

    aidesign::rules.black_hole_generator_chance = 0;
    s_ship_design design = {};
    aidesign::Auto_Design_Ship(owner, MOX::settings.game_difficulty, world.stardate, MOX::cur_combat_x, game::id_player{static_cast<uint32_t>(kPlayer)}, &design, SHIP_SIZE_TITAN);
    DOCTEST_CHECK(design.ship_weapon[0].type == 0);

    aidesign::rules.black_hole_generator_chance = 4;
    aidesign::Auto_Design_Ship(owner, MOX::settings.game_difficulty, world.stardate, MOX::cur_combat_x, game::id_player{static_cast<uint32_t>(kPlayer)}, &design, SHIP_SIZE_TITAN);
    DOCTEST_CHECK(design.ship_weapon[0].type == WEAPON_BLACK_HOLE_GENERATOR);
}

DOCTEST_TEST_CASE_FIXTURE(s_design_fixture, "Stellar Converter chance selects the Doom Star special-weapon design class") {
    Reset_Aidesign_();
    players[kPlayer].tech_applications[TECH_APP_LASER_CANNON] =
        TECH_RESEARCH_STATUS_RESEARCHED;
    players[kPlayer].tech_applications[TECH_APP_STELLAR_CONVERTER] =
        TECH_RESEARCH_STATUS_RESEARCHED;
    TECHDATA::hull_data[SHIP_SIZE_DOOM_STAR].size = 100;
    TECHDATA::weapons[WEAPON_STELLAR_CONVERTER].tech_app_id =
        TECH_APP_STELLAR_CONVERTER;
    memset(aidesign::rules.allocations.profiles, -1,
           sizeof(aidesign::rules.allocations));
    aidesign::rules.allocations.profiles[6][SHIP_SIZE_DOOM_STAR].special_weapon = 100;
    aidesign::rules.priorities.special_priority.special_weapon[0] = {
        WEAPON_STELLAR_CONVERTER,
        AI_SPECIAL_ITEM_WEAPON,
    };
    MOX::cur_combat_x = -1000;

    aidesign::rules.stellar_converter_chance = 0;
    s_ship_design design = {};
    aidesign::Auto_Design_Ship(owner, MOX::settings.game_difficulty, world.stardate, MOX::cur_combat_x, game::id_player{static_cast<uint32_t>(kPlayer)}, &design, SHIP_SIZE_DOOM_STAR);
    DOCTEST_CHECK(design.ship_weapon[0].type == 0);

    aidesign::rules.stellar_converter_chance = 4;
    aidesign::Auto_Design_Ship(owner, MOX::settings.game_difficulty, world.stardate, MOX::cur_combat_x, game::id_player{static_cast<uint32_t>(kPlayer)}, &design, SHIP_SIZE_DOOM_STAR);
    DOCTEST_CHECK(design.ship_weapon[0].type == WEAPON_STELLAR_CONVERTER);
}
