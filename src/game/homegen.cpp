#include "pch.h"
#include "legacy_ids.h"
#include "string_overrides.h"

namespace HOMEGEN {
    const char s_Orion[8] = "Orion";

    struct s_home_generation_work {
        s_good_star* good_stars = nullptr;
        s_animation_header* progress_bitmap = nullptr;
        char progress_message[36]{};
        int16_t progress_count = 0;
        int32_t progress_max = 0;
    };

    static void Set_Up_Home_Gen_Msg(s_home_generation_work& work);
    static bool Modify_Home_Worlds(game::s_game_state& state, std::span<int16_t, MAX_PLAYERS> food_worlds, bool* companion_star);
    static uint8_t Ensure_At_Least_1_Food_Planet(game::s_game_state& state, std::span<int16_t, MAX_PLAYERS> food_worlds, bool companion_star);
    static int16_t Generate_Orion(game::s_game_state& state, int16_t scale, std::span<const int16_t> food_worlds);

    static int16_t Generation_Update_Interval(const game::s_game_state& state) {
        return std::ssize(state.stars) <= ORIGINAL_MAX_STARS ? 1 : 32;
    }

    static bool Should_Update_Generation(const game::s_game_state& state, int16_t star_idx) {
        return &state == &game::current_state && star_idx % Generation_Update_Interval(state) == 0;
    }

    static int32_t __cdecl Compare_Star_Dist(const s_star_dist* candidate_a, const s_star_dist* candidate_b) {
        if (candidate_a->dist == candidate_b->dist) {
            return 0;
        }

        return (candidate_a->dist > candidate_b->dist) ? 1 : -1;
    }

    int __cdecl qsort_1(const void* candidate_a_ptr, const void* candidate_b_ptr) {
        const s_orion_candidate* candidate_a = (const s_orion_candidate*)candidate_a_ptr;
        const s_orion_candidate* candidate_b = (const s_orion_candidate*)candidate_b_ptr;
        return candidate_a->dist - candidate_b->dist;
    }

    static int32_t Dist_Between_Stars(const game::s_game_state& state, int16_t star_idx_1, int16_t star_idx_2) {
        const auto* star1 = &state.stars.at(game::Star_Key_At_Row(state, star_idx_1));
        const auto* star2 = &state.stars.at(game::Star_Key_At_Row(state, star_idx_2));

        return Dist_Between_Points(star1->x, star1->y, star2->x, star2->y);
    }

    int32_t __cdecl Dist_Between_Stars(int16_t first, int16_t second) {
        return Dist_Between_Stars(game::current_state, first, second);
    }

    int32_t __cdecl Dist_Between_Points(int16_t x1, int16_t y1, int16_t x2, int16_t y2) {
        int32_t dx = (int32_t)x1 - (int32_t)x2;
        int32_t dy = (int32_t)y1 - (int32_t)y2;
        return (dx * dx) + (dy * dy);
    }

    static void Build_Min_Star_Distances(const game::s_game_state& state, s_good_star* good_stars, int32_t min_dist_sq) {
        for (int16_t i = 0; i < std::ssize(state.stars); ++i) {
            if (Should_Update_Generation(state, i)) {
                RUSS::Mox_Update();
            }

            s_good_star* current_star = &good_stars[i];
            current_star->star_count = 0;

            for (int16_t j = 0; j < std::ssize(state.stars); ++j) {
                int32_t dist = Dist_Between_Stars(state, i, j);

                if (dist >= min_dist_sq) {
                    struct_::Set_Bit_Field(current_star->star_bitmap, j);

                    current_star->star_distances[j] = dist;
                    current_star->star_count++;
                }
            }
        }
    }

    static uint8_t Build_Home_Star_List(game::s_game_state& state, s_home_generation_work& work, int16_t* home_stars_out, int32_t min_distance_sq) {
        const bool live = &state == &game::current_state;
        s_colors colors1 = live ? *MISC::Font_Colors2(4, 0x77, 0x79) : s_colors{};
        s_colors colors2 = live ? *MISC::Font_Colors2(4, 0x77, 0x7c) : s_colors{};

        CandidateList candidates[MAX_STARS];
        for (int i = 0; i < MAX_STARS; ++i) {
            candidates[i].count = 0;
            for (int j = 0; j < 20; ++j) candidates[i].stars[j] = 0;
        }

        if (std::ssize(state.stars) > 1) {
            for (int16_t current_star = 1; current_star < std::ssize(state.stars); ++current_star) {
                bool update_progress = Should_Update_Generation(state, current_star);
                if (update_progress) {
                    RUSS::Mox_Update();
                }

                CandidateList* list = &candidates[current_star]; // Note: Original code uses index up to NUM_STARS
                list->count = 1;
                list->stars[0] = current_star;

                if (update_progress && work.progress_count < work.progress_max) {
                    fonts::Set_Font_Style(4, &colors1);
                    int16_t width = fonts::Get_String_Width(work.progress_message);
                    MISC::Draw_Advancing_Fill_Message(4, &work.progress_count, (uint16_t)work.progress_max, &colors1, &colors2, (640 - width) / 2, 215, work.progress_message, work.progress_bitmap, 0);
                    RUSS::Mox_Sync_Update();
                }

                for (int16_t star_j = 1; star_j < std::ssize(state.stars); ++star_j) {
                    if (star_j == current_star) continue;

                    s_good_star* field = &work.good_stars[current_star];
                    if (struct_::Test_Bit_Field(field->star_bitmap, star_j)) {
                        bool valid = true;
                        for (int k = 0; k < list->count; ++k) {
                            int16_t existing_star = list->stars[k];
                            int32_t dist = Dist_Between_Stars(state, existing_star, star_j);
                            s_good_star* field_k = &work.good_stars[existing_star];
                            int16_t bit = struct_::Test_Bit_Field(field_k->star_bitmap, star_j);

                            if (existing_star != star_j && (bit == 0 || dist < min_distance_sq)) {
                                valid = false;
                                break;
                            }
                        }

                        if (valid) {
                            if (list->count < 20) {
                                list->stars[list->count++] = star_j;
                            }
                        }
                    }
                }
            }
        }

        int16_t selected_index = -1;
        int32_t pick_count = 1;
        for (int16_t si = 0; si < MAX_STARS; ++si) {
            if (Should_Update_Generation(state, si)) {
                RUSS::Mox_Update();
            }
            if (candidates[si].count >= state.player_count) {
                if (game_random::Random(state, pick_count) == 1) {
                    selected_index = si;
                    pick_count++;
                }
            }
        }

        if (selected_index >= 0) {
            CandidateList* sel_list = &candidates[selected_index];
            for (int i = 0; i < 4; ++i) {
                int idx1 = game_random::Random(state, sel_list->count) - 1;
                int idx2 = game_random::Random(state, sel_list->count) - 1;
                int16_t swapped_star = sel_list->stars[idx1];
                sel_list->stars[idx1] = sel_list->stars[idx2];
                sel_list->stars[idx2] = swapped_star;
            }

            // Clear the player-slot output list.
            for (int i = 0; i < MAX_PLAYERS; ++i) home_stars_out[i] = -1;

            for (int i = 0; i < state.player_count; ++i) {
                home_stars_out[i] = sel_list->stars[i];
            }
            return 0; // Success
        }

        return 1; // Failure
    }

    static bool Is_Added_Food_World(std::span<const int16_t> food_worlds, int16_t star_idx) {
        return std::ranges::find(food_worlds, star_idx) != food_worlds.end();
    }

    static void Randomize_Home_Worlds(game::s_game_state& state, int16_t* home_star_ids) {
        for (int32_t i = 0; i < 100; ++i) {
            int16_t idx1 = (uint16_t)game_random::Random(state, state.player_count) - 1;
            int16_t idx2 = (uint16_t)game_random::Random(state, state.player_count) - 1;

            if (idx1 != idx2) {
                int16_t swapped_home_star = home_star_ids[idx1];
                home_star_ids[idx1] = home_star_ids[idx2];
                home_star_ids[idx2] = swapped_home_star;
            }
        }
    }

    void __cdecl Randomize_Home_Worlds(int16_t* home_star_ids) {
        Randomize_Home_Worlds(game::current_state, home_star_ids);
    }

    uint16_t Generate_Home_Worlds(std::span<int16_t, MAX_PLAYERS> food_worlds) {
        return Generate_Home_Worlds(game::current_state, MOX::cur_map_scale, food_worlds);
    }

    uint16_t Generate_Home_Worlds(game::s_game_state& state, int16_t map_scale,
        std::span<int16_t, MAX_PLAYERS> food_worlds, bool* companion_star) {
        if (state.player_count <= 0 || state.player_count > MAX_PLAYERS || state.stars.size() > MAX_STARS || map_scale <= 0) return 0;
        const bool live = &state == &game::current_state;
        int16_t home_star_ids[MAX_PLAYERS];
        s_home_generation_work work;
        std::unique_ptr<s_good_star[]> scratch;

        s_colors local_color1 = live ? *MISC::Font_Colors2(4, 0x77, 0x79) : s_colors{};
        s_colors local_color2 = live ? *MISC::Font_Colors2(4, 0x77, 0x7c) : s_colors{};

        if (live) {
            work.good_stars = (s_good_star*)allocate::Allocate_First_Block(MOX::screen_seg, MAX_STARS * sizeof(*work.good_stars));
            memset(work.good_stars, 0, MAX_STARS * sizeof(*work.good_stars));
        } else {
            scratch = std::make_unique<s_good_star[]>(state.stars.size());
            work.good_stars = scratch.get();
        }

        std::ranges::fill(food_worlds, -1);

        if (live) {
            RUSS::Mox_Update();
            video::Set_Refresh_Full();
        }

        int16_t base_players = (int16_t)state.player_count;
        int16_t adj_players = base_players;
        if (base_players > 6) {
            adj_players += live ? MOX::g_galaxy_size : Galaxy_Size_For_Classic_Rules_(state.rules.galaxy_size);
        }
        int16_t max_retries = adj_players + 4;

        if (live) {
            RUSS::Mox_Update();
            Set_Up_Home_Gen_Msg(work);
        }

        while (true) {
            if (live) RUSS::Mox_Update();
            for (auto& [star_id, star] : state.stars) {
                star.owner = factions::From_Legacy(-1);
            }

            const int scale = live ? MOX::cur_map_scale : map_scale;
            const int64_t dx = (int64_t(state.geometry.max_x) * scale) / (adj_players * 10);
            const int64_t dy = (int64_t(state.geometry.max_y) * scale) / (adj_players * 10);
            int32_t min_dist_sq = static_cast<int32_t>(std::min<int64_t>(dx * dx + dy * dy, INT32_MAX));

            if (min_dist_sq < 15000) {
                min_dist_sq = 15000;
            }

            if (live && work.progress_count < (uint16_t)work.progress_max) {
                fonts::Set_Font_Style(4, &local_color1);
                int16_t text_width = fonts::Get_String_Width(work.progress_message);
                int16_t x_pos = (0x280 - text_width) / 2;
                MISC::Draw_Advancing_Fill_Message(4, &work.progress_count, (uint16_t)work.progress_max, &local_color1, &local_color2, x_pos, 215, work.progress_message, work.progress_bitmap, 0);
                RUSS::Mox_Sync_Update();
            }

            if (live) RUSS::Mox_Update();
            Build_Min_Star_Distances(state, work.good_stars, min_dist_sq);

            if (live && work.progress_count < (uint16_t)work.progress_max) {
                fonts::Set_Font_Style(4, &local_color1);
                int16_t text_width = fonts::Get_String_Width(work.progress_message);
                int16_t x_pos = (0x280 - text_width) / 2;
                MISC::Draw_Advancing_Fill_Message(4, &work.progress_count, (uint16_t)work.progress_max, &local_color1, &local_color2, x_pos, 215, work.progress_message, work.progress_bitmap, 0);
                RUSS::Mox_Sync_Update();
            }

            uint8_t ok = Build_Home_Star_List(state, work, home_star_ids, min_dist_sq);
            if (live) RUSS::Mox_Update();

            if (!ok) {
                break;
            }

            adj_players++;
            if (adj_players > max_retries) {
                return 0;
            }
        }

        Randomize_Home_Worlds(state, home_star_ids);

        for (int16_t i = 0; i < state.player_count; ++i) {
            state.stars.at(game::Star_Key_At_Row(state, home_star_ids[i])).owner = factions::From_Legacy((char)i);
        }

        if (!Modify_Home_Worlds(state, food_worlds, companion_star)) return 0;

        if (live) {
            fonts::Set_Font_Style(4, &local_color1);
            int16_t text_width = fonts::Get_String_Width(work.progress_message);
            int16_t x_pos = (0x280 - text_width) / 2;
            MISC::Draw_Advancing_Fill_Message(4, &work.progress_count, (uint16_t)work.progress_max, &local_color1, &local_color2, x_pos, 215, work.progress_message, work.progress_bitmap, 1);
            RUSS::Mox_Sync_Update();
        }

        if (MAPGEN::special_generation_config.generate_orion) {
            Generate_Orion(state, live ? MOX::cur_map_scale : map_scale, food_worlds);
        }
        return 1;
    }

    static void Set_Up_Home_Gen_Msg(s_home_generation_work& work) {
        // Retrieve and cache font colors for rendering
        s_colors colors1 = *MISC::Font_Colors2(4, 0x77, 0x79);
        s_colors colors2 = *MISC::Font_Colors2(4, 0x77, 0x7C);
        (void)colors2;

        // Determine home world generation counter limits
        if (std::ssize(game::current_state.stars) <= ORIGINAL_MAX_STARS) {
            work.progress_max = ((int32_t)std::ssize(game::current_state.stars) * 25) / 20;
        } else {
            const auto interval = Generation_Update_Interval(game::current_state);
            work.progress_max = (std::ssize(game::current_state.stars) + interval - 1) / interval + 2;
        }
        if (std::ssize(game::current_state.stars) > 54 && std::ssize(game::current_state.stars) <= ORIGINAL_MAX_STARS) {
            work.progress_max = 372;
        }

        video::Set_Page_Back();
        s_animation_header* lbx_buf = (s_animation_header*)buffer::Buffer_Reload(MAPGEN::s_raceopt_lbx, 0, MOX::global_cache_seg);
        animate::Draw(0, 0, lbx_buf);
        video::Copy_Back_To_Off();

        // Initialize background bitmap for the progress message
        uint32_t bmp_size = bitmap::Get_Bitmap_Size(325, 30);
        work.progress_bitmap = (s_animation_header*)allocate::Allocate_Next_Block(MOX::screen_seg, bmp_size);
        bitmap::Create_Blank_Bitmap(325, 30, work.progress_bitmap);

        // Load specific UI string and render it to the cached bitmap
        const char* msg_str = HAROLD::H_Message(0xA1);
        strlcpy(work.progress_message, msg_str, sizeof(work.progress_message));

        fonts::Set_Font_Style_Outline_Heavy(4, &colors1);
        fonts::Set_Outline_Color(2, 1);
        fonts::Print_To_Bitmap(0, 0, work.progress_message, work.progress_bitmap);
    }

    void __cdecl Assign_Home_Star_Names() {
        uint8_t is_race_assigned[14];
        for (int i = 0; i < 14; ++i) {
            is_race_assigned[i] = 0;
        }

        char* star_names = (char*)farload::Far_Reload_Data(MAPGEN::s_starname_lbx, 0, MOX::screen_seg, 0, 0x0D, 0x0F);
        for (int i = 0; i < 13; ++i) {
            string_overrides::Apply_String(MAPGEN::s_starname_lbx, i + 1, star_names + i * 15, 15);
        }

        for (int16_t i = 0; i < (int16_t)game::current_state.player_count; ++i) {
            s_player* plr = &game::current_state.players[i];
            int race_idx = (int)plr->race;

            if (is_race_assigned[race_idx] == 0) {
                char* src_name = &star_names[race_idx * 15];
                const auto home_planet_id = plr->home_planet_id;
                const auto home = game::current_state.planets.find(home_planet_id);
                if (home == game::current_state.planets.end()) continue;
                s_star_data* star = &game::current_state.stars.at(home->second.star_id);

                char* dst = star->name;
                char* src = src_name;
                while ((*dst++ = *src++) != '\0');

                is_race_assigned[race_idx] = 1;
            }
        }
    }

    /**
     * @brief Generates space monsters at eligible star systems based on user preferences and map scale.
     */
    void Make_System_Monsters(std::span<const int16_t> food_worlds, uint8_t space_monsters) {
        MOX2::user_wants_n_space_monsters = Make_System_Monsters(game::current_state, food_worlds,
            space_monsters, MOX2::user_wants_n_space_monsters, MOX::cur_map_scale);
    }

    uint8_t Make_System_Monsters(game::s_game_state& state, std::span<const int16_t> food_worlds,
        uint8_t space_monsters, uint8_t requested_count, int16_t map_scale) {
        const int16_t scaled_x = state.geometry.max_x * 10 / map_scale;
        const int16_t scaled_y = state.geometry.max_y * 10 / map_scale;
        uint32_t dist_limit_sq = (uint32_t)(scaled_x * scaled_x + scaled_y * scaled_y);

        const auto eligible = [&](int16_t row) {
            const auto& star = state.stars.at(state.star_order[row]);
            return strncmp(star.name, s_Orion, 6) != 0 && HAROLD::Home_Player_At_Star(state, row) == game::NO_PLAYER &&
                !HAROLD::Is_Colony_Star(state, row) && !Is_Added_Food_World(food_worlds, row) &&
                HAROLD::N_Satellites(state, row) != 0 && star.spectral_class != STAR_CLASS_BLACK_HOLE;
        };
        if (requested_count == 255) {
            if (space_monsters > MAPGEN::monster_generation_config.natural_count_cap) {
                space_monsters = MAPGEN::monster_generation_config.natural_count_cap;
            }
        } else {
            int eligible_count = 0;
            for (int16_t i = 0; i < std::ssize(state.star_order); ++i) eligible_count += eligible(i);
            space_monsters = requested_count = std::min<int>(requested_count, eligible_count);
            // Disable distance constraints for custom monster counts
            dist_limit_sq = 0;
        }

        if (space_monsters == 0) return requested_count;

        uint16_t weights[MAX_STARS]{};
        int16_t placed_monster_stars[MAX_STARS];
        for (int16_t i = 0; i < std::ssize(state.star_order); ++i) weights[i] = eligible(i);

        for (int m = 0; m < (int)space_monsters; ++m) {
            int divisor = (m * 2 > 1) ? (m * 2) : 1;
            int32_t current_min_dist = dist_limit_sq / divisor;

            int16_t selected_star = -1;
            int attempts = 0;
            bool success = false;

            do {
                const auto choice = RUSS::Choose_Weighted_Index_U16(state, weights, state.star_order.size());
                if (!choice) return requested_count;
                const int16_t star_idx = static_cast<int16_t>(*choice);
                bool dist_ok = true;

                for (int j = 0; j < m; ++j) {
                    if (Dist_Between_Stars(state, star_idx, placed_monster_stars[j]) < current_min_dist) {
                        dist_ok = false;
                        break;
                    }
                }

                if (dist_ok) {
                    selected_star = star_idx;
                    success = true;
                } else {
                    attempts++;
                    if (attempts > 250) {
                        success = true;
                    }
                }
            } while (!success);

            if (selected_star == -1) {
                return requested_count;
            }

            auto& star = state.stars.at(state.star_order[selected_star]);
            // Store original system special for later use
            star.twinkling1 = star.system_special;
            star.system_special = SYSTEM_SPECIAL_SPACE_MONSTER;

            weights[selected_star] = 0;
            placed_monster_stars[m] = selected_star;
        }
        return requested_count;
    }

    game::id_planet Random_Planet(game::s_game_state& state, game::id_star star_id) {
        uint16_t weights[5] = {0, 0, 0, 0, 0};
        const auto& star = state.stars.at(star_id);

        for (int16_t i = 0; i < 5; ++i) {
            const auto id = star.orbit_planet_ids[i];
            if (id != game::NO_PLANET) {
                const auto type = state.planets.at(id).planet_type;
                if (type >= PLANET_TYPE_ASTEROID && type <= PLANET_TYPE_PLANET) {
                    weights[i] = 1;
                }
            }
        }

        const auto choice = RUSS::Choose_Weighted_Index_U16(state, weights, 5);
        return choice ? star.orbit_planet_ids[*choice] : game::NO_PLANET;
    }

    void __cdecl Upgrade_Planet_Guarded_By_Monster(s_planet_data* planet, int16_t monster_type) {
        MAPGEN::s_generation_rolls local;
        Upgrade_Planet_Guarded_By_Monster(game::current_state, *planet, monster_type,
            local, MOX2::user_wants_n_space_monsters != 0);
    }

    void Upgrade_Planet_Guarded_By_Monster(game::s_game_state& state, s_planet_data& target,
        int16_t monster_type, MAPGEN::s_generation_rolls& rolls, bool allow_monsters) {
        auto* planet = &target;
        const auto choose = [&](const uint16_t* weights, uint32_t count) -> int16_t {
            const auto choice = RUSS::Choose_Weighted_Index_U16(state, weights, count);
            return choice ? static_cast<int16_t>(*choice) : -1;
        };
        bool should_upgrade_climate = true;
        uint16_t size_weights[PLANET_SIZE_COUNT] = {0};
        uint16_t mineral_weights[MINERAL_RESOURCE_COUNT] = {0};
        uint16_t climate_weights[PLANET_CLIMATE_COUNT] = {0};

        switch (monster_type) {
            case 10:
                size_weights[PLANET_SIZE_MEDIUM] = 1;
                size_weights[PLANET_SIZE_LARGE] = 1;
                size_weights[PLANET_SIZE_HUGE] = 1;
                mineral_weights[MINERAL_RESOURCE_RICH] = 1;
                mineral_weights[MINERAL_RESOURCE_ULTRA_RICH] = 1;
                if (planet->planet_type == PLANET_TYPE_PLANET) {
                    should_upgrade_climate = false;
                } else {
                    for (int i = 0; i < PLANET_CLIMATE_COUNT; ++i) climate_weights[i] = 1;
                }
                break;
            case 11:
            case 14:
                size_weights[PLANET_SIZE_LARGE] = 1;
                size_weights[PLANET_SIZE_HUGE] = 1;
                mineral_weights[MINERAL_RESOURCE_RICH] = 1;
                mineral_weights[MINERAL_RESOURCE_ULTRA_RICH] = 1;
                climate_weights[PLANET_CLIMATE_TERRAN] = 1;
                climate_weights[PLANET_CLIMATE_GAIA] = 1;
                break;
            case 12:
                size_weights[PLANET_SIZE_MEDIUM] = 1;
                size_weights[PLANET_SIZE_LARGE] = 1;
                size_weights[PLANET_SIZE_HUGE] = 1;
                mineral_weights[MINERAL_RESOURCE_RICH] = 1;
                mineral_weights[MINERAL_RESOURCE_ULTRA_RICH] = 1;
                climate_weights[PLANET_CLIMATE_TERRAN] = 1;
                climate_weights[PLANET_CLIMATE_GAIA] = 1;
                break;
            case 13:
                size_weights[PLANET_SIZE_LARGE] = 1;
                size_weights[PLANET_SIZE_HUGE] = 1;
                mineral_weights[MINERAL_RESOURCE_RICH] = 1;
                mineral_weights[MINERAL_RESOURCE_ULTRA_RICH] = 1;
                if (planet->planet_type == PLANET_TYPE_PLANET) {
                    should_upgrade_climate = false;
                } else {
                    for (int i = 0; i < PLANET_CLIMATE_COUNT; ++i) climate_weights[i] = 1;
                }
                break;
            default:
                break;
        }

        planet->planet_type = PLANET_TYPE_PLANET;

        int16_t new_size = choose(size_weights, PLANET_SIZE_COUNT);
        if ((int16_t)planet->size < new_size) {
            planet->size = (int8_t)new_size;
        }

        int16_t new_minerals = choose(mineral_weights, MINERAL_RESOURCE_COUNT);
        if ((int16_t)planet->mineral_class < new_minerals) {
            planet->mineral_class = (int8_t)new_minerals;
        }

        if (should_upgrade_climate) {
            int16_t new_climate = choose(climate_weights, PLANET_CLIMATE_COUNT);
            if ((int16_t)planet->climate < new_climate) {
                planet->climate = (int8_t)new_climate;
            }
        }

        auto& star = state.stars.at(planet->star_id);
        MAPGEN::Set_Secondary_Planet_Data(*planet, star);
        Set_Special_For_Star_Guarded_By_Monster(state, star, monster_type, rolls, allow_monsters);
    }

    static void Remove_Specials(game::s_game_state& state, s_star_data& star);
    static void Enforce_Gravity(game::s_game_state& state, s_planet_data& planet, s_planet_data& mineral_target,
        int8_t gravity_class, bool heavy_gravity_trait);

    static bool Modify_Home_Worlds(game::s_game_state& state, std::span<int16_t, MAX_PLAYERS> food_worlds, bool* companion_star) {
        int16_t home_star_ids[MAX_PLAYERS + 1];
        int16_t home_star_count = 0;

        home_star_ids[1] = -1;
        home_star_ids[2] = -1;
        home_star_ids[3] = -1;
        home_star_ids[4] = -1;
        home_star_ids[5] = -1;
        home_star_ids[6] = -1;
        home_star_ids[7] = -1;
        home_star_ids[MAX_PLAYERS] = -1;

        // Pass 1: Collect star IDs of all home worlds
        for (int16_t i = 0; i < std::ssize(state.star_order); ++i) {
            const auto star_id = state.star_order[i];
            int8_t owner = factions::Legacy_Code(state.stars.at(star_id).owner);
            if (owner >= 0 && owner < MAX_PLAYERS) {
                home_star_ids[home_star_count + 1] = i;
                home_star_count++;
            }
        }

        // Pass 2: Process and enforce traits on each home world
        for (int16_t i = 0; i < std::ssize(state.star_order); ++i) {
            const auto star_id = state.star_order[i];
            auto& star_record = state.stars.at(star_id);
            int16_t owner_idx = (int16_t)factions::Legacy_Code(star_record.owner);
            if (owner_idx >= 0 && owner_idx < MAX_PLAYERS) {
                s_player* player = &state.players[owner_idx];

                Enforce_3_Planet_Minimum(state, i, companion_star);

                int16_t climate_threshold = PLANET_CLIMATE_TERRAN;
                if (player->traits[TRAIT_AQUATIC] != 0) { // Aquatic
                    climate_threshold = PLANET_CLIMATE_OCEAN;
                }

                const auto home_planet_id = Enforce_Climate(state, star_id, climate_threshold);
                if (home_planet_id == game::NO_PLANET) return false;
                Remove_Specials(state, star_record);

                player->home_planet_id = home_planet_id;
                auto& home_planet = state.planets.at(home_planet_id);

                if (player->traits[TRAIT_LARGE_HOME_WORLD] == 0) { // Not Large Home World
                    Enforce_Medium_Planet_Size(home_planet);
                } else {
                    Set_Planet_Size(home_planet, PLANET_SIZE_LARGE);
                }

                Enforce_Planet_Type(home_planet);
                Enforce_Planet_Abundant_Mineral_Class(home_planet);

                if (player->traits[TRAIT_RICH_HOME_WORLD] > 0) { // Rich Home World
                    Enforce_Mineral_Richness(state, home_planet, MINERAL_RESOURCE_RICH);
                } else if (player->traits[TRAIT_RICH_HOME_WORLD] < 0) { // Poor Home World
                    Enforce_Mineral_Richness(state, home_planet, MINERAL_RESOURCE_POOR);
                }

                if (player->traits[TRAIT_ANCIENT_HOME_WORLD] != 0) { // Ancient Home World (Artifacts)
                    home_planet.planet_special = star_record.system_special = SYSTEM_SPECIAL_ANCIENT_ARTIFACTS;
                }

                int8_t gravity_type;
                if (player->traits[TRAIT_LOW_G_WORLD] != 0) {
                    gravity_type = PLANET_GRAVITY_LOW_G;
                } else {
                    gravity_type = (player->traits[TRAIT_HEAVY_G_WORLD] == 0) ? PLANET_GRAVITY_NORMAL_G : PLANET_GRAVITY_HEAVY_G;
                }
                // The original rule writes new minerals to a planet by player position.
                const auto mineral_target = state.planet_order.at(owner_idx);
                Enforce_Gravity(state, home_planet, state.planets.at(mineral_target), gravity_type,
                    player->traits[TRAIT_HEAVY_G_WORLD] != 0);
                home_planet.food_per_farmer = MAPGEN::Generate_Food_Per_Farmer(home_planet, star_record);
                home_planet.max_farms = MAPGEN::Generate_Max_Farms(home_planet, star_record);

                ERICNET::Init_Homeworld_Colony2(state, home_planet_id, player->id, 1);

                Guarantee_A_Planet_At_Min_Dist(state, i, 4, &home_star_ids[1], companion_star);

                if (star_record.system_special == SYSTEM_SPECIAL_SPACE_MONSTER) {
                    star_record.system_special = SYSTEM_SPECIAL_NO_SPECIAL;
                }
            }
        }

        if (&state == &game::current_state) Assign_Home_Star_Names();
        Ensure_At_Least_1_Food_Planet(state, food_worlds, companion_star && *companion_star);
        return true;
    }

    game::id_planet Enforce_Climate(game::s_game_state& state, game::id_star star_id, int16_t climate_id) {
        auto& star = state.stars.at(star_id);
        game::id_planet candidates[5];
        int candidate_count = 0;

        for (const auto& link : star.orbit_planet_ids) {
            const auto id = link;
            if (id == game::NO_PLANET) continue;
            candidates[candidate_count++] = id;
            auto& planet = state.planets.at(id);
            if (planet.climate == climate_id) {
                planet.food_per_farmer = MAPGEN::Generate_Food_Per_Farmer(planet, star);
                return id;
            }
        }

        if (candidate_count == 0) {
            if (&state != &game::current_state) return game::NO_PLANET;
            char error_msg[128];
            snprintf(error_msg, sizeof(error_msg), "Found no satellites after 3_MIN enforcement: Star key: %u", star_id.id);
            exitm::Exit_With_Message(error_msg);
        }

        // If no planet has the requested climate, we force one.
        for (int attempt = 0; &state == &game::current_state || attempt < 200; ++attempt) {
            int16_t valid_groups[PLANET_GROUP_COUNT];
            int16_t valid_group_count = 0;

            for (int16_t group_idx = 0; group_idx < PLANET_GROUP_COUNT; ++group_idx) {
                if (MOX::climate_roll_table[climate_id][group_idx] > 0) {
                    valid_groups[valid_group_count++] = group_idx;
                }
            }

            int8_t current_spectral = star.spectral_class;
            bool possible_with_spectral = false;

            if (current_spectral >= 0 && current_spectral < STAR_CLASS_BLACK_HOLE) {
                for (int16_t i = 0; i < 5; ++i) {
                    int8_t allowed_group = MAPGEN::environment_group[current_spectral][i];
                    for (int16_t j = 0; j < valid_group_count; ++j) {
                        if ((int16_t)allowed_group == valid_groups[j]) {
                            possible_with_spectral = true;
                            break;
                        }
                    }
                    if (possible_with_spectral) break;
                }
            }

            if (possible_with_spectral) {
                // Pick a random planet from the candidates and force the climate/group
                int16_t chosen_candidate = game_random::Random(state, candidate_count) - 1;
                const auto id = candidates[chosen_candidate];
                auto& planet = state.planets.at(id);
                planet.climate = (int8_t)climate_id;

                int16_t chosen_group_idx = game_random::Random(state, valid_group_count) - 1;
                planet.group = (int8_t)valid_groups[chosen_group_idx];
                planet.food_per_farmer = MAPGEN::Generate_Food_Per_Farmer(planet, star);
                return id;
            } else {
                // If the current star's spectral class cannot support this climate, regenerate it
                star.spectral_class = MAPGEN::Generate_Spectral_Class(state, state.rules.galaxy_age);
            }
        }
        return game::NO_PLANET;
    }

    void __cdecl Remove_Specials(int16_t star_idx) {
        auto& state = game::current_state;
        Remove_Specials(state, state.stars.at(game::Star_Key_At_Row(state, star_idx)));
    }

    static void Remove_Specials(game::s_game_state& state, s_star_data& star) {
        star.system_special = SYSTEM_SPECIAL_NO_SPECIAL;
        star.wormhole_star_id = game::NO_STAR;

        for (int i = 0; i < 5; ++i) {
            const auto planet_idx = star.orbit_planet_ids[i];
            if (planet_idx != game::NO_PLANET) {
                state.planets.at(planet_idx).planet_special = SYSTEM_SPECIAL_NO_SPECIAL;
            }
        }
    }

    void __cdecl Set_Planet_Size(s_planet_data& planet, int8_t size) {
        planet.size = size;
    }

    void __cdecl Enforce_Medium_Planet_Size(s_planet_data& planet) {
        if (planet.size != PLANET_SIZE_MEDIUM) {
            planet.size = PLANET_SIZE_MEDIUM;
            planet.max_farms = MOX::planet_max_farms[planet.size];
        }
    }

    void __cdecl Enforce_Planet_Type(s_planet_data& planet) {
        planet.planet_type = PLANET_TYPE_PLANET;
    }

    void __cdecl Enforce_Planet_Abundant_Mineral_Class(s_planet_data& planet) {
        planet.mineral_class = MINERAL_RESOURCE_ABUNDANT;
    }

    void __cdecl Set_System_Planet_Artifact_Special(s_planet_data& planet, int16_t star_idx) {
        planet.planet_special = SYSTEM_SPECIAL_ANCIENT_ARTIFACTS;
        game::current_state.stars.at(game::Star_Key_At_Row(game::current_state, star_idx)).system_special = SYSTEM_SPECIAL_ANCIENT_ARTIFACTS;
    }

    void __cdecl Enforce_Gravity(s_planet_data& planet, s_planet_data& mineral_target,
        int8_t gravity_class, bool heavy_gravity_trait) {
        Enforce_Gravity(game::current_state, planet, mineral_target, gravity_class, heavy_gravity_trait);
    }

    static void Enforce_Gravity(game::s_game_state& state, s_planet_data& planet, s_planet_data& mineral_target,
        int8_t gravity_class, bool heavy_gravity_trait) {
        planet.gravity_class = gravity_class;
        if (planet.mineral_class == MINERAL_RESOURCE_ULTRA_RICH && !heavy_gravity_trait) {
            mineral_target.mineral_class = MAPGEN::Generate_Mineral_Class(state, state.stars.at(planet.star_id));
        }
    }

    static void Add_Non_Food_Planets_To_List(const game::s_game_state& state, int16_t row, game::id_planet* list, int16_t* count);

    static uint8_t Ensure_At_Least_1_Food_Planet(game::s_game_state& state,
        std::span<int16_t, MAX_PLAYERS> food_worlds, bool companion_star) {
        game::id_planet planet_buffer[MAX_PLANETS];
        uint8_t overall_success = 1;

        for (auto& [roster_id, roster_colony] : state.colonies) {
            s_colony& colony = roster_colony;
            int8_t owner = legacy_world::Encode_Player_Slot(colony.owner);
            const auto planet_idx = colony.planet_id;

            if (planet_idx != game::NO_PLANET && state.players[owner].traits[TRAIT_EATS_MINERALS] == 0) {
                int16_t buffer_count = 0;
                int16_t food_star = -1;
                int16_t nearest_empty_star = -1;
                int16_t nearest_star_in_range = -1;
                int16_t min_dist = 999;
                uint8_t found_food_system = 0;

                int16_t colony_star = game::Star_Row(state, state.planets.at(planet_idx).star_id);

                for (int16_t star_idx = 1; star_idx < std::ssize(state.star_order); ++star_idx) {
                    const auto star_id = state.star_order[star_idx];
                    if (found_food_system != 0) break;

                    if (star_idx != colony_star) {
                        int16_t dist = GEO::Parsecs_Between_Stars(state, colony_star, star_idx);

                        if (dist < min_dist) {
                            min_dist = dist;
                            if (dist <= 6) {
                                nearest_star_in_range = star_idx;
                            }
                        }

                        if (dist <= 6) {
                            if (HAROLD::N_Planets_In_System(state, star_idx) == 0) {
                                if (state.stars.at(star_id).spectral_class != STAR_CLASS_BLACK_HOLE) {
                                    nearest_empty_star = star_idx;
                                }
                            } else {
                                found_food_system = (uint8_t)HAROLD::N_Food_Planets_In_System(state, star_idx);
                                if (found_food_system == 0) {
                                    Add_Non_Food_Planets_To_List(state, star_idx, planet_buffer, &buffer_count);
                                } else {
                                    if (food_star == -1) {
                                        food_star = star_idx;
                                    }
                                }
                            }
                        }
                    }
                }

                if (found_food_system == 0) {
                    if (nearest_empty_star != -1) {
                        int16_t orbit = Usable_Orbit(state, nearest_empty_star);
                        auto& link = state.stars.at(game::Star_Key_At_Row(state, nearest_empty_star)).orbit_planet_ids[orbit];
                        auto planet = Make_One_Planet(state, nearest_empty_star, orbit, 1, companion_star);
                        if (link == game::NO_PLANET) {
                            if (const auto id = game::Create_Planet(state, planet)) link = *id;
                        } else {
                            planet.id = link;
                            state.planets.at(planet.id) = planet;
                        }
                        if (link != game::NO_PLANET) food_star = nearest_empty_star;
                    } else if (nearest_star_in_range != -1 && buffer_count != 0) {
                        const auto choice = game_random::Random(state, buffer_count) - 1;
                        auto& planet = state.planets.at(planet_buffer[choice]);
                        const auto original_special = planet.planet_special;
                        food_star = game::Star_Row(state, planet.star_id);
                        planet = Make_One_Planet(state, food_star, planet.orbit, 1, companion_star);
                        planet.id = planet_buffer[choice];
                        planet.planet_special = original_special;
                    }
                } else {
                    if (buffer_count > 0 && food_star == -1) {
                        food_star = game::Star_Row(state, state.planets.at(planet_buffer[0]).star_id);
                    }
                }

                food_worlds[owner] = food_star;

                if (food_star >= 0 &&
                    state.stars.at(game::Star_Key_At_Row(state, food_star)).system_special == SYSTEM_SPECIAL_SPACE_MONSTER) {
                    state.stars.at(game::Star_Key_At_Row(state, food_star)).system_special = SYSTEM_SPECIAL_NO_SPECIAL;
                }

                if (food_star == -1 && state.players[owner].traits[TRAIT_EATS_MINERALS] == 0) {
                    overall_success = 0;
                }
            }
        }

        return overall_success;
    }

    void __cdecl Add_Non_Food_Planets_To_List(int16_t star_idx, game::id_planet* planet_list, int16_t* count_in_out) {
        Add_Non_Food_Planets_To_List(game::current_state, star_idx, planet_list, count_in_out);
    }

    static void Add_Non_Food_Planets_To_List(const game::s_game_state& state, int16_t star_idx, game::id_planet* planet_list, int16_t* count_in_out) {
        for (const auto& link : state.stars.at(game::Star_Key_At_Row(state, star_idx)).orbit_planet_ids) {
            const auto id = link;
            if (id != game::NO_PLANET) planet_list[(*count_in_out)++] = id;
        }
    }

    static int16_t Get_Orion_Star_Id(game::s_game_state& state, int16_t scale, std::span<const int16_t> food_worlds) {
        int16_t x_center = (scale * 253) / 10 + 21;
        int16_t y_center = (scale * 200) / 10 + 21;
        int16_t dist_limit = 4;

        const auto eligible = [&](int16_t row) {
            if (Is_Added_Food_World(food_worlds, row)) return false;
            const auto& star = state.stars.at(game::Star_Key_At_Row(state, row));
            for (int i = 0; i < state.player_count; ++i) {
                const auto home = state.players[i].home_planet_id;
                if (home != game::NO_PLANET && std::ranges::find(star.orbit_planet_ids, home) != std::end(star.orbit_planet_ids)) return false;
            }
            return true;
        };

        uint8_t visited[MAX_STARS];
        memset(visited, 0, sizeof(visited));

        s_orion_candidate candidates[MAX_STARS];
        memset(candidates, 0xFF, sizeof(candidates));

        int candidate_count = 0;
        do {
            if (dist_limit >= 8) break;

            for (int16_t i = 0; i < std::ssize(state.star_order); ++i) {
                const auto star_id = state.star_order[i];
                const auto& star_record = state.stars.at(star_id);
                if (visited[i] == 0) {
                    if (eligible(i)) {
                        int16_t d = GEO::Parsecs_Between_Points(star_record.x, star_record.y, x_center, y_center);
                        if (d < dist_limit) {
                            visited[i] = 1;
                            candidates[candidate_count].dist = (int32_t)d;
                            candidates[candidate_count].star_idx = i;
                            candidate_count++;
                        }
                    }
                }
            }
            dist_limit++;
        } while (candidate_count < 4);

        qsort(candidates, state.stars.size(), sizeof(s_orion_candidate), qsort_1);

        int valid_count = 0;
        for (int i = 0; i < (int)std::ssize(state.stars); ++i) {
            if (candidates[i].dist > 0) {
                candidates[valid_count].star_idx = candidates[i].star_idx;
                candidates[valid_count].dist = candidates[i].dist;
                valid_count++;
            }
        }

        int16_t selected_star;
        if (valid_count < 2) {
            bool has_eligible_star = false;
            for (int16_t row = 0; row < std::ssize(state.star_order); ++row) has_eligible_star |= eligible(row);
            if (!has_eligible_star) return -1;
            bool found = false;
            do {
                selected_star = game_random::Random(state, state.stars.size()) - 1;
                if (eligible(selected_star)) {
                    found = true;
                }
            } while (!found);
        } else {
            int r = game_random::Random(state, valid_count);
            selected_star = candidates[r - 1].star_idx;
        }

        return selected_star;
    }

    static int16_t Generate_Orion(game::s_game_state& state, int16_t scale, std::span<const int16_t> food_worlds) {
        int16_t orion_star_idx = Get_Orion_Star_Id(state, scale, food_worlds);
        if (orion_star_idx < 0) return -1;
        int16_t selected_orbit = -1;
        auto& first_star = state.stars.at(game::Star_Key_At_Row(state, 0));

        for (int16_t i = 0; i < 5; ++i) {
            if (first_star.orbit_planet_ids[i] != game::NO_PLANET && i > 2) {
                if (game_random::Random(state, i - 1) == 1) {
                    selected_orbit = i;
                }
            }
        }

        if (selected_orbit < 2) {
            selected_orbit = (int16_t)game_random::Random(state, 3) + 1;
        }

        auto target_id = first_star.orbit_planet_ids[selected_orbit];
        if (target_id == game::NO_PLANET) {
            const auto id = game::Create_Planet(state, {});
            if (!id) return -1;
            target_id = *id;
            first_star.orbit_planet_ids[selected_orbit] = *id;
        }

        for (int16_t i = 0; i < 5; ++i) {
            const auto id = first_star.orbit_planet_ids[i];
            if (i != selected_orbit && id != game::NO_PLANET) {
                state.planets.at(id).planet_type = PLANET_TYPE_ASTEROID;
            }
        }

        first_star.system_special = SYSTEM_SPECIAL_ORION_STAR;
        memcpy(first_star.name, "Orion", sizeof("Orion"));

        if (first_star.spectral_class == STAR_CLASS_BLACK_HOLE) {
            first_star.spectral_class =
                MAPGEN::Generate_Non_Black_Hole_Spectral_Class(state, state.rules.galaxy_age);
        }

        auto& selected_star = state.stars.at(game::Star_Key_At_Row(state, orion_star_idx));
        std::swap(first_star.x, selected_star.x);
        std::swap(first_star.y, selected_star.y);

        s_planet_data* p = &state.planets.at(target_id);
        *p = {.star_id = first_star.id, .id = target_id};
        p->orbit = (int8_t)selected_orbit;
        p->planet_type = PLANET_TYPE_PLANET;
        p->size = PLANET_SIZE_HUGE;
        p->gravity_class = PLANET_GRAVITY_NORMAL_G;
        p->group = PLANET_GROUP_LIFE_SUPPORTING;
        p->climate = PLANET_CLIMATE_GAIA;
        p->mineral_class = MINERAL_RESOURCE_ULTRA_RICH;
        p->planet_special = SYSTEM_SPECIAL_ORION_STAR;
        p->food_per_farmer = MAPGEN::Generate_Food_Per_Farmer(*p, first_star);
        p->max_farms = MAPGEN::Generate_Max_Farms(*p, first_star);

        return orion_star_idx;
    }
} // namespace HOMEGEN
