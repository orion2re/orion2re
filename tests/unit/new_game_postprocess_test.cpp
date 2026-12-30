#include "pch.h"

#include "doctest/doctest.h"

#include <chrono>
#include <filesystem>
#include <fstream>

#include "config/config_loader.h"
#include "config/mod_manifest.h"
#include "game/game_origin.h"
#include "game/leader_serialization.h"
#include "game/savegame.h"
#include "game/vfs.h"
#include "lua/lua_mod_runtime.h"
#include "lua/lua_registry.h"
#include "lua/lua_game.h"
#include "fixtures/game_state.h"

namespace {
    namespace fs = std::filesystem;

    struct s_postprocess_state {
        test::s_game_state game;
        test::s_saved_value<MAPGEN::s_special_generation_config> specials{MAPGEN::special_generation_config};
        test::s_saved_value<MAPGEN::s_planet_generation_config> planets{MAPGEN::planet_generation_config};
        test::s_saved_value<MAPGEN::s_home_system_config> home_systems{MAPGEN::home_system_config};
        test::s_saved_value<MAPGEN::s_monster_generation_config> monsters{MAPGEN::monster_generation_config};
        test::s_saved_value<uint8_t> reveal{MAPGEN::starting_reveal_radius};
        test::s_saved_value<int8_t> game_type{MOX::game_type};
        fs::path root;
        bool config_loaded = false;
        std::unique_ptr<MAPGEN::s_map_generation> generation = std::make_unique<MAPGEN::s_map_generation>();

        explicit s_postprocess_state(bool neutral_generation = true) {
            if (neutral_generation) {
                MAPGEN::special_generation_config = {};
                MAPGEN::planet_generation_config = {};
                MAPGEN::home_system_config = {};
                MAPGEN::monster_generation_config = {};
                MAPGEN::starting_reveal_radius = 0;
            }
            MOX::game_type = 0;
            auto& world = game::current_state;
            world.geometry.max_x = 506;
            world.geometry.max_y = 400;
            world.player_count = 2;
            test_stars::Resize(4);
            test_planets::Resize_Dense(4);
            const int16_t positions[4][2] = {
                {100, 100},
                {400, 100},
                {130, 130},
                {370, 130},
            };
            for (int16_t index = 0; index < 4; ++index) {
                auto& star = world.stars.at(game::id_star{static_cast<uint32_t>(index)});
                star.x = positions[index][0];
                star.y = positions[index][1];
                star.spectral_class = STAR_CLASS_G;
                star.owner = factions::From_Legacy(index < 2 ? index : -1);
                star.wormhole_star_id = game::NO_STAR;
                star.next_wfi_in_list = game::NO_STAR;
                std::ranges::fill(star.orbit_planet_ids, game::NO_PLANET);
                std::ranges::fill(star.officer_id, game::NO_LEADER);
                std::ranges::fill(star.relocate_ship_to, game::NO_STAR);
                star.orbit_planet_ids[0] = game::id_planet{static_cast<uint32_t>(index)};
                auto& planet = test_planets::Record(index);
                planet.star_id = star.id;
                planet.orbit = 0;
                planet.colony_id = index < 2 ? game::id_colony{static_cast<uint32_t>(index)} : game::NO_COLONY;
                planet.planet_type = PLANET_TYPE_PLANET;
                planet.size = PLANET_SIZE_MEDIUM;
                planet.gravity_class = PLANET_GRAVITY_NORMAL_G;
                planet.climate = PLANET_CLIMATE_TERRAN;
                planet.mineral_class = MINERAL_RESOURCE_ABUNDANT;
                if (index < 2) {
                    world.players[index].home_planet_id = planet.id;
                    const auto colony = game::Create_Colony(world, {
                        .owner = game::id_player{static_cast<uint32_t>(index)}, .planet_id = planet.id});
                    REQUIRE(colony == planet.colony_id);
                }
            }
            for (int16_t index = 0; index < MAX_LEADERS; ++index) {
                auto& leader = world.leaders[index];
                leader.id = game::id_leader{static_cast<uint32_t>(index)};
                snprintf(leader.name,
                    sizeof(leader.name),
                    "Leader %d",
                    index);
                leader.Clear_Location();
            }
            strcpy(world.leaders[34].name, "Source Hero");
            world.leaders[34].status = 5;
            world.leaders[34].Set_Star_Location(game::id_star{2});
            test_stars::Record(2).system_special = SYSTEM_SPECIAL_MAROONED_HERO;
            std::array<std::array<char, 15>, MAPGEN::STAR_NAME_COUNT> names{};
            std::array<uint16_t, MAPGEN::STAR_NAME_COUNT> indices{};
            for (int index = 0; index < MAPGEN::STAR_NAME_COUNT; ++index) {
                snprintf(names[index].data(), names[index].size(), "Star %d", index);
                indices[index] = static_cast<uint16_t>(index);
            }
            MAPGEN::Prepare_Generated_Star_Names(*generation, names.data(), indices.data());
            game::current_state.random_seed = 0x12345678;
        }

        ~s_postprocess_state() {
            orion2re::lua::Reset_Mod_Runtimes(::game::current_game);
            if (config_loaded) config::Shutdown_Config_Loader(game::current_game);
            vfs::Shutdown();
            std::error_code error;
            fs::remove_all(root, error);
        }

        void Install_Postprocessor(const char* script = nullptr, bool load_config = false) {
            const std::string id = "postprocess_probe";
            root = fs::temp_directory_path() /
                ("orion2re-postprocess-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
            const fs::path package_dir = root / "data" / "mods" / id;
            fs::create_directories(package_dir);
            {
                std::ofstream file(package_dir / "main.lua");
                file << (script != nullptr ? script : R"lua(
events.on("new_game.postprocess", function()
  local source = game.systems:get(2)
  local copy = game.systems:copy(source)
  for _, planet in ipairs(source.planets:all()) do
    game.planets:copy(planet, copy, planet.orbit)
  end
  if source.special == defines.planet_special.marooned_hero then
    game.leaders:copy(game.leaders:get(34), game.leaders:get(19), copy)
  end
end)
)lua");
                REQUIRE(file.good());
            }
            REQUIRE(vfs::Init(root.string().c_str()) == 1);
            if (load_config) {
                const auto write = [](const fs::path& path, const char* text) {
                    std::ofstream file(path);
                    file << text;
                    REQUIRE(file.good());
                };
                write(package_dir / "mod.json5", R"({id:'postprocess_probe',name:'Postprocess probe',version:'1.0.0',
                    requires:{engine:'>=2.0.0'},config:'main.cfg',lua:{api:1,storage_version:1}})");
                write(package_dir / "main.cfg", "");
                write(root / "data/orion2re.cfg", "enable postprocess_probe;\n");
                config::s_effective_config effective;
                config::s_cfg_diagnostic diagnostic;
                bool loaded = false;
                config_loaded = true;
                REQUIRE_MESSAGE(config::Load_Startup_Config(game::current_game, "orion2re.cfg", "base_game", &effective, &loaded, &diagnostic), diagnostic.message);
                return;
            }
            auto* transaction = vfs::Begin_Mount_Transaction();
            REQUIRE(transaction != nullptr);
            std::string diagnostic;
            REQUIRE(vfs::Stage_Package_Mount(transaction, id.c_str(), &diagnostic));
            REQUIRE(vfs::Order_Package_Mounts(transaction, {id}, &diagnostic));
            config::s_mod_manifest package;
            package.id = id;
            package.version_text = "26.11";
            package.has_lua_runtime = true;
            package.lua_runtime.api = 1;
            package.lua_runtime.storage_version = 1;
            const std::vector<config::s_mod_manifest> packages{package};
            orion2re::lua::s_lua_mod_limits limits;
            orion2re::lua::s_lua_registry registry;
            orion2re::lua::s_lua_mod_runtime_set* runtimes = nullptr;
            config::s_cfg_diagnostic config_diagnostic;
            REQUIRE(orion2re::lua::Stage_Mod_Runtimes(::game::current_state, &packages,
                &limits,
                &registry,
                &runtimes,
                &config_diagnostic));
            orion2re::lua::Commit_Mod_Runtimes(game::current_game, &runtimes);
        }
    };
} // namespace

TEST_CASE("postprocess leader copies and expired draft ship handles survive a full save and reload") {
    s_postprocess_state fixture(false);
    test::s_saved_value saved_map(game::current_session.map);
    test::s_saved_value saved_origin(game_origin::state);
    auto& world = game::current_state;
    game::current_session.map.cur_map_scale = game::current_session.map.max_map_scale = 1;
    const game::id_ship source_key{90000};
    s_ship_data source{};
    source.id = source_key;
    source.owner = factions::From_Player(game::id_player{0});
    source.position.Set({game::e_ship_location::at_star, game::id_star{0}});
    ship_slots::Resize(world, 1);
    ship_slots::Put(world, 0, source);
    world.next_ship_id = source_key.id + 1;
    fixture.Install_Postprocessor(R"lua(
events.on("new_game.postprocess", function()
  local original = game.systems:get(2)
  local system = game.systems:copy(original)
  for _, planet in ipairs(original.planets:all()) do
    game.planets:copy(planet, system, planet.orbit)
  end
  local hero = game.leaders:copy(game.leaders:get(34), game.leaders:get(19), system)
  assert(hero.valid and hero.id == 19)
  local ship = game.ships:copy(game.ships:get(90000), system)
  assert(ship.valid)
  storage.draft_ship = ship
  storage.ship_key = ship.id
end)
events.on("game.loaded", function()
  assert(storage.draft_ship ~= nil and not storage.draft_ship.valid)
  assert(game.ships:get(storage.ship_key).valid)
end)
)lua", true);
    bool invoked = false;
    std::string diagnostic;
    REQUIRE_MESSAGE(MAPGEN::Apply_Lua_New_Game_Postprocess(game::current_game, &invoked, &diagnostic, fixture.generation.get()), diagnostic);
    REQUIRE(invoked);
    REQUIRE(world.leaders[19].id == game::id_leader{19});
    REQUIRE(world.leaders[19].status == 5);
    const auto copied_leader = world.leaders[19];
    const game::id_ship copied_ship{source_key.id + 1};
    REQUIRE(world.ships.contains(copied_ship));

    const auto round_trip = [&] {
        std::vector<uint8_t> bytes(SAVEGAME::BUFFER_CAPACITY);
        SERIAL::Writer_ writer(bytes.data(), bytes.size(), "postprocess save overflow");
        constexpr char description[sizeof(SAVEGAME::s_metadata::description)] = "Postprocess round trip";
        REQUIRE_MESSAGE(SAVEGAME::Write_Game(game::current_game, game::current_session, MOX::settings,
            game_origin::state, &writer, description, world.random_seed, &diagnostic), diagnostic);
        SERIAL::Reader_ reader(bytes.data(), writer.Length(), "postprocess save underflow", true);
        SAVEGAME::s_metadata metadata{};
        s_settings settings{};
        uint32_t seed = 0;
        REQUIRE_MESSAGE(SAVEGAME::Read_Game(game::current_game, &reader, &metadata, &settings, &seed, &diagnostic), diagnostic);
        CHECK(reader.Remaining() == 0);
        CHECK(world.leaders[19] == copied_leader);
        CHECK(world.ships.contains(copied_ship));
    };
    round_trip();
    round_trip(); // A restored expired proxy must itself remain serializable.
}

TEST_CASE("postprocessing copies finalized systems without duplicating removed heroes") {
    for (bool remove_heroes : {false, true}) {
        CAPTURE(remove_heroes);
        s_postprocess_state state;
        state.Install_Postprocessor();
        MAPGEN::special_generation_config.remove_marooned_heroes = remove_heroes;
        const auto before = game::current_state.leaders;
        CHECK_FALSE(orion2re::lua::Has_Active_Galaxy_Generator(::game::current_game));
        REQUIRE(orion2re::lua::Has_Active_New_Game_Postprocess(::game::current_game));
        const test::s_saved_value viewer{MOX::local_player};
        MOX::local_player = game::id_player{0};
        MAINSCR::Update_Star_Owners(game::current_state);
        REQUIRE(test_stars::Record(1).owner == game::NO_OWNER);
        bool succeeded = false;

        CHECK(MAPGEN::Finalize_Configured_New_Game(game::current_game, &succeeded, state.generation.get()));

        REQUIRE(succeeded);
        CHECK(game::current_state.stars.size() == 5);
        const auto& world = game::current_state;
        const auto& foreign_home = world.planets.at(world.players[1].home_planet_id);
        REQUIRE(world.colonies.contains(foreign_home.colony_id));
        CHECK(world.colonies.at(foreign_home.colony_id).owner == game::id_player{1});
        CHECK(world.stars.at(foreign_home.star_id).owner == game::NO_OWNER);
        int source_hero_count = 0;
        int marooned_count = 0;
        int cache_count = 0;
        for (int16_t index = 0; index < MAX_LEADERS; ++index) {
            const auto& leader = game::current_state.leaders[index];
            source_hero_count += strcmp(leader.name, "Source Hero") == 0;
            marooned_count += leader.status == 5;
            if (remove_heroes && index != 34) {
                CHECK(before[index] == leader);
            }
        }
        for (const auto& [key, star] : game::current_state.stars) {
            cache_count += star.system_special ==
                SYSTEM_SPECIAL_PIRATE_CACHE;
        }
        CHECK(source_hero_count == (remove_heroes ? 1 : 2));
        CHECK(marooned_count == (remove_heroes ? 0 : 2));
        CHECK(cache_count == (remove_heroes ? 2 : 0));
        if (!remove_heroes) {
            const game::id_leader copied{19};
            REQUIRE(world.leaders.at(copied.id).id == copied);
            REQUIRE(world.leaders.at(copied.id).status == 5);
            std::array<uint8_t, MAX_LEADERS * SERIAL::LEADER_BYTES> bytes{};
            SERIAL::Writer_ writer(bytes.data(), bytes.size(), "leader save overflow");
            SERIAL::Write_Leader_State(world, writer);
            SERIAL::Reader_ reader(bytes.data(), writer.Length(), "leader save underflow", true);
            auto restored = std::make_unique<game::s_game_state>();
            REQUIRE(SERIAL::Read_Leader_State(*restored, reader));
            CHECK(restored->leaders.at(copied.id) == world.leaders.at(copied.id));
            CHECK(reader.Remaining() == 0);
        }
        if (remove_heroes) {
            CHECK(game::current_state.leaders[34].status == -1);
            CHECK(game::current_state.leaders[34].employer == game::NO_PLAYER);
            CHECK(game::current_state.leaders[34].star_location == game::NO_STAR);
        }
    }
}

TEST_CASE("Lua colony enumeration uses roster slots rather than keyed map order") {
    s_postprocess_state state;
    auto& world = game::current_state;
    world.colony_slots = {game::id_colony{1}, game::NO_COLONY, game::id_colony{0}};
    world.creation_budget.enabled = true;
    state.Install_Postprocessor(R"lua(
events.on("new_game.postprocess", function()
  local colonies = game.colonies:all()
  assert(#colonies == 2)
  assert(colonies[1] == game.colonies:get(1))
  assert(colonies[2] == game.colonies:get(0))
end)
)lua");
    bool invoked = false;
    std::string diagnostic;
    REQUIRE_MESSAGE(MAPGEN::Apply_Lua_New_Game_Postprocess(game::current_game, &invoked, &diagnostic, state.generation.get()), diagnostic);
    CHECK(invoked);
}

TEST_CASE("Lua colony deletion moves the last slot without changing survivor identities") {
    s_postprocess_state state;
    auto& world = game::current_state;
    const game::id_planet removed_planet{2};
    const auto removed = game::Create_Colony(world, {.owner = game::id_player{0}, .planet_id = removed_planet});
    REQUIRE(removed == game::id_colony{2});
    world.planets.at(removed_planet).colony_id = *removed;
    world.colony_slots = {game::id_colony{2}, game::id_colony{0}, game::id_colony{1}};
    state.Install_Postprocessor(R"lua(
events.on("new_game.postprocess", function()
  local colonies = game.colonies:all()
  local first, middle, last = colonies[1], colonies[2], colonies[3]
  first.planet:delete()
  local remaining = game.colonies:all()
  assert(#remaining == 2 and remaining[1] == last and remaining[2] == middle)
  assert(not first.valid and last.id == 1 and middle.id == 0)
end)
)lua");
    bool invoked = false;
    std::string diagnostic;
    REQUIRE_MESSAGE(MAPGEN::Apply_Lua_New_Game_Postprocess(game::current_game, &invoked, &diagnostic, state.generation.get()), diagnostic);
    CHECK(invoked);
    CHECK_FALSE(world.colonies.contains(*removed));
    CHECK((world.colony_slots == std::vector{game::id_colony{1}, game::id_colony{0}}));
    CHECK(world.planets.at(game::id_planet{1}).colony_id == game::id_colony{1});
}

TEST_CASE("a retried galaxy draft cannot reuse a rejected topology handle") {
    s_postprocess_state state;
    state.Install_Postprocessor(R"lua(
local abandoned
events.on("new_game.postprocess", function()
  local star = game.systems:get(0)
  if not abandoned then
    abandoned = star
    star.x = 105
    game.rng:set_seed(42)
    error("reject first draft")
  end
  assert(not abandoned.valid and star.valid and abandoned ~= star)
  assert(star.x == 100 and game.rng:get_seed() == 0x12345678)
  star.x = 101
end)
)lua");

    const auto& world = game::current_state;
    const auto key = game::id_star{0};
    const auto* original = &world.stars.at(key);
    bool invoked = false;
    std::string diagnostic;
    CHECK_FALSE(MAPGEN::Apply_Lua_New_Game_Postprocess(game::current_game, &invoked, &diagnostic, state.generation.get()));
    CHECK(diagnostic.find("reject first draft") != std::string::npos);
    CHECK(&world.stars.at(key) == original);
    CHECK((world.stars.at(key).x == 100));
    CHECK(game::current_state.random_seed == 0x12345678u);

    REQUIRE(MAPGEN::Apply_Lua_New_Game_Postprocess(game::current_game, &invoked, &diagnostic, state.generation.get()));
    CHECK(invoked);
    CHECK((world.stars.at(key).x == 101));
}

TEST_CASE("home and planet callbacks publish their shared draft seed on success") {
    s_postprocess_state state;
    state.Install_Postprocessor(R"lua(
events.on("new_game.home_system_generated", function(event)
  assert(game.rng:get_seed() == (event.player_id == 0 and 0x12345678 or 0x42))
  game.rng:set_seed(0x42 + event.player_id)
end)
events.on("planet.generated", function(event)
  if event.planet_id == 0 then
    assert(game.rng:get_seed() == 0x43)
    assert(game.rng:integer(0, 1) == 1)
    assert(game.rng:get_seed() ~= 0x43)
    storage.expected_seed = game.rng:get_seed()
  end
end)
events.on("new_game.postprocess", function()
  assert(game.rng:get_seed() == storage.expected_seed)
end)
)lua");
    bool succeeded = false;
    REQUIRE(MAPGEN::Finalize_Configured_New_Game(game::current_game, &succeeded, state.generation.get()));
    REQUIRE(succeeded);
    auto expected = uint32_t{0x43};
    game_random::Random_From_Seed(expected, 1);
    CHECK(game::current_state.random_seed == expected);
}

TEST_CASE("starting reveal uses the postprocessed galaxy") {
    s_postprocess_state state;
    test_stars::Record(0).y = 50;
    test_stars::Record(1).y = 50;
    bool reveal_enabled = true;
    SUBCASE("with a starting reveal radius") {
        MAPGEN::starting_reveal_radius = 12;
    }
    SUBCASE("with starting reveal disabled") {
        reveal_enabled = false;
    }
    state.Install_Postprocessor(R"lua(
events.on("new_game.postprocess", function()
  local source = game.systems:get(3)
  source.visited = 0
  source.x, source.y = 100, 260
  local copy = game.systems:copy(source)
  copy.x = 400
  local distant = game.systems:get(2)
  assert(distant.visited == 0)
  distant.x, distant.y = 250, 395
  distant.visited = 1
end)
)lua");

    bool succeeded = false;
    REQUIRE(MAPGEN::Finalize_Configured_New_Game(game::current_game, &succeeded, state.generation.get()));
    REQUIRE(succeeded);
    REQUIRE(game::current_state.stars.size() == 5);
    CHECK(test_stars::Record(3).visited.To_Byte() == (reveal_enabled ? 1 : 0));
    CHECK(test_stars::Record(4).visited.To_Byte() == (reveal_enabled ? 2 : 0));
    CHECK(test_stars::Record(2).visited.To_Byte() == 1);
}

TEST_CASE("postprocessing reserves yellow stars for home systems") {
    s_postprocess_state state;
    test_stars::Record(0).spectral_class = STAR_CLASS_B;
    test_stars::Record(3).spectral_class = STAR_CLASS_M;
    state.Install_Postprocessor(R"lua(
events.on("new_game.postprocess", function()
    local colors = defines.star_class
    local homes = {}
    for _, player in ipairs(game.players:all()) do
        local home = player.home_system
        if home then homes[home.id] = true end
    end
    for _, system in ipairs(game.systems:all()) do
        if homes[system.id] then
            system.spectral_class = colors.g
            system.size = 2
            system.picture = 1
        elseif system.spectral_class == colors.g then
            system.spectral_class = colors.k
        end
    end
end)
)lua");
    bool invoked = false;
    std::string diagnostic;
    CAPTURE(diagnostic);
    REQUIRE(MAPGEN::Apply_Lua_New_Game_Postprocess(game::current_game, &invoked, &diagnostic, state.generation.get()));
    REQUIRE(invoked);
    CHECK(test_stars::Record(0).spectral_class == STAR_CLASS_G);
    CHECK(test_stars::Record(1).spectral_class == STAR_CLASS_G);
    CHECK(test_stars::Record(1).size == 2);
    CHECK(test_stars::Record(1).pict_type == 1);
    CHECK(test_stars::Record(2).spectral_class == STAR_CLASS_K);
    CHECK(test_stars::Record(3).spectral_class == STAR_CLASS_M);
}

TEST_CASE("failed postprocessing preserves live handles and expires candidate handles") {
    s_postprocess_state state;
    orion2re::lua::game::Reset_Semantic_State();
    game::current_state.geometry.nebula_count = 1;
    game::current_state.geometry.nebulas[0] = {50, 60, 0};
    state.Install_Postprocessor(R"lua(
local live, candidate
local function capture()
    return {
        system = game.systems:get(0),
        planet = game.planets:get(0),
        leader = game.leaders:get(34),
        nebula = game.nebulas:get(0),
    }
end
events.on("game.initialized", function()
    if not live then
        live = capture()
        return
    end
    for key, handle in pairs(live) do
        assert(handle.valid, "live " .. key .. " expired")
        assert(not candidate[key].valid, "candidate " .. key .. " survived")
    end
    assert(live.system.x == 100)
    assert(live.planet.size == defines.planet_size.medium)
    assert(live.leader.name == "Source Hero")
    assert(live.nebula.x == 50)
end)
events.on("new_game.postprocess", function()
    candidate = capture()
    candidate.system.x = 199
    candidate.nebula.x = 111
    error("requested postprocess failure")
end)
)lua");
    std::string diagnostic;
    REQUIRE(orion2re::lua::Dispatch_Active_Initialized_Event(::game::current_game, &diagnostic));
    const auto before = std::make_unique<game::s_game_state>(game::current_state);
    bool invoked = false;

    CHECK_FALSE(MAPGEN::Apply_Lua_New_Game_Postprocess(game::current_game, &invoked, &diagnostic, state.generation.get()));
    CHECK(invoked);
    CHECK(diagnostic.find("requested postprocess failure") != std::string::npos);
    CHECK(game::current_state == *before);
    const bool checked_handles = orion2re::lua::Dispatch_Active_Initialized_Event(::game::current_game, &diagnostic);
    REQUIRE_MESSAGE(checked_handles, diagnostic);
}

TEST_CASE("postprocessing rejects invalid colony ownership and display owner IDs") {
    s_postprocess_state state;
    state.Install_Postprocessor();
    SUBCASE("home colony belongs to another valid player") {
        game::current_state.colonies.at(game::id_colony{1}).owner = game::id_player{0};
    }
    SUBCASE("non-home star has an out-of-range display owner") {
        test_stars::Record(3).owner = factions::From_Legacy(game::current_state.player_count);
    }
    SUBCASE("display owner is below the hidden-owner sentinel") {
        test_stars::Record(3).owner = factions::From_Legacy(-2);
    }

    bool invoked = false;
    std::string diagnostic;
    CHECK_FALSE(MAPGEN::Apply_Lua_New_Game_Postprocess(game::current_game, &invoked, &diagnostic, state.generation.get()));
    CHECK(invoked);
    CHECK(diagnostic == "new_game.postprocess produced invalid construction state");
    CHECK(game::current_state.stars.size() == 4);
}
