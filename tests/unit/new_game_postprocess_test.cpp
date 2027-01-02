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
            MOX::NUM_PLAYERS = 2;
            MOX::NUM_STARS = 4;
            MOX::planet_count = 4;
            MOX::NUM_COLONIES = 2;
            const int16_t positions[4][2] = {
                {100, 100},
                {400, 100},
                {130, 130},
                {370, 130},
            };
            for (int16_t index = 0; index < 4; ++index) {
                auto& star = MOX::star[index];
                star.x = positions[index][0];
                star.y = positions[index][1];
                star.spectral_class = STAR_CLASS_G;
                star.owner = index < 2 ? index : -1;
                star.wormhole_star_id = -1;
                star.next_wfi_in_list = -1;
                memset(star.planet_index, 0xff, sizeof(star.planet_index));
                memset(star.officer_index, 0xff, sizeof(star.officer_index));
                memset(star.relocate_ship_to, 0xff, sizeof(star.relocate_ship_to));
                star.planet_index[0] = index;
                auto& planet = MOX::planet[index];
                planet.star_index = index;
                planet.orbit = 0;
                planet.colony_index = index < 2 ? index : -1;
                planet.planet_type = PLANET_TYPE_PLANET;
                planet.size = PLANET_SIZE_MEDIUM;
                planet.gravity_class = PLANET_GRAVITY_NORMAL_G;
                planet.climate = PLANET_CLIMATE_TERRAN;
                planet.mineral_class = MINERAL_RESOURCE_ABUNDANT;
                if (index < 2) {
                    MOX::player[index].home_planet_id = index;
                    MOX::colony[index].planet = index;
                    MOX::colony[index].owner = index;
                }
            }
            for (int16_t index = 0; index < MAX_LEADERS; ++index) {
                snprintf(MOX::leaders[index].name,
                    sizeof(MOX::leaders[index].name),
                    "Leader %d",
                    index);
                MOX::leaders[index].location = -1;
            }
            strcpy(MOX::leaders[34].name, "Source Hero");
            MOX::leaders[34].status = 5;
            MOX::leaders[34].location = 2;
            MOX::star[2].system_special = SYSTEM_SPECIAL_MAROONED_HERO;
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
        const std::vector<s_leader_data> before(
            MOX::leaders, MOX::leaders + MAX_LEADERS);
        CHECK_FALSE(orion2re::lua::Has_Active_Galaxy_Generator());
        REQUIRE(orion2re::lua::Has_Active_New_Game_Postprocess());
        const test::s_saved_value viewer{MOX::PLAYER_NUM};
        MOX::PLAYER_NUM = 0;
        MAINSCR::Update_Star_Owners();
        REQUIRE(MOX::star[1].owner == -1);
        bool succeeded = false;

        CHECK(MAPGEN::Finalize_Configured_New_Game(&succeeded));

        REQUIRE(succeeded);
        CHECK(MOX::NUM_STARS == 5);
        const auto& foreign_home = MOX::planet[MOX::player[1].home_planet_id];
        REQUIRE(foreign_home.colony_index >= 0);
        CHECK(MOX::colony[foreign_home.colony_index].owner == 1);
        CHECK(MOX::star[foreign_home.star_index].owner == -1);
        int source_hero_count = 0;
        int marooned_count = 0;
        int cache_count = 0;
        for (int16_t index = 0; index < MAX_LEADERS; ++index) {
            source_hero_count += strcmp(MOX::leaders[index].name, "Source Hero") == 0;
            marooned_count += MOX::leaders[index].status == 5;
            if (remove_heroes && index != 34) {
                CHECK(memcmp(&before[index],
                          &MOX::leaders[index],
                          sizeof(s_leader_data)) == 0);
            }
        }
        for (int16_t index = 0; index < MOX::NUM_STARS; ++index) {
            cache_count += MOX::star[index].system_special ==
                SYSTEM_SPECIAL_PIRATE_CACHE;
        }
        CHECK(source_hero_count == (remove_heroes ? 1 : 2));
        CHECK(marooned_count == (remove_heroes ? 0 : 2));
        CHECK(cache_count == (remove_heroes ? 2 : 0));
        if (remove_heroes) {
            CHECK(MOX::leaders[34].status == -1);
            CHECK(MOX::leaders[34].player_index == -1);
            CHECK((MOX::leaders[34].location == -1));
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
        MOX::colony[1].owner = 0;
    }
    SUBCASE("non-home star has an out-of-range display owner") {
        MOX::star[3].owner = static_cast<int8_t>(MOX::NUM_PLAYERS);
    }
    SUBCASE("display owner is below the hidden-owner sentinel") {
        MOX::star[3].owner = -2;
    }

    bool invoked = false;
    std::string diagnostic;
    CHECK_FALSE(MAPGEN::Apply_Lua_New_Game_Postprocess(&invoked, &diagnostic));
    CHECK(invoked);
    CHECK(diagnostic == "new_game.postprocess produced invalid construction state");
    CHECK(MOX::NUM_STARS == 4);
}
