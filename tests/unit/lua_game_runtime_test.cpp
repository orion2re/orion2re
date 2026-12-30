#include "../fixtures/ship_rows.h"
#include "lua/lua_game.h"
#include "../fixtures/star_roster.h"
#include "../fixtures/planet_roster.h"

#include <doctest/doctest.h>

#include <cstring>
#include <exception>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "config/generated/config_enums.h"
#include "config/mod_manifest.h"
#include "game/raceopt.h"
#include "game/random.h"
#include "game/serialization.h"
#include "game/vfs.h"
#include "lua/lua_mod_runtime.h"
#include "lua/lua_game_internal.h"
#include "lua/lua_game_setup.h"
#include "lua/lua_game_ship_identity.h"
#include "lua/lua_storage.h"
#include "lua/lua_game_storage_reference.h"
#include "lua/lua_game_traits.h"
#include "lua/lua_registry.h"
#include "lua/lua_save.h"

extern "C" {
#include <lauxlib.h>
#include <lua.h>
}

namespace TEST_LUA_GAME {
    void Prepare_Names_(MAPGEN::s_map_generation& generation);
    void Reset_();
}

namespace {

    namespace fs = std::filesystem;

    struct s_package_files {
        fs::path root;
    };

    void Write_File_(const s_package_files& files,
        const fs::path& relative_path,
        const std::string& source) {
        const fs::path path =
            files.root / "data" / "mods" / "scavenger" / relative_path;
        fs::create_directories(path.parent_path());
        std::ofstream file(path, std::ios::binary);
        file.write(source.data(), static_cast<std::streamsize>(source.size()));
        DOCTEST_REQUIRE(file.good());
    }

    void Initialize_Files_(s_package_files* files) {
        static unsigned int next_id;
        files->root = fs::temp_directory_path() /
            ("orion2re-lua-game-" + std::to_string(next_id++));
        fs::create_directories(
            files->root / "data" / "mods" / "scavenger");
        const std::string root = files->root.string();
        DOCTEST_REQUIRE(vfs::Init(root.c_str()) == 1);
        s_vfs_mount_transaction* transaction =
            vfs::Begin_Mount_Transaction();
        DOCTEST_REQUIRE(transaction != nullptr);
        std::string diagnostic;
        DOCTEST_REQUIRE(vfs::Stage_Package_Mount(
                            transaction, "scavenger", &diagnostic) == 1);
        DOCTEST_REQUIRE(vfs::Order_Package_Mounts(
                            transaction, {"scavenger"}, &diagnostic) == 1);
    }

    void Shutdown_Files_(s_package_files* files) {
        orion2re::lua::game::Reset_Semantic_State();
        orion2re::lua::Reset_Mod_Runtimes(::game::current_game);
        vfs::Shutdown();
        std::error_code error;
        fs::remove_all(files->root, error);
    }

    int Build_Empty_Context_(lua_State* lua_state, void*) {
        lua_newtable(lua_state);
        return 1;
    }

    int Build_Integer_Context_(lua_State* lua_state, void* user_data) {
        lua_pushinteger(lua_state,
            *static_cast<const lua_Integer*>(user_data));
        return 1;
    }

    template<class Test>
    void With_Lua_World(game::s_game_state& world, Test test) {
        using namespace orion2re::lua;
        s_lua_limits limits;
        s_lua_result result;
        s_lua_runtime_state* runtime = nullptr;
        REQUIRE(Create_Runtime_State(&limits, &runtime, &result));
        const std::unique_ptr<s_lua_runtime_state, decltype(&Destroy_Runtime_State)> guard(runtime, Destroy_Runtime_State);
        std::exception_ptr failure;
        auto context = std::pair{&test, &failure};
        const bool ok = Execute_Runtime_Operation(runtime, [](lua_State* vm, void* data) {
            auto& context = *static_cast<std::pair<Test*, std::exception_ptr*>*>(data);
            try {
                (*context.first)(vm);
            } catch (...) {
                *context.second = std::current_exception();
            }
            return 0;
        }, &context, &result, &world);
        CAPTURE(result.diagnostic);
        REQUIRE(ok);
        if (failure) std::rethrow_exception(failure);
    }

    struct s_technology_state_guard {
        s_tech_app_data applications[TECH_APP_COUNT];
        s_tech_field_data fields[TECH_FIELD_COUNT];
        std::int16_t known_fields[6];

        s_technology_state_guard() {
            std::memcpy(applications,
                TECHDATA::technology_applications,
                sizeof(applications));
            std::memcpy(
                fields, TECHDATA::technology_fields, sizeof(fields));
            std::memcpy(known_fields,
                TECHDATA::starting_tech_field_ids,
                sizeof(known_fields));
        }

        ~s_technology_state_guard() {
            Restore_();
        }

        void Restore_() const {
            std::memcpy(TECHDATA::technology_applications,
                applications,
                sizeof(applications));
            std::memcpy(
                TECHDATA::technology_fields, fields, sizeof(fields));
            std::memcpy(TECHDATA::starting_tech_field_ids,
                known_fields,
                sizeof(known_fields));
        }
    };
} // namespace

TEST_CASE("technology setup composes writes and preserves completed RNG draws") {
    TEST_LUA_GAME::Reset_();
    orion2re::lua::game::Reset_Semantic_State();
    s_technology_state_guard technology_guard;
    s_package_files files;
    Initialize_Files_(&files);
    Write_File_(files,
        "main.lua",
        "events.on('new_game.technology_setup', function(event)\n"
        "  if (event.setup_sequence ~= 7 and event.setup_sequence ~= 1) or\n"
        "      pcall(function() event.setup_sequence = 1 end) then\n"
        "    error('invalid technology setup payload')\n"
        "  end\n"
        "  storage.first = game.rng:integer(0, 100)\n"
        "  game.technology.applications:get('plasma_cannon').field =\n"
        "    game.technology.fields:get('advanced_biology')\n"
        "end)\n"
        "events.on('new_game.technology_setup', function()\n"
        "  local application = game.technology.applications:get('plasma_cannon')\n"
        "  if application.field.id ~= 'advanced_biology' then\n"
        "    error('earlier write was not visible')\n"
        "  end\n"
        "  storage.second = game.rng:integer(0, 100)\n"
        "  application.field = game.technology.fields:get('plasma_physics')\n"
        "end)\n"
        "events.on('new_game.player_setup', function()\n"
        "  if game.technology.applications:get('plasma_cannon').field.id ~=\n"
        "      'plasma_physics' then\n"
        "    error('player setup did not observe installed technology')\n"
        "  end\n"
        "end)\n");

    config::s_mod_manifest package;
    package.id = "scavenger";
    package.version_text = "1.0.0";
    package.has_lua_runtime = true;
    package.lua_runtime.api = 1;
    package.lua_runtime.storage_version = 1;
    std::vector<config::s_mod_manifest> packages = {package};
    orion2re::lua::s_lua_mod_limits limits;
    orion2re::lua::s_lua_registry registry;
    orion2re::lua::s_lua_mod_runtime_set* runtimes = nullptr;
    config::s_cfg_diagnostic stage_diagnostic;
    REQUIRE(orion2re::lua::Stage_Mod_Runtimes(::game::current_state,
        &packages, &limits, &registry, &runtimes, &stage_diagnostic));
    orion2re::lua::Commit_Mod_Runtimes(game::current_game, &runtimes);

    constexpr uint32_t SEED = 0x24681357;
    game_random::Set_Random_Seed(SEED);
    game_random::Random(100);
    game_random::Random(100);
    const uint32_t expected_seed = game_random::Get_Random_Seed();
    game_random::Set_Random_Seed(SEED);
    const orion2re::lua::game::s_technology_setup_event event = {7};
    std::string diagnostic;
    CAPTURE(diagnostic);
    REQUIRE(orion2re::lua::game::Technology_Setup(game::current_game, &event, &diagnostic));
    REQUIRE(TECHINIT::Validate_And_Rebuild_Technology(
        TECHDATA::technology_applications,
        TECHDATA::technology_fields,
        TECHDATA::starting_tech_field_ids,
        &diagnostic));
    CHECK(game_random::Get_Random_Seed() == expected_seed);
    CHECK(TECHDATA::technology_applications[TECH_APP_PLASMA_CANNON]
              .tech_field_id == TECH_FIELD_PLASMA_PHYSICS);
    const orion2re::lua::game::s_player_setup_event player_event = {game::id_player{0}};
    orion2re::lua::game::Player_Setup(game::current_game, &player_event);

    const std::int16_t installed_field =
        TECHDATA::technology_applications[TECH_APP_PLASMA_CANNON]
            .tech_field_id;
    orion2re::lua::Reset_Mod_Runtimes(::game::current_game);
    orion2re::lua::s_lua_registry reconstructed_registry;
    orion2re::lua::s_lua_mod_runtime_set* reconstructed = nullptr;
    REQUIRE(orion2re::lua::Stage_Mod_Runtimes(::game::current_state, &packages,
        &limits,
        &reconstructed_registry,
        &reconstructed,
        &stage_diagnostic));
    std::string load_diagnostic;
    REQUIRE(orion2re::lua::Dispatch_Loaded_Event(::game::current_game,
        reconstructed, &load_diagnostic));
    CHECK(TECHDATA::technology_applications[TECH_APP_PLASMA_CANNON]
              .tech_field_id == installed_field);
    CHECK(game_random::Get_Random_Seed() == expected_seed);
    orion2re::lua::Commit_Mod_Runtimes(game::current_game, &reconstructed);
    CHECK(TECHDATA::technology_applications[TECH_APP_PLASMA_CANNON]
              .tech_field_id == installed_field);
    CHECK(game_random::Get_Random_Seed() == expected_seed);

    MOX::game_type = 3;
    game_random::Set_Random_Seed(SEED);
    {
        orion2re::lua::game::s_network_new_game_host_scope host_setup;
        REQUIRE(TECHINIT::Finalize_Configured_New_Game_Technology(game::current_game, &diagnostic));
    }
    CHECK(game_random::Get_Random_Seed() == expected_seed);
    game_random::Set_Random_Seed(SEED);
    REQUIRE(TECHINIT::Finalize_Configured_New_Game_Technology(game::current_game, &diagnostic));
    CHECK(game_random::Get_Random_Seed() == SEED);
    Shutdown_Files_(&files);
}

TEST_CASE("technology setup failures preserve completed live writes and RNG draws") {
    TEST_LUA_GAME::Reset_();
    orion2re::lua::game::Reset_Semantic_State();
    s_technology_state_guard technology_guard;
    s_package_files files;
    Initialize_Files_(&files);
    const auto stage = [&](const std::string& source,
                           std::uint64_t instructions = 1'000'000) {
        Write_File_(files, "main.lua", source);
        config::s_mod_manifest package;
        package.id = "scavenger";
        package.version_text = "1.0.0";
        package.has_lua_runtime = true;
        package.lua_runtime.api = 1;
        package.lua_runtime.storage_version = 1;
        std::vector<config::s_mod_manifest> packages = {package};
        orion2re::lua::s_lua_mod_limits limits;
        limits.runtime.instructions = instructions;
        orion2re::lua::s_lua_registry registry;
        orion2re::lua::s_lua_mod_runtime_set* runtimes = nullptr;
        config::s_cfg_diagnostic diagnostic;
        REQUIRE(orion2re::lua::Stage_Mod_Runtimes(::game::current_state,
            &packages, &limits, &registry, &runtimes, &diagnostic));
        orion2re::lua::Commit_Mod_Runtimes(game::current_game, &runtimes);
    };
    const auto unchanged = [&]() {
        CHECK(std::memcmp(TECHDATA::technology_applications,
                  technology_guard.applications,
                  sizeof(technology_guard.applications)) == 0);
        CHECK(std::memcmp(TECHDATA::technology_fields,
                  technology_guard.fields,
                  sizeof(technology_guard.fields)) == 0);
    };

    constexpr uint32_t SEED = 0x13572468;
    stage("events.on('new_game.technology_setup', function()\n"
          "  game.rng:integer(0, 100)\n"
          "  game.technology.applications:get('plasma_cannon').field =\n"
          "    game.technology.fields:get('advanced_biology')\n"
          "  error('stop')\n"
          "end)\n");
    game_random::Set_Random_Seed(SEED);
    game_random::Random(100);
    const uint32_t one_draw_seed = game_random::Get_Random_Seed();
    game_random::Set_Random_Seed(SEED);
    std::string diagnostic;
    CHECK_FALSE(TECHINIT::Finalize_Configured_New_Game_Technology(
        game::current_game, &diagnostic));
    CHECK(game_random::Get_Random_Seed() == one_draw_seed);
    CHECK(TECHDATA::technology_applications[TECH_APP_PLASMA_CANNON]
              .tech_field_id == TECH_FIELD_ADVANCED_BIOLOGY);
    technology_guard.Restore_();
    unchanged();

    orion2re::lua::Reset_Mod_Runtimes(::game::current_game);
    stage("events.on('new_game.technology_setup', function()\n"
          "  game.rng:integer(0, 100)\n"
          "  while true do end\n"
          "end)\n",
        2000);
    game_random::Set_Random_Seed(SEED);
    CHECK_FALSE(TECHINIT::Finalize_Configured_New_Game_Technology(
        game::current_game, &diagnostic));
    CHECK(game_random::Get_Random_Seed() == one_draw_seed);
    unchanged();

    orion2re::lua::Reset_Mod_Runtimes(::game::current_game);
    stage("events.on('new_game.technology_setup', function()\n"
          "  game.rng:integer(0, 100)\n"
          "  local applications = game.technology.applications\n"
          "  local field = game.technology.fields:get('advanced_biology')\n"
          "  applications:get('achilles_targeting_unit').field = field\n"
          "  applications:get('adamantium_armor').field = field\n"
          "  applications:get('advanced_city_planning').field = field\n"
          "  applications:get('advanced_damage_control').field = field\n"
          "  applications:get('alien_management_center').field = field\n"
          "end)\n");
    game_random::Set_Random_Seed(SEED);
    CHECK_FALSE(TECHINIT::Finalize_Configured_New_Game_Technology(
        game::current_game, &diagnostic));
    CAPTURE(diagnostic);
    CHECK(game_random::Get_Random_Seed() == one_draw_seed);
    const std::int16_t reassigned_applications[] = {
        TECH_APP_ACHILLES_TARGETING_UNIT,
        TECH_APP_ADAMANTIUM_ARMOR,
        TECH_APP_ADVANCED_CITY_PLANNING,
        TECH_APP_ADVANCED_DAMAGE_CONTROL,
        TECH_APP_ALIEN_MANAGEMENT_CENTER,
    };
    for (const std::int16_t application_id : reassigned_applications) {
        CHECK(TECHDATA::technology_applications[application_id]
                  .tech_field_id == TECH_FIELD_ADVANCED_BIOLOGY);
    }
    technology_guard.Restore_();
    unchanged();
    Shutdown_Files_(&files);
}

TEST_CASE("game RNG directly advances the native deterministic stream") {
    TEST_LUA_GAME::Reset_();
    orion2re::lua::game::Reset_Semantic_State();

    constexpr uint32_t INITIAL_SEED = 0x12345678;
    game_random::Set_Random_Seed(INITIAL_SEED);
    lua_Integer expected_setup =
        static_cast<lua_Integer>(game_random::Random(20)) - 10;
    lua_Integer expected_read_only =
        static_cast<lua_Integer>(game_random::Random(200)) - 100;
    lua_Integer expected_mutable =
        static_cast<lua_Integer>(game_random::Random(10)) + 10;
    lua_Integer expected_rule =
        static_cast<lua_Integer>(game_random::Random(20)) + 20;
    const uint32_t expected_seed = game_random::Get_Random_Seed();
    game_random::Set_Random_Seed(INITIAL_SEED);

    const orion2re::lua::s_lua_event_descriptor events[] = {
        {"test.setup", 1},
        {"test.read_only", 1},
        {"test.mutable", 1, orion2re::lua::LUA_GAME_STATE_MUTABLE},
        {"test.invalid", 1},
    };
    const orion2re::lua::s_lua_rule_descriptor rules[] = {
        {"test.value", 1},
    };
    const char source[] =
        "local setup_roll = game.rng:integer(-10, 10)\n"
        "if game.players ~= nil or storage ~= nil then\n"
        "  error('setup exposed live game or storage state')\n"
        "end\n"
        "events.on('test.setup', function(expected)\n"
        "  if setup_roll ~= expected then error('wrong setup RNG result') end\n"
        "end)\n"
        "events.on('test.read_only', function(expected)\n"
        "  if game.rng:integer(-100, 100) ~= expected then\n"
        "    error('wrong read-only event RNG result')\n"
        "  end\n"
        "end)\n"
        "events.on('test.mutable', function(expected)\n"
        "  if game.rng:integer(10, 20) ~= expected then\n"
        "    error('wrong mutable event RNG result')\n"
        "  end\n"
        "end)\n"
        "events.on('test.invalid', function()\n"
        "  local seed = game.rng:get_seed()\n"
        "  game.rng:set_seed(4294967295)\n"
        "  if game.rng:get_seed() ~= 4294967295 then\n"
        "    error('RNG seed did not round trip')\n"
        "  end\n"
        "  game.rng:set_seed(seed)\n"
        "  local seed_was_not_advanced =\n"
        "    not pcall(function() game.rng:integer(4, 4) end) and\n"
        "    not pcall(function() game.rng:integer(5, 4) end) and\n"
        "    not pcall(function() game.rng:integer(0, 4294967295) end) and\n"
        "    not pcall(function() game.rng:integer(-9223372036854775807,\n"
        "      9223372036854775807) end)\n"
        "  if not seed_was_not_advanced or\n"
        "      pcall(function() game.rng:set_seed(-1) end) or\n"
        "      pcall(function() game.rng:set_seed(4294967296) end) or\n"
        "      pcall(function() game.rng.integer = nil end) then\n"
        "    error('invalid RNG access succeeded')\n"
        "  end\n"
        "end)\n"
        "rules.modify('test.value', function(expected, value)\n"
        "  local roll = game.rng:integer(20, 40)\n"
        "  if roll ~= expected then error('wrong rule RNG result') end\n"
        "  return roll\n"
        "end)\n";
    orion2re::lua::s_lua_mod_limits limits;
    orion2re::lua::s_lua_result result;
    orion2re::lua::s_lua_mod_runtime* runtime = nullptr;
    CAPTURE(result.diagnostic);
    REQUIRE(orion2re::lua::Create_Mod_Runtime("rng",
        "1.0.0",
        source,
        sizeof(source) - 1,
        "mods/rng/main.lua",
        sizeof(source) - 1,
        events,
        std::size(events),
        rules,
        std::size(rules),
        &limits,
        &runtime,
        &result, &game::current_state));

    REQUIRE(orion2re::lua::Dispatch_Mod_Event(runtime,
        "test.setup",
        Build_Integer_Context_,
        &expected_setup,
        &result, nullptr, &game::current_state));
    MOX::game_type = 2;
    REQUIRE(orion2re::lua::Dispatch_Mod_Event(runtime,
        "test.read_only",
        Build_Integer_Context_,
        &expected_read_only,
        &result, nullptr, &game::current_state));
    MOX::game_type = 3;
    REQUIRE(orion2re::lua::Dispatch_Mod_Event(runtime,
        "test.mutable",
        Build_Integer_Context_,
        &expected_mutable,
        &result, nullptr, &game::current_state));
    std::int64_t rule_result = 0;
    REQUIRE(orion2re::lua::Dispatch_Mod_Rule(runtime,
        "test.value",
        Build_Integer_Context_,
        &expected_rule,
        0,
        100,
        &rule_result,
        &result, nullptr, &game::current_state));
    CHECK(rule_result == expected_rule);
    CHECK(game_random::Get_Random_Seed() == expected_seed);
    REQUIRE(orion2re::lua::Dispatch_Mod_Event(
        runtime, "test.invalid", nullptr, nullptr, &result, nullptr, &game::current_state));
    CHECK(game_random::Get_Random_Seed() == expected_seed);
    orion2re::lua::Destroy_Mod_Runtime(runtime);
}

TEST_CASE("player trait reads include canonical built-in traits") {
    TEST_LUA_GAME::Reset_();
    orion2re::lua::game::Reset_Semantic_State();

    const orion2re::lua::s_lua_event_descriptor events[] = {
        {"test.selected", 1},
        {"test.poor", 1},
        {"test.false", 1},
        {"test.unrelated", 1},
        {"test.invalid", 1},
    };
    const char source[] =
        "local traits = {\n"
        "  'low_gravity', 'high_gravity', 'aquatic', 'subterranean',\n"
        "  'large_home_world', 'rich_home_world', 'poor_home_world',\n"
        "  'artifacts_home_world', 'cybernetic', 'lithovore', 'repulsive',\n"
        "  'charismatic', 'uncreative', 'creative', 'tolerant',\n"
        "  'fantastic_traders', 'telepathic', 'lucky', 'omniscient',\n"
        "  'stealthy_ships', 'trans_dimensional', 'warlord',\n"
        "}\n"
        "local selected_index = 1\n"
        "events.on('test.selected', function()\n"
        "  local player = game.players:get(0)\n"
        "  for index, trait in ipairs(traits) do\n"
        "    if player:has_trait(trait) ~= (index == selected_index) then\n"
        "      error('selected built-in trait mismatch: ' .. trait)\n"
        "    end\n"
        "  end\n"
        "  selected_index = selected_index + 1\n"
        "  if pcall(function() return player:has_trait('missing') end) then\n"
        "    error('unknown trait was accepted')\n"
        "  end\n"
        "end)\n"
        "events.on('test.poor', function()\n"
        "  local player = game.players:get(0)\n"
        "  if player:has_trait('rich_home_world') or\n"
        "      not player:has_trait('poor_home_world') then\n"
        "    error('signed home-world trait mismatch')\n"
        "  end\n"
        "end)\n"
        "events.on('test.false', function()\n"
        "  local player = game.players:get(0)\n"
        "  for _, trait in ipairs(traits) do\n"
        "    if player:has_trait(trait) then\n"
        "      error('false built-in trait mismatch: ' .. trait)\n"
        "    end\n"
        "  end\n"
        "end)\n"
        "events.on('test.unrelated', function()\n"
        "  assert(game.players:get(0):has_trait('lithovore'))\n"
        "end)\n"
        "events.on('test.invalid', function()\n"
        "  game.players:get(0):has_trait('artifacts_home_world')\n"
        "end)\n";
    orion2re::lua::s_lua_mod_limits limits;
    orion2re::lua::s_lua_result result;
    orion2re::lua::s_lua_mod_runtime* runtime = nullptr;
    REQUIRE(orion2re::lua::Create_Mod_Runtime("traits",
        "1.0.0",
        source,
        sizeof(source) - 1,
        "mods/traits/main.lua",
        sizeof(source) - 1,
        events,
        std::size(events),
        nullptr,
        0,
        &limits,
        &runtime,
        &result));

    CAPTURE(result.diagnostic);
    for (int index = 0; index < raceopt::SPECIAL_PICK_COUNT; ++index) {
        memset(game::current_state.players[0].traits + TRAIT_LOW_G_WORLD,
            0,
            TRAIT_COUNT - TRAIT_LOW_G_WORLD);
        const raceopt::s_special_pick_identity& identity =
            raceopt::special_pick_identities[index];
        game::current_state.players[0].traits[identity.trait] = identity.selected_value;
        REQUIRE(orion2re::lua::Dispatch_Mod_Event(
            runtime, "test.selected", nullptr, nullptr, &result, nullptr, &game::current_state));
    }
    game::current_state.players[0].traits[TRAIT_RICH_HOME_WORLD] = -1;
    REQUIRE(orion2re::lua::Dispatch_Mod_Event(
        runtime, "test.poor", nullptr, nullptr, &result, nullptr, &game::current_state));
    memset(game::current_state.players[0].traits + TRAIT_LOW_G_WORLD,
        0,
        TRAIT_COUNT - TRAIT_LOW_G_WORLD);
    REQUIRE(orion2re::lua::Dispatch_Mod_Event(
        runtime, "test.false", nullptr, nullptr, &result, nullptr, &game::current_state));
    auto& player = game::current_state.players[0];
    strlcpy(player.race_name, "Psilon", sizeof(player.race_name));
    player.traits[TRAIT_EATS_MINERALS] = 1;
    player.traits[TRAIT_ANCIENT_HOME_WORLD] = 2;
    REQUIRE(orion2re::lua::Dispatch_Mod_Event(
        runtime, "test.unrelated", nullptr, nullptr, &result, nullptr, &game::current_state));
    CHECK_FALSE(orion2re::lua::Dispatch_Mod_Event(
        runtime, "test.invalid", nullptr, nullptr, &result, nullptr, &game::current_state));
    CHECK(result.diagnostic.find("player 0 (Psilon) has invalid native race trait "
        "'artifacts_home_world' (16): value 2; expected 0..1") != std::string::npos);
    orion2re::lua::Destroy_Mod_Runtime(runtime);
}

TEST_CASE("built-in player trait reads reject malformed metadata and players") {
    auto state = std::make_unique<game::s_game_state>();
    auto& world = *state;
    world.player_count = 2;
    using orion2re::lua::game::internal::e_player_builtin_trait_result;
    using orion2re::lua::game::internal::Read_Player_Builtin_Trait;

    const config::s_generated_enum* metadata =
        config::Find_Generated_Enum("race_special_choice");
    REQUIRE(metadata != nullptr);
    bool has_trait = true;
    CHECK(Read_Player_Builtin_Trait(world,
              game::NO_PLAYER, "low_gravity", metadata, &has_trait) ==
        e_player_builtin_trait_result::invalid);
    CHECK_FALSE(has_trait);
    CHECK(Read_Player_Builtin_Trait(world,
              game::id_player{static_cast<uint32_t>(world.player_count)}, "low_gravity", metadata, &has_trait) ==
        e_player_builtin_trait_result::invalid);

    config::s_generated_enum malformed = *metadata;
    --malformed.value_count;
    CHECK(Read_Player_Builtin_Trait(world,
              game::id_player{0}, "low_gravity", &malformed, &has_trait) ==
        e_player_builtin_trait_result::invalid);
    malformed = *metadata;
    malformed.name = "wrong_trait_type";
    CHECK(Read_Player_Builtin_Trait(world,
              game::id_player{0}, "low_gravity", &malformed, &has_trait) ==
        e_player_builtin_trait_result::invalid);

    std::vector<config::s_generated_enum_symbol> symbols(
        metadata->values, metadata->values + metadata->value_count);
    malformed = *metadata;
    malformed.values = symbols.data();
    symbols[0].value = 1;
    CHECK(Read_Player_Builtin_Trait(world,
              game::id_player{0}, "low_gravity", &malformed, &has_trait) ==
        e_player_builtin_trait_result::invalid);
    symbols[0] = metadata->values[0];
    symbols[0].name = nullptr;
    CHECK(Read_Player_Builtin_Trait(world,
              game::id_player{0}, "low_gravity", &malformed, &has_trait) ==
        e_player_builtin_trait_result::invalid);
    const char* first_name = symbols[0].name;
    symbols[0].name = symbols[1].name;
    symbols[1].name = first_name;
    CHECK(Read_Player_Builtin_Trait(world,
              game::id_player{0}, "low_gravity", &malformed, &has_trait) ==
        e_player_builtin_trait_result::invalid);

    world.players[0].traits[TRAIT_LOW_G_WORLD] = -1;
    CHECK(Read_Player_Builtin_Trait(world,
              game::id_player{0}, "low_gravity", metadata, &has_trait) ==
        e_player_builtin_trait_result::invalid);
    world.players[0].traits[TRAIT_RICH_HOME_WORLD] = -2;
    CHECK(Read_Player_Builtin_Trait(world,
              game::id_player{0}, "rich_home_world", metadata, &has_trait) ==
        e_player_builtin_trait_result::invalid);
    world.players[0].traits[TRAIT_RICH_HOME_WORLD] = 2;
    CHECK(Read_Player_Builtin_Trait(world,
              game::id_player{0}, "poor_home_world", metadata, &has_trait) ==
        e_player_builtin_trait_result::invalid);
    world.players[0].traits[TRAIT_LOW_G_WORLD] = 0;
    world.players[0].traits[TRAIT_WARLORD] = 2;
    CHECK(Read_Player_Builtin_Trait(world,
              game::id_player{0}, "low_gravity", metadata, &has_trait) ==
        e_player_builtin_trait_result::valid);
    CHECK_FALSE(has_trait);
    CHECK(Read_Player_Builtin_Trait(world,
              game::id_player{0}, "missing", metadata, &has_trait) ==
        e_player_builtin_trait_result::unknown);
}

TEST_CASE("scavenger trait awards research and retains event history") {
    TEST_LUA_GAME::Reset_();
    game::current_state.players[0].tech_applications[TECH_APP_PLASMA_CANNON] =
        TECH_RESEARCH_STATUS_AVAILABLE;
    game::current_state.players[0].tech_applications[TECH_APP_PLASMA_RIFLE] =
        TECH_RESEARCH_STATUS_RESEARCHED;
    game::current_state.players[0].tech_applications[TECH_APP_PLASMA_TORPEDOES] =
        TECH_RESEARCH_STATUS_UNAVAILABLE;
    orion2re::lua::game::Reset_Semantic_State();
    s_package_files files;
    Initialize_Files_(&files);
    Write_File_(files, "content/scavenger.lua", "return { id = 'scavenger', cost = 5 }\n");
    Write_File_(files, "main.lua", "local scavenger = require('content.scavenger')\n"
                                   "prototypes.race_traits:add(scavenger)\n"
                                   "local prior_killer\n"
                                   "events.on('game.loaded', function(event)\n"
                                   "  if getmetatable(event) ~= 'immutable Lua event object' then\n"
                                   "    error('loaded event metatable is exposed')\n"
                                   "  end\n"
                                   "  if pcall(function() event.changed = true end) then\n"
                                   "    error('loaded event is mutable')\n"
                                   "  end\n"
                                   "  if #game.players:all() ~= 2 then error('loaded game read failed') end\n"
                                   "  if pcall(function() game.players:get(0):add_research(1) end) then\n"
                                   "    error('loaded event mutated player state')\n"
                                   "  end\n"
                                   "end)\n"
                                   "events.on('ship.destroyed', function(event)\n"
                                   "  local players = game.players:all()\n"
                                   "  if #players ~= 2 or players[1].id ~= 0 or players[2].id ~= 1 or\n"
                                   "      game.players:get(0) ~= players[1] or game.players:get(9) ~= nil or\n"
                                   "      game.players:get(65536) ~= nil or game.players:get(4294967296) ~= nil or\n"
                                   "      not players[1].is_human or players[2].is_human or\n"
                                   "      players[1].government ~= defines.government.democracy or\n"
                                   "      players[2].government ~= defines.government.unification or\n"
                                   "      players[1].home_planet ~= game.planets:get(0) or\n"
                                   "      players[1].home_system ~= game.systems:get(0) or\n"
                                   "      players[2].home_planet ~= nil or players[2].home_system ~= nil then\n"
                                   "    error('player collection is not stable and ordered')\n"
                                   "  end\n"
                                   "  local ships = game.ships:all()\n"
                                   "  if #ships ~= 2 or ships[1].id ~= 0 or ships[2].id ~= 1 or\n"
                                   "      game.ships:get(0) ~= event.killer or game.ships:get(9) ~= nil then\n"
                                   "    error('ship collection is not stable and ordered')\n"
                                   "  end\n"
                                   "  local planets = game.planets:all()\n"
                                   "  local systems = game.systems:all()\n"
                                   "  local inner = systems[1].planets:all()\n"
                                   "  if #planets ~= 3 or planets[1].id ~= 0 or planets[3].id ~= 2 or\n"
                                   "      #systems ~= 2 or systems[1].id ~= 0 or systems[2].id ~= 1 or\n"
                                   "      #inner ~= 2 or inner[1].id ~= 0 or inner[2].id ~= 2 or\n"
                                   "      planets[1] ~= game.planets:get(0) or\n"
                                   "      planets[1].system ~= systems[1] or planets[1].orbit ~= 0 or\n"
                                   "      planets[1].planet_type ~= defines.planet_type.planet or\n"
                                   "      planets[1].size ~= defines.planet_size.medium or\n"
                                   "      planets[1].gravity ~= defines.gravity.normal or\n"
                                   "      planets[1].climate ~= defines.climate.terran or\n"
                                   "      planets[1].minerals ~= defines.minerals.abundant or\n"
                                   "      planets[1].special ~= defines.planet_special.none then\n"
                                   "    error('planet or system collection is not stable and ordered')\n"
                                   "  end\n"
                                   "  if pcall(function() planets[1].size = 4 end) then\n"
                                   "    error('planet proxy is mutable')\n"
                                   "  end\n"
                                   "  local technology = game.technology\n"
                                   "  local applications = technology.applications:all()\n"
                                   "  local fields = technology.fields:all()\n"
                                   "  local plasma = technology.applications:get('plasma_cannon')\n"
                                   "  local plasma_field = technology.fields:get('plasma_physics')\n"
                                   "  local field_apps = plasma_field.applications:all()\n"
                                   "  local player_technologies = players[1].technologies\n"
                                   "  local alternatives = player_technologies:alternatives('plasma_physics')\n"
                                   "  local starting = technology.known_fields:all()\n"
                                   "  local found_plasma = false\n"
                                   "  for _, application in ipairs(field_apps) do\n"
                                   "    found_plasma = found_plasma or application == plasma\n"
                                   "  end\n"
                                   "  if #applications ~= 212 or applications[1].id ~= 'no_tech' or\n"
                                   "      applications[138].id ~= 'plasma_cannon' or\n"
                                   "      #fields ~= 83 or fields[1].id ~= 'starting_tech' or\n"
                                   "      fields[60].id ~= 'plasma_physics' or plasma.field ~= plasma_field or\n"
                                   "      plasma_field.cost ~= 3500 or\n"
                                   "      plasma_field.previous.id ~= 'multi_phased_physics' or\n"
                                   "      plasma_field.next.id ~= 'multi_dimensional_physics' or\n"
                                   "      not found_plasma or #starting ~= 6 or\n"
                                   "      starting[1].id ~= 'engineering' or\n"
                                   "      technology.known_fields:get(2).id ~= 'nuclear_fission' or\n"
                                   "      technology.known_fields:get(0) ~= nil or\n"
                                   "      applications[126].field ~= nil or\n"
                                   "      technology.applications:get('missing') ~= nil or\n"
                                   "      technology.fields:get('missing') ~= nil then\n"
                                   "    error('technology graph is not stable and ordered')\n"
                                   "  end\n"
                                   "  if player_technologies ~= players[1].technologies or\n"
                                   "      player_technologies:status('plasma_cannon') ~=\n"
                                   "        defines.technology_status.available or\n"
                                   "      not player_technologies:is_available('plasma_cannon') or\n"
                                   "      player_technologies:is_researched('plasma_cannon') or\n"
                                   "      player_technologies:status('plasma_rifle') ~=\n"
                                   "        defines.technology_status.researched or\n"
                                   "      not player_technologies:is_researched('plasma_rifle') or\n"
                                   "      player_technologies:status('plasma_torpedo') ~=\n"
                                   "        defines.technology_status.unavailable or\n"
                                   "      player_technologies:is_available('plasma_torpedo') or\n"
                                   "      player_technologies:field_of('plasma_cannon') ~= plasma_field or\n"
                                   "      player_technologies:field_of('phase_shifter') ~= nil or\n"
                                   "      #alternatives ~= #field_apps then\n"
                                   "    error('player technology state is invalid')\n"
                                   "  end\n"
                                   "  for index, application in ipairs(alternatives) do\n"
                                   "    if application ~= field_apps[index] then\n"
                                   "      error('player technology alternatives are not stable')\n"
                                   "    end\n"
                                   "  end\n"
                                   "  if pcall(function() return player_technologies:status('missing') end) or\n"
                                   "      pcall(function() return player_technologies:field_of(137) end) or\n"
                                   "      pcall(function() return player_technologies:alternatives('missing') end) or\n"
                                   "      player_technologies.make_available ~= nil or\n"
                                   "      player_technologies.make_unavailable ~= nil or\n"
                                   "      player_technologies.replace_initial_choice ~= nil or\n"
                                   "      pcall(function() player_technologies.status = nil end) or\n"
                                   "      pcall(function() defines.technology_status.researched = 3 end) then\n"
                                   "    error('player technology API accepted invalid access')\n"
                                   "  end\n"
                                   "  if pcall(function() plasma.field = fields[1] end) or\n"
                                   "      pcall(function() plasma_field.cost = 1 end) then\n"
                                   "    error('technology graph is mutable')\n"
                                   "  end\n"
                                   "  if defines.ship_special.augmented_engines == nil or\n"
                                   "      defines.ship_special.reinforced_hull == nil or\n"
                                   "      defines.ship_special.augmented_engines ==\n"
                                   "        defines.ship_special.reinforced_hull or\n"
                                   "      pcall(function() defines.ship_special.reinforced_hull = 0 end) then\n"
                                   "    error('ship special definitions are unavailable or mutable')\n"
                                   "  end\n"
                                   "  if prior_killer then\n"
                                   "    if prior_killer.kind ~= 'ship' or prior_killer.id ~= 0 or\n"
                                   "        not prior_killer.valid then\n"
                                   "      error('ship proxy did not retain stable identity')\n"
                                   "    end\n"
                                   "  end\n"
                                   "  local mutable = pcall(function() event.sequence = 0 end)\n"
                                   "  if mutable then error('event payload is mutable') end\n"
                                   "  if event.phase ~= 'combat' then error('wrong phase') end\n"
                                   "  if event.destroyed_ship.id ~= 1 or\n"
                                   "      event.destroyed_ship.owner.id ~= 1 or\n"
                                   "      event.destroyed_ship.cost ~= 200 or\n"
                                   "      event.destroyed_ship.name ~= 'Target' then\n"
                                   "    error('wrong destroyed ship record')\n"
                                   "  end\n"
                                   "  local owner = event.killer and event.killer.owner\n"
                                   "  if owner ~= game.players:get(0) then error('player identity mismatch') end\n"
                                   "  if owner and owner:has_trait('scavenger') then\n"
                                   "    storage.scavenged_ships = (storage.scavenged_ships or 0) + 1\n"
                                   "    owner:add_research(event.destroyed_ship.cost // 20 +\n"
                                   "      storage.scavenged_ships - 1)\n"
                                   "  end\n"
                                   "  prior_killer = event.killer\n"
                                   "end)\n");

    config::s_mod_manifest package;
    package.id = "scavenger";
    package.version_text = "1.0.0";
    package.has_lua_runtime = true;
    package.lua_runtime.api = 1;
    package.lua_runtime.storage_version = 1;
    std::vector<config::s_mod_manifest> packages = {package};
    orion2re::lua::s_lua_mod_limits limits;
    orion2re::lua::s_lua_registry registry;
    orion2re::lua::s_lua_mod_runtime_set* runtimes = nullptr;
    config::s_cfg_diagnostic diagnostic;
    REQUIRE(orion2re::lua::Stage_Mod_Runtimes(::game::current_state,
        &packages, &limits, &registry, &runtimes, &diagnostic));
    orion2re::lua::Commit_Mod_Runtimes(game::current_game, &runtimes);

    const orion2re::lua::s_lua_game_traits* traits =
        orion2re::lua::Get_Active_Game_Traits(::game::current_game);
    CHECK_FALSE(registry.prototype_identity.empty());
    REQUIRE(orion2re::lua::Get_Race_Trait_Prototype_Count(traits) == 1);
    orion2re::lua::s_lua_race_trait_prototype trait;
    REQUIRE(orion2re::lua::Find_Race_Trait_Prototype(
        traits, "scavenger", &trait));
    CHECK(trait.cost == 5);
    REQUIRE(orion2re::lua::game::Set_Player_Race_Trait(::game::current_game,
        game::id_player{0}, "scavenger", true));
    std::string load_diagnostic;
    CAPTURE(load_diagnostic);
    REQUIRE(orion2re::lua::Dispatch_Active_Loaded_Event(::game::current_game, &load_diagnostic));
    CHECK((game::current_state.players[0].research_accumulated == 0));

    MOX::combat_data[0].ship_id = game::id_ship{static_cast<uint32_t>(0)};
    MOX::combat_data[0].owner = factions::From_Legacy(0);
    strcpy(MOX::combat_data[0].name, "Hunter");
    MOX::combat_data[1].ship_id = game::id_ship{static_cast<uint32_t>(1)};
    MOX::combat_data[1].owner = factions::From_Legacy(1);
    strcpy(MOX::combat_data[1].name, "Target");
    test_ships::Rows(game::current_state)[1].d.cost = 200;

    const orion2re::lua::game::s_ship_destroyed_event event = {
        1,
        0,
        1,
    };
    orion2re::lua::game::Ship_Destroyed(game::current_game, &event);
    CHECK((game::current_state.players[0].research_accumulated == 10));
    orion2re::lua::game::Ship_Destroyed(game::current_game, &event);
    CHECK((game::current_state.players[0].research_accumulated == 21));

    Shutdown_Files_(&files);
}

TEST_CASE("race trait prototype registration rejects invalid definitions") {
    struct s_case {
        const char* prototype;
        const char* message;
    };
    const s_case cases[] = {
        {"{ id = 'Bad-Trait', cost = 1 }", "invalid race trait prototype ID"},
        {"{ id = 'scavenger', cost = 40000 }", "signed 16-bit range"},
    };
    for (const s_case& value : cases) {
        CAPTURE(value.prototype);
        s_package_files files;
        Initialize_Files_(&files);
        Write_File_(files, "main.lua", "prototypes.race_traits:add(" + std::string(value.prototype) + ")\n");
        config::s_mod_manifest package;
        package.id = "scavenger";
        package.version_text = "1.0.0";
        package.has_lua_runtime = true;
        package.lua_runtime.api = 1;
        package.lua_runtime.storage_version = 1;
        std::vector<config::s_mod_manifest> packages = {package};
        orion2re::lua::s_lua_mod_limits limits;
        orion2re::lua::s_lua_registry registry;
        orion2re::lua::s_lua_mod_runtime_set* runtimes = nullptr;
        config::s_cfg_diagnostic diagnostic;
        CHECK_FALSE(orion2re::lua::Stage_Mod_Runtimes(::game::current_state,
            &packages, &limits, &registry, &runtimes, &diagnostic));
        CHECK(diagnostic.message.find(value.message) != std::string::npos);
        orion2re::lua::Destroy_Mod_Runtime_Set(runtimes);
        Shutdown_Files_(&files);
    }
}

TEST_CASE("player technology mutations use existing callback capabilities") {
    TEST_LUA_GAME::Reset_();
    orion2re::lua::game::Reset_Semantic_State();
    game::current_state.players[0].tech_applications[TECH_APP_PLASMA_CANNON] =
        TECH_RESEARCH_STATUS_AVAILABLE;
    game::current_state.players[0].tech_applications[TECH_APP_PLASMA_RIFLE] =
        TECH_RESEARCH_STATUS_RESEARCHED;
    game::current_state.players[0].tech_applications[TECH_APP_PLASMA_WEB] =
        TECH_RESEARCH_STATUS_UNAVAILABLE;

    const orion2re::lua::s_lua_event_descriptor events[] = {
        {"test.read_only", 1},
        {"test.mutable", 1, orion2re::lua::LUA_GAME_STATE_MUTABLE},
        {"test.invalid_status", 1, orion2re::lua::LUA_GAME_STATE_MUTABLE},
        {"new_game.player_setup",
            1,
            orion2re::lua::LUA_GAME_STATE_PLAYER_SETUP_MUTABLE},
    };
    const char source[] =
        "events.on('test.read_only', function()\n"
        "  local technologies = game.players:get(0).technologies\n"
        "  if pcall(function()\n"
        "      technologies:set_available('plasma_cannon', false)\n"
        "    end) or pcall(function()\n"
        "      technologies:set_field_application(\n"
        "        'plasma_physics', 'plasma_web')\n"
        "    end) then\n"
        "    error('read-only callback mutated player technologies')\n"
        "  end\n"
        "end)\n"
        "events.on('test.mutable', function()\n"
        "  local technologies = game.players:get(0).technologies\n"
        "  technologies:set_available('phase_shifter', true)\n"
        "  technologies:set_field_application(\n"
        "    'plasma_physics', 'plasma_web')\n"
        "  if not technologies:is_available('phase_shifter') or\n"
        "      not technologies:is_available('plasma_web') or\n"
        "      technologies:is_available('plasma_cannon') then\n"
        "    error('technology mutation is not immediately visible')\n"
        "  end\n"
        "  local invalid = {\n"
        "    function() technologies:set_available('no_tech', true) end,\n"
        "    function() technologies:set_available('plasma_rifle', false) end,\n"
        "    function() technologies:set_available('plasma_web', 1) end,\n"
        "    function() technologies:replace_available(\n"
        "      'plasma_cannon', 'plasma_rifle', 'plasma_web', true) end,\n"
        "    function() technologies:set_field_application(\n"
        "      'plasma_physics', 'plasma_torpedo') end,\n"
        "  }\n"
        "  for _, operation in ipairs(invalid) do\n"
        "    if pcall(operation) then error('invalid technology mutation succeeded') end\n"
        "  end\n"
        "end)\n"
        "events.on('test.invalid_status', function()\n"
        "  local technologies = game.players:get(0).technologies\n"
        "  if pcall(function() technologies:set_field_application(\n"
        "      'plasma_physics', 'plasma_web') end) then\n"
        "    error('malformed technology status was accepted')\n"
        "  end\n"
        "end)\n"
        "events.on('new_game.player_setup', function()\n"
        "  local technologies = game.players:get(0).technologies\n"
        "  technologies:replace_available(\n"
        "    'plasma_cannon', 'plasma_rifle', 'plasma_web', true)\n"
        "  technologies:replace_available(\n"
        "    'plasma_rifle', 'plasma_cannon', 'plasma_web', false)\n"
        "  local invalid = {\n"
        "    function() technologies:replace_available(\n"
        "      'no_tech', 'plasma_rifle', 'plasma_web', true) end,\n"
        "    function() technologies:replace_available(\n"
        "      'plasma_cannon', 'plasma_cannon', 'plasma_web', true) end,\n"
        "  }\n"
        "  for _, operation in ipairs(invalid) do\n"
        "    if pcall(operation) then\n"
        "      error('invalid technology replacement succeeded')\n"
        "    end\n"
        "  end\n"
        "  technologies:set_status(\n"
        "    'phase_shifter', defines.technology_status.researched)\n"
        "  if technologies:status('phase_shifter') ~=\n"
        "      defines.technology_status.researched or\n"
        "      pcall(function() technologies:set_status('phase_shifter', 3) end) then\n"
        "    error('technology status conversion failed')\n"
        "  end\n"
        "end)\n";
    orion2re::lua::s_lua_mod_limits limits;
    orion2re::lua::s_lua_result result;
    orion2re::lua::s_lua_mod_runtime* runtime = nullptr;
    REQUIRE(orion2re::lua::Create_Mod_Runtime("technology_mutation",
        "1.0.0",
        source,
        sizeof(source) - 1,
        "mods/technology_mutation/main.lua",
        sizeof(source) - 1,
        events,
        std::size(events),
        nullptr,
        0,
        &limits,
        &runtime,
        &result));

    CAPTURE(result.diagnostic);
    REQUIRE(orion2re::lua::Dispatch_Mod_Event(
        runtime, "test.read_only", nullptr, nullptr, &result, nullptr, &game::current_state));
    CHECK(game::current_state.players[0].tech_applications[TECH_APP_PLASMA_CANNON] ==
        TECH_RESEARCH_STATUS_AVAILABLE);
    game::current_state.players[0].tech_applications[TECH_APP_PLASMA_CANNON] = 2;
    REQUIRE(orion2re::lua::Dispatch_Mod_Event(
        runtime, "test.invalid_status", nullptr, nullptr, &result, nullptr, &game::current_state));
    CHECK(game::current_state.players[0].tech_applications[TECH_APP_PLASMA_WEB] ==
        TECH_RESEARCH_STATUS_UNAVAILABLE);
    game::current_state.players[0].tech_applications[TECH_APP_PLASMA_CANNON] =
        TECH_RESEARCH_STATUS_AVAILABLE;
    REQUIRE(orion2re::lua::Dispatch_Mod_Event(
        runtime, "test.mutable", nullptr, nullptr, &result, nullptr, &game::current_state));
    CHECK(game::current_state.players[0].tech_applications[TECH_APP_PHASE_SHIFTER] ==
        TECH_RESEARCH_STATUS_AVAILABLE);
    CHECK(game::current_state.players[0].tech_applications[TECH_APP_PLASMA_CANNON] ==
        TECH_RESEARCH_STATUS_UNAVAILABLE);
    CHECK(game::current_state.players[0].tech_applications[TECH_APP_PLASMA_RIFLE] ==
        TECH_RESEARCH_STATUS_RESEARCHED);
    CHECK(game::current_state.players[0].tech_applications[TECH_APP_PLASMA_WEB] ==
        TECH_RESEARCH_STATUS_AVAILABLE);
    game::current_state.players[0].tech_applications[TECH_APP_PLASMA_CANNON] =
        TECH_RESEARCH_STATUS_AVAILABLE;
    game::current_state.players[0].tech_applications[TECH_APP_PLASMA_RIFLE] =
        TECH_RESEARCH_STATUS_RESEARCHED;
    game::current_state.players[0].tech_applications[TECH_APP_PLASMA_WEB] =
        TECH_RESEARCH_STATUS_RESEARCHED;
    REQUIRE(orion2re::lua::Dispatch_Mod_Event(
        runtime, "new_game.player_setup", nullptr, nullptr, &result, nullptr, &game::current_state));
    CHECK(game::current_state.players[0].tech_applications[TECH_APP_PLASMA_RIFLE] ==
        TECH_RESEARCH_STATUS_UNAVAILABLE);
    CHECK(game::current_state.players[0].tech_applications[TECH_APP_PLASMA_WEB] ==
        TECH_RESEARCH_STATUS_AVAILABLE);
    CHECK(game::current_state.players[0].tech_applications[TECH_APP_PLASMA_CANNON] ==
        TECH_RESEARCH_STATUS_UNAVAILABLE);
    CHECK(game::current_state.players[0].tech_applications[TECH_APP_PHASE_SHIFTER] ==
        TECH_RESEARCH_STATUS_RESEARCHED);
    orion2re::lua::Destroy_Mod_Runtime(runtime);
}

TEST_CASE("new game player setup dispatches a mutable player ID event") {
    TEST_LUA_GAME::Reset_();
    orion2re::lua::game::Reset_Semantic_State();
    game::current_state.players[0].tech_applications[TECH_APP_PLASMA_CANNON] =
        TECH_RESEARCH_STATUS_AVAILABLE;
    game::current_state.players[1].tech_applications[TECH_APP_PHASE_SHIFTER] =
        TECH_RESEARCH_STATUS_UNAVAILABLE;

    s_package_files files;
    Initialize_Files_(&files);
    // clang-format off
    Write_File_(files, "main.lua",
        "events.on('new_game.player_setup', function(event)\n"
        "  if getmetatable(event) ~= 'immutable Lua event object' or\n"
        "      event.player_id == nil or event.extra ~= nil or\n"
        "      pcall(function() event.player_id = 7 end) then\n"
        "    error('invalid player setup payload')\n"
        "  end\n"
        "  local technologies = game.players:get(event.player_id).technologies\n"
        "  if event.player_id == 0 then\n"
        "    technologies:set_field_application(\n"
        "      'plasma_physics', 'plasma_web')\n"
        "  elseif event.player_id == 1 then\n"
        "    technologies:set_available('phase_shifter', true)\n"
        "  else\n"
        "    error('unexpected player ID')\n"
        "  end\n"
        "end)\n");
    // clang-format on
    config::s_mod_manifest package;
    package.id = "scavenger";
    package.version_text = "1.0.0";
    package.has_lua_runtime = true;
    package.lua_runtime.api = 1;
    package.lua_runtime.storage_version = 1;
    std::vector<config::s_mod_manifest> packages = {package};
    orion2re::lua::s_lua_mod_limits limits;
    orion2re::lua::s_lua_registry registry;
    orion2re::lua::s_lua_mod_runtime_set* runtimes = nullptr;
    config::s_cfg_diagnostic diagnostic;
    REQUIRE(orion2re::lua::Stage_Mod_Runtimes(::game::current_state,
        &packages, &limits, &registry, &runtimes, &diagnostic));
    orion2re::lua::Commit_Mod_Runtimes(game::current_game, &runtimes);

    const orion2re::lua::game::s_player_setup_event first = {game::id_player{0}};
    const orion2re::lua::game::s_player_setup_event second = {game::id_player{1}};
    orion2re::lua::game::Player_Setup(game::current_game, &first);
    orion2re::lua::game::Player_Setup(game::current_game, &second);
    CHECK(game::current_state.players[0].tech_applications[TECH_APP_PLASMA_CANNON] ==
        TECH_RESEARCH_STATUS_UNAVAILABLE);
    CHECK(game::current_state.players[0].tech_applications[TECH_APP_PLASMA_WEB] ==
        TECH_RESEARCH_STATUS_AVAILABLE);
    CHECK(game::current_state.players[1].tech_applications[TECH_APP_PHASE_SHIFTER] ==
        TECH_RESEARCH_STATUS_AVAILABLE);

    MOX::game_type = 3;
    game::current_state.players[0].tech_applications[TECH_APP_PLASMA_CANNON] =
        TECH_RESEARCH_STATUS_AVAILABLE;
    {
        orion2re::lua::game::s_network_new_game_host_scope host_setup;
        orion2re::lua::game::Player_Setup(game::current_game, &first);
    }
    CHECK(game::current_state.players[0].tech_applications[TECH_APP_PLASMA_CANNON] ==
        TECH_RESEARCH_STATUS_UNAVAILABLE);
    CHECK(game::current_state.players[0].tech_applications[TECH_APP_PLASMA_WEB] ==
        TECH_RESEARCH_STATUS_AVAILABLE);
    game::current_state.players[0].tech_applications[TECH_APP_PLASMA_CANNON] =
        TECH_RESEARCH_STATUS_AVAILABLE;
    game::current_state.players[0].tech_applications[TECH_APP_PLASMA_WEB] =
        TECH_RESEARCH_STATUS_UNAVAILABLE;
    orion2re::lua::game::Player_Setup(game::current_game, &first);
    CHECK(game::current_state.players[0].tech_applications[TECH_APP_PLASMA_CANNON] ==
        TECH_RESEARCH_STATUS_AVAILABLE);
    CHECK(game::current_state.players[0].tech_applications[TECH_APP_PLASMA_WEB] ==
        TECH_RESEARCH_STATUS_UNAVAILABLE);
    Shutdown_Files_(&files);
}

TEST_CASE("planet mutation requires a staged home-system callback") {
    TEST_LUA_GAME::Reset_();
    orion2re::lua::game::Reset_Semantic_State();
    s_package_files files;
    Initialize_Files_(&files);
    Write_File_(files, "main.lua", "events.on('new_game.player_setup', function(event)\n"
                                   "  local planet = game.players:get(event.player_id).home_planet\n"
                                   "  if pcall(function() planet.size = defines.planet_size.huge end) or\n"
                                   "      pcall(function() planet.climate = defines.climate.gaia end) or\n"
                                   "      pcall(function() planet:set_special(\n"
                                   "        defines.planet_special.gold_deposits) end) then\n"
                                   "    error('planet mutation escaped staged home-system setup')\n"
                                   "  end\n"
                                   "end)\n");
    config::s_mod_manifest package;
    package.id = "scavenger";
    package.version_text = "1.0.0";
    package.has_lua_runtime = true;
    package.lua_runtime.api = 1;
    package.lua_runtime.storage_version = 1;
    std::vector<config::s_mod_manifest> packages = {package};
    orion2re::lua::s_lua_mod_limits limits;
    orion2re::lua::s_lua_registry registry;
    orion2re::lua::s_lua_mod_runtime_set* runtimes = nullptr;
    config::s_cfg_diagnostic diagnostic;
    REQUIRE(orion2re::lua::Stage_Mod_Runtimes(::game::current_state,
        &packages, &limits, &registry, &runtimes, &diagnostic));
    orion2re::lua::Commit_Mod_Runtimes(game::current_game, &runtimes);

    const orion2re::lua::game::s_player_setup_event event = {game::id_player{0}};
    orion2re::lua::game::Player_Setup(game::current_game, &event);
    CHECK(test_planets::Record(0).size == PLANET_SIZE_MEDIUM);
    CHECK(test_planets::Record(0).climate == PLANET_CLIMATE_TERRAN);
    CHECK(test_planets::Record(0).planet_special == SYSTEM_SPECIAL_NO_SPECIAL);
    Shutdown_Files_(&files);
}

TEST_CASE("home-system planet mutations validate semantic operations") {
    TEST_LUA_GAME::Reset_();
    orion2re::lua::game::Reset_Semantic_State();
    s_package_files files;
    Initialize_Files_(&files);
    Write_File_(files, "main.lua", "events.on('new_game.home_system_generated', function(event)\n"
                                   "  local player = game.players:get(event.player_id)\n"
                                   "  local planet = player.home_planet\n"
                                   "  local system = game.systems:get(event.system_id)\n"
                                   "  assert(system.name == 'Draft' and system == player.home_system)\n"
                                   "  if pcall(function() planet.size = 5 end) or\n"
                                   "      pcall(function() planet.climate = 10 end) or\n"
                                   "      pcall(function() planet.food_base = 6 end) or\n"
                                   "      pcall(function() planet:set_special(\n"
                                   "        defines.planet_special.space_debris) end) or\n"
                                   "      pcall(function() player.technologies:set_available(\n"
                                   "        'plasma_cannon', true) end) then\n"
                                   "    error('invalid home-system mutation was accepted')\n"
                                   "  end\n"
                                   "  planet.size = defines.planet_size.huge\n"
                                   "  planet:set_special(defines.planet_special.gold_deposits)\n"
                                   "end)\n"
                                   "events.on('planet.generated', function(event)\n"
                                   "  local planet = game.planets:get(event.planet_id)\n"
                                   "  assert(planet.size == defines.planet_size.huge and planet.system.name == 'Draft')\n"
                                   "  planet.climate = defines.climate.gaia\n"
                                   "end)\n");
    config::s_mod_manifest package;
    package.id = "scavenger";
    package.version_text = "1.0.0";
    package.has_lua_runtime = true;
    package.lua_runtime.api = 1;
    package.lua_runtime.storage_version = 1;
    std::vector<config::s_mod_manifest> packages = {package};
    orion2re::lua::s_lua_mod_limits limits;
    orion2re::lua::s_lua_registry registry;
    orion2re::lua::s_lua_mod_runtime_set* runtimes = nullptr;
    config::s_cfg_diagnostic diagnostic;
    REQUIRE(orion2re::lua::Stage_Mod_Runtimes(::game::current_state,
        &packages, &limits, &registry, &runtimes, &diagnostic));
    orion2re::lua::Commit_Mod_Runtimes(game::current_game, &runtimes);

    game::current_state.players[0].tech_applications[TECH_APP_PLASMA_CANNON] =
        TECH_RESEARCH_STATUS_UNAVAILABLE;
    auto candidate = std::make_unique<game::s_game_state>(game::current_state);
    const auto home = candidate->players[0].home_planet_id;
    const auto star = candidate->planets.at(home).star_id;
    strlcpy(candidate->stars.at(star).name, "Draft", sizeof(candidate->stars.at(star).name));
    const auto live_special = game::current_state.stars.at(star).system_special;
    candidate->stars.at(star).system_special = SYSTEM_SPECIAL_NO_SPECIAL;
    for (const auto id : candidate->stars.at(star).orbit_planet_ids) {
        if (id != game::NO_PLANET) candidate->planets.at(id).planet_special = SYSTEM_SPECIAL_NO_SPECIAL;
    }
    const orion2re::lua::game::s_home_system_generated_event event = {game::id_player{0}, 0};
    orion2re::lua::game::Home_System_Generated(game::current_game, *candidate, &event);
    const orion2re::lua::game::s_planet_generated_event planet_event{home};
    orion2re::lua::game::Planet_Generated(game::current_game, *candidate, &planet_event);
    CHECK(candidate->planets.at(home).size == PLANET_SIZE_HUGE);
    CHECK(candidate->planets.at(home).climate == PLANET_CLIMATE_GAIA);
    CHECK(candidate->planets.at(home).planet_special == SYSTEM_SPECIAL_GOLD_DEPOSITS);
    CHECK(candidate->stars.at(star).system_special == SYSTEM_SPECIAL_GOLD_DEPOSITS);
    CHECK(game::current_state.stars.at(star).system_special == live_special);
    CHECK(test_planets::Record(0).size == PLANET_SIZE_MEDIUM);
    CHECK(test_planets::Record(0).climate == PLANET_CLIMATE_TERRAN);
    CHECK(test_planets::Record(0).planet_special == SYSTEM_SPECIAL_NO_SPECIAL);
    CHECK(game::current_state.players[0].tech_applications[TECH_APP_PLASMA_CANNON] ==
        TECH_RESEARCH_STATUS_UNAVAILABLE);
    Shutdown_Files_(&files);
}

TEST_CASE("prepared star name lookup reads only the supplied generation") {
    auto first = std::make_unique<MAPGEN::s_map_generation>();
    auto second = std::make_unique<MAPGEN::s_map_generation>();
    TEST_LUA_GAME::Prepare_Names_(*first);
    char name[15] = {};
    CHECK_FALSE(MAPGEN::Copy_Generated_Star_Name(*second, 0, name, sizeof(name)));
    REQUIRE(MAPGEN::Copy_Generated_Star_Name(*first, 0, name, sizeof(name)));
    CHECK(std::string(name) == "Star 0");
    std::strcpy(second->names[0].data(), "Other Star");
    second->names_ready = true;
    REQUIRE(MAPGEN::Copy_Generated_Star_Name(*second, 0, name, sizeof(name)));
    CHECK(std::string(name) == "Other Star");
    REQUIRE(MAPGEN::Copy_Generated_Star_Name(*first, 0, name, sizeof(name)));
    CHECK(std::string(name) == "Star 0");
}

TEST_CASE("stable game collections honor callback capabilities") {
    TEST_LUA_GAME::Reset_();
    orion2re::lua::game::Reset_Semantic_State();
    const orion2re::lua::s_lua_event_descriptor events[] = {
        {"game.loaded", 1},
        {"test.invalid_counts", 1},
        {"test.invalid_player", 1},
        {"test.invalid_player_technology", 1},
        {"test.invalid_player_technology_field", 1},
        {"test.invalid_technology", 1},
        {"test.invalid_technology_field", 1},
        {"test.mutable", 1, orion2re::lua::LUA_GAME_STATE_MUTABLE},
        {"test.topology_valid", 1},
        {"test.topology", 1},
    };
    const orion2re::lua::s_lua_rule_descriptor rules[] = {
        {"test.value", 1},
    };
    const char source[] =
        "events.on('game.loaded', function()\n"
        "  if #game.players:all() ~= 2 or game.players:get(0).id ~= 0 then\n"
        "    error('read-only collection access failed')\n"
        "  end\n"
        "  if pcall(function() game.players:get(0):add_research(1) end) then\n"
        "    error('loaded event mutated player state')\n"
        "  end\n"
        "end)\n"
        "events.on('test.invalid_player_technology', function()\n"
        "  local technologies = game.players:get(0).technologies\n"
        "  local status_ok = pcall(function()\n"
        "    return technologies:status('plasma_cannon')\n"
        "  end)\n"
        "  local available_ok = pcall(function()\n"
        "    return technologies:is_available('plasma_cannon')\n"
        "  end)\n"
        "  local researched_ok = pcall(function()\n"
        "    return technologies:is_researched('plasma_cannon')\n"
        "  end)\n"
        "  local field_ok = pcall(function()\n"
        "    return technologies:field_of('plasma_cannon')\n"
        "  end)\n"
        "  local alternatives_ok = pcall(function()\n"
        "    return technologies:alternatives('plasma_physics')\n"
        "  end)\n"
        "  if status_ok or available_ok or researched_ok or field_ok or\n"
        "      alternatives_ok then\n"
        "    error('invalid player technology state was accepted')\n"
        "  end\n"
        "end)\n"
        "events.on('test.invalid_counts', function()\n"
        "  local collections = {\n"
        "    game.players, game.ships, game.planets, game.systems,\n"
        "  }\n"
        "  for _, collection in ipairs(collections) do\n"
        "    if collection:get(0) ~= nil or\n"
        "        pcall(function() collection:all() end) then\n"
        "      error('invalid native collection count was accepted')\n"
        "    end\n"
        "  end\n"
        "end)\n"
        "events.on('test.invalid_player', function()\n"
        "  local player = game.players:get(0)\n"
        "  local government_ok = pcall(function() return player.government end)\n"
        "  local planet_ok = pcall(function() return player.home_planet end)\n"
        "  local system_ok = pcall(function() return player.home_system end)\n"
        "  if government_ok or planet_ok or system_ok then\n"
        "    error('invalid native player relationship was accepted')\n"
        "  end\n"
        "end)\n"
        "events.on('test.invalid_player_technology_field', function()\n"
        "  local technologies = game.players:get(0).technologies\n"
        "  local field_ok = pcall(function()\n"
        "    return technologies:field_of('plasma_cannon')\n"
        "  end)\n"
        "  local alternatives_ok = pcall(function()\n"
        "    return technologies:alternatives('plasma_physics')\n"
        "  end)\n"
        "  if field_ok or alternatives_ok then\n"
        "    error('invalid player technology field status was accepted')\n"
        "  end\n"
        "end)\n"
        "events.on('test.invalid_technology', function()\n"
        "  local application_missing =\n"
        "    game.technology.applications:get('plasma_cannon') == nil\n"
        "  local applications_ok =\n"
        "    pcall(function() return game.technology.applications:all() end)\n"
        "  local next_ok = pcall(function()\n"
        "    return game.technology.fields:get('plasma_physics').next\n"
        "  end)\n"
        "  if not application_missing or applications_ok or next_ok then\n"
        "    error('invalid native technology state was accepted')\n"
        "  end\n"
        "end)\n"
        "events.on('test.invalid_technology_field', function()\n"
        "  local technology = game.technology\n"
        "  local application_field_ok = pcall(function()\n"
        "    return technology.applications:get('plasma_cannon').field\n"
        "  end)\n"
        "  local previous_ok = pcall(function()\n"
        "    return technology.fields:get('plasma_physics').previous\n"
        "  end)\n"
        "  local starting_ok = pcall(function()\n"
        "    return technology.known_fields:all()\n"
        "  end)\n"
        "  local membership_ok = pcall(function()\n"
        "    return technology.fields:get('plasma_physics').applications:all()\n"
        "  end)\n"
        "  if application_field_ok or previous_ok or starting_ok or membership_ok then\n"
        "    error('invalid technology field relationship was accepted')\n"
        "  end\n"
        "end)\n"
        "events.on('test.mutable', function() game = {} end)\n"
        "rules.modify('test.value', function(context, value)\n"
        "  if game.players:get(0).id ~= 0 then error('rule read failed') end\n"
        "  if game.planets:get(0).system ~= game.systems:get(0) then\n"
        "    error('rule planet read failed')\n"
        "  end\n"
        "  if pcall(function() game.players:get(0):add_research(1) end) then\n"
        "    error('rule mutated player state')\n"
        "  end\n"
        "  return value\n"
        "end)\n"
        "local retained_planet\n"
        "local retained_player\n"
        "local retained_home\n"
        "local retained_system\n"
        "events.on('test.topology_valid', function()\n"
        "  if not retained_planet or not retained_planet.valid or\n"
        "      not retained_system.valid or not retained_player.valid or\n"
        "      retained_home ~= retained_player.home_planet then\n"
        "    error('topology reference unexpectedly expired')\n"
        "  end\n"
        "end)\n"
        "events.on('test.topology', function()\n"
        "  if not retained_planet then\n"
        "    retained_planet = game.planets:get(0)\n"
        "    retained_player = game.players:get(0)\n"
        "    retained_home = retained_player.home_planet\n"
        "    retained_system = game.systems:get(0)\n"
        "    return\n"
        "  end\n"
        "  if retained_planet.valid or retained_system.valid or\n"
        "      retained_home.valid or not retained_player.valid then\n"
        "    error('retained topology reference did not expire')\n"
        "  end\n"
        "  if retained_player.home_planet ~= game.planets:get(0) or\n"
        "      retained_player.home_system ~= game.systems:get(0) then\n"
        "    error('player did not resolve the replacement topology')\n"
        "  end\n"
        "  if retained_planet == game.planets:get(0) or\n"
        "      retained_system == game.systems:get(0) then\n"
        "    error('retained topology reference silently retargeted')\n"
        "  end\n"
        "  if pcall(function() return retained_planet.size end) or\n"
        "      pcall(function() return retained_system.x end) then\n"
        "    error('expired topology reference remained readable')\n"
        "  end\n"
        "end)\n";
    orion2re::lua::s_lua_mod_limits limits;
    orion2re::lua::s_lua_result result;
    orion2re::lua::s_lua_mod_runtime* runtime = nullptr;
    REQUIRE(orion2re::lua::Create_Mod_Runtime(
        "collections",
        "1.0.0",
        source,
        sizeof(source) - 1,
        "mods/collections/main.lua",
        sizeof(source) - 1,
        events,
        std::size(events),
        rules,
        std::size(rules),
        &limits,
        &runtime,
        &result));

    REQUIRE(orion2re::lua::Dispatch_Mod_Event(
        runtime, "game.loaded", nullptr, nullptr, &result, nullptr, &game::current_state));
    CHECK((game::current_state.players[0].research_accumulated == 0));

    REQUIRE(orion2re::lua::Dispatch_Mod_Event(
        runtime, "test.topology", nullptr, nullptr, &result, nullptr, &game::current_state));
    orion2re::lua::game::s_semantic_state_replacement replacement;
    orion2re::lua::game::Begin_Semantic_State_Replacement(&replacement);
    orion2re::lua::game::Abort_Semantic_State_Replacement(&replacement);
    REQUIRE(orion2re::lua::Dispatch_Mod_Event(
        runtime, "test.topology_valid", nullptr, nullptr, &result, nullptr, &game::current_state));
    orion2re::lua::game::Begin_Semantic_State_Replacement(&replacement);
    orion2re::lua::game::Commit_Semantic_State_Replacement(&replacement);
    REQUIRE(orion2re::lua::Dispatch_Mod_Event(
        runtime, "test.topology", nullptr, nullptr, &result, nullptr, &game::current_state));

    std::int64_t value = 7;
    CAPTURE(result.diagnostic);
    REQUIRE(orion2re::lua::Dispatch_Mod_Rule(runtime,
        "test.value",
        Build_Empty_Context_,
        nullptr,
        0,
        10,
        &value,
        &result, nullptr, &game::current_state));
    CHECK(value == 7);
    CHECK((game::current_state.players[0].research_accumulated == 0));

    CHECK_FALSE(orion2re::lua::Dispatch_Mod_Event(
        runtime, "test.mutable", nullptr, nullptr, &result, nullptr, &game::current_state));
    CHECK(result.diagnostic.find("replaced the engine-owned game root") !=
        std::string::npos);
    REQUIRE(orion2re::lua::Dispatch_Mod_Event(
        runtime, "game.loaded", nullptr, nullptr, &result, nullptr, &game::current_state));

    game::current_state.player_count = MAX_PLAYERS + 1;
    ship_slots::Resize(game::current_state, MAX_SHIPS + 1);
    test_planets::Resize_Dense(MAX_PLANETS + 1);
    test_stars::Resize(MAX_STARS + 1);
    REQUIRE(orion2re::lua::Dispatch_Mod_Event(
        runtime, "test.invalid_counts", nullptr, nullptr, &result, nullptr, &game::current_state));
    game::current_state.player_count = 2;
    ship_slots::Resize(game::current_state, 2);
    test_planets::Resize_Dense(3);
    test_stars::Resize(2);

    game::current_state.players[0].traits[TRAIT_CURRENT_GOVERNMENT] = GOVERNMENT_COUNT;
    game::current_state.players[0].home_planet_id = game::id_planet{99};
    REQUIRE(orion2re::lua::Dispatch_Mod_Event(
        runtime, "test.invalid_player", nullptr, nullptr, &result, nullptr, &game::current_state));
    game::current_state.players[0].traits[TRAIT_CURRENT_GOVERNMENT] =
        GOVERNMENT_DEMOCRACY;
    game::current_state.players[0].home_planet_id = game::id_planet{0};

    game::current_state.players[0].tech_applications[TECH_APP_PLASMA_CANNON] = 2;
    TECHDATA::technology_applications[TECH_APP_PLASMA_CANNON]
        .tech_field_id = TECH_FIELD_COUNT;
    REQUIRE(orion2re::lua::Dispatch_Mod_Event(runtime,
        "test.invalid_player_technology",
        nullptr,
        nullptr,
        &result, nullptr, &game::current_state));
    game::current_state.players[0].tech_applications[TECH_APP_PLASMA_CANNON] =
        TECH_RESEARCH_STATUS_UNAVAILABLE;
    TECHDATA::technology_applications[TECH_APP_PLASMA_CANNON]
        .tech_field_id = TECH_FIELD_PLASMA_PHYSICS;

    game::current_state.players[0].tech_fields[TECH_FIELD_PLASMA_PHYSICS] = 4;
    REQUIRE(orion2re::lua::Dispatch_Mod_Event(runtime,
        "test.invalid_player_technology_field",
        nullptr,
        nullptr,
        &result, nullptr, &game::current_state));
    game::current_state.players[0].tech_fields[TECH_FIELD_PLASMA_PHYSICS] = 0;

    TECHDATA::technology_applications[137].tech_app_id = 0;
    TECHDATA::technology_fields[59].next_field_id = TECH_FIELD_COUNT;
    REQUIRE(orion2re::lua::Dispatch_Mod_Event(
        runtime, "test.invalid_technology", nullptr, nullptr, &result, nullptr, &game::current_state));
    TECHDATA::technology_applications[137].tech_app_id = 137;
    TECHDATA::technology_fields[59].next_field_id = 51;

    const std::int16_t prior_application_fields[] = {
        TECHDATA::technology_applications[0].tech_field_id,
        TECHDATA::technology_applications[1].tech_field_id,
        TECHDATA::technology_applications[2].tech_field_id,
        TECHDATA::technology_applications[3].tech_field_id,
        TECHDATA::technology_applications[4].tech_field_id,
    };
    const std::int16_t prior_starting_field =
        TECHDATA::starting_tech_field_ids[0];
    const std::int16_t prior_previous_field =
        TECHDATA::technology_fields[59].prev_field_id;
    TECHDATA::technology_applications[137].tech_field_id = TECH_FIELD_COUNT;
    TECHDATA::technology_fields[59].prev_field_id = TECH_FIELD_COUNT;
    TECHDATA::starting_tech_field_ids[0] = TECH_FIELD_COUNT;
    for (std::int16_t application_id = 0; application_id < 5;
         ++application_id) {
        TECHDATA::technology_applications[application_id].tech_field_id = 59;
    }
    REQUIRE(orion2re::lua::Dispatch_Mod_Event(
        runtime, "test.invalid_technology_field", nullptr, nullptr, &result, nullptr, &game::current_state));
    TECHDATA::technology_applications[137].tech_field_id = 59;
    TECHDATA::technology_fields[59].prev_field_id = prior_previous_field;
    TECHDATA::starting_tech_field_ids[0] = prior_starting_field;
    for (std::int16_t application_id = 0; application_id < 5;
         ++application_id) {
        TECHDATA::technology_applications[application_id].tech_field_id =
            prior_application_fields[application_id];
    }

    orion2re::lua::Destroy_Mod_Runtime(runtime);
}

TEST_CASE("Lua ship handles expire on committed world replacement but not rollback") {
    TEST_LUA_GAME::Reset_();
    namespace lua_game = orion2re::lua::game;
    namespace handles = lua_game::internal;
    lua_game::Reset_Semantic_State();
    auto& state = game::current_state;
    const game::id_ship key{90000};
    test_ships::Rows(state).Replace_Row(0, s_ship_data{.id = key});
    state.next_ship_id = key.id + 1;

    With_Lua_World(state, [&](lua_State* lua) {
    handles::Create_Ship_Metatables(lua);
    handles::Push_Ship(lua, 0);
    const auto valid = [&](int index) {
        lua_getfield(lua, index, "valid");
        const bool result = lua_toboolean(lua, -1);
        lua_pop(lua, 1);
        return result;
    };
    REQUIRE(valid(1));
    test_ships::Rows(state).Swap_Rows(0, 1);
    REQUIRE(valid(1));
    handles::Push_Ship(lua, 1);
    CHECK(lua_compare(lua, 1, 2, LUA_OPEQ));
    lua_pop(lua, 1);
    test_ships::Rows(state).Swap_Rows(0, 1);

    const auto* adapter = orion2re::lua::Get_Game_Storage_Reference_Adapter();
    orion2re::lua::s_lua_storage_reference saved;
    std::string diagnostic;
    REQUIRE(adapter->read(lua, 1, &saved, &diagnostic) == orion2re::lua::LUA_STORAGE_REFERENCE_OK);
    CHECK(saved.id == key.id);
    CHECK(saved.generation == 0);

    lua_game::s_semantic_state_replacement replacement;
    lua_game::Begin_Semantic_State_Replacement(&replacement);
    CHECK_FALSE(valid(1));
    REQUIRE(adapter->write(lua, &saved, &diagnostic));
    REQUIRE(valid(2));
    lua_game::Abort_Semantic_State_Replacement(&replacement);
    CHECK(valid(1));
    CHECK_FALSE(valid(2));

    lua_game::Begin_Semantic_State_Replacement(&replacement);
    test_ships::Rows(state).Replace_Row(0, s_ship_data{.x = 42, .id = key});
    REQUIRE(adapter->write(lua, &saved, &diagnostic));
    lua_game::Commit_Semantic_State_Replacement(&replacement);
    CHECK_FALSE(valid(1));
    CHECK_FALSE(valid(2));
    CHECK_FALSE(lua_compare(lua, 1, 3, LUA_OPEQ));
    REQUIRE(valid(3));
    REQUIRE(adapter->read(lua, 1, &saved, &diagnostic) == orion2re::lua::LUA_STORAGE_REFERENCE_OK);
    CHECK(saved.id == game::NO_SHIP.id);
    CHECK(saved.generation == 0);
    lua_newtable(lua);
    lua_pushvalue(lua, 1);
    lua_setfield(lua, -2, "expired");
    const orion2re::lua::s_lua_storage_limits limits;
    std::vector<uint8_t> bytes;
    REQUIRE(orion2re::lua::Serialize_Storage_With_References(lua, -1, &limits, adapter, &bytes, &diagnostic));
    lua_pop(lua, 1);
    REQUIRE(orion2re::lua::Deserialize_Storage_With_References(lua, bytes.data(), bytes.size(), &limits, adapter, &diagnostic));
    lua_getfield(lua, -1, "expired");
    CHECK_FALSE(valid(lua_gettop(lua)));
    CHECK(valid(3)); // The live hull has the same key as the expired handle originally had.
    test_ships::Rows(state).Set_Key_At_Row(0, game::id_ship{90001});
    CHECK_FALSE(valid(3));
    });
}

TEST_CASE("legacy stored ship references bind once after checking the saved generation") {
    TEST_LUA_GAME::Reset_();
    namespace lua_game = orion2re::lua::game;
    lua_game::Reset_Semantic_State();
    lua_game::Restore_Legacy_Ship_Generations(game::current_state);
    auto& state = game::current_state;
    const game::id_ship original{90000};
    test_ships::Rows(state).Set_Key_At_Row(0, original);
    state.next_ship_id = original.id + 1;
    With_Lua_World(state, [&](lua_State* lua) {
    lua_game::internal::Push_Stored_Ship(lua, int16_t{0}, uint64_t{1});
    lua_game::internal::Push_Stored_Ship(lua, int16_t{0}, uint64_t{2});
    const auto valid = [&](int index) {
        lua_getfield(lua, index, "valid");
        const bool result = lua_toboolean(lua, -1);
        lua_pop(lua, 1);
        return result;
    };
    REQUIRE(valid(1));
    CHECK_FALSE(valid(2));
    REQUIRE(lua_game::Advance_Ship_Generation(game::current_state, 0));
    test_ships::Rows(state).Swap_Rows(0, 1);
    CHECK(valid(1));
    CHECK_FALSE(valid(2));
    auto* adapter = orion2re::lua::Get_Game_Storage_Reference_Adapter();
    orion2re::lua::s_lua_storage_reference saved;
    std::string diagnostic;
    REQUIRE(adapter->read(lua, 1, &saved, &diagnostic) == orion2re::lua::LUA_STORAGE_REFERENCE_OK);
    CHECK(saved.id == original.id);
    CHECK(saved.generation == 0);
    test_ships::Rows(state).Set_Key_At_Row(1, game::Allocate_Ship_Id(state));
    CHECK_FALSE(valid(1));
    CHECK_FALSE(valid(2));
    });
}

TEST_CASE("stored keyed ship references survive recreation and expire on slot reuse") {
    TEST_LUA_GAME::Reset_();
    orion2re::lua::game::Reset_Semantic_State();
    orion2re::lua::game::Restore_Legacy_Ship_Generations(game::current_state);
    s_package_files files;
    Initialize_Files_(&files);
    Write_File_(files, "main.lua", "events.on('ship.destroyed', function(event)\n"
                                   "  if not storage.ship then\n"
                                   "    if game.ships:get(0) ~= event.killer then error('lookup identity mismatch') end\n"
                                   "    storage.ship = event.killer\n"
                                   "  elseif storage.ship.kind ~= 'ship' or storage.ship.id ~= 0 then\n"
                                   "    error('stored ship identity changed')\n"
                                   "  elseif storage.ship.valid then\n"
                                   "    if storage.ship ~= game.ships:get(0) then error('restored identity mismatch') end\n"
                                   "    storage.ship.owner:add_research(3)\n"
                                   "  else\n"
                                   "    if storage.ship == game.ships:get(0) then error('reused slot retained identity') end\n"
                                   "    local live = pcall(function() return storage.ship.owner end)\n"
                                   "    if live then error('expired ship reference remained usable') end\n"
                                   "    event.killer.owner:add_research(7)\n"
                                   "  end\n"
                                   "end)\n");

    config::s_mod_manifest package;
    package.id = "scavenger";
    package.version_text = "1.0.0";
    package.has_lua_runtime = true;
    package.lua_runtime.api = 1;
    package.lua_runtime.storage_version = 1;
    std::vector<config::s_mod_manifest> packages = {package};
    orion2re::lua::s_lua_mod_limits limits;
    orion2re::lua::s_lua_registry registry;
    orion2re::lua::s_lua_mod_runtime_set* runtimes = nullptr;
    config::s_cfg_diagnostic diagnostic;
    REQUIRE(orion2re::lua::Stage_Mod_Runtimes(::game::current_state,
        &packages, &limits, &registry, &runtimes, &diagnostic));
    registry.packages_high_to_low_priority.push_back(
        {"scavenger", "1.0.0"});
    orion2re::lua::Commit_Registry(game::current_game, &registry);
    orion2re::lua::Commit_Mod_Runtimes(game::current_game, &runtimes);

    test_ships::Rows(game::current_state)[0].owner = factions::From_Legacy(0);
    test_ships::Rows(game::current_state)[0].status = 0;
    MOX::combat_data[0].ship_id = game::id_ship{static_cast<uint32_t>(0)};
    MOX::combat_data[0].owner = factions::From_Legacy(0);
    MOX::combat_data[1].ship_id = game::id_ship{static_cast<uint32_t>(1)};
    MOX::combat_data[1].owner = factions::From_Legacy(1);
    const orion2re::lua::game::s_ship_destroyed_event event = {
        1,
        0,
        1,
    };
    orion2re::lua::game::Ship_Destroyed(game::current_game, &event);

    orion2re::lua::s_lua_save_snapshot captured;
    std::string storage_diagnostic;
    REQUIRE(orion2re::lua::Capture_Lua_Save_Snapshot(
        game::current_game, &captured, &storage_diagnostic));
    REQUIRE(captured.ship_generation_count == 2);
    CHECK(captured.ship_generations[0] == 1);
    const uint32_t snapshot_size =
        orion2re::lua::Lua_Save_Snapshot_Size(&captured);
    REQUIRE(snapshot_size != 0);
    std::vector<uint8_t> encoded(snapshot_size);
    SERIAL::Writer_ writer(
        encoded.data(), encoded.size(), "Lua save snapshot overflow");
    orion2re::lua::Write_Lua_Save_Snapshot(&writer, &captured);
    REQUIRE(writer.Length() == snapshot_size);
    SERIAL::Reader_ reader(
        encoded.data(), encoded.size(), "Lua save snapshot underflow");
    orion2re::lua::s_lua_save_snapshot decoded;
    REQUIRE(orion2re::lua::Read_Lua_Save_Snapshot(
        &reader, game::current_state.ship_slots.size(), &decoded, &storage_diagnostic));
    CHECK(reader.Remaining() == 0);

    REQUIRE(orion2re::lua::game::Advance_Ship_Generation(game::current_state, 0));
    CHECK(orion2re::lua::game::Ship_Generation(game::current_state, 0) == 2);

    orion2re::lua::s_lua_registry restored_registry;
    orion2re::lua::s_lua_mod_runtime_set* restored = nullptr;
    REQUIRE(orion2re::lua::Stage_Mod_Runtimes(::game::current_state,
        &packages,
        &limits,
        &restored_registry,
        &restored,
        &diagnostic));
    restored_registry.packages_high_to_low_priority.push_back(
        {"scavenger", "1.0.0"});
    REQUIRE(orion2re::lua::Restore_Lua_Save_Snapshot(::game::current_game, &decoded,
        &restored_registry,
        restored,
        &storage_diagnostic));
    CHECK(orion2re::lua::game::Ship_Generation(game::current_state, 0) == 2);
    orion2re::lua::Commit_Registry(game::current_game, &restored_registry);
    orion2re::lua::Commit_Mod_Runtimes(game::current_game, &restored);
    CHECK(orion2re::lua::game::Ship_Generation(game::current_state, 0) == 1);

    orion2re::lua::game::Ship_Destroyed(game::current_game, &event);
    CHECK((game::current_state.players[0].research_accumulated == 3));

    REQUIRE(orion2re::lua::game::Advance_Ship_Generation(game::current_state, 0));
    const auto replacement_key = game::Allocate_Ship_Id(game::current_state);
    REQUIRE(replacement_key != game::NO_SHIP);
    test_ships::Rows(game::current_state).Set_Key_At_Row(0, replacement_key);
    MOX::combat_data[0].ship_id = replacement_key;
    orion2re::lua::game::Ship_Destroyed(game::current_game, &event);
    CHECK((game::current_state.players[0].research_accumulated == 10));

    Shutdown_Files_(&files);
}