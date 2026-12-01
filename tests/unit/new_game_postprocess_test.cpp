#include "pch.h"

#include "doctest/doctest.h"

#include <filesystem>
#include <fstream>

#include "config/mod_manifest.h"
#include "game/vfs.h"
#include "lua/lua_mod_runtime.h"
#include "lua/lua_registry.h"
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
        test::s_saved_value<int16_t> width{MOX::MAP_MAX_X};
        test::s_saved_value<int16_t> height{MOX::MAP_MAX_Y};
        test::s_saved_value<uint8_t> nebula_count{MOX::NUM_NEBULAS};
        test::s_saved_value<s_nebula*> nebulas{MOX::nebula};
        std::vector<s_nebula> nebula_storage{MAX_NEBULAS};
        fs::path root;

        s_postprocess_state() {
            MAPGEN::special_generation_config = {};
            MAPGEN::planet_generation_config = {};
            MAPGEN::home_system_config = {};
            MAPGEN::monster_generation_config = {};
            MAPGEN::starting_reveal_radius = 0;
            MOX::game_type = 0;
            MOX::MAP_MAX_X = 506;
            MOX::MAP_MAX_Y = 400;
            MOX::NUM_NEBULAS = 0;
            MOX::nebula = nebula_storage.data();
            auto& world = game::current_state;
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
            test::s_saved_value prior_names{MAPGEN::name_seg};
            test::s_saved_value prior_indices{MAPGEN::name_index};
            MAPGEN::name_seg = names.data();
            MAPGEN::name_index = indices.data();
            MAPGEN::Prepare_Generated_Star_Names();
            game_random::Set_Random_Seed(0x12345678);
        }

        ~s_postprocess_state() {
            orion2re::lua::Reset_Mod_Runtimes();
            vfs::Shutdown();
            std::error_code error;
            fs::remove_all(root, error);
        }

        void Install_Postprocessor(const char* script = nullptr) {
            const std::string id = "postprocess_probe";
            static unsigned int next_id;
            root = fs::temp_directory_path() /
                ("orion2re-postprocess-" + std::to_string(next_id++));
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
            REQUIRE(orion2re::lua::Stage_Mod_Runtimes(&packages,
                &limits,
                &registry,
                &runtimes,
                &config_diagnostic));
            orion2re::lua::Commit_Mod_Runtimes(&runtimes);
        }
    };
} // namespace

TEST_CASE("postprocessing copies finalized systems without duplicating removed heroes") {
    for (bool remove_heroes : {false, true}) {
        CAPTURE(remove_heroes);
        s_postprocess_state state;
        state.Install_Postprocessor();
        MAPGEN::special_generation_config.remove_marooned_heroes = remove_heroes;
        const auto before = game::current_state.leaders;
        CHECK_FALSE(orion2re::lua::Has_Active_Galaxy_Generator());
        REQUIRE(orion2re::lua::Has_Active_New_Game_Postprocess());
        const test::s_saved_value viewer{MOX::local_player};
        MOX::local_player = game::id_player{0};
        MAINSCR::Update_Star_Owners();
        REQUIRE(test_stars::Record(1).owner == game::NO_OWNER);
        bool succeeded = false;

        CHECK(MAPGEN::Finalize_Configured_New_Game(&succeeded));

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
        if (remove_heroes) {
            CHECK(game::current_state.leaders[34].status == -1);
            CHECK(game::current_state.leaders[34].employer == game::NO_PLAYER);
            CHECK(game::current_state.leaders[34].star_location == game::NO_STAR);
        }
    }
}

TEST_CASE("starting reveal uses the postprocessed galaxy") {
    s_postprocess_state state;
    MOX::star[0].y = 50;
    MOX::star[1].y = 50;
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
  distant.x, distant.y = 250, 395
  distant.visited = 1
end)
)lua");

    bool succeeded = false;
    REQUIRE(MAPGEN::Finalize_Configured_New_Game(&succeeded));
    REQUIRE(succeeded);
    REQUIRE(MOX::NUM_STARS == 5);
    CHECK(MOX::star[3].visited == (reveal_enabled ? 1 : 0));
    CHECK(MOX::star[4].visited == (reveal_enabled ? 2 : 0));
    CHECK(MOX::star[2].visited == 1);
}

TEST_CASE("postprocessing reserves yellow stars for home systems") {
    s_postprocess_state state;
    MOX::star[0].spectral_class = STAR_CLASS_B;
    MOX::star[3].spectral_class = STAR_CLASS_M;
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
    REQUIRE(MAPGEN::Apply_Lua_New_Game_Postprocess(&invoked, &diagnostic));
    REQUIRE(invoked);
    CHECK(MOX::star[0].spectral_class == STAR_CLASS_G);
    CHECK(MOX::star[1].spectral_class == STAR_CLASS_G);
    CHECK(MOX::star[1].size == 2);
    CHECK(MOX::star[1].pict_type == 1);
    CHECK(MOX::star[2].spectral_class == STAR_CLASS_K);
    CHECK(MOX::star[3].spectral_class == STAR_CLASS_M);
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
    CHECK_FALSE(MAPGEN::Apply_Lua_New_Game_Postprocess(&invoked, &diagnostic));
    CHECK(invoked);
    CHECK(diagnostic == "new_game.postprocess produced invalid construction state");
    CHECK(game::current_state.stars.size() == 4);
}
