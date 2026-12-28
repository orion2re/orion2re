#include "pch.h"
#include "game/game_origin.h"
#include "ship_slots.h"

#include "leader_serialization.h"
#include "legacy_ids.h"
#include "ship_ids.h"
#include "string_overrides.h"

#include "lua/lua_game.h"
#include "lua/lua_game_ship_identity.h"

namespace INITGAME {

    void Init_Ships_Array() {
        orion2re::lua::game::Reset_Ship_Generations();
        game::current_state.ships.clear();
        game::current_state.ship_slots.clear();
        game::current_state.spare_ship_owners.fill({});
        game::current_state.creation_budget = {};
        // Setup is host-only. Issue multiplayer allowances after the initial galaxy exists.
        if (MOX::game_type != 2 && MOX::game_type != 3) SHIPMOVE::Allocate_New_Ship_Slots();
    }

    /**
     * @brief Initializes the global colonies array.
     * Clears the entire array and sets initial sentinel values for owner, planet, and officer.
     */
    void Init_Colonies_Array() {
        game::Reset_Colonies(game::current_state);
    }

    /**
     * Sets all game settings to their default values, clears specific memory ranges,
     * generates a default network game name using the current clock, and persists the settings.
     */
    void Set_Default_Game_Settings() {
        memset(&MOX::settings, 0, sizeof(MOX::settings));
        // Initialize general game settings
        MOX::settings.end_of_turn_summary = 1;
        MOX::settings.end_of_turn_wait = 1;
        MOX::settings.random_events = 1;
        MOX::settings.enemy_moves = 0;
        MOX::settings.expanding_help = 0;
        MOX::settings.auto_select_ships = 1;
        MOX::settings.animations_on = 1;
        MOX::settings.auto_select_colony = 0;
        MOX::settings.show_relocation_lines = 1;
        MOX::settings.show_gnn_report = 1;
        MOX::settings.auto_delete_tg_housing = 0;
        MOX::settings.auto_saves = 1;
        MOX::settings.only_show_serious_turn_summary_reports = 0;
        MOX::settings.ship_initiative = 1;
        MOX::settings.tactical_combat_speed = 0;
        MOX::settings.message_delay = 0;

        // Sound and Music
        MOX::settings.sound_fx_on = 1;
        MOX::settings.sound_fx_level = 50;
        MOX::settings.music_on = 1;
        MOX::settings.music_level = 50;

        // Galaxy and Difficulty
        MOX::settings.xenons_exist = 1;
        MOX::settings.game_difficulty = GAME_DIFFICULTY_TUTOR;
        MOX::settings.galaxy_size = GALAXY_SIZE_MEDIUM;
        MOX::settings.galaxy_age = GALAXY_AGE_AVERAGE;
        MOX::settings.strategic_combat_flag = 0;
        MOX::settings.starting_civilization_level = STARTING_CIVILIZATION_LEVEL_AVERAGE;
        MOX::settings.number_of_players = NEW_GAME_DEFAULT_PLAYER_COUNT;

        // Combat Flags
        MOX::settings.combat_speedx2_flag = 0;
        MOX::settings.combat_legal_moves_flag = 1;
        MOX::settings.combat_missile_impact_flag = 1;
        MOX::settings.combat_shields_arc_flag = 0;
        MOX::settings.combat_grid_flag = 0;

        // Save Slot and Versioning
        MOX::settings.active_save_slot = -1; // 0xFF
        MOX::settings.version = 0x82;

        MOX::settings.sound_driver_id = 2;
        MOX::settings.music_driver_id = 1;

        // Clear the first byte of each save-game description record.
        for (auto& save_game_description : MOX::save_game_description) {
            save_game_description.description[0] = '\0';
        }

        // Generate default network name: MOX-<clock % 10>
        const int32_t clock_value = (int32_t)clock();
        snprintf(MOX::settings.net_game_name, sizeof(MOX::settings.net_game_name), "MOX-%d", clock_value % 10);

        // Finalize default settings
        MULTPLAY::Set_Default_Online_Settings();
        INITGAME::Write_Game_Settings();
    }

    void Write_Game_Settings() {
        FILE* settings_file = fopen_case(GAME_SETTINGS_FILENAME, "wb");

        if (settings_file == nullptr) {
            exitm::Exit_With_Message("Unable to open ORION2RE.SET");
        }

        fwrite(&MOX::settings, sizeof(MOX::settings), 1, settings_file);
        fflush(settings_file);
        fclose(settings_file);
    }

    bool __cdecl Init_New_Game(int16_t game_difficulty, int16_t galaxy_size, int16_t galaxy_age, int16_t num_players, int16_t strategic_combat_flag, int16_t starting_civilization_level) {
        if (num_players != NEW_GAME_RANDOM_PLAYER_COUNT &&
            (num_players < 2 || num_players > MAX_PLAYERS)) {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
                "initgame: invalid player count %d (expected 2..%d or Random)",
                (int)num_players,
                (int)MAX_PLAYERS);
            return false;
        }
        AIDATA::Reset(&AIDATA::state);
        orion2re::lua::game::Reset_Semantic_State();
        const bool random_player_count =
            num_players == NEW_GAME_RANDOM_PLAYER_COUNT;
        num_players = Resolve_New_Game_Player_Count(num_players, game::current_state.players.data());
        if (random_player_count) {
            MOX::settings.number_of_players = NEW_GAME_RANDOM_PLAYER_COUNT;
        }

        bool extra_maps_generated = false;
        int16_t map_index = 0;
        int16_t generation_success;

        auto& rules = game::current_state.rules;
        rules = MOX::Read_Rules(MOX::settings);
        rules.start_of_game_seed = game_random::Get_Random_Seed();
        MOX2::Set_Game_Seed();
        game::current_state.stardate = 35000;
        game::current_state.player_count = num_players;

        Init_Ships_Array();
        RUSS::Mox_Update();
        Init_Colonies_Array();
        RUSS::Mox_Update();

        // Clear antaran invasion data (66 bytes)
        game::current_state.antarans = {};
        RUSS::Mox_Update();

        if (MOX::game_type != 2) {
            MOX::local_player = game::id_player{0};
        }

        Init_Leaders(game::current_state);
        RUSS::Mox_Update();
        Init_Players();
        RUSS::Mox_Update();
        BILL::Cache_Player_Scientist_Anim();
        RUSS::Mox_Update();
        MSG_::Allocate_Msg_Slots();

        MOX2::Set_Game_Seed();
        rules.start_of_game_seed = game_random::Get_Random_Seed();

        int16_t food_worlds[MAX_PLAYERS];
        const auto generation = std::make_unique<MAPGEN::s_map_generation>();
        do {
            MAPGEN::Universe_Generation(*generation, (uint8_t)galaxy_size, (uint8_t)galaxy_age, (int8_t)game_difficulty);
            RUSS::Mox_Update();

            generation_success = HOMEGEN::Generate_Home_Worlds(game::current_state, MOX::cur_map_scale,
                food_worlds, &generation->rolls.companion_star);
            RUSS::Mox_Update();

            if (generation_success != 0) {
                video::Set_Page_Off();
                graphics::Fill(0, 0, 0x27F, 0x1DF, 0);
                platform::Toggle_Pages_Stub();
                MAPGEN::Enforce_Configured_Planet_Max(food_worlds);
                MAPGEN::Set_Black_Hole_Visited_Flags();
                HAROLD::Confirm_Planet_And_Star_Index_Link(HAROLD::s_after_home_world_gen);

                if (rules.starting_civilization_level ==
                    STARTING_CIVILIZATION_LEVEL_ADVANCED) {
                    ADVCIV::Advanced_Civilization_Colonies(game::current_state, generation->rolls,
                        MOX2::user_wants_n_space_monsters != 0);
                    ADVCIV::Assign_Advanced_Civilization_Starting_Ships();
                }
            }

            if (map_index < MOX::maps_to_generate) {
                extra_maps_generated = true;
                MOX::star_fields_dim[0] = 33;
                MOX::star_fields_dim[1] = 29;
                MOX::star_fields_dim[2] = 25;
                MOX::star_fields_dim[3] = 23;
                MOX::star_fields_dim[4] = 21;
                MOX::star_fields_dim[5] = 17;

                HAROLD::Set_All_Visited_Flags();
                MAINSCR::Update_Star_Owners();
                video::Set_Page_Off();
                MAINSCR::Draw_Mini_Main_Screen();
                RUSS::Mox_Sync_Update();

                const int16_t map_no = map_index;
                map_index++;
                RUSS::PFMT(0, 0x17, RUSS::s_Map_d, map_no);

                RUSS::PFMT(0, 0x18, RUSS::s_Seed_ld, rules.start_of_game_seed);
                capture::Screen_Flic_Capture();
            }
        } while (generation_success == 0);

        if (extra_maps_generated) {
            exitm::Exit_With_Message("done");
        }

        Seed_Galaxy_Encounters(game::current_state, food_worlds, generation->rolls,
            MOX2::user_wants_n_space_monsters, MOX::cur_map_scale, SHIPS::Live_Nonplayer_Placement());

        std::string galaxy_diagnostic;
        if (!MAPGEN::Apply_Lua_Galaxy_Generator(&galaxy_diagnostic, generation.get())) {
            const std::string message =
                "Lua galaxy_generator failed: " + galaxy_diagnostic;
            exitm::Exit_With_Message(message.c_str());
        }

        Bootstrap_Generated_World(game::current_state, MOX::local_player);

        FILEDEF::Save_Game_Settings();
        RUSS::Mox_Update();
        MOX2::Init_Map_Pictures_Default_();

        if (MOX::game_type == 0) {
            FILEDEF::Save_Moo_Custom_Player_Data(game::current_state.players.data());
        }

        if (rules.starting_civilization_level ==
            STARTING_CIVILIZATION_LEVEL_POST_WARP) {
            TECHINIT::Grant_Postwarp_Technologies();
        }

        bool finalization_succeeded = false;
        if (MAPGEN::Finalize_Configured_New_Game(&finalization_succeeded, generation.get())) {
            COLCALC::Compute_All_Star_Colony_Stuff();
            COLCALC::All_Colony_Calculations();
            MAINSCR::Update_Star_Owners();
        }
        if (!finalization_succeeded) return false;
        if (MOX::game_type == 2 || MOX::game_type == 3) {
            game::current_state.creation_budget.enabled = true;
            game::current_state.creation_budget.peer = MOX::local_player;
            COLONIZE::Allocate_New_Colony_Slots();
            SHIPMOVE::Allocate_New_Ship_Slots();
        }
        game_origin::state = game_origin::Capture(game::current_state.players.data(), game::current_state.player_count, game_origin::Local_Date());
        FILEDEF::Save_Game(9);
        RUSS::Mox_Update();

        game_random::Set_Random_Seed(rules.start_of_game_seed);
        return true;
    }

    bool Generate_Native_Campaign(game::s_game_state& state, const s_native_campaign_setup& setup) {
        const auto& rules = state.rules;
        if (&state == &game::current_state || state.player_count < 2 || state.player_count > MAX_PLAYERS ||
            !state.stars.empty() || !state.planets.empty() || !state.colonies.empty() || !state.ships.empty() ||
            rules.strategic_combat_flag != 1 || rules.starting_civilization_level < 0 ||
            rules.starting_civilization_level >= STARTING_CIVILIZATION_LEVEL_COUNT ||
            rules.galaxy_size < 0 || rules.galaxy_size >= GALAXY_SIZE_COUNT ||
            setup.layout.star_count <= state.player_count || setup.max_attempts == 0 ||
            setup.placement.map_scale <= 0 || setup.placement.star_width <= 0 || setup.placement.star_height <= 0 ||
            (setup.viewer != game::NO_PLAYER && setup.viewer.id >= state.player_count)) return false;

        auto initial = std::make_unique<game::s_game_state>();
        initial->rules = rules;
        initial->geometry = state.geometry;
        initial->player_count = state.player_count;
        initial->players = state.players;
        initial->leaders = state.leaders;
        initial->stardate = 35000;
        initial->random_seed = rules.start_of_game_seed;
        if (!Init_Players(*initial, setup.player_names)) return false;
        MSG_::Allocate_Msg_Slots(*initial);

        auto generation = std::make_unique<MAPGEN::s_map_generation>(setup.star_names);
        auto layout = setup.layout;
        layout.allow_monster_specials &= setup.requested_monsters != 0;
        auto draft = std::make_unique<game::s_game_state>();
        auto& world = *draft;
        // Match the setup phase boundary: player rolls do not consume the layout stream.
        auto layout_seed = rules.start_of_game_seed;
        for (int attempt = 0; attempt < setup.max_attempts; ++attempt) {
            world = *initial;
            world.random_seed = layout_seed;
            std::array<int16_t, MAX_PLAYERS> food_worlds;
            if (!MAPGEN::Generate_Galaxy_Layout(world, *generation, layout) ||
                !HOMEGEN::Generate_Home_Worlds(world, layout.scale, food_worlds)) {
                layout_seed = world.random_seed;
                continue;
            }

            const auto players = std::span(world.players).first(world.player_count);
            if (!std::ranges::all_of(players, [&](const s_player& player) {
                const auto home = world.planets.find(player.home_planet_id);
                if (home == world.planets.end()) return false;
                const auto colony = world.colonies.find(home->second.colony_id);
                return colony != world.colonies.end() && colony->second.owner == player.id;
            })) return false;

            MAPGEN::Enforce_Configured_Planet_Max(world, food_worlds);
            MAPGEN::Set_Black_Hole_Visited_Flags(world);
            if (rules.starting_civilization_level == STARTING_CIVILIZATION_LEVEL_ADVANCED) {
                ADVCIV::Advanced_Civilization_Colonies(world, generation->rolls, layout.allow_monster_specials);
            }
            Seed_Galaxy_Encounters(world, food_worlds, generation->rolls, setup.requested_monsters,
                layout.scale, setup.placement);
            Bootstrap_Generated_World(world, setup.viewer);
            if (rules.starting_civilization_level == STARTING_CIVILIZATION_LEVEL_POST_WARP) {
                TECHINIT::Grant_Postwarp_Technologies(world, {});
            }
            if (MAPGEN::Finalize_Native_Galaxy(world)) {
                COLCALC::Compute_All_Star_Colony_Stuff(world);
                COLCALC::Refresh_Colony_Economy(world);
            }
            world.random_seed = rules.start_of_game_seed;
            state = std::move(world);
            return true;
        }
        return false;
    }

    std::optional<SHIPS::s_nonplayer_placement> Generate_Native_Campaign_From_Preset(
        game::s_game_state& state, const s_native_campaign_preset& setup) {
        if (&state == &game::current_state || !state.stars.empty() || !state.planets.empty() ||
            !state.colonies.empty() || !state.ships.empty()) return std::nullopt;
        auto draft = std::make_unique<game::s_game_state>(state);
        auto generation = std::make_unique<MAPGEN::s_map_generation>();
        // Name and nebula preparation is independent of the roster and layout streams.
        draft->random_seed = draft->rules.start_of_game_seed;
        auto preset = MAPGEN::Prepare_Native_Galaxy(*draft, *generation, setup.vocabulary, setup.nebula_extent);
        if (!preset) return std::nullopt;
        preset->layout.name_width = setup.name_width;
        const SHIPS::s_nonplayer_placement placement{preset->maximum_display_scale,
            preset->layout.star_width, preset->layout.star_height};
        if (!Generate_Native_Campaign(*draft, {setup.player_names, *generation, preset->layout, placement,
                setup.viewer, setup.requested_monsters, setup.max_attempts})) return std::nullopt;
        state = std::move(*draft);
        return placement;
    }

    void Bootstrap_Generated_World(game::s_game_state& state, game::id_player local_player) {
        const bool live = &state == &game::current_state;
        const auto service = [&] { if (live) RUSS::Mox_Update(); };
        const auto reserve_locally = [&] { return !live || (MOX::game_type != 2 && MOX::game_type != 3); };

        GEO::Initialize_Black_Hole_Blocks(state, 45);
        service();
        if (live) GEO::Initialize_Star_In_Nebula_Info();
        else GEO::Initialize_Star_In_Nebula_Info(state);
        service();

        if (live) {
            MOX2::Init_Map_Defaults();
            KEN::Ken_Init();
            HAROLD::Harold_Init();
            ERIC::Eric_Init();
        }
        BILL::Bill_Init(state);
        if (live) MAINSCR::Update_Star_Owners();
        else for (auto& [key, star] : state.stars) star.owner = factions::From_Player(HAROLD::Star_Owner(state, key, local_player));
        service();
        if (reserve_locally()) COLONIZE::Allocate_New_Colony_Slots(state);
        service();
        COLCALC::Twiddle_Initial_Homeworlds(state);
        service();
        if (reserve_locally()) {
            if (live) SHIPMOVE::Allocate_New_Ship_Slots();
            else ship_slots::Allocate_Reservations(state, local_player, 0, state.stardate);
        }
        service();
        COLCALC::Compute_All_Star_Colony_Stuff(state);
        service();
        TRADE::Process_Trade_And_Research_Agreements(state);
        service();
        if (live && MOX::settings.auto_select_colony != 0) Set_Initial_Colony_Auto_Selects();
        service();
        REPORT::Initialize_Reports(state);
        service();
        COLCALC::Init_Surrenders(state);
        service();
        service();
    }

    game::id_colony __cdecl Init_Colony(game::s_game_state& state, game::id_colony colony_id, game::id_planet planet_id, game::id_player owner) {
        return Init_Colony(state, colony_id, planet_id, owner, false);
    }

    game::id_colony Init_Colony(game::s_game_state& state, game::id_colony colony_id, game::id_planet planet_id, game::id_player owner, bool reuse_first_hole) {
        if (owner.id >= MAX_PLAYERS) return game::NO_COLONY;
        auto& planet = state.planets.at(planet_id);
        s_colony colony{.owner = owner, .planet_id = planet_id};
        std::ranges::fill(colony.producing, COLONY_PRODUCTION_NONE);
        colony.occupation_policy = 4;
        colony.just_produced = COLONY_PRODUCTION_NONE;
        if (colony_id == game::NO_COLONY) {
            if (state.colonies.size() >= MAX_COLONIES) return game::NO_COLONY;
            // Unscheduled creation must not claim an ID held by the round's reservation order.
            for (const auto& ids : state.colony_reservations) {
                if (!ids.empty()) state.next_colony_id = std::max(state.next_colony_id, ids.back().id + 1);
            }
            const auto created = game::Create_Colony(state, colony, reuse_first_hole);
            if (!created) return game::NO_COLONY;
            colony_id = *created;
        } else {
            const auto existing = state.colonies.find(colony_id);
            if (state.creation_budget.enabled && existing == state.colonies.end()) return game::NO_COLONY;
            if (existing != state.colonies.end() && existing->second.planet_id != planet_id) return game::NO_COLONY;
            if (!state.colonies.contains(colony_id) && state.colonies.size() >= MAX_COLONIES) return game::NO_COLONY;
            colony.id = colony_id;
            const auto [record, inserted] = state.colonies.insert_or_assign(colony.id, colony);
            if (inserted) Place_New_Colony_In_Slot(state, colony.id);
            state.next_colony_id = std::max(state.next_colony_id, colony_id.id + 1);
        }
        planet.colony_id = colony_id;

        // Mark the star system as visited/seen by the player
        state.stars.at(planet.star_id).visited.set(owner);

        return colony_id;
    }

    void __cdecl Init_Leaders(game::s_game_state& state) {
        char lbx_filename[20];
        HAROLD::Get_Officer_Data_LBX_Name(lbx_filename);

        constexpr auto size = MAX_LEADERS * SERIAL::LEGACY_LEADER_BYTES;
        const void* leader_records = farload::Far_Reload_Data(lbx_filename, 0, MOX::screen_seg, 0, MAX_LEADERS, SERIAL::LEGACY_LEADER_BYTES);
        SERIAL::Reader_ reader(leader_records, size, "invalid leader resource");
        if (!SERIAL::Read_Leader_State(state, reader, 7)) {
            exitm::Exit_With_Message("invalid leader resource");
        }

        for (int16_t i = 0; i < MAX_LEADERS; ++i) {
            auto& leader = state.leaders.at(i);
            if (i == OFFICER::progression.special_leaders.random_skills_colony_leader_id) {
                // Special handling for leader at index 41
                OFFICER::Get_Random_Skills(&leader.special_skills, &leader.general_skills, 2, 5, 1);
            } else if (i == OFFICER::progression.special_leaders.random_skills_ship_officer_id) {
                // Special handling for leader at index 52
                OFFICER::Get_Random_Skills(&leader.special_skills, &leader.general_skills, 1, 5, 1);
            } else if (i == 65) {
                // Special randomized tech application for leader at index 65
                leader.tech_application[0] = (uint8_t)game_random::Random(101);
                leader.tech_application[1] = (uint8_t)game_random::Random(102) + 101;
            }

            // Calculate and set the skill value for this leader.
            leader.skill_value = OFFICER::Officer_Skill_Value(leader);

            // Refresh systems after each leader update.
            RUSS::Mox_Update();
        }
    }

    void Set_Initial_Colony_Auto_Selects() {
        if (std::ssize(game::current_state.stars) <= 0) {
            return;
        }

        for (int16_t star_idx = 0; star_idx < std::ssize(game::current_state.star_order); ++star_idx) {
            const auto star_id = game::current_state.star_order[star_idx];
            // Initialize selection history to none (-1) for all planets in this system
            for (int planet_idx = 0; planet_idx < 8; ++planet_idx) {
                game::current_state.stars.at(star_id).last_planet_selected[planet_idx] = -1;
            }

            // Determine and set the default auto-selection logic for this star
            game::id_planet selected_planet_idx;
            HACCESS::Set_Colony_Auto_Select_For_Star(star_idx, MOX::local_player, &selected_planet_idx);
        }
    }

    static void Make_System_Monsters_Into_Ships(game::s_game_state& state, MAPGEN::s_generation_rolls& rolls,
        bool allow_monsters, const SHIPS::s_nonplayer_placement& placement) {
        const auto spawn = [&](int16_t type, game::id_star id) {
            if (state.ship_slots.size() < MAX_SHIPS) {
                ship_slots::Reserve(state, state.ship_slots.size(), game::owner_slot{MAX_PLAYERS});
            }
            SHIPS::Build_Nonplayer_Ship(state, type, game::Destination_At_Row(state, game::Star_Row(state, id)), 0, placement);
        };
        // Process standard Space Monsters
        for (const auto id : state.star_order) {
            auto& star = state.stars.at(id);
            if (star.system_special == SYSTEM_SPECIAL_SPACE_MONSTER) {
                const auto type = static_cast<int16_t>(game_random::Random(state, 5) + 9);
                const auto planet = HOMEGEN::Random_Planet(state, id);
                if (planet != game::NO_PLANET) spawn(type, id);

                // Restore previous special status from backup field and clear backup
                star.system_special = star.twinkling1;
                star.twinkling1 = 0;

                if (planet != game::NO_PLANET) {
                    HOMEGEN::Upgrade_Planet_Guarded_By_Monster(state, state.planets.at(planet), type, rolls, allow_monsters);
                }
            }
        }

        for (const auto id : state.star_order) {
            if (state.stars.at(id).system_special == SYSTEM_SPECIAL_ORION_STAR) {
                spawn(NONPLAYER_SHIP_TYPE_GUARDIAN, id);
                break;
            }
        }
    }

    void __cdecl Make_System_Monsters_Into_Ships() {
        MAPGEN::s_generation_rolls local;
        Make_System_Monsters_Into_Ships(game::current_state, local,
            MOX2::user_wants_n_space_monsters != 0, SHIPS::Live_Nonplayer_Placement());
    }

    void Seed_Galaxy_Encounters(game::s_game_state& state, std::span<const int16_t> food_worlds,
        MAPGEN::s_generation_rolls& rolls, uint8_t requested_monsters, int16_t map_scale,
        const SHIPS::s_nonplayer_placement& placement) {
        const bool live = &state == &game::current_state;
        const auto service = [&] { if (live) RUSS::Mox_Update(); };
        service();
        const auto requested = HOMEGEN::Make_System_Monsters(state, food_worlds, rolls.space_monsters,
            live ? MOX2::user_wants_n_space_monsters : requested_monsters, live ? MOX::cur_map_scale : map_scale);
        if (live) MOX2::user_wants_n_space_monsters = requested;
        service();
        Make_System_Monsters_Into_Ships(state, rolls, (live ? MOX2::user_wants_n_space_monsters : requested) != 0,
            live ? SHIPS::Live_Nonplayer_Placement() : placement);
        service();
        MAPGEN::Generate_Wormhole_Links(state, rolls.wormholes);
        service();
        if (state.rules.starting_civilization_level == STARTING_CIVILIZATION_LEVEL_ADVANCED) {
            OFFICER::Allocate_Adv_Civ_Game_Officers(state);
            service();
        }
        MAPGEN::Assign_Marooned_Heroes(state);
        service();
        service();
    }

} // namespace INITGAME
