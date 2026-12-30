#include "pch.h"
#include "../fixtures/ship_rows.h"

#include <memory>
#include "../fixtures/star_roster.h"
#include "../fixtures/planet_roster.h"

#include "doctest/doctest.h"
#include "game/colony_reservations.h"
#include "game/config_refresh.h"
#include "game/debug_game_editors.h"
#include "game/fleet_movement.h"
#include "game/loader.h"
#include "config/config_loader.h"
#include "game/savegame.h"
#include "game/game_origin.h"
#include "game/initgame.h"
#include "game/newgame.h"
#include "lua/lua_game.h"
#include "../fixtures/game_state.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <vector>

#include "miniz.h"

namespace {
    namespace fs = std::filesystem;

    struct Fixture {
        fs::path root = fs::temp_directory_path() /
            ("orion-resource-reload-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        std::unique_ptr<game::s_game_state> old_state = std::make_unique<game::s_game_state>(std::move(game::current_state));


        Fixture() {
            platform::Reset_Exit();
            fs::create_directories(root);
            MOX::settings = {};
            game::current_state = std::move(*std::make_unique<game::s_game_state>());

            game::current_state.player_count = 1;
            ship_slots::Resize(game::current_state, 1);
            MOX::global_screen_seg = allocate::Allocate_Space(allocate::Global_Screen_Space());
            MOX::screen_seg = (s_animation_header*)MOX::global_screen_seg;
            MOX::global_cache_seg = buffer::Allocate_Buffer_Space(0x174508);
            Write_Resources("data/", 'B', 0);
            Write_Resources("data/mods/visual/data/", 'M', 7);
            Write_Resources("data/mods/alternate/data/", 'A', 3);
            Write("data/mods/visual/mod.json5",
                R"({id:'visual',name:'Visual',version:'1.0.0',requires:{engine:'>=2.0.0'},config:'config/main.cfg'})");
            Write("data/mods/alternate/mod.json5",
                R"({id:'alternate',name:'Alternate',version:'1.0.0',requires:{engine:'>=2.0.0'}})");
            Write("data/mods/visual/config/main.cfg", "interface print_research_value = percentage1;\n");
            Write("data/orion2re.cfg", "interface print_research_value = classic;\n");
            DOCTEST_REQUIRE(vfs::Init(root.string().c_str()));
        }

        ~Fixture() {
            CONFIG_REFRESH::Resources_Unloaded();
            config::Shutdown_Config_Loader(game::current_game);
            LOADER::Free_Pictures();
            buffer::Free_Buffer_Space();
            free((allocate::s_alloc_header*)MOX::global_screen_seg - 1);
            MOX::screen_seg = nullptr;
            MOX::global_screen_seg = nullptr;
            game::current_state = std::move(*old_state);

            vfs::Shutdown();
            std::error_code error;
            fs::remove_all(root, error);
        }

        void Write(const std::string& path, const std::string& bytes) {
            const auto full = root / path;
            fs::create_directories(full.parent_path());
            std::ofstream out(full, std::ios::binary);
            out.write(bytes.data(), (std::streamsize)bytes.size());
            DOCTEST_REQUIRE(out.good());
        }

        static std::string Record(const std::string& bytes, uint16_t count = 1, uint16_t width = 0) {
            if (width == 0) width = (uint16_t)bytes.size();
            std::string result((char*)&count, sizeof(count));
            result.append((char*)&width, sizeof(width));
            result += bytes;
            return result;
        }

        static std::string Table(size_t size, int count, char label) {
            std::string result;
            for (int i = 0; i < count; ++i) {
                result += std::string(1, label) + std::to_string(i);
                result.push_back('\0');
            }
            result.resize(size, '\0');
            return Record(result);
        }

        void Write_Resources(const std::string& prefix, char label, uint32_t extra) {
            Write(prefix + "ESTRINGS.LBX/000", Table(21000, 812, label));
            Write(prefix + "HESTRNGS.LBX/000", Table(0x34D1, 397, label));
            Write(prefix + "RSTRING0.LBX/000", Table(6500, 182, label));
            std::string titles(MAX_LEADERS * 59, '\0');
            for (int i = 0; i < MAX_LEADERS; ++i) titles[i * 59 + 15] = label;
            Write(prefix + "HERODATA.LBX/000", Record(titles, MAX_LEADERS, 59));
            std::string font(64 + sizeof(s_font) + 32, '\0');
            s_font header{};
            header.font_heights[0] = label == 'M' ? 13 : 8;
            memcpy(font.data() + 64, &header, sizeof(header));
            Write(prefix + "FONTS.LBX/000", font);
            for (int i = 1; i < 14; ++i) {
                char entry[4];
                snprintf(entry, sizeof(entry), "%03d", i);
                Write(prefix + "FONTS.LBX/" + entry, std::string(1600, label));
            }
            auto picture = [&](const char* file, int entry) {
                char number[4];
                snprintf(number, sizeof(number), "%03d", entry);
                std::string bytes(sizeof(s_animation_header) + (entry % 8) + extra, label);
                Write(prefix + file + "/" + number, bytes);
            };
            for (int i = 0; i <= 12; ++i) picture("BUFFER0.LBX", i);
            picture("BUFFER0.LBX", 0x52);
            for (int i = 0x3A; i <= 0x48; ++i) picture("BUFFER0.LBX", i);
            for (int i = 0xF1; i < 0xF1 + 24; ++i) picture("BUFFER0.LBX", i);
            for (int i = 1; i <= 11; ++i) picture("GSTAR.LBX", i);
            for (int i = 0; i < MAX_PLAYERS; ++i) picture("BUFFER0.LBX", 0x109 + i);
        }

        void Mount(bool mod) {
            Mount(mod ? std::vector<std::string>{"visual"} : std::vector<std::string>{});
        }

        void Mount(const std::vector<std::string>& mods) {
            auto* transaction = vfs::Begin_Mount_Transaction();
            DOCTEST_REQUIRE(transaction != nullptr);
            std::string diagnostic;
            for (const auto& mod : mods) {
                DOCTEST_REQUIRE(vfs::Stage_Package_Mount(transaction, mod.c_str(), &diagnostic));
            }
            DOCTEST_REQUIRE(vfs::Commit_Mount_Transaction(transaction));
        }

        void Package_As_Zip() {
            mz_zip_archive archive{};
            const auto directory = root / "data/mods/visual";
            const auto path = root / "data/mods/visual.zip";
            DOCTEST_REQUIRE(mz_zip_writer_init_file(&archive, path.string().c_str(), 0));
            for (const auto& item : fs::recursive_directory_iterator(directory)) {
                if (!item.is_regular_file()) continue;
                std::ifstream input(item.path(), std::ios::binary);
                const std::string bytes((std::istreambuf_iterator<char>(input)), {});
                const std::string name = fs::relative(item.path(), directory).generic_string();
                DOCTEST_REQUIRE(mz_zip_writer_add_mem(&archive, name.c_str(), bytes.data(), bytes.size(), MZ_BEST_COMPRESSION));
            }
            DOCTEST_REQUIRE(mz_zip_writer_finalize_archive(&archive));
            DOCTEST_REQUIRE(mz_zip_writer_end(&archive));
            fs::remove_all(directory);
        }
    };
} // namespace

DOCTEST_TEST_CASE("diplomacy statements use the supplied recipient and handle missing betrayal records") {
    Fixture fixture;
    constexpr int16_t defender = 0;
    constexpr int16_t other_human = 1;
    constexpr int16_t ambassador = 2;
    constexpr int16_t betrayed_empire = 3;
    const int16_t saved_player = MOX::PLAYER_NUM;
    const int16_t saved_player_count = MOX::NUM_PLAYERS;
    const uint32_t saved_seed = game_random::Get_Random_Seed();
    const int16_t saved_music = DIP_SCRN::diplomacy_current_music;
    // One synthetic message variant with the recipient-name and betrayal-name tokens.
    std::string message(5202, '\0');
    message[1] = 1;
    message[2] = static_cast<char>(0x80);
    message[3] = '/';
    message[4] = static_cast<char>(0x94);
    fixture.Write("data/DIPLOMSE.LBX/177", Fixture::Record(message));

    MOX::PLAYER_NUM = other_human;
    MOX::NUM_PLAYERS = 4;
    strlcpy(fixture.players[defender].name, "Defender", sizeof(s_player::name));
    strlcpy(fixture.players[other_human].name, "Other Human", sizeof(s_player::name));
    strlcpy(fixture.players[betrayed_empire].race_name, "Third Empire", sizeof(s_player::race_name));
    fixture.players[ambassador].trust_breaker_player[defender] = betrayed_empire;
    fixture.players[ambassador].trust_breaker_player[other_human] = -1;

    char text[80];
    DIP_SCRN::Get_Diplomacy_Statement(177, defender, ambassador, text, sizeof(text));
    DOCTEST_CHECK(std::string(text) == "Defender/Third Empire");
    DIP_SCRN::Get_Diplomacy_Statement(177, other_human, ambassador, text, sizeof(text));
    DOCTEST_CHECK(std::string(text) == "Other Human/?");
    fixture.players[ambassador].trust_breaker_player[defender] = MAX_PLAYERS;
    DIP_SCRN::Get_Diplomacy_Statement(177, defender, ambassador, text, sizeof(text));
    DOCTEST_CHECK(std::string(text) == "Defender/?");

    MOX::PLAYER_NUM = saved_player;
    MOX::NUM_PLAYERS = saved_player_count;
    game_random::Set_Random_Seed(saved_seed);
    DIP_SCRN::diplomacy_current_music = saved_music;
}

DOCTEST_TEST_CASE("stock cancellation replies use neutral localized wording without replacing custom entries") {
    Fixture fixture;
    std::string message(5202, '\0');
    message[1] = 1;
    const auto base_record = Fixture::Record(message);
    s_lbx_disk_header header{};
    header.entry_count = 173;
    header.magic = 0xFEAD;
    uint32_t offsets[510] = {};
    std::string entries;
    for (uint16_t i = 0; i < header.entry_count; ++i) {
        offsets[i] = sizeof(header) + sizeof(offsets) + entries.size();
        if (i == 157 || i == 159 || i == 171 || i == 172) entries += base_record;
    }
    offsets[header.entry_count] = sizeof(header) + sizeof(offsets) + entries.size();
    std::string archive(reinterpret_cast<const char*>(&header), sizeof(header));
    archive.append(reinterpret_cast<const char*>(offsets), sizeof(offsets));
    archive += entries;
    fixture.Write("DIPLOMSE.LBX", archive);
    fixture.Write("DIPLOMSF.LBX", archive);

    const uint32_t saved_seed = game_random::Get_Random_Seed();
    const int16_t saved_music = DIP_SCRN::diplomacy_current_music;
    char text[100];
    for (int16_t id : {171, 172}) {
        DIP_SCRN::Get_Diplomacy_Statement(id, 0, 1, text, sizeof(text));
        DOCTEST_CHECK(strstr(text, "The tribute agreement is over.") != nullptr);
    }
    fixture.players[1].last_broken_treaty[0] = 1;
    DIP_SCRN::Get_Diplomacy_Statement(157, 0, 1, text, sizeof(text));
    DOCTEST_CHECK(std::string(text) == "We are ending our non-aggression pact as well.");
    fixture.players[1].last_broken_treaty[0] = 2;
    DIP_SCRN::Get_Diplomacy_Statement(159, 0, 1, text, sizeof(text));
    DOCTEST_CHECK(std::string(text) == "We are ending our alliance as well.");

    MOX::settings.language = 2;
    DIP_SCRN::Get_Diplomacy_Statement(171, 0, 1, text, sizeof(text));
    DOCTEST_CHECK(std::string(text) == "Le tribut prend fin.");
    MOX::settings.language = 0;
    memcpy(message.data() + 2, "Custom reply", sizeof("Custom reply"));
    fixture.Write("data/DIPLOMSE.LBX/171", Fixture::Record(message));
    DIP_SCRN::Get_Diplomacy_Statement(171, 0, 1, text, sizeof(text));
    DOCTEST_CHECK(std::string(text) == "Custom reply");
    game_random::Set_Random_Seed(saved_seed);
    DIP_SCRN::diplomacy_current_music = saved_music;
}

DOCTEST_TEST_CASE("text boxes and help work with a full screen arena without a scratch file") {
    Fixture fixture;
    struct s_restore_directory {
        fs::path path = fs::current_path();
        ~s_restore_directory() { fs::current_path(path); }
    } restore_directory;
    fs::current_path(fixture.root);

    struct s_test_animation {
        s_animation_header header;
        uint32_t offsets[3];
        s_palette_header palette;
        s_packed_frame_header frame;
    } animation{};
    animation.header.width = 1;
    animation.header.height = 1;
    animation.header.frame_count = 2;
    animation.header.flags = ANIMATION_FLAG_HAS_PALETTE;
    animation.offsets[0] = animation.offsets[1] = offsetof(s_test_animation, frame);
    animation.offsets[2] = sizeof(animation);
    animation.frame.start_y = 1; // Empty sprite frame.
    const std::string bytes(reinterpret_cast<const char*>(&animation), sizeof(animation));
    for (const char* entry : {"000", "001", "002", "003"}) {
        fixture.Write(std::string("data/TEXTBOX.LBX/") + entry, bytes);
    }
    s_help_record help{};
    help.title[0] = '\x14'; // No title.
    strlcpy(help.anim_lbx, "TEXTBOX.LBX", sizeof(help.anim_lbx));
    fixture.Write("data/HELP.LBX/000", Fixture::Record(std::string(reinterpret_cast<const char*>(&help), sizeof(help))));

    std::vector<uint8_t> off(640 * 480), back(640 * 480);
    video::s_scan_list_entry refresh[480]{}, stencil[480]{};
    test::s_saved_value saved_off{video::g_page_off};
    test::s_saved_value saved_back{video::g_page_back};
    test::s_saved_value saved_x{video::g_screen_res_x};
    test::s_saved_value saved_y{video::g_screen_res_y};
    test::s_saved_value saved_page{video::current_video_page};
    test::s_saved_value saved_buffer{platform::g_render_buffer};
    test::s_saved_value saved_refresh{video::refresh_scan_list};
    test::s_saved_value saved_stencil{video::refresh_stencil_list};
    test::s_saved_value saved_refresh_flag{video::screen_refresh_flag};
    test::s_saved_value saved_animation{animate::animation_header};
    test::s_saved_value saved_palette{animate::palette_header};
    test::s_saved_value saved_game_type{MOX::game_type};
    MOX::game_type = 0;
    video::g_page_off = {off.data(), 640, 480};
    video::g_page_back = {back.data(), 640, 480};
    video::g_screen_res_x = 640;
    video::g_screen_res_y = 480;
    video::refresh_scan_list = refresh;
    video::refresh_stencil_list = stencil;
    video::Set_Page_Off();
    graphics::Reset_Window();

    const auto capacity = allocate::Get_Max_Block_Space(MOX::screen_seg);
    DOCTEST_REQUIRE(allocate::Allocate_Next_Block_No_Header(MOX::screen_seg, capacity) != nullptr);
    const auto mark_depth = allocate::mark_stack_pos[0];
    TEXTBOX::Timed_Text_Box(game::current_game, nullptr, "", 1);
    DOCTEST_CHECK(allocate::Get_Remaining_Block_Space(MOX::screen_seg) == 0);
    key::Push_Key_Code(0x011B, SDL_SCANCODE_ESCAPE);
    TEXTBOX::Draw_Help_Entry(game::current_game, 0);
    DOCTEST_CHECK(allocate::Get_Remaining_Block_Space(MOX::screen_seg) == 0);
    DOCTEST_CHECK(allocate::mark_stack_pos[0] == mark_depth);
    DOCTEST_CHECK(TEXTBOX::field_save_ix == 0);
    DOCTEST_CHECK_FALSE(fs::exists("TEMP.TMP"));
    DOCTEST_CHECK_FALSE(fs::exists("cache"));
}

DOCTEST_TEST_CASE("detached NPC technology refresh uses mounted ship names without a live allocator") {
    Fixture fixture;
    std::string names(SHIP_SIZE_COUNT * 8 * 16, '\0');
    for (int i = 0; i < SHIP_SIZE_COUNT * 8; ++i) {
        snprintf(names.data() + i * 16, 16, "Hull %d", i);
    }
    fixture.Write("data/SHIPNAME.LBX/000", Fixture::Record(names, SHIP_SIZE_COUNT * 8, 16));
    std::string special(100, '\0');
    memcpy(special.data(), "Special hull", 12);
    fixture.Write("data/KENTEXT1.LBX/024", Fixture::Record(special));
    fixture.Mount(false);

    test::s_saved_value arena{MOX::global_data_seg};
    test::s_saved_value design{MOX::design};
    MOX::global_data_seg = nullptr;
    MOX::design = nullptr;
    const auto live = std::make_unique<game::s_game_state>(game::current_state);
    auto owner = std::make_unique<game::s_game>();
    auto* world = &owner->world;
    constexpr game::id_player npc{0};
    world->player_count = 1;
    world->stardate = 35001;
    world->random_seed = 141;
    auto& player = world->players[npc.id];
    player.objectives = PLAYER_OBJECTIVE_INDUSTRIALIST;
    player.race = 0;
    world->rules.game_difficulty = GAME_DIFFICULTY_AVERAGE;
    const game::s_tech_grant_context context{.combat_x = -1000};
    COLCALC::Player_Gets_Tech_App(*owner, &player, TECH_APP_LASER_CANNON, context);
    DOCTEST_CHECK(player.tech_applications[TECH_APP_LASER_CANNON] == TECH_RESEARCH_STATUS_RESEARCHED);
    DOCTEST_CHECK(std::string_view(player.ship_designs[SHIP_SIZE_SMALL].name) == "Special hull");
    INITSHIP::Update_Player_Ship_Designs(*owner, npc, {});
    DOCTEST_CHECK(std::string_view(player.ship_designs[SHIP_SIZE_SMALL].name).starts_with("Hull "));
    DOCTEST_CHECK(world->random_seed != 141);
    DOCTEST_CHECK(game::current_state == *live);
    DOCTEST_CHECK(MOX::global_data_seg == nullptr);
    DOCTEST_CHECK(MOX::design == nullptr);
}

DOCTEST_TEST_CASE("imported setup preferences recover without changing the loaded player count") {
    Fixture fixture;
    const uint32_t prior_seed = game::current_state.random_seed;
    constexpr uint32_t seed = 0x12345678;
    game::current_state.random_seed = seed;
    const int16_t actual_counts[] = {0, 2, 6, MAX_PLAYERS, NEW_GAME_RANDOM_PLAYER_COUNT};
    for (int16_t actual_count : actual_counts) {
        game::current_state.player_count = actual_count;
        const int fallback = actual_count >= 2 && actual_count <= MAX_PLAYERS ? actual_count : 5;
        for (int count = INT8_MIN; count <= INT8_MAX; ++count) {
            DOCTEST_CAPTURE(actual_count);
            DOCTEST_CAPTURE(count);
            s_settings imported = {};
            imported.number_of_players = (int8_t)count;
            imported.game_difficulty = GAME_DIFFICULTY_HARD;
            imported.start_of_game_seed = 123;
            const s_settings original = imported;
            MOX::Apply_Save_Settings(game::current_state, &imported);
            const bool valid = (count >= 2 && count <= MAX_PLAYERS) ||
                count == NEW_GAME_RANDOM_PLAYER_COUNT;
            const int expected = valid ? count : fallback;
            DOCTEST_CHECK(MOX::settings.number_of_players == expected);
            DOCTEST_CHECK(game::current_state.player_count == actual_count);
            DOCTEST_CHECK(MOX::settings.game_difficulty == GAME_DIFFICULTY_HARD);
            DOCTEST_CHECK((MOX::settings.start_of_game_seed == 123));
            DOCTEST_CHECK(memcmp(&imported, &original, sizeof(imported)) == 0);
            NEWGAME::Globals_To_Temps();
            NEWGAME::Temps_To_Globals();
            DOCTEST_CHECK(NEWGAME::Player_Count_For_Initialization() == expected);
            DOCTEST_CHECK(game::current_state.random_seed == seed);
        }
    }
    game::current_state.random_seed = prior_seed;
}

DOCTEST_TEST_CASE("local settings files normalize only the remembered player count") {
    Fixture fixture;
    struct Restore_Directory {
        fs::path path = fs::current_path();
        ~Restore_Directory() {
            fs::current_path(path);
        }
    } restore;
    fs::current_path(fixture.root);
    game::current_state.player_count = 6;
    for (int count = INT8_MIN; count <= INT8_MAX; ++count) {
        DOCTEST_CAPTURE(count);
        s_settings disk = {};
        disk.number_of_players = (int8_t)count;
        disk.game_difficulty = GAME_DIFFICULTY_HARD;
        disk.music_level = 25;
        disk.sound_fx_level = 50;
        const std::string bytes((const char*)&disk, sizeof(disk));
        fixture.Write(GAME_SETTINGS_FILENAME, bytes);
        FILEDEF::Load_Game_Settings();
        const bool valid = (count >= 2 && count <= MAX_PLAYERS) ||
            count == NEW_GAME_RANDOM_PLAYER_COUNT;
        s_settings expected = disk;
        expected.number_of_players = valid ? (int8_t)count : 5;
        DOCTEST_CHECK(memcmp(&MOX::settings, &expected, sizeof(expected)) == 0);
        DOCTEST_CHECK(game::current_state.player_count == 6);
        std::ifstream input(GAME_SETTINGS_FILENAME, std::ios::binary);
        DOCTEST_CHECK(std::string((std::istreambuf_iterator<char>(input)), {}) == bytes);
    }
}

DOCTEST_TEST_CASE("invalid new-game requests fail before resetting game or Lua state") {
    Fixture fixture;
    game::current_state.player_count = 6;
    game::current_state.stardate = 35123;
    MOX::settings.number_of_players = 6;
    MOX::settings.start_of_game_seed = 123;
    game::current_state.players[0].bc = 1234;
    test_ships::Rows(game::current_state)[0].status = 1;
    game::current_state.leaders[0].xp = 42;
    const s_settings settings = MOX::settings;
    const s_player player = game::current_state.players[0];
    const s_ship_data ship = test_ships::Rows(game::current_state)[0];
    const s_leader_data leader = game::current_state.leaders[0];
    const auto semantic_state = []() {
        orion2re::lua::game::s_semantic_state_replacement state;
        orion2re::lua::game::Begin_Semantic_State_Replacement(&state);
        orion2re::lua::game::Abort_Semantic_State_Replacement(&state);
        return state;
    };
    const auto before = semantic_state();
    const uint32_t prior_seed = game::current_state.random_seed;
    constexpr uint32_t seed = 0x12345678;
    game::current_state.random_seed = seed;
    const int invalid_counts[] = {INT16_MIN, INT8_MIN, -1, 0, 1, MAX_PLAYERS + 2, INT8_MAX, 256, INT16_MAX};
    for (int count : invalid_counts) {
        DOCTEST_CAPTURE(count);
        DOCTEST_CHECK_FALSE(INITGAME::Init_New_Game(game::current_game,
            GAME_DIFFICULTY_HARD, GALAXY_SIZE_MEDIUM, GALAXY_AGE_AVERAGE, (int16_t)count, 0, STARTING_CIVILIZATION_LEVEL_AVERAGE));
        DOCTEST_CHECK(game::current_state.player_count == 6);
        DOCTEST_CHECK(game::current_state.stardate == 35123);
        DOCTEST_CHECK(game::current_state.ship_slots.size() == 1);
        DOCTEST_CHECK(memcmp(&MOX::settings, &settings, sizeof(settings)) == 0);
        DOCTEST_CHECK(memcmp(&game::current_state.players[0], &player, sizeof(player)) == 0);
        DOCTEST_CHECK(test_ships::Rows(game::current_state)[0] == ship);
        DOCTEST_CHECK(game::current_state.leaders[0] == leader);
        DOCTEST_CHECK(game::current_state.random_seed == seed);
        const auto after = semantic_state();
        DOCTEST_CHECK(after.prior_event_sequence == before.prior_event_sequence);
        DOCTEST_CHECK(after.prior_topology_generation == before.prior_topology_generation);
    }
    game::current_state.random_seed = prior_seed;
}

DOCTEST_TEST_CASE("HERODATA imports leader IDs from the fixed catalog slots") {
    Fixture fixture;
    auto owner = std::make_unique<game::s_game>();
    auto& state = owner->world;
    for (const auto& leader : state.leaders) DOCTEST_CHECK(leader.id == game::NO_LEADER);
    INITGAME::Init_Leaders(*owner);
    for (uint32_t slot = 0; slot < state.leaders.size(); ++slot) {
        DOCTEST_CHECK(state.leaders[slot].id == game::id_leader{slot});
    }
    DOCTEST_CHECK(state.leaders.back().title[0] == 'B');
}

DOCTEST_TEST_CASE("reload requests before resource initialization are ignored") {
    CONFIG_REFRESH::Resources_Unloaded();
    CONFIG_REFRESH::Request_Resource_Reload();
    DOCTEST_CHECK_FALSE(CONFIG_REFRESH::Resource_Reload_Pending());
    CONFIG_REFRESH::Resources_Loaded();
    CONFIG_REFRESH::Request_Resource_Reload();
    DOCTEST_CHECK(CONFIG_REFRESH::Resource_Reload_Pending());
    CONFIG_REFRESH::Resources_Unloaded();
    DOCTEST_CHECK_FALSE(CONFIG_REFRESH::Resource_Reload_Pending());
    CONFIG_REFRESH::Reload_Resources_Between_Screens(game::current_game);
}

DOCTEST_TEST_CASE("real resources switch repeatedly without consuming screen storage or renaming saves") {
    Fixture fixture;
    DOCTEST_SUBCASE("directory package") {}
    DOCTEST_SUBCASE("ZIP package") {
        fixture.Package_As_Zip();
    }
    CONFIG_REFRESH::Resources_Loaded();
    strcpy(game::current_state.players[0].race_name, "Saved race");
    strcpy(test_ships::Rows(game::current_state)[0].d.name, "Saved ship");
    test_ships::Rows(game::current_state)[0].d.ship_type = SHIP_TYPE_COLONY;
    void* screen = MOX::screen_seg;
    const uint32_t capacity = allocate::Get_Max_Block_Space(screen);
    const uint32_t base_size = LOADER::Persistent_Picture_Space();

    for (int repeat = 0; repeat < 40; ++repeat) {
        const bool mod = repeat % 2 != 0;
        fixture.Mount(mod);
        const char expected = mod ? 'M' : 'B';
        const uint32_t measured = LOADER::Persistent_Picture_Space();
        DOCTEST_CHECK(measured >= base_size);
        COLSUM::colsum_strings_been_loaded = 1;
        CONFIG_REFRESH::Request_Resource_Reload();
        CONFIG_REFRESH::Request_Resource_Reload();
        DOCTEST_REQUIRE(CONFIG_REFRESH::Resource_Reload_Pending());
        CONFIG_REFRESH::Reload_Resources_Between_Screens(game::current_game);
        DOCTEST_CHECK_FALSE(CONFIG_REFRESH::Resource_Reload_Pending());
        DOCTEST_CHECK(MOX::screen_seg == screen);
        DOCTEST_CHECK(allocate::Get_Max_Block_Space(screen) == capacity);
        DOCTEST_CHECK(allocate::Get_Remaining_Block_Space(screen) == (int32_t)capacity - 16);
        DOCTEST_CHECK(ESTRINGS::E_Strings(126)[0] == expected);
        DOCTEST_CHECK(MOX::race_names[0] == ESTRINGS::E_Strings(0x285));
        DOCTEST_CHECK(MOX::h_strings[0] == expected);
        DOCTEST_CHECK(RUSS::russ_strings[0] == expected);
        DOCTEST_CHECK(COLSUM::colsum_strings_been_loaded == 0);
        DOCTEST_CHECK(fonts::font_header.font_heights[0] == (mod ? 13 : 8));
        fonts::Load_Palette(5, 0, 255);
        DOCTEST_CHECK(video::current_palette[0].r == (uint8_t)expected);
        DOCTEST_CHECK(video::mouse_palette[0] == (uint8_t)expected);
        DOCTEST_CHECK(((char*)MOX::main_game_button_seg)[0] == expected);
        DOCTEST_CHECK(allocate::Get_Max_Block_Space(MOX::main_game_button_seg) == measured);
        DOCTEST_CHECK(allocate::Get_Remaining_Block_Space(MOX::main_game_button_seg) == 0);
        DOCTEST_CHECK(((char*)MOX::star_colors_seg[10])[0] == expected);
        DOCTEST_CHECK(((char*)MOX::fleet_box_close_sm_button_seg)[0] == expected);
        DOCTEST_CHECK(strcmp(game::current_state.players[0].race_name, "Saved race") == 0);
        DOCTEST_CHECK(strcmp(test_ships::Rows(game::current_state)[0].d.name, "Saved ship") == 0);
        DOCTEST_CHECK(game::current_state.leaders[0].title[0] == expected);
        DOCTEST_CHECK(MOX::star_name_loaded_string == nullptr);
        DOCTEST_CHECK(MOX::sys_disp == nullptr);
        DOCTEST_CHECK(allocate::Get_Max_Block_Space(SYS::sys_data_buffer) == 0xDC);
        DOCTEST_CHECK(allocate::Get_Max_Block_Space(COLONY::swap_bitm) == 0x3A4);
        DOCTEST_CHECK(allocate::Get_Max_Block_Space(COLONY::mouse_bitm) == 0x3A4);
        memset(screen, 0xCD, capacity);
        DOCTEST_CHECK(((char*)MOX::main_game_button_seg)[0] == expected);
        void* art = MOX::main_game_button_seg;
        CONFIG_REFRESH::Reload_Resources_Between_Screens(game::current_game);
        DOCTEST_CHECK(MOX::main_game_button_seg == art);
        DOCTEST_CHECK(((uint8_t*)screen)[0] == 0xCD);
    }
}

DOCTEST_TEST_CASE("persistent packed string tables grow beyond disk size and rebuild pointers on reload") {
    Fixture fixture;
    for (size_t length : {size_t(70000), size_t(90000), size_t(3)}) {
        const std::string replacement(length, 'X');
        const std::string sidecar = "{1:'" + replacement + "'}";
        fixture.Write("data/estrings.json5", sidecar);
        fixture.Write("data/hestrngs.json5", sidecar);
        fixture.Write("data/rstring0.json5", sidecar);
        strings::Load_Strings();
        DOCTEST_CHECK(std::string(ESTRINGS::E_Strings(0)) == replacement);
        DOCTEST_CHECK(std::string(ESTRINGS::E_Strings(1)) == "B1");
        DOCTEST_CHECK(MOX::race_names[0] == ESTRINGS::E_Strings(0x285));
        DOCTEST_CHECK(std::string(HAROLD::H_Message(0)) == replacement);
        DOCTEST_CHECK(MOX::h_string_ix[1] == length + 1);
        DOCTEST_CHECK(std::string(HAROLD::H_Message(1)) == "B1");
        DOCTEST_CHECK(std::string(RUSS::russ_strings.data()) == replacement);
        DOCTEST_CHECK(std::string(RUSS::russ_strings.data() + length + 1) == "B1");
    }
}

DOCTEST_TEST_CASE("all mod mount and priority transitions reload strings and artwork") {
    Fixture fixture;
    CONFIG_REFRESH::Resources_Loaded();
    const struct {
        std::vector<std::string> mods;
        char expected;
    } cases[] = {
        {{}, 'B'},
        {{"visual"}, 'M'},
        {{"alternate"}, 'A'},
        {{"visual", "alternate"}, 'M'},
        {{"alternate", "visual"}, 'A'},
    };
    for (const auto& source : cases) {
        fixture.Mount(source.mods);
        CONFIG_REFRESH::Request_Resource_Reload();
        CONFIG_REFRESH::Reload_Resources_Between_Screens(game::current_game);
        for (const auto& target : cases) {
            fixture.Mount(target.mods);
            CONFIG_REFRESH::Request_Resource_Reload();
            CONFIG_REFRESH::Reload_Resources_Between_Screens(game::current_game);
            DOCTEST_CHECK(ESTRINGS::E_Strings(126)[0] == target.expected);
            DOCTEST_CHECK(((char*)MOX::main_game_button_seg)[0] == target.expected);
            DOCTEST_CHECK(game::current_state.leaders[0].title[0] == target.expected);
            DOCTEST_CHECK_FALSE(CONFIG_REFRESH::Resource_Reload_Pending());
        }
    }
}

DOCTEST_TEST_CASE("persistent arena sizing handles alignment growth and refuses oversized entries") {
    Fixture fixture;
    const uint32_t initial = LOADER::Persistent_Picture_Space();
    LOADER::Load_Main_Screen_Pictures();
    void* old = MOX::main_game_button_seg;
    const auto path = fixture.root / "data/BUFFER0.LBX/001";
    for (uint32_t extra = 0; extra < 16; ++extra) {
        const uint32_t size = sizeof(s_animation_header) + 1 + extra;
        fixture.Write("data/BUFFER0.LBX/001", std::string(size, 'G'));
        DOCTEST_CHECK(LOADER::Persistent_Picture_Space() == initial - allocate::Nested_No_Header_Pool_Size(sizeof(s_animation_header) + 1) + allocate::Nested_No_Header_Pool_Size(size));
        LOADER::Load_Main_Screen_Pictures();
        DOCTEST_CHECK(((char*)MOX::main_game_button_seg)[size - 1] == 'G');
    }
    old = MOX::main_game_button_seg;
    fixture.Write("data/BUFFER0.LBX/001", "");
    DOCTEST_CHECK_THROWS(LOADER::Load_Main_Screen_Pictures());
    DOCTEST_CHECK(MOX::main_game_button_seg == old);
    fixture.Write("data/BUFFER0.LBX/001", "x");
    fs::resize_file(path, (uintmax_t)INT32_MAX - 32);
    DOCTEST_CHECK_THROWS(LOADER::Persistent_Picture_Space());
    DOCTEST_CHECK(MOX::main_game_button_seg == old);
}

DOCTEST_TEST_CASE("saved mods and canonical launch restoration refresh resources while retaining local preferences") {
    Fixture fixture;
    DOCTEST_SUBCASE("directory package") {}
    DOCTEST_SUBCASE("ZIP package") {
        fixture.Package_As_Zip();
    }
    config::s_effective_config effective;
    config::s_cfg_diagnostic diagnostic;
    bool loaded = false;
    const bool started = config::Load_Startup_Config(game::current_game, "orion2re.cfg", "base_game", &effective, &loaded, &diagnostic);
    DOCTEST_INFO(diagnostic.message);
    DOCTEST_REQUIRE(started);
    DOCTEST_CHECK(loaded);
    CONFIG_REFRESH::Resources_Loaded();
    CONFIG_REFRESH::Request_Resource_Reload();
    CONFIG_REFRESH::Reload_Resources_Between_Screens(game::current_game);
    DOCTEST_CHECK(ESTRINGS::E_Strings(126)[0] == 'B');
    config::s_config_state saved;
    DOCTEST_REQUIRE(config::Initialize_Tracked_Defaults(&saved));
    const std::vector<config::s_mod_requirement> required = {{"visual", "1.0.0"}};

    for (int repeat = 0; repeat < 5; ++repeat) {
        DOCTEST_INFO(diagnostic.message);
        DOCTEST_REQUIRE(config::Reapply_Config_Snapshot(game::current_game, required,
            &config::saved_config_snapshot,
            &saved,
            &diagnostic));
        DOCTEST_REQUIRE(CONFIG_REFRESH::Resource_Reload_Pending());
        DOCTEST_CHECK(ESTRINGS::E_Strings(126)[0] == 'B');
        CONFIG_REFRESH::Reload_Resources_Between_Screens(game::current_game);
        DOCTEST_CHECK(COLSUM::print_research_value == COLSUM::RESEARCH_VALUE_CLASSIC);
        DOCTEST_CHECK(ESTRINGS::E_Strings(126)[0] == 'M');
        DOCTEST_CHECK(((char*)MOX::main_game_button_seg)[0] == 'M');

        DOCTEST_REQUIRE(config::Restore_Launch_Config(game::current_game, &diagnostic));
        DOCTEST_REQUIRE(CONFIG_REFRESH::Resource_Reload_Pending());
        CONFIG_REFRESH::Reload_Resources_Between_Screens(game::current_game);
        DOCTEST_CHECK(COLSUM::print_research_value == COLSUM::RESEARCH_VALUE_CLASSIC);
        DOCTEST_CHECK(ESTRINGS::E_Strings(126)[0] == 'B');
        DOCTEST_CHECK(((char*)MOX::main_game_button_seg)[0] == 'B');
        DOCTEST_CHECK(fonts::font_header.font_heights[0] == 8);
    }

    const std::vector<config::s_mod_requirement> unavailable = {{"missing", "1.0.0"}};
    DOCTEST_CHECK_FALSE(config::Reapply_Config_Snapshot(game::current_game, unavailable,
        &config::saved_config_snapshot,
        &saved,
        &diagnostic));
    DOCTEST_CHECK_FALSE(CONFIG_REFRESH::Resource_Reload_Pending());
    DOCTEST_CHECK(ESTRINGS::E_Strings(126)[0] == 'B');
}

DOCTEST_TEST_CASE("invalid planet links do not escape the planet and star arrays") {
    test::s_game_state state;
    test_planets::Resize_Dense(1);
    test_stars::Resize(1);
    test_planets::Record(0).star_id = game::id_star{static_cast<uint32_t>(5000)};
    test_planets::Record(0).orbit = 9;
    state.stars[0].orbit_planet_ids[0] = game::id_planet{5000};
    for (int j = 1; j < 5; ++j) state.stars[0].orbit_planet_ids[j] = game::NO_PLANET;
    DOCTEST_CHECK(HAROLD::Planet_Number(game::current_state, game::id_planet{0}) == 0);
    DOCTEST_CHECK(HAROLD::Planet_Number(game::current_state, game::NO_PLANET) == 0);
    DOCTEST_CHECK(HAROLD::Planet_Number(game::current_state, game::id_planet{70000}) == 0);
    HAROLD::Confirm_Planet_And_Star_Index_Link(game::current_state, "test");
    state.stars[0].orbit_planet_ids[0] = game::id_planet{0};
    HAROLD::Confirm_Planet_And_Star_Index_Link(game::current_state, "test");
    test_planets::Record(0).star_id = game::id_star{static_cast<uint32_t>(0)};
    test_planets::Record(0).orbit = 0;
    DOCTEST_CHECK(HAROLD::Planet_Number(game::current_state, game::id_planet{0}) == 0);
}

DOCTEST_TEST_CASE("planet names use the parent and orbit order in the supplied roster") {
    test::s_game_state fixture;
    auto state_storage = std::make_unique<game::s_game_state>();
    auto& state = *state_storage;
    state.next_star_id = 90000;
    const auto star = game::Create_Star(state);
    DOCTEST_REQUIRE(star);
    const auto inner = game::Create_Planet(state, {.star_id = *star, .orbit = 0});
    const auto outer = game::Create_Planet(state, {.star_id = *star, .orbit = 3});
    DOCTEST_REQUIRE((inner && outer));
    auto& parent = state.stars.at(*star);
    strlcpy(parent.name, "Detached", sizeof(parent.name));
    parent.orbit_planet_ids[0] = *inner;
    parent.orbit_planet_ids[3] = *outer;

    auto& singleton = test_stars::Record(star->id);
    strlcpy(singleton.name, "Singleton", sizeof(singleton.name));
    singleton.orbit_planet_ids[3] = *outer;

    DOCTEST_CHECK(HAROLD::Planet_Number(state, *outer) == 1);
    DOCTEST_CHECK(std::string_view(HACCESS::Get_Planet_Name_No_Prime(state, *outer)) == "Detached II");
    state.planets.at(*outer).star_id = game::id_star{90001};
    DOCTEST_CHECK(std::string_view(HACCESS::Get_Planet_Name_No_Prime(state, *outer)).empty());
}

DOCTEST_TEST_CASE("system display returns the clicked planet key and keeps the hover orbit") {
    test::s_game_state fixture;
    test::s_saved_value system_star{MOX::system_star_id};
    s_sys_disp display[5]{};
    test::s_saved_value saved_display{MOX::sys_disp};
    MOX::sys_disp = display;
    test::s_saved_array ships{MOX::system_display_ships};
    test_stars::Resize(1);
    MOX::system_star_id = fixture.stars[0].id;
    for (auto& ship : MOX::system_display_ships) ship.pic = nullptr;
    int16_t buttons[]{301, 302, 303, 304, 305};

    constexpr game::id_planet planet_id{70000};
    auto& planet = test_planets::Record(planet_id.id);
    planet.star_id = MOX::system_star_id;
    planet.orbit = 4;
    fixture.stars[0].orbit_planet_ids[4] = planet_id;
    MOX::sys_disp[0].planet_id = planet_id; // Display order differs from orbit order.

    auto clicked = game::NO_PLANET;
    int16_t hovered_ship, clicked_ship, selection;
    DOCTEST_CHECK(MAINSCR::Scan_System_Display_Fields(game::current_game, 301, 301, buttons, &clicked, &hovered_ship, &clicked_ship, &selection) == 0);
    DOCTEST_CHECK(clicked == planet_id);
    DOCTEST_CHECK(clicked_ship == -1);
    DOCTEST_CHECK(MAINSCR::Scan_System_Display_Fields(game::current_game, 301, 400, buttons, &clicked, &hovered_ship, &clicked_ship, &selection) == 4);
    DOCTEST_CHECK(clicked == game::NO_PLANET);
    DOCTEST_CHECK(selection == 4);
}

DOCTEST_TEST_CASE("colony screen resolves its selected colony key instead of the old orbit occupant") {
    test::s_game_state fixture;
    test::s_saved_value selected{COLONY::screen_colony_id};
    test::s_saved_value shown_colony{COLONY::colony_handle};
    test::s_saved_value shown_planet{COLONY::planet_handle};
    test::s_saved_value shown_star{COLONY::star_handle};
    test::s_saved_value shown_orbit{COLONY::orbit_n};
    test::s_saved_value screen_star{MOX::screen_star_id};
    test_stars::Resize(1);
    auto& star = fixture.stars[0];
    constexpr game::id_colony colony_id{80000};
    constexpr game::id_colony replacement{80001};
    constexpr game::id_planet planet_id{70000};
    auto& colony = test_colonies::Record(colony_id.id);
    auto& planet = test_planets::Record(planet_id.id);
    colony.planet_id = planet_id;
    planet.star_id = star.id;
    planet.colony_id = colony_id;
    planet.orbit = 1;
    star.orbit_planet_ids[1] = planet_id;
    COLONY::screen_colony_id = colony_id;

    star.orbit_planet_ids[1] = game::NO_PLANET;
    star.orbit_planet_ids[4] = planet_id;
    planet.orbit = 4;
    DOCTEST_REQUIRE(COLONY::Resolve_Colony_Screen_Target(game::current_state));
    DOCTEST_CHECK(COLONY::planet_handle == planet_id);
    DOCTEST_CHECK(COLONY::colony_handle == colony_id);
    DOCTEST_CHECK(COLONY::orbit_n == 4);

    game::current_state.colonies.erase(colony_id);
    test_colonies::Record(replacement.id).planet_id = planet_id;
    planet.colony_id = replacement;
    DOCTEST_CHECK_FALSE(COLONY::Resolve_Colony_Screen_Target(game::current_state));
    DOCTEST_CHECK(COLONY::colony_handle == colony_id);
}

DOCTEST_TEST_CASE("empty colony summary returns to the map without loading screen resources") {
    test::s_game_state fixture;
    test::s_saved_value screen{MOX::current_screen};
    test::s_saved_value return_screen{MOX::return_screen};
    test::s_saved_value selected{COLONY::g_colony_n};
    test::s_saved_value scanned{MOX::galaxy_map_scanned_star};
    test::s_saved_value count_override{COLXPORT::cheezy_hack_col_count_state};
    test::s_saved_array rows{COLSUM::list_col};
    COLXPORT::cheezy_hack_col_count_state = 0;
    MOX::current_screen = SCREEN_COLONY_SUMMARY;
    MOX::return_screen = SCREEN_MAIN;
    COLONY::g_colony_n = game::id_colony{42};
    MOX::galaxy_map_scanned_star = game::id_star{42};

    COLSUM::Colony_Summary_Screen(game::current_game);

    DOCTEST_CHECK(MOX::current_screen == SCREEN_MAIN);
    DOCTEST_CHECK(COLONY::g_colony_n == game::NO_COLONY);
    DOCTEST_CHECK(MOX::galaxy_map_scanned_star == game::NO_STAR);
    DOCTEST_CHECK(COLSUM::list_col[0] == game::NO_COLONY);
}

DOCTEST_TEST_CASE("officer system selection tolerates a missing home planet") {
    test::s_game_state fixture;
    test::s_saved_value box{MOX::moveable_box[0]};
    MOX::moveable_box[0].star_id = game::NO_STAR;
    auto& state = game::current_state;
    const auto player = MOX::local_player;
    state.players[player.id].home_planet_id = game::NO_PLANET;
    DOCTEST_CHECK(game::Home_Star(state, player) == game::NO_STAR);
    DOCTEST_CHECK(MAINSCR::Get_Star_Id_For_Officers_Screen(game::current_state) == -1);

    test_stars::Resize(2);
    auto& colony_star = test_stars::Record(1);
    colony_star.has_colony.set(player);
    state.players[player.id].home_planet_id = game::id_planet{60000};
    DOCTEST_CHECK(game::Home_Star(state, player) == game::NO_STAR);
    DOCTEST_CHECK(MAINSCR::Get_Star_Id_For_Officers_Screen(game::current_state) == 1);

    auto& home = test_planets::Record(60000);
    home.star_id = game::id_star{60000};
    DOCTEST_CHECK(game::Home_Star(state, player) == game::NO_STAR);
    home.star_id = test_stars::Record(0).id;
    DOCTEST_CHECK(game::Home_Star(state, player) == home.star_id);
    colony_star.has_colony.reset(player);
    DOCTEST_CHECK(MAINSCR::Get_Star_Id_For_Officers_Screen(game::current_state) == 0);
}

DOCTEST_TEST_CASE("colony auto-select preserves a remembered orbit owned by the player") {
    test::s_game_state state;
    test_stars::Resize(1);
    MOX::local_player = game::id_player{0};

    constexpr game::id_planet remembered{70000};
    constexpr game::id_planet alternative{70001};
    auto& selected = state.stars[0].last_planet_selected[MOX::Legacy_Local_Player_Slot()];
    selected = 1;
    state.stars[0].orbit_planet_ids[1] = remembered;
    state.stars[0].orbit_planet_ids[3] = alternative;
    test_planets::Record(remembered.id).colony_id = game::id_colony{12};
    test_planets::Record(alternative.id).colony_id = game::id_colony{4};
    state.colonies[12].owner = legacy_world::Decode_Player_Slot(MOX::Legacy_Local_Player_Slot());
    state.colonies[4].owner = legacy_world::Decode_Player_Slot(MOX::Legacy_Local_Player_Slot());

    HACCESS::Set_All_Colony_Auto_Select_Flags(game::current_state);
    DOCTEST_CHECK(selected == 1);
    DOCTEST_CHECK(HACCESS::Last_Colony_Selected(game::current_state, 0, game::id_player{0}) == game::id_colony{12});

    // A foreign colony in record 0 is not owned by player 0.
    test_planets::Record(remembered.id).colony_id = game::id_colony{0};
    state.colonies[0].owner = legacy_world::Decode_Player_Slot(1);
    HACCESS::Set_All_Colony_Auto_Select_Flags(game::current_state);
    DOCTEST_CHECK(selected == 3);
    DOCTEST_CHECK(HACCESS::Last_Colony_Selected(game::current_state, 0, game::id_player{0}) == game::id_colony{4});
}

DOCTEST_TEST_CASE("session settings recover missing and short files without losing live choices") {
    Fixture fixture;
    struct Restore_Directory {
        fs::path path = fs::current_path();
        ~Restore_Directory() {
            fs::current_path(path);
        }
    } restore;
    fs::current_path(fixture.root);
    memset(&MOX::settings, 0x5A, sizeof(MOX::settings));
    const s_settings live = MOX::settings;
    const auto read = [&]() {
        s_settings result = {};
        std::ifstream file(GAME_SETTINGS_FILENAME, std::ios::binary);
        file.read(reinterpret_cast<char*>(&result), sizeof(result));
        DOCTEST_REQUIRE(file.good());
        return result;
    };
    LOADSAVE::Save_Session_Related_Settings();
    auto saved = read();
    DOCTEST_CHECK(memcmp(&live, &saved, sizeof(live)) == 0);
    fixture.Write(GAME_SETTINGS_FILENAME, "short");
    LOADSAVE::Save_Session_Related_Settings();
    saved = read();
    DOCTEST_CHECK(memcmp(&live, &saved, sizeof(live)) == 0);

    fixture.Write(GAME_SETTINGS_FILENAME, std::string(sizeof(s_settings), '\x33'));
    LOADSAVE::Save_Session_Related_Settings();
    saved = read();
    DOCTEST_CHECK(memcmp(&live, &saved, 211) == 0);
    const auto* bytes = reinterpret_cast<const uint8_t*>(&saved);
    for (size_t i = 211; i < sizeof(saved); ++i) DOCTEST_CHECK(bytes[i] == 0x33);

    fs::remove(GAME_SETTINGS_FILENAME);
    fs::create_directory(GAME_SETTINGS_FILENAME);
    DOCTEST_CHECK_FALSE(FILEDEF::Save_Game_Settings());
    LOADSAVE::Save_Session_Related_Settings();
    DOCTEST_CHECK(memcmp(&live, &MOX::settings, sizeof(live)) == 0);
}

DOCTEST_TEST_CASE("missing startup save returns to the menu without drawing or waiting for input") {
    Fixture fixture;
    struct Restore_Menu_State {
        fs::path path = fs::current_path();
        void* global_data_seg = MOX::global_data_seg;
        s_main_menu* menu = MAINMENU::mainmenu;
        s_animation_header* first_seg = MAINMENU::mainmenu_first_seg;
        void* game_type_buffer = MAINMENU::_gametype;
        s_game_popup_fields* popup_fields = LOADSAVE::game_popup_fields;
        char* save_dates = MOX::save_game_dates;
        char* save_stardates = MOX::save_game_stardates;
        int8_t game_type = MOX::game_type;
        bool show_mod_list = MAINMENU::show_mod_list;
        int16_t slot = MAINMENU::autoload_save_slot;
        int16_t screen = MOX::current_screen;
        uint8_t pan = MOX2::pan_main_menu_panel;
        uint8_t fade_in = MAINSCR2::main_screen_fade_in_flag;
        uint16_t full_draw = MOX::FULL_DRAW_SCREEN_FLAG;

        ~Restore_Menu_State() {
            fs::current_path(path);
            free((allocate::s_alloc_header*)MOX::global_data_seg - 1);
            MOX::global_data_seg = global_data_seg;
            MAINMENU::mainmenu = menu;
            MAINMENU::mainmenu_first_seg = first_seg;
            MAINMENU::_gametype = game_type_buffer;
            LOADSAVE::game_popup_fields = popup_fields;
            MOX::save_game_dates = save_dates;
            MOX::save_game_stardates = save_stardates;
            MOX::game_type = game_type;
            MAINMENU::show_mod_list = show_mod_list;
            MAINMENU::autoload_save_slot = slot;
            MOX::current_screen = screen;
            MOX2::pan_main_menu_panel = pan;
            MAINSCR2::main_screen_fade_in_flag = fade_in;
            MOX::FULL_DRAW_SCREEN_FLAG = full_draw;
        }
    } restore;
    MOX::global_data_seg = allocate::Allocate_Space(0x2800 + MAX_SHIPS - ORIGINAL_MAX_SHIPS);
    fs::current_path(fixture.root);
    // Provide only the asset read by menu setup, not the assets needed to draw the menu.
    fixture.Write("data/MAINMENU.LBX/001", std::string(sizeof(s_animation_header), '\0'));
    MAINMENU::show_mod_list = true;
    MAINMENU::autoload_save_slot = 9;
    MOX::current_screen = SCREEN_MAIN_MENU;
    MOX2::pan_main_menu_panel = 1;

    MAINMENU::Main_Menu_Screen(game::current_game);

    DOCTEST_CHECK(MAINMENU::autoload_save_slot == -1);
    DOCTEST_CHECK(MOX::current_screen == SCREEN_MAIN_MENU);
    DOCTEST_CHECK(MOX2::pan_main_menu_panel == 1);
}

DOCTEST_TEST_CASE("multiplayer file load restores reservations without rewriting damaged build queues") {
    Fixture fixture;
    MOX::global_data_seg = allocate::Allocate_Space(0x2800 + MAX_SHIPS - ORIGINAL_MAX_SHIPS);
    test_planets::Reset();
    test_stars::Resize(0);
    ship_slots::Resize(game::current_state, 0);
    auto& world = game::current_state;
    world = std::move(*std::make_unique<game::s_game_state>());
    world.player_count = 3;
    MOX::local_player = game::id_player{0};
    MOX::game_type = 2;
    MOX::max_map_scale = 30;
    MOX::cur_map_scale = 10;
    strcpy(world.players[0].name, "Tom");
    for (int player_idx = 0; player_idx < world.player_count; ++player_idx) {
        world.players[player_idx].objectives = PLAYER_OBJECTIVE_HUMAN;
        world.players[player_idx].surrender_to = game::NO_PLAYER;
    }
    test_stars::Resize(1);
    auto& star = test_stars::Record(0);
    star.orbit_planet_ids[3] = game::id_planet{0};
    star.orbit_planet_ids[1] = game::id_planet{1};
    star.colonize_player = game::owner_slot{0};
    strcpy(star.name, "Jacob");
    test_planets::Record(0).planet_type = PLANET_TYPE_PLANET;
    test_planets::Record(0).orbit = 3;
    test_planets::Record(0).star_id = star.id;
    test_planets::Record(0).colony_id = game::id_colony{0};
    test_planets::Record(1).planet_type = PLANET_TYPE_PLANET;
    test_planets::Record(1).orbit = 1;
    test_planets::Record(1).star_id = star.id;
    test_planets::Record(1).colony_id = game::NO_COLONY;
    test_planets::Record(1).food_per_farmer = 2;
    test_planets::Record(1).max_population = 8;
    auto& colony = test_colonies::Record(0);
    colony.owner = game::id_player{0};
    colony.planet_id = game::id_planet{0};
    colony.allocated_to = game::NO_PLAYER;
    std::ranges::fill(colony.producing, COLONY_PRODUCTION_NONE);
    colony.producing[0] = game::Queued_Ship_Product(game::id_ship{0});
    colony.producing[1] = COLONY_PRODUCTION_REPEAT;
    colony.producing[2] = BUILDING_RESEARCH_LAB;
    colony.production_spent = 565;
    colony.bought_outright = 85;
    colony.auto_building = 1;
    const int32_t saved_bc = world.players[0].bc;
    ship_slots::Grow(world, 1);
    s_ship_data ship{};
    ship.id = game::id_ship{0};
    ship.d.ship_type = SHIP_TYPE_COLONY;
    ship.d.cost = 650;
    ship.owner = game::owner_slot{0};
    ship.status = 6;
    ship.position.Set({game::e_ship_location::at_star, star.id});
    ship_slots::Put(world, 0, ship);
    world.next_ship_id = 1;
    bool expect_warning = false;
    bool from_popup = false;
    bool near_ship_limit = false;
    bool unknown_reservation_section = false;
    DOCTEST_SUBCASE("healthy build needs no warning") {}
    DOCTEST_SUBCASE("last available empire slot stays with its original owner") {
        near_ship_limit = true;
    }
    DOCTEST_SUBCASE("an unrecognized optional section falls back to rebuilding reservations") {
        unknown_reservation_section = true;
    }
    DOCTEST_SUBCASE("foreign completed ship warns without repairing") {
        ship_slots::At(world, 0).owner = game::owner_slot{1};
        ship_slots::At(world, 0).status = 0;
        expect_warning = true;
    }
    DOCTEST_SUBCASE("overlapping queue slots warn without repairing") {
        colony.producing[3] = colony.producing[0];
        expect_warning = true;
    }
    DOCTEST_SUBCASE("main menu load defers the warning without redrawing the outgoing popup") {
        MOX::game_type = 1; // Hotseat saves can be loaded through the main menu.
        colony.producing[3] = colony.producing[0];
        expect_warning = true;
        from_popup = true;
    }
    auto saved_hotseat_reservation = game::NO_COLONY;
    if (from_popup) {
        game::Reserve_Colony_Ids(world, world.player_count, world.stardate);
        DOCTEST_REQUIRE(world.colony_reservations[0].size() == 1);
        saved_hotseat_reservation = world.colony_reservations[0].front();
    }
    const auto saved_ship = ship_slots::At(world, 0);
    const std::vector<game::colony_product> saved_queue(std::begin(colony.producing), std::end(colony.producing));
    for (int zoom = 0; zoom < 4; ++zoom) {
        fixture.Write("data/BUFFER0.LBX/" + std::to_string(205 + zoom),
            std::string(sizeof(s_animation_header), '\0'));
    }
    config::s_effective_config effective;
    config::s_cfg_diagnostic diagnostic;
    bool loaded = false;
    DOCTEST_REQUIRE(config::Load_Startup_Config(game::current_game, "orion2re.cfg", "base_game", &effective, &loaded, &diagnostic));
    CONFIG_REFRESH::Resources_Loaded();
    CONFIG_REFRESH::Request_Resource_Reload();
    CONFIG_REFRESH::Reload_Resources_Between_Screens(game::current_game);
    constexpr int8_t saved_history_btns = 0x05; // History tab, with two graphs selected.
    world.players[0].history_btns = saved_history_btns;
    world.rules.game_difficulty = GAME_DIFFICULTY_HARD;
    std::vector<uint8_t> bytes(SAVEGAME::BUFFER_CAPACITY);
    SERIAL::Writer_ writer(bytes.data(), (uint32_t)bytes.size(), "test save overflow");
    std::string error;
    const char description[sizeof(SAVEGAME::s_metadata::description)] = "resource lifecycle";
    INITGAME::Init_Leaders(game::current_game);
    const bool written = SAVEGAME::Write_Game(game::current_game, game::current_session, MOX::settings,
        game_origin::state, &writer, description, 123, &error);
    DOCTEST_INFO(error);
    DOCTEST_REQUIRE(written);
    const auto saved_world = std::make_unique<game::s_game_state>(world);
    world = std::move(*std::make_unique<game::s_game_state>());
    world.player_count = saved_world->player_count;
    world.players = saved_world->players;
    world.leaders = saved_world->leaders;
    std::vector<uint8_t> empty_bytes(SAVEGAME::BUFFER_CAPACITY);
    SERIAL::Writer_ empty_writer(empty_bytes.data(), empty_bytes.size(), "empty save overflow");
    DOCTEST_REQUIRE(SAVEGAME::Write_Game(game::current_game, game::current_session, MOX::settings,
        game_origin::state, &empty_writer, description, 123, &error));
    const auto prior_off_flag = MOX::box_off_flag[0];
    MOX::box_off_flag[0] = -1;
    HAROLD::Init_Moving_Boxes();
    MOX::box_off_flag[0] = prior_off_flag;
    DOCTEST_CHECK(MOX::moveable_box[0].star_id.get() == game::NO_STAR);
    SERIAL::Reader_ rejected(empty_bytes.data(), empty_writer.Length() - 1, "truncated save", true);
    SAVEGAME::s_metadata rejected_metadata{};
    s_settings rejected_settings{};
    uint32_t rejected_seed = 0;
    DOCTEST_CHECK_FALSE(SAVEGAME::Read_Game(game::current_game, &rejected, &rejected_metadata, &rejected_settings, &rejected_seed));
    DOCTEST_CHECK(game::current_state.stars.empty());
    DOCTEST_CHECK(MOX::moveable_box[0].star_id.get() == game::NO_STAR);
    world = *saved_world;
    fixture.Write("SAVE1.GAM", std::string((char*)bytes.data(), writer.Length()));
    const auto prior = fs::current_path();
    struct Restore_Directory {
        fs::path path;
        ~Restore_Directory() {
            fs::current_path(path);
        }
    } restore{prior};
    fs::current_path(fixture.root);
    world.rules.game_difficulty = GAME_DIFFICULTY_EASY;
    std::string warning = "stale warning";
    if (from_popup) {
        MOX::current_screen = SCREEN_MAIN_MENU;
        fields::Assign_Auto_Function([] {
            DOCTEST_FAIL("Load_Game redrew the popup after releasing its screen data");
        },
            1);
        const auto loaded_game = FILEDEF::Load_Game(game::current_game, 0);
        fields::Deactivate_Auto_Function();
        fields::function = nullptr;
        DOCTEST_REQUIRE(loaded_game == 1);
    } else {
        DOCTEST_REQUIRE(FILEDEF::Load_Game(game::current_game, 0, &warning) == 1);
    }
    DOCTEST_CHECK(world.rules.game_difficulty == GAME_DIFFICULTY_HARD);
    DOCTEST_CHECK(world.players[0].history_btns == saved_history_btns);
    DOCTEST_CHECK(world.ships.size() == 1);
    DOCTEST_CHECK(saved_ship == ship_slots::At(world, 0));
    const auto& loaded_colony = world.colonies.at(game::id_colony{0});
    DOCTEST_CHECK(std::equal(saved_queue.begin(), saved_queue.end(), std::begin(loaded_colony.producing)));
    DOCTEST_CHECK((loaded_colony.production_spent == 565));
    DOCTEST_CHECK((loaded_colony.bought_outright == 85));
    DOCTEST_CHECK((loaded_colony.auto_building == 1));
    DOCTEST_CHECK(world.players[0].bc == saved_bc);
    DOCTEST_CHECK(world.colonies.size() == 1);
    DOCTEST_CHECK(test_planets::Record(1).colony_id == game::NO_COLONY);
    {
        const auto reservations = std::make_unique<game::s_game_state>(world);
        DOCTEST_CHECK(world.creation_budget.enabled == !from_popup);
        s_ship_design design{};
        design.ship_type = SHIP_TYPE_COLONY;
        if (!from_popup) world.creation_budget.peer = game::id_player{1};
        const auto first_ship = COLBLDG::Create_Ship_From_Design(world, game::id_player{1}, &design,
            game::id_colony{0}, world.rules.strategic_combat_flag != 0);
        DOCTEST_REQUIRE(first_ship != game::NO_SHIP);
        DOCTEST_CHECK(world.ships.at(first_ship).owner == game::owner_slot{1});
        if (!from_popup) {
            DOCTEST_CHECK(first_ship.id % MAX_PLAYERS == 1);
            world = *reservations;
            world.creation_budget.peer = game::id_player{2};
        }
        const auto second_ship = COLBLDG::Create_Ship_From_Design(world, game::id_player{2}, &design,
            game::id_colony{0}, world.rules.strategic_combat_flag != 0);
        DOCTEST_REQUIRE(second_ship != game::NO_SHIP);
        DOCTEST_CHECK(world.ships.at(second_ship).owner == game::owner_slot{2});
        if (!from_popup) DOCTEST_CHECK(second_ship.id % MAX_PLAYERS == 2);
        DOCTEST_CHECK(first_ship != second_ship);
        world = *reservations;
        if (from_popup) {
            DOCTEST_REQUIRE(world.colony_reservations[0].size() == 1);
            DOCTEST_CHECK(world.colony_reservations[0].front() == saved_hotseat_reservation);
        }
        DOCTEST_REQUIRE(COLONIZE::Found_Settlement(game::current_game, game::id_planet{1}, game::id_player{0}, false));
        const auto founded = test_planets::Record(1).colony_id;
        if (from_popup) DOCTEST_CHECK(founded == saved_hotseat_reservation);
        DOCTEST_REQUIRE(world.colonies.contains(founded));
        DOCTEST_CHECK(world.colonies.at(founded).planet_id == game::id_planet{1});
        DOCTEST_CHECK(world.colonies.at(founded).owner == game::id_player{0});
    }
    DOCTEST_CHECK(CONFIG_REFRESH::Resource_Reload_Pending());
    CONFIG_REFRESH::Reload_Resources_Between_Screens(game::current_game);
    DOCTEST_CHECK_FALSE(CONFIG_REFRESH::Resource_Reload_Pending());
    DOCTEST_CHECK(ESTRINGS::E_Strings(126)[0] == 'B');
    if (from_popup) warning = FILEDEF::Consume_Load_Warning();
    DOCTEST_CHECK(FILEDEF::Consume_Load_Warning().empty());
    DOCTEST_CHECK(warning.empty() == !expect_warning);
    if (expect_warning) {
        DOCTEST_CHECK(warning.find("Tom - Jacob IV") != std::string::npos);
        DOCTEST_CHECK(warning.find("earlier clean save") != std::string::npos);
        DOCTEST_CHECK(warning.find("requeue the intended ship there") != std::string::npos);
        DOCTEST_CHECK(warning.find("start a new game") != std::string::npos);
        DOCTEST_CHECK(warning.find("No build queues or production were changed") != std::string::npos);
    }

    const auto check_retirement = [&](bool refitting) {
        auto& world = game::current_state;
        const auto star = game::Create_Star(world);
        DOCTEST_REQUIRE(star);
        const auto planet = game::Create_Planet(world, {.star_id = *star});
        DOCTEST_REQUIRE(planet);
        const auto colony_id = game::Create_Colony(world, {.owner = 0, .planet_id = *planet});
        DOCTEST_REQUIRE(colony_id);
        world.stars.at(*star).orbit_planet_ids[0] = *planet;
        world.planets.at(*planet).colony_id = *colony_id;
        constexpr game::id_leader captain{0};
        constexpr game::id_ship refit{90000}, replacement{90001};
        auto& colony = world.colonies.at(*colony_id);
        std::ranges::fill(colony.producing, COLONY_PRODUCTION_NONE);
        if (refitting) colony.producing[0] = game::Queued_Ship_Product(refit);
        auto& leader = world.leaders.at(captain.id);
        leader.type = LEADER_TYPE_SHIP;
        leader.employer = game::id_player{0};
        leader.status = 1;
        leader.ship_location = refit;
        s_ship_data hull{.id = refit};
        hull.status = refitting ? 4 : 0;
        hull.owner = game::owner_slot{0};
        hull.officer_id = captain;
        hull.position.Set({game::e_ship_location::at_star, *star});
        ship_slots::Resize(world, 1);
        ship_slots::Put(world, 0, hull);
        if (refitting) COLBLDG::Delete_From_Colony_Queue(world, *colony_id, 0);
        else DOCTEST_REQUIRE(SHIPS::Kill_Ship(game::current_state, refit));
        DOCTEST_CHECK(world.ships.at(refit).status == 5);
        DOCTEST_CHECK(world.ships.at(refit).officer_id == game::NO_LEADER);
        DOCTEST_CHECK(leader.ship_location == game::NO_SHIP);
        DOCTEST_CHECK(leader.status == 0);

        hull.id = replacement;
        hull.status = 0;
        hull.officer_id = game::NO_LEADER;
        ship_slots::Put(world, 0, hull);
        world.next_ship_id = replacement.id + 1;
        DOCTEST_CHECK_FALSE(world.ships.contains(refit));

        SERIAL::Writer_ refit_save(bytes.data(), bytes.size(), "refit save overflow");
        DOCTEST_REQUIRE(SAVEGAME::Write_Game(game::current_game, game::current_session, MOX::settings,
            game_origin::state, &refit_save, description, 123, &error));
        SERIAL::Reader_ reload(bytes.data(), refit_save.Length(), "refit save underflow", true);
        DOCTEST_REQUIRE(SAVEGAME::Read_Game(game::current_game, &reload, &rejected_metadata, &rejected_settings, &rejected_seed, &error));
        DOCTEST_CHECK(world.leaders.at(captain.id).ship_location == game::NO_SHIP);
        DOCTEST_CHECK(world.leaders.at(captain.id).status == 0);
        DOCTEST_CHECK(world.colonies.at(*colony_id).producing[0] == COLONY_PRODUCTION_NONE);
        DOCTEST_CHECK(world.ships.at(replacement) == hull);
        if (!refitting) {
            std::vector<uint8_t> packet(NETMOX::NETMOX_MAX_GAME_DATA_PAYLOAD_BYTES);
            const auto size = NETMOX::Encode_Broadcast_Game_Data_Snapshot(game::current_game, packet.data(), static_cast<uint32_t>(packet.size()));
            DOCTEST_REQUIRE(size > 0);
            world.leaders.at(captain.id).ship_location = replacement;
            world.ships.at(replacement).officer_id = captain;
            DOCTEST_REQUIRE(NETMOX::Decode_Broadcast_Game_Data_Differential(game::current_game, packet.data(), size, 1) == 1);
            DOCTEST_CHECK(world.leaders.at(captain.id).ship_location == game::NO_SHIP);
            DOCTEST_CHECK(world.leaders.at(captain.id).status == 0);
            DOCTEST_CHECK(world.ships.at(replacement) == hull);
        }
    };
    DOCTEST_SUBCASE("a canceled captain-bearing refit can be saved after slot reuse") {
        check_retirement(true);
    }
    DOCTEST_SUBCASE("retirement pools an arrived captain before save and snapshot round-trips") {
        check_retirement(false);
    }
    DOCTEST_SUBCASE("editor replacement does not carry a captain across ship keys") {
        auto& world = game::current_state;
        const auto star = game::Create_Star(world);
        DOCTEST_REQUIRE(star);
        constexpr game::id_ship original{90000};
        constexpr game::id_leader captain{0};
        s_ship_data hull{.id = original};
        hull.owner = game::owner_slot{0};
        hull.officer_id = captain;
        hull.position.Set({game::e_ship_location::at_star, *star});
        ship_slots::Resize(world, 1);
        ship_slots::Put(world, 0, hull);
        world.next_ship_id = original.id + 1;
        auto& leader = world.leaders.at(captain.id);
        leader.type = LEADER_TYPE_SHIP;
        leader.status = 1;
        leader.employer = game::id_player{0};
        leader.ship_location = original;

        hull.status = 5;
        DOCTEST_REQUIRE(debug_game_editors::Store_Ship_Edit(world, original, hull) == original);
        DOCTEST_CHECK(world.ships.at(original).officer_id == game::NO_LEADER);
        DOCTEST_CHECK(leader.ship_location == game::NO_SHIP);
        DOCTEST_CHECK(leader.status == 0);

        // Also exercise an old destroyed record that still has both links.
        world.ships.at(original).officer_id = captain;
        leader.ship_location = original;
        leader.status = 1;
        hull.status = 0;
        const auto replacement = debug_game_editors::Store_Ship_Edit(world, original, hull);
        DOCTEST_REQUIRE(replacement != game::NO_SHIP);
        DOCTEST_CHECK(replacement != original);
        DOCTEST_CHECK_FALSE(world.ships.contains(original));
        DOCTEST_CHECK(world.ships.at(replacement).officer_id == game::NO_LEADER);
        DOCTEST_CHECK(leader.ship_location == game::NO_SHIP);

        SERIAL::Writer_ edited_save(bytes.data(), static_cast<uint32_t>(bytes.size()), "edited ship save overflow");
        DOCTEST_REQUIRE(SAVEGAME::Write_Game(game::current_game, game::current_session, MOX::settings,
            game_origin::state, &edited_save, description, 123, &error));
        SERIAL::Reader_ reload(bytes.data(), edited_save.Length(), "edited ship save underflow", true);
        DOCTEST_REQUIRE(SAVEGAME::Read_Game(game::current_game, &reload, &rejected_metadata, &rejected_settings, &rejected_seed, &error));
        DOCTEST_CHECK(world.leaders.at(captain.id).ship_location == game::NO_SHIP);
        DOCTEST_CHECK(world.leaders.at(captain.id).status == 0);
        DOCTEST_CHECK(world.ships.at(replacement).officer_id == game::NO_LEADER);
    }
    DOCTEST_SUBCASE("editor active ship edits preserve reciprocal captain assignments through reload") {
        auto& world = game::current_state;
        world.player_count = 2;
        const auto star = game::Create_Star(world);
        DOCTEST_REQUIRE(star);
        constexpr game::id_ship first{90000}, second{90001};
        constexpr game::id_leader captain{0}, other{1};
        ship_slots::Resize(world, 2);
        for (const auto [key, officer, slot] : {std::tuple{first, captain, 0}, std::tuple{second, other, 1}}) {
            s_ship_data ship{.id = key};
            ship.owner = game::owner_slot{0};
            ship.position.Set({game::e_ship_location::at_star, *star});
            ship.officer_id = officer;
            ship_slots::Put(world, slot, ship);
            auto& leader = world.leaders[officer.id];
            leader.type = LEADER_TYPE_SHIP;
            leader.status = 1;
            leader.employer = game::id_player{0};
            leader.ship_location = key;
        }
        world.next_ship_id = second.id + 1;
        auto draft = world.ships.at(first);
        draft.owner = game::owner_slot{1};
        DOCTEST_REQUIRE(debug_game_editors::Store_Ship_Edit(world, first, draft) == first);
        DOCTEST_CHECK(world.leaders[captain.id].ship_location == game::NO_SHIP);
        DOCTEST_CHECK(world.ships.at(first).officer_id == game::NO_LEADER);
        draft = world.ships.at(first);
        draft.officer_id = other;
        DOCTEST_CHECK(debug_game_editors::Store_Ship_Edit(world, first, draft) == game::NO_SHIP);
        DOCTEST_CHECK(world.ships.at(second).officer_id == other);

        draft.owner = game::owner_slot{0};
        DOCTEST_REQUIRE(debug_game_editors::Store_Ship_Edit(world, first, draft) == first);
        DOCTEST_CHECK(world.leaders[other.id].ship_location == first);
        DOCTEST_CHECK(world.ships.at(second).officer_id == game::NO_LEADER);
        DOCTEST_CHECK(game::Arrived_Captain(world, world.ships.at(first)) == other);
        draft = world.ships.at(first);
        draft.officer_id = game::NO_LEADER;
        DOCTEST_REQUIRE(debug_game_editors::Store_Ship_Edit(world, first, draft) == first);
        DOCTEST_CHECK(world.leaders[other.id].ship_location == game::NO_SHIP);
        draft.officer_id = captain;
        DOCTEST_REQUIRE(debug_game_editors::Store_Ship_Edit(world, first, draft) == first);
        world.ships.at(second).officer_id = captain;
        world.leaders[captain.id].special_skills = LEADER_SHIP_SKILL_NAVIGATOR;
        world.leaders[captain.id].general_skills = LEADER_GENERAL_SKILL_COMMANDO;

        SERIAL::Writer_ edited_save(bytes.data(), static_cast<uint32_t>(bytes.size()), "edited captain save overflow");
        DOCTEST_REQUIRE(SAVEGAME::Write_Game(game::current_game, game::current_session, MOX::settings,
            game_origin::state, &edited_save, description, 123, &error));
        SERIAL::Reader_ reload(bytes.data(), edited_save.Length(), "edited captain save underflow", true);
        DOCTEST_REQUIRE(SAVEGAME::Read_Game(game::current_game, &reload, &rejected_metadata, &rejected_settings, &rejected_seed, &error));
        DOCTEST_CHECK(world.leaders[captain.id].ship_location == first);
        DOCTEST_CHECK(game::Arrived_Captain(world, world.ships.at(first)) == captain);
        DOCTEST_CHECK(game::Arrived_Captain(world, world.ships.at(second)) == game::NO_LEADER);
        DOCTEST_REQUIRE(world.ships.at(second).officer_id == captain);
        for (const auto key : {first, second}) {
            const game::id_ship fleet[]{key};
            const game::s_star_destination destination{game::e_star_destination::star, *star};
            s_ship_move_info info{};
            SHIPMOVE::Evaluate_Fleet_Move(world, fleet, destination, &info);
            DOCTEST_CHECK((info.has_navigator > 0) == (key == first));
            s_invasion_player_bonuses bonuses{};
            invasion::Compute_Attacker_Officer_Bonus(game::current_state, fleet, &bonuses);
            DOCTEST_CHECK((bonuses.officer_bonus > 0) == (key == first));
            DOCTEST_CHECK(bonuses.officer_id.get() == (key == first ? captain : game::NO_LEADER));
        }
    }
    DOCTEST_SUBCASE("failed retreat reports retain the origin for multiple casualties including owner zero") {
        auto& world = game::current_state;
        world = std::move(*std::make_unique<game::s_game_state>());
        for (int i = 0; i < 2; ++i) world.players[i].objectives = PLAYER_OBJECTIVE_HUMAN;
        const auto origin = game::Create_Star(world);
        DOCTEST_REQUIRE(origin);
        world.player_count = 2;
        test::s_saved_array saved_first{world.first_message};
        test::s_saved_array saved_max{world.message_capacity};
        test::s_saved_array saved_n{world.message_count};
        test::s_saved_array saved_msgs{world.messages};
        world.first_message[0] = 0;
        world.first_message[1] = 10;
        world.message_capacity[0] = world.message_capacity[1] = 10;
        world.message_count[0] = world.message_count[1] = 0;
        ship_slots::Resize(world, 5);
        for (uint32_t i = 0; i < 4; ++i) {
            s_ship_data ship{.status = 9, .id = game::id_ship{90000 + i}};
            ship.owner = game::owner_slot{static_cast<int16_t>(i / 2)};
            ship.position.Set({game::e_ship_location::at_star, *origin});
            ship_slots::Put(world, i, ship);
        }
        s_ship_data monster{.id = game::id_ship{90004}};
        monster.owner = game::owner_slot{NONPLAYER_SHIP_TYPE_CRYSTAL};
        monster.position.Set({game::e_ship_location::at_star, game::NO_STAR, game::e_ship_target::antares});
        ship_slots::Put(world, 4, monster);
        world.next_ship_id = 90005;
        COMBFIND::Process_Retreating_Ships(game::current_game);
        for (int owner = 0; owner < 2; ++owner) {
            DOCTEST_REQUIRE(world.message_count[owner] == 1);
            const auto report = world.messages[world.first_message[owner]].View();
            DOCTEST_CHECK(report.msg_type == MSG_TYPE_FAILED_RETREAT);
            DOCTEST_CHECK(report.u.retreat.destination.star_id.get() == *origin);
            DOCTEST_CHECK(static_cast<int>(report.u.retreat.ships_lost) == 2);
        }
        for (uint32_t i = 0; i < 4; ++i) DOCTEST_CHECK(world.ships.at(game::id_ship{90000 + i}).status == 5);
        DOCTEST_CHECK(world.ships.at(monster.id).status == 0);
    }
    DOCTEST_SUBCASE("Antares retreat distinguishes portal row 72 from no portal") {
        auto& world = game::current_state;
        world = std::move(*std::make_unique<game::s_game_state>());
        world.player_count = 2;
        for (auto& player : world.players) player.objectives = PLAYER_OBJECTIVE_HUMAN;
        test_stars::Resize(73);
        auto& portal = test_stars::Record(72);
        portal.has_dimensional_portal.set_slot(0);
        portal.x = 120;
        portal.y = 80;
        test::s_saved_array saved_first{world.first_message};
        test::s_saved_array saved_max{world.message_capacity};
        test::s_saved_array saved_n{world.message_count};
        test::s_saved_array saved_msgs{world.messages};
        for (int i = 0; i < 2; ++i) {
            world.first_message[i] = 10 * i;
            world.message_capacity[i] = 10;
            world.message_count[i] = 0;
        }
        ship_slots::Resize(world, 3);
        for (int i = 0; i < 3; ++i) {
            s_ship_data ship{.id = game::id_ship{static_cast<uint32_t>(i)}};
            ship.owner = game::owner_slot{i == 0 ? 1 : 0};
            ship.position.Set({game::e_ship_location::at_star, game::NO_STAR, game::e_ship_target::antares});
            ship_slots::Put(world, i, ship);
        }
        world.next_ship_id = 3;

        COMBFIND::Process_Retreating_Ships(game::current_game);

        for (int i : {1, 2}) {
            const auto& ship = ship_slots::At(world, i);
            DOCTEST_CHECK(ship.status == 0);
            DOCTEST_CHECK(ship.position.star_id == portal.id);
            DOCTEST_CHECK(ship.x == portal.x);
            DOCTEST_CHECK(ship.y == portal.y);
        }
        DOCTEST_CHECK(world.message_count[0] == 0);
        DOCTEST_CHECK(ship_slots::At(world, 0).status == 5);
        DOCTEST_REQUIRE(world.message_count[1] == 1);
        const auto report = world.messages[world.first_message[1]].View();
        DOCTEST_CHECK(report.msg_type == MSG_TYPE_FAILED_RETREAT);
        DOCTEST_CHECK(report.u.retreat.destination.kind == game::e_star_destination::antares);
    }
    free((allocate::s_alloc_header*)MOX::global_data_seg - 1);
    MOX::global_data_seg = nullptr;
}

DOCTEST_TEST_CASE("strategic fleet recovery resolves fuel loss, portal returns and retirement in the supplied world") {
    constexpr game::id_player explorer{0}, stranded{1};
    constexpr game::id_ship fleet_a{90004}, fleet_b{90000}, return_a{90002}, return_b{90003},
        casualty{90001}, raider{90005}, monster{90006};
    constexpr game::id_leader captain{0};
    test::s_saved_value keep_monsters{COMBFIND::monsters_stay};
    test::s_saved_value retirement_roll{COMBFIND::monsters_stay_chance};
    COMBFIND::monsters_stay = 0;
    COMBFIND::monsters_stay_chance = 1;

    auto owner = std::make_unique<game::s_game>();
    auto& world = owner->world;
    world.player_count = 2;
    world.next_star_id = 70000;
    world.next_planet_id = 71000;
    world.next_colony_id = 72000;
    world.next_ship_id = 90007;
    world.players[explorer.id].ship_range = 4;
    world.players[explorer.id].ship_speed = 5;
    world.first_message[stranded.id] = 8;
    world.message_capacity[explorer.id] = world.message_capacity[stranded.id] = 8;
    const auto home = game::Create_Star(world, {.x = 120, .y = 80});
    const auto origin = game::Create_Star(world, {.x = 420, .y = 80});
    DOCTEST_REQUIRE(home);
    DOCTEST_REQUIRE(origin);
    const auto planet = game::Create_Planet(world, {.star_id = *home});
    DOCTEST_REQUIRE(planet);
    const auto colony = game::Create_Colony(world, {.owner = explorer, .planet_id = *planet, .n_pops = 1});
    DOCTEST_REQUIRE(colony);
    world.planets.at(*planet).colony_id = *colony;
    world.stars.at(*home).orbit_planet_ids[0] = *planet;
    world.stars.at(*home).has_colony.set(explorer);
    world.stars.at(*home).has_dimensional_portal.set(explorer);
    world.players[explorer.id].home_planet_id = *planet;

    ship_slots::Resize(world, 8);
    const auto add_ship = [&](int slot, game::id_ship key, game::owner_slot owner, bool at_antares = false) {
        s_ship_data ship{};
        ship.id = key;
        ship.owner = owner;
        ship.officer_id = game::NO_LEADER;
        ship.d.speed = 1;
        ship.x = 420;
        ship.y = 80;
        ship.mission = 4;
        ship.position.Set(at_antares ? game::s_ship_location{game::e_ship_location::at_star, game::NO_STAR, game::e_ship_target::antares}
                                    : game::s_ship_location{game::e_ship_location::at_star, *origin});
        ship_slots::Put(world, slot, ship);
    };
    add_ship(0, fleet_a, factions::From_Player(explorer));
    add_ship(2, fleet_b, factions::From_Player(explorer));
    add_ship(3, return_a, factions::From_Player(explorer), true);
    add_ship(4, return_b, factions::From_Player(explorer), true);
    add_ship(5, casualty, factions::From_Player(stranded));
    add_ship(6, raider, game::owner_slot{8});
    add_ship(7, monster, game::owner_slot{NONPLAYER_SHIP_TYPE_CRYSTAL});
    world.antarans.offensive_deployed[0] = 2;
    world.ships.at(casualty).officer_id = captain;
    world.leaders[captain.id] = {.type = LEADER_TYPE_SHIP, .status = 1, .employer = stranded,
        .id = captain, .ship_location = casualty};

    auto blocked_owner = std::make_unique<game::s_game>();
    blocked_owner->world = world;
    auto* blocked = &blocked_owner->world;
    blocked->events.records[EVENT_HYPERSPACE_FLUX].status = 2;
    blocked->stars.at(*home).has_dimensional_portal.reset(explorer);
    const auto blocked_before = std::make_unique<game::s_game_state>(*blocked);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);

    lostship::Lose_Out_Of_Range_Ships(*owner);
    for (const auto key : {fleet_a, fleet_b}) {
        const auto& ship = world.ships.at(key);
        DOCTEST_CHECK(int(ship.status) == 1);
        DOCTEST_CHECK(int(ship.mission) == 0);
        DOCTEST_CHECK(ship.position.kind == game::e_ship_location::in_flight);
        DOCTEST_CHECK(ship.position.star_id == *home);
    }
    for (const auto key : {return_a, return_b}) {
        const auto& ship = world.ships.at(key);
        DOCTEST_CHECK(int(ship.status) == 0);
        DOCTEST_CHECK(ship.position.star_id == *home);
        DOCTEST_CHECK(int(ship.x) == 120);
    }
    for (const auto key : {casualty, raider, monster}) DOCTEST_CHECK(int(world.ships.at(key).status) == 5);
    DOCTEST_CHECK(int(world.leaders[captain.id].status) == -2);
    DOCTEST_CHECK(int(world.antarans.offensive_deployed[0]) == 1);
    DOCTEST_CHECK(world.events.records[EVENT_SPACE_CRYSTAL].status == 4);
    DOCTEST_CHECK(world.random_seed == 3554416254u); // Crystal retirement, then one portal draw for both ships.
    DOCTEST_CHECK(world.message_count[explorer.id] == 0);
    DOCTEST_REQUIRE(world.message_count[stranded.id] == 1);
    const auto loss = world.messages[world.first_message[stranded.id]].View();
    DOCTEST_CHECK(loss.msg_type == MSG_TYPE_FAILED_RETREAT);
    DOCTEST_CHECK(loss.u.retreat.destination.star_id.get() == *origin);
    DOCTEST_CHECK(int(loss.u.retreat.reason) == 2);
    DOCTEST_CHECK(int(loss.u.retreat.leader_count) == 1);
    DOCTEST_CHECK(*blocked == *blocked_before);

    lostship::Lose_Out_Of_Range_Ships(*blocked_owner);
    DOCTEST_REQUIRE(blocked->message_count[explorer.id] == 2);
    const auto flux_loss = blocked->messages[0].View();
    const auto portal_loss = blocked->messages[1].View();
    DOCTEST_CHECK(flux_loss.u.retreat.destination.star_id.get() == *origin);
    DOCTEST_CHECK(int(flux_loss.u.retreat.reason) == 1);
    DOCTEST_CHECK(int(flux_loss.u.retreat.ships_lost) == 2);
    DOCTEST_CHECK(portal_loss.u.retreat.destination.kind == game::e_star_destination::antares);
    DOCTEST_CHECK(int(portal_loss.u.retreat.ships_lost) == 2);
    DOCTEST_CHECK(blocked->random_seed == 12345u);
    DOCTEST_CHECK(game::current_state == *live_before);
}

DOCTEST_TEST_CASE("strategic targeting resolves sneak attacks and monster priorities in the supplied world") {
    constexpr game::id_player attacker{0}, first_owner{1}, second_owner{2};
    constexpr game::owner_slot crystal{NONPLAYER_SHIP_TYPE_CRYSTAL};
    constexpr int hull = HULL_CRUISER;
    test::s_saved_value hull_data{TECHDATA::hull_data[hull]};
    test::s_saved_value laser{TECHDATA::weapons[WEAPON_LASER_CANNON]};
    TECHDATA::hull_data[hull].structure_hp = 100;
    TECHDATA::hull_data[hull].armor_hp = 100;
    TECHDATA::weapons[WEAPON_LASER_CANNON].type = WEAPON_TYPE_BEAM;
    TECHDATA::weapons[WEAPON_LASER_CANNON].max_damage = 80;

    auto state = std::make_unique<game::s_game_state>();
    auto& world = *state;
    world.player_count = 3;
    world.next_star_id = 70000;
    world.next_planet_id = 71000;
    world.next_colony_id = 72000;
    world.next_ship_id = 90002;
    const auto star = game::Create_Star(world);
    DOCTEST_REQUIRE(star);
    const game::s_star_destination destination{game::e_star_destination::star, *star};

    auto ai = std::make_unique<AIDATA::s_state>();
    const auto make_colony = [&](int orbit, game::id_player owner, int value) {
        const auto planet = game::Create_Planet(world, {.star_id = *star});
        DOCTEST_REQUIRE(planet);
        const auto colony = game::Create_Colony(world, {.owner = owner, .planet_id = *planet, .n_pops = 2});
        DOCTEST_REQUIRE(colony);
        world.planets.at(*planet).colony_id = *colony;
        world.stars.at(*star).orbit_planet_ids[orbit] = *planet;
        world.stars.at(*star).has_colony.set(owner);
        ai->planets[*planet].base_values[attacker.id] = ai->planets[*planet].base_values[owner.id] = value;
        return std::pair{*planet, *colony};
    };
    const auto [first_planet, first_colony] = make_colony(0, first_owner, 100);
    const auto second_colony = make_colony(1, second_owner, 200).second;
    auto& player = world.players[attacker.id];
    player.objectives = PLAYER_OBJECTIVE_EXPANSIONIST;
    player.treaty[first_owner.id] = player.treaty[second_owner.id] = 4;
    player.sneak_attack_planet = first_planet;
    player.sneak_attack_player = first_owner;
    player.war_buildup_duration = 12;
    world.players[first_owner.id].traits[TRAIT_LUCKY] = 1;

    ship_slots::Resize(world, 2);
    s_ship_data ship{};
    ship.id = game::id_ship{90000};
    ship.owner = ship.d.previous_owner = factions::From_Player(attacker);
    ship.officer_id = game::NO_LEADER;
    ship.d.size = hull;
    ship.d.armor_type = ARMOR_TITANIUM_ARMOR;
    ship.d.ship_type = SHIP_TYPE_COMBAT;
    ship.d.ship_weapon[0].type = WEAPON_LASER_CANNON;
    ship.d.ship_weapon[0].count = ship.d.ship_weapon[0].current_count = 10;
    ship.position.Set({game::e_ship_location::at_star, *star});
    ship_slots::Put(world, 0, ship);
    s_ship_data monster{};
    monster.id = game::id_ship{90001};
    monster.owner = crystal;
    monster.officer_id = game::NO_LEADER;
    monster.position.Set({game::e_ship_location::at_star, *star});
    ship_slots::Put(world, 1, monster);

    auto allied = std::make_unique<game::s_game_state>(world);
    allied->players[attacker.id].treaty[first_owner.id] = 2;
    allied->players[first_owner.id].traits[TRAIT_LUCKY] = 0;
    allied->players[second_owner.id].traits[TRAIT_LUCKY] = 1;
    const auto before = std::make_unique<game::s_game_state>(*allied);
    const auto live = std::make_unique<game::s_game_state>(game::current_state);

    const auto sneak = COMBFIND::Choose_Automated_Target(world, *ai, destination, factions::From_Player(attacker));
    DOCTEST_CHECK(sneak.colony == first_colony);
    DOCTEST_CHECK(sneak.defender == game::NO_OWNER);
    DOCTEST_CHECK(int(sneak.sneak_attack) == 1);
    DOCTEST_CHECK(player.sneak_attack_planet == game::NO_PLANET);
    DOCTEST_CHECK(player.sneak_attack_player == game::NO_PLAYER);
    DOCTEST_CHECK(player.war_buildup_duration == 0);
    DOCTEST_CHECK(*allied == *before);
    const auto normal = COMBFIND::Choose_Automated_Target(*allied, *ai, destination, factions::From_Player(attacker));
    DOCTEST_CHECK(normal.colony == second_colony);
    DOCTEST_CHECK(int(normal.sneak_attack) == 0);
    DOCTEST_CHECK(allied->random_seed == 0);

    game::owner_bitmap pending[MAX_STARS + 1]{};
    pending[0].set(attacker.id);
    pending[0].set(crystal.code);
    DOCTEST_CHECK(COMBFIND::Pick_Attacker_At_Star(world, destination, pending) == crystal);
    DOCTEST_CHECK(world.random_seed == 12345u);
    DOCTEST_CHECK(COMBFIND::Choose_Automated_Target(world, *ai, destination, crystal).colony == second_colony);
    DOCTEST_CHECK(COMBFIND::Choose_Automated_Target(*allied, *ai, destination, crystal).colony == first_colony);
    DOCTEST_CHECK(world.random_seed == 2802067423u);
    DOCTEST_CHECK(allied->random_seed == 3554416254u);
    DOCTEST_CHECK(world.colonies.at(first_colony).owner == first_owner);
    DOCTEST_CHECK(world.ships.at(ship.id).status == 0);
    DOCTEST_CHECK(game::current_state == *live);
}

DOCTEST_TEST_CASE("system discoveries resolve salvage, splinter colonies and artifacts in the supplied world") {
    constexpr game::id_player explorer{0}, rival{1};
    constexpr game::id_ship artifact_ship{90005}, blocker{90006};
    constexpr int16_t application = TECH_APP_JUMP_GATE;
    test::s_saved_value rewards{COMBFIND::system_discovery_bc};
    test::s_saved_value population{COLCALC::population_capacity};
    test::s_saved_value artifact_rule{MAPGEN::special_generation_config.artifacts_grant_technology};
    test::s_saved_array applications{TECHDATA::technology_applications};
    COMBFIND::system_discovery_bc = {40, 70};
    std::ranges::fill(COLCALC::population_capacity.climate, 100);
    COLCALC::population_capacity.size[PLANET_SIZE_MEDIUM] = 12;
    MAPGEN::special_generation_config.artifacts_grant_technology = 1;
    for (auto& app : TECHDATA::technology_applications) app.tech_field_id = TECH_FIELD_INVALID;
    TECHDATA::technology_applications[application].tech_field_id = TECH_FIELD_PHYSICS;

    auto owner = std::make_unique<game::s_game>();
    auto& state = owner->world;
    state.player_count = 2;
    state.stardate = 35100;
    state.rules.game_difficulty = GAME_DIFFICULTY_AVERAGE;
    state.next_star_id = 70000;
    state.next_planet_id = 71000;
    state.next_colony_id = 72000;
    state.next_ship_id = 90007;
    state.players[explorer.id].home_planet_id = game::NO_PLANET;
    state.players[rival.id].home_planet_id = game::NO_PLANET;
    state.players[rival.id].tech_fields[TECH_FIELD_PHYSICS] = 2;
    state.message_capacity[rival.id] = 4;
    const auto add_system = [&](int8_t special) {
        const auto star = game::Create_Star(state, {.system_special = special});
        DOCTEST_REQUIRE(star);
        const auto planet = game::Create_Planet(state, {.star_id = *star, .planet_type = PLANET_TYPE_PLANET,
            .size = PLANET_SIZE_MEDIUM, .gravity_class = PLANET_GRAVITY_NORMAL_G,
            .climate = PLANET_CLIMATE_TERRAN, .planet_special = special});
        DOCTEST_REQUIRE(planet);
        state.stars.at(*star).orbit_planet_ids[0] = *planet;
        return std::pair{*star, *planet};
    };
    const auto [debris, debris_planet] = add_system(SYSTEM_SPECIAL_SPACE_DEBRIS);
    const auto cache = add_system(SYSTEM_SPECIAL_PIRATE_CACHE).first;
    const auto [splinter, splinter_planet] = add_system(SYSTEM_SPECIAL_SPLINTER_COLONY);
    const auto hero = add_system(SYSTEM_SPECIAL_MAROONED_HERO).first;
    const auto [artifact, artifact_planet] = add_system(SYSTEM_SPECIAL_ANCIENT_ARTIFACTS);

    ship_slots::Resize(state, 7);
    const auto orbit = [&](int slot, game::id_star star, game::owner_slot owner) {
        s_ship_data ship{};
        ship.id = game::id_ship{90000u + static_cast<uint32_t>(slot)};
        ship.owner = owner;
        ship.officer_id = game::NO_LEADER;
        ship.position.Set({game::e_ship_location::at_star, star});
        ship_slots::Put(state, slot, ship);
    };
    orbit(0, debris, factions::From_Player(explorer));
    orbit(1, debris, factions::From_Player(rival));
    orbit(2, cache, factions::From_Player(rival));
    orbit(3, splinter, factions::From_Player(explorer));
    orbit(4, hero, factions::From_Player(rival));
    orbit(5, artifact, factions::From_Player(rival));

    auto blocked_owner = std::make_unique<game::s_game>();
    auto* blocked = &blocked_owner->world;
    *blocked = state;
    s_ship_data monster{};
    monster.id = blocker;
    monster.owner = game::owner_slot{NONPLAYER_SHIP_TYPE_CRYSTAL};
    monster.position.Set({game::e_ship_location::at_star, splinter});
    ship_slots::Put(*blocked, 6, monster);
    auto& transport = blocked->ships.at(artifact_ship);
    transport.d.ship_type = SHIP_TYPE_TRANSPORT;
    transport.status = 1;
    transport.turns_left = 1;
    transport.position.Set({game::e_ship_location::in_flight, artifact});
    const auto blocked_before = std::make_unique<game::s_game_state>(*blocked);
    const auto live_before = std::make_unique<game::s_game_state>(game::current_state);
    const game::s_tech_grant_context context{};

    COMBFIND::Resolve_System_Discoveries(*owner, context);
    DOCTEST_CHECK(state.players[explorer.id].bc == 40);
    DOCTEST_CHECK(state.players[rival.id].bc == 70);
    DOCTEST_CHECK(int(state.stars.at(debris).system_special) == 50);
    DOCTEST_CHECK(int(state.stars.at(cache).system_special) == 61);
    DOCTEST_CHECK(int(state.stars.at(hero).system_special) == 81);
    const game::id_colony founded{72000};
    DOCTEST_REQUIRE(state.planets.at(splinter_planet).colony_id == founded);
    const auto& colony = state.colonies.at(founded);
    DOCTEST_CHECK(colony.owner == explorer);
    DOCTEST_CHECK(int(colony.n_pops) == 3);
    DOCTEST_CHECK(colony.pop[0].profession == POP::PROF_SCIENTIST);
    DOCTEST_CHECK(colony.pop[1].profession == POP::PROF_WORKER);
    DOCTEST_CHECK(colony.pop[2].profession == POP::PROF_SCIENTIST);
    DOCTEST_CHECK(state.stars.at(splinter).has_colony.test(explorer));
    DOCTEST_CHECK(state.stars.at(artifact).artifacts_gave_app == 1);
    DOCTEST_CHECK(state.players[rival.id].tech_applications[application] == TECH_RESEARCH_STATUS_RESEARCHED);
    DOCTEST_REQUIRE(state.report_count == 1);
    DOCTEST_CHECK((state.reports[0] == Make_Report(rival, s_report_artifacts{artifact_planet, application})));
    DOCTEST_REQUIRE(state.message_count[rival.id] == 1);
    const auto notice = state.messages[0].View();
    DOCTEST_CHECK(notice.msg_type == MSG_TYPE_ARTIFACTS);
    DOCTEST_CHECK(notice.u.artifacts.destination.star_id.get() == artifact);
    DOCTEST_CHECK(notice.u.artifacts.discovered_tech_apps[0] == application);
    DOCTEST_CHECK(state.random_seed == 551188310u);
    DOCTEST_CHECK(*blocked == *blocked_before);

    COMBFIND::Resolve_System_Discoveries(*owner, context);
    DOCTEST_CHECK(state.random_seed == 551188310u);
    DOCTEST_CHECK(state.planets.at(debris_planet).planet_special == SYSTEM_SPECIAL_NO_SPECIAL);
    DOCTEST_CHECK(state.planets.at(artifact_planet).planet_special == SYSTEM_SPECIAL_ANCIENT_ARTIFACTS);
    DOCTEST_CHECK(state.players[explorer.id].bc == 40);
    DOCTEST_CHECK(state.report_count == 1);

    COMBFIND::Resolve_System_Discoveries(*blocked_owner, context);
    DOCTEST_CHECK(blocked->planets.at(splinter_planet).colony_id == game::NO_COLONY);
    DOCTEST_CHECK(blocked->stars.at(splinter).system_special == SYSTEM_SPECIAL_SPLINTER_COLONY);
    DOCTEST_CHECK(blocked->stars.at(artifact).artifacts_gave_app == 0);
    DOCTEST_CHECK(blocked->report_count == 0);
    DOCTEST_CHECK(blocked->random_seed == 2802067423u);
    DOCTEST_CHECK(game::current_state == *live_before);
}

DOCTEST_TEST_CASE("original filename placeholder is replaced by the mod percentage research format") {
    Fixture fixture;
    auto research_table = [](char label, const std::string& format) {
        std::string data;
        for (int i = 0; i < 812; ++i) {
            data += i == 126 ? format : std::string(1, label) + std::to_string(i);
            data.push_back('\0');
        }
        data.resize(21000, '\0');
        return Fixture::Record(data);
    };
    fixture.Write("data/ESTRINGS.LBX/000", research_table('B', "????.lbx"));
    fixture.Write("data/mods/visual/data/ESTRINGS.LBX/000",
        research_table('M', "%sResearch: %s%d%%"));
    CONFIG_REFRESH::Resources_Loaded();
    for (bool mod : {false, true, false, true}) {
        fixture.Mount(mod);
        CONFIG_REFRESH::Request_Resource_Reload();
        CONFIG_REFRESH::Reload_Resources_Between_Screens(game::current_game);
        DOCTEST_CHECK(strcmp(ESTRINGS::E_Strings(126),
                          mod ? "%sResearch: %s%d%%" : "????.lbx") == 0);
        COLSUM::Load_Colsum_Strings();
        DOCTEST_CHECK(COLSUM::wee_event_strings[0] == ESTRINGS::E_Strings(0x104));
        DOCTEST_CHECK(COLSUM::wee_event_strings[35] == ESTRINGS::E_Strings(0x186));
        DOCTEST_CHECK(COLSUM::wee_event_strings[0][0] == (mod ? 'M' : 'B'));
    }
}
