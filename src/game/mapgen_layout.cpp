#include "pch.h"

using game::current_state;
#include "string_overrides.h"

namespace MAPGEN {
    namespace {
        int16_t Generation_Progress_Interval() {
            return std::ssize(current_state.stars) <= ORIGINAL_MAX_STARS ? 1 : 16;
        }

        bool Should_Update_Generation_Progress(int16_t star_idx) {
            return star_idx % Generation_Progress_Interval() == 0;
        }

        int16_t Generation_Progress_Max() {
            int16_t interval = Generation_Progress_Interval();
            return (int16_t)(((std::ssize(current_state.stars) + interval - 1) / interval) * 2);
        }

        int16_t Maximum_Galaxy_Grid_Y() {
            int16_t grid_y = 8;
            while ((((grid_y * 5) + 3) / 4) * grid_y < maximum_star_count) {
                ++grid_y;
            }
            return grid_y;
        }

        int16_t Maximum_Galaxy_Grid_X() {
            return (int16_t)(((Maximum_Galaxy_Grid_Y() * 5) + 3) / 4);
        }

        constexpr int16_t MAXIMUM_GALAXY_MAP_SCALE = 30;
        constexpr int16_t MAXIMUM_GALAXY_CELL_SIZE = 50;

        int16_t Maximum_Galaxy_Display_Scale() {
            const int32_t raw_cell_size = (MAXIMUM_GALAXY_CELL_SIZE * MAXIMUM_GALAXY_MAP_SCALE) / 10;
            const int32_t map_width = Maximum_Galaxy_Grid_X() * raw_cell_size;
            const int32_t map_height = Maximum_Galaxy_Grid_Y() * raw_cell_size;
            const int32_t scale_x = (map_width * 10 + 0x1FA - 1) / 0x1FA;
            const int32_t scale_y = (map_height * 10 + 0x190 - 1) / 0x190;
            return (int16_t)((scale_x > scale_y) ? scale_x : scale_y);
        }
    } // namespace

    struct s_layout_work {
        uint8_t attempts = 0;
        uint32_t maps_to_generate = 1;
        s_animation_header* progress_bitmap = nullptr;
        char progress_message[36]{};
        int16_t progress_count = 0;
    };

    static int16_t Scale_Coordinate(int16_t value, int16_t scale) {
        return static_cast<int16_t>(static_cast<int32_t>(value) * 10 / scale);
    }

    static int16_t Up_Scale_Coordinate(int16_t value, int16_t scale) {
        return static_cast<int16_t>(static_cast<int32_t>(value) * scale / 10);
    }

    static bool Star_XY_Invalid(const game::s_game_state& state, int16_t scale,
        int16_t target_idx, int16_t limit_x, int16_t limit_y, int16_t offset_val);

    static bool Set_Star_XYs(game::s_game_state& state, s_layout_work* live, const s_map_generation& generation,
        const s_layout_parameters& parameters, int16_t galaxy_age, bool generate_spectral, bool use_names) {
        const auto scale = parameters.scale;
        const auto x_cells = parameters.columns;
        int16_t x_cell_size = state.geometry.max_x / x_cells;
        int16_t y_cell_size = state.geometry.max_y / parameters.rows;
        int16_t scaled_max_x = Scale_Coordinate(state.geometry.max_x, scale);
        int16_t scaled_max_y = Scale_Coordinate(state.geometry.max_y, scale);

        s_colors font_colors_main{}, font_colors_alt{};
        if (live) {
            font_colors_main = *MISC::Font_Colors2(4, 'w', 'y');
            font_colors_alt = *MISC::Font_Colors2(4, 'w', '|');
            HAROLD::Set_Player_Font_Style(game::owner_slot{0}, 0);
            HAROLD::Map_Scale_To_Zoom_Level();
        }

        int16_t collision_h = 30;
        int8_t y_collision_padding = 4;
        switch (scale) {
            case 10:
            case 15:
                collision_h = 50;
                y_collision_padding = 8;
                break;
            case 20:
                collision_h = 36;
                y_collision_padding = 6;
                break;
            case 30:
                break;
        }

        const auto max_x = scaled_max_x - parameters.star_width / 2;
        const auto max_y = scaled_max_y - parameters.star_height / 2 - y_collision_padding;
        if (max_x < 0x18 || max_y < 0x16) return true;

        for (int16_t i = 0; i < std::ssize(state.stars); ++i) {
            bool update_progress = live && (generate_spectral || use_names) && Should_Update_Generation_Progress(i);
            if (update_progress) {
                RUSS::Mox_Update();
            }

            if (update_progress && live->maps_to_generate == 1) {
                fonts::Set_Font_Style(4, &font_colors_main);
                int16_t str_w = fonts::Get_String_Width(live->progress_message);
                MISC::Draw_Advancing_Fill_Message(4, &live->progress_count, Generation_Progress_Max(), &font_colors_main, &font_colors_alt, (0x280 - str_w) / 2, 0xD7, live->progress_message, live->progress_bitmap, 0);
                RUSS::Mox_Sync_Update();
            }

            auto& star = state.stars.at(state.star_order[i]);
            if (generate_spectral) star.spectral_class = Generate_Spectral_Class(state, galaxy_age);

            int16_t collision_w = parameters.name_width;
            if (use_names) {
                const auto& name = generation.names[i];
                const auto len = std::min(sizeof(star.name) - 1, static_cast<size_t>(std::ranges::find(name, '\0') - name.begin()));
                memcpy(star.name, name.data(), len);
                star.name[len] = '\0';
                if (live) {
                    HAROLD::Set_Player_Font_Style(game::owner_slot{0}, 0);
                    char formatted_name[32];
                    snprintf(formatted_name, sizeof(formatted_name), HAROLD::s___s__00556ae4, star.name);
                    if (len < 7) strlcat(formatted_name, "w", sizeof(formatted_name));
                    collision_w = fonts::Get_String_Width(formatted_name);
                }
            }

            if (!use_names || (live && live->attempts > 2)) {
                collision_w = static_cast<int16_t>(32 + game_random::Random(state, 8) +
                    game_random::Random(state, 8) + game_random::Random(state, 8));
            }

            int16_t retry_count = 0;
            if (live) {
                HAROLD::Set_Player_Font_Style(game::owner_slot{0}, 0);
                HAROLD::Map_Scale_To_Zoom_Level();
            }

            bool collision;
            do {
                int16_t rx, scaled_x;
                int draws = 0;
                do {
                    if (!live && ++draws > 512) return true;
                    rx = (int16_t)(game_random::Random(state, x_cell_size * 2) + (i % x_cells) * x_cell_size) % state.geometry.max_x;
                    scaled_x = Scale_Coordinate(rx, scale);
                } while (scaled_x < 0x18 || max_x < scaled_x);
                star.x = rx;

                int16_t ry, scaled_y;
                draws = 0;
                do {
                    if (!live && ++draws > 512) return true;
                    ry = (int16_t)(game_random::Random(state, y_cell_size * 2) + (y_cell_size * i) / x_cells) % state.geometry.max_y;
                    scaled_y = Scale_Coordinate(ry, scale);
                } while (scaled_y < 0x16 || max_y < scaled_y);
                star.y = ry;

                collision = Star_XY_Invalid(state, scale, i, collision_w, collision_h, scaled_x);
                if (!collision) break;

                if (++retry_count > 0x96) {
                    bool fallback_found = false;
                    int32_t fallback_min_x = 0x18;
                    int32_t fallback_min_y = 0x16;
                    int32_t fallback_range_x = max_x - fallback_min_x + 1;
                    int32_t fallback_range_y = max_y - fallback_min_y + 1;
                    int32_t fallback_attempt_limit = std::max<int32_t>(0x96, std::ssize(state.stars) * 8);

                    for (int32_t fallback_attempt = 0; fallback_attempt < fallback_attempt_limit; ++fallback_attempt) {
                        int32_t fx = game_random::Random(state, fallback_range_x) + fallback_min_x - 1;
                        int32_t fy = game_random::Random(state, fallback_range_y) + fallback_min_y - 1;
                        star.x = Up_Scale_Coordinate((int16_t)fx, scale);
                        star.y = Up_Scale_Coordinate((int16_t)fy, scale);

                        if (!Star_XY_Invalid(state, scale, i, collision_w, collision_h, (int16_t)fx)) {
                            fallback_found = true;
                            break;
                        }
                    }

                    if (!fallback_found) return true;
                    collision = false;
                }
            } while (collision);
        }
        return false;
    }

    int8_t Generate_Spectral_Class(game::s_game_state& state, int16_t star_type_index) {
        uint8_t weights[STAR_CLASS_COUNT];

        for (int32_t i = 0; i < STAR_CLASS_COUNT; ++i) {
            weights[i] = MOX::star_class_table[i][star_type_index];
        }
        if (!special_generation_config.generate_black_holes) {
            weights[STAR_CLASS_BLACK_HOLE] = 0;
        }

        int16_t choice = RUSS::Get_Weighted_Choice_Char(state, weights, STAR_CLASS_COUNT);
        return choice >= 0 ? (int8_t)choice : STAR_CLASS_M;
    }

    int8_t __cdecl Generate_Spectral_Class(int16_t star_type_index) {
        return Generate_Spectral_Class(current_state, star_type_index);
    }

    int8_t Generate_Non_Black_Hole_Spectral_Class(game::s_game_state& state, int16_t star_type_index) {
        for (int16_t attempt = 0; attempt < 200; ++attempt) {
            int8_t spectral_class = Generate_Spectral_Class(state, star_type_index);
            if (spectral_class < STAR_CLASS_BLACK_HOLE) {
                return spectral_class;
            }
        }

        return STAR_CLASS_M;
    }

    int8_t __cdecl Generate_Non_Black_Hole_Spectral_Class(int16_t star_type_index) {
        return Generate_Non_Black_Hole_Spectral_Class(current_state, star_type_index);
    }

    void __cdecl Set_Black_Hole_Visited_Flags() {
        Set_Black_Hole_Visited_Flags(current_state);
    }

    void Set_Black_Hole_Visited_Flags(game::s_game_state& state) {
        for (auto& [key, star_record] : state.stars) {
            if (star_record.spectral_class == STAR_CLASS_BLACK_HOLE) {
                star_record.visited = game::player_bitmap::All();
            }
        }
    }

    void Generate_Wormhole_Links(uint8_t wormholes) {
        Generate_Wormhole_Links(current_state, wormholes);
    }

    void Generate_Wormhole_Links(game::s_game_state& state, uint8_t wormholes) {
        if (!special_generation_config.generate_wormholes) return;
        const auto star_count = std::ssize(state.star_order);
        if (star_count < 2) return;

        uint8_t star_used[MAX_STARS];
        memset(star_used, 0, sizeof(star_used));

        for (int i = 0; i < state.player_count; ++i) {
            const auto home = state.planets.find(state.players[i].home_planet_id);
            if (home == state.planets.end()) continue;
            const auto row = game::Star_Row(state, home->second.star_id);
            if (row >= 0) star_used[row] = 1;
        }

        if (wormholes != 0) {
            for (int16_t wormhole_idx = 0; wormhole_idx < (int16_t)wormholes; ++wormhole_idx) {
                int16_t found_star_idx = -1;
                for (int attempt = 0; attempt <= 200; ++attempt) {
                    int16_t star_idx = game_random::Random(state, star_count - 1);
                    const auto& star = state.stars.at(state.star_order[star_idx]);
                    if (star_idx != 0 &&
                        star_used[star_idx] == 0 &&
                        star.system_special == SYSTEM_SPECIAL_NO_SPECIAL && HAROLD::N_Satellites(state, star_idx) != 0 &&
                        star.spectral_class != STAR_CLASS_BLACK_HOLE && game::Star_Row(state, star.wormhole_star_id) == -1) {
                        found_star_idx = star_idx;
                        break;
                    }
                }

                if (found_star_idx != -1) {
                    HAROLD::Set_Wormhole_Id(state, found_star_idx, star_used);
                }
            }
        }
    }

    void __cdecl Assign_Marooned_Heroes() {
        Assign_Marooned_Heroes(current_state);
    }

    void Assign_Marooned_Heroes(game::s_game_state& state) {
        for (const auto star_id : state.star_order) {
            auto& star_record = state.stars.at(star_id);
            if (star_record.system_special == SYSTEM_SPECIAL_MAROONED_HERO) {
                int16_t attempts = 0;
                bool stop_searching = false;
                int16_t selected_hero_idx = -1;

                do {
                    int16_t hero_candidate = (int16_t)game_random::Random(state, 38) - 1;

                    if (hero_candidate == 0x41 || state.leaders.at(hero_candidate).status != -1) {
                        attempts++;
                    } else {
                        selected_hero_idx = hero_candidate;
                        stop_searching = true;
                    }

                    if (attempts == 100) {
                        stop_searching = true;
                    }
                } while (!stop_searching);

                if (selected_hero_idx == -1) {
                    star_record.system_special = SYSTEM_SPECIAL_NO_SPECIAL;
                } else {
                    auto& leader = state.leaders.at(selected_hero_idx);
                    leader.status = 5;
                    leader.Set_Star_Location(star_id);
                }
            }
        }
    }
    static void Generate_Number_Of_Nebulas(game::s_game_state& state, int16_t galaxy_size, int16_t planned_stars, bool enabled) {
        state.geometry.nebula_count = 0;

        if (!enabled || !special_generation_config.generate_nebulas ||
            galaxy_size < 0 || galaxy_size >= GALAXY_SIZE_COUNT) {
            return;
        }

        const s_nebula_count_config& range = nebula_count[galaxy_size];
        int32_t count = range.minimum;
        if (range.maximum > range.minimum) {
            count += game_random::Random(state, range.maximum - range.minimum + 1) - 1;
        }
        if (range.scale_with_star_count) {
            count = (count * planned_stars + ORIGINAL_MAX_STARS * 2 - 1) /
                (ORIGINAL_MAX_STARS * 2);
        }
        state.geometry.nebula_count = (uint8_t)std::min<int32_t>(MAX_NEBULAS, count);
    }

    void __cdecl Generate_Number_Of_Nebulas(int16_t galaxy_size, int16_t) {
        Generate_Number_Of_Nebulas(current_state, galaxy_size, std::ssize(current_state.stars), MOX::nebula_screen_seg != nullptr);
    }

    static void Build_Min_Point_Distances(game::s_game_state& state, int16_t x, int16_t y,
        int16_t min_x, int16_t min_y, int16_t max_x, int16_t max_y, int32_t dist_sq,
        int16_t* out_points, int16_t* count, int16_t max_count);

    static constexpr int32_t POINT_BUFFER_VALUES = 30000 * 2;
    static constexpr int32_t COORD_BUFFER_VALUES = 10000 * 2;
    static constexpr int32_t WEIGHT_BUFFER_VALUES = 10000;

    static void Place_Nebulas(game::s_game_state& state, const s_layout_parameters& layout,
        s_nebula_extent extent, int16_t* point_buffer, int16_t* coord_buffer, uint16_t* weight_buffer,
        void (*update)()) {
        const auto service = [&] { if (update) update(); };
        auto& geometry = state.geometry;
        const auto scale = layout.scale;
        uint8_t nebula_types[MAX_NEBULAS];
        int16_t min_dist_param = 0x14;
        int16_t attempts = 0;

        for (int16_t i = 0; i < geometry.nebula_count; ++i) {
            service();
            nebula_types[i] = static_cast<uint8_t>(game_random::Random(state, 12) - 1);
            service();
        }

        if (layout.star_count > ORIGINAL_MAX_STARS) {
            int16_t scaled_map_max_x = Scale_Coordinate(geometry.max_x, scale);
            int16_t scaled_map_max_y = Scale_Coordinate(geometry.max_y, scale);
            int16_t nebula_width = Scale_Coordinate(0xA5, scale);
            int16_t nebula_height = Scale_Coordinate(0x82, scale);
            int16_t min_x = 10;
            int16_t min_y = 10;
            int16_t max_x = scaled_map_max_x - nebula_width;
            int16_t max_y = scaled_map_max_y - nebula_height;
            int16_t placed_x[MAX_NEBULAS];
            int16_t placed_y[MAX_NEBULAS];
            int32_t initial_dx = nebula_width + 40;
            int32_t initial_dy = nebula_height + 40;
            int32_t initial_min_dist_sq = initial_dx * initial_dx + initial_dy * initial_dy;

            for (int16_t i = 0; i < geometry.nebula_count; ++i) {
                bool placed = false;
                int32_t min_dist_sq = initial_min_dist_sq;

                for (int16_t relaxation = 0; relaxation < 8 && !placed; ++relaxation) {
                    for (int16_t attempt = 0; attempt < 500 && !placed; ++attempt) {
                        int16_t x = (int16_t)(game_random::Random(state, max_x - min_x + 1) + min_x - 1);
                        int16_t y = (int16_t)(game_random::Random(state, max_y - min_y + 1) + min_y - 1);
                        bool too_close = false;

                        for (int16_t j = 0; j < i; ++j) {
                            if (HOMEGEN::Dist_Between_Points(x, y, placed_x[j], placed_y[j]) < min_dist_sq) {
                                too_close = true;
                                break;
                            }
                        }

                        if (!too_close) {
                            placed_x[i] = x;
                            placed_y[i] = y;
                            placed = true;
                        }
                    }

                    min_dist_sq = min_dist_sq * 3 / 4;
                }

                if (!placed) {
                    placed_x[i] = (int16_t)(game_random::Random(state, max_x - min_x + 1) + min_x - 1);
                    placed_y[i] = (int16_t)(game_random::Random(state, max_y - min_y + 1) + min_y - 1);
                }

                geometry.nebulas[i].type = (int8_t)nebula_types[i];
                geometry.nebulas[i].x = Up_Scale_Coordinate(placed_x[i], scale);
                geometry.nebulas[i].y = Up_Scale_Coordinate(placed_y[i], scale);
            }

            return;
        }

        int16_t scaled_x_limit = Scale_Coordinate(0xA5, scale);
        int16_t scaled_y_limit = Scale_Coordinate(0x82, scale);
        int16_t scaled_x_limit_plus_20 = scaled_x_limit + 0x14;
        int16_t scaled_y_limit_plus_20 = scaled_y_limit + 0x14;

        while (true) {
            service();
            ++attempts;
            if (attempts > 100) {
                geometry.nebula_count = 1;
                break;
            }

            memset(point_buffer, 0, sizeof(*point_buffer) * POINT_BUFFER_VALUES);
            memset(coord_buffer, 0, sizeof(*coord_buffer) * COORD_BUFFER_VALUES);
            memset(weight_buffer, 0, sizeof(*weight_buffer) * WEIGHT_BUFFER_VALUES);
            service();

            int16_t start_x = (int16_t)game_random::Random(state, 0x1FA - extent.width);
            int16_t start_y = (int16_t)game_random::Random(state, 0x190 - extent.height);

            geometry.nebulas[0].type = (int8_t)nebula_types[0];
            geometry.nebulas[0].x = Up_Scale_Coordinate(start_x, scale);
            geometry.nebulas[0].y = Up_Scale_Coordinate(start_y, scale);

            if (geometry.nebula_count < 2) break;

            int16_t valid_points_count = 0;
            int32_t dx = (int32_t)(scaled_x_limit_plus_20 + min_dist_param);
            int32_t dy = (int32_t)(scaled_y_limit_plus_20 + min_dist_param);
            int32_t dist_sq_threshold = dx * dx + dy * dy;

            Build_Min_Point_Distances(state, start_x, start_y, 10, 10, 0x1FA - scaled_x_limit, 0x190 - scaled_y_limit, dist_sq_threshold, point_buffer, &valid_points_count, 30000);
            service();

            if (valid_points_count < geometry.nebula_count) {
                min_dist_param -= 10;
                continue;
            }

            coord_buffer[0] = start_x;
            coord_buffer[1] = start_y;
            weight_buffer[0] = 1;
            int16_t placed_count = 1;
            int16_t buffer_full = 0;

            for (int16_t i = 0; i < valid_points_count && buffer_full == 0; ++i) {
                int16_t px = point_buffer[i * 2];
                int16_t py = point_buffer[i * 2 + 1];

                int16_t too_close = 0;
                for (int16_t j = 0; j < placed_count; ++j) {
                    int16_t coord_x = coord_buffer[j * 2];
                    int16_t coord_y = coord_buffer[j * 2 + 1];

                    if (px != coord_x || py != coord_y) {
                        if (HOMEGEN::Dist_Between_Points(px, py, coord_x, coord_y) < dist_sq_threshold) {
                            too_close = 1;
                            break;
                        }
                    }
                }

                if (too_close == 0) {
                    coord_buffer[placed_count * 2] = point_buffer[i * 2];
                    coord_buffer[placed_count * 2 + 1] = point_buffer[i * 2 + 1];
                    weight_buffer[placed_count] = 1;
                    ++placed_count;
                    if (placed_count >= 10000) {
                        buffer_full = 1;
                    }
                }
            }

            service();
            if (geometry.nebula_count <= placed_count) {
                for (int16_t i = 0; i < geometry.nebula_count; ++i) {
                    const auto choice = *RUSS::Choose_Weighted_Index_U16(state, weight_buffer, placed_count);

                    geometry.nebulas[i].type = (int8_t)nebula_types[i];
                    geometry.nebulas[i].x = Up_Scale_Coordinate(coord_buffer[choice * 2], scale);
                    geometry.nebulas[i].y = Up_Scale_Coordinate(coord_buffer[choice * 2 + 1], scale);
                    weight_buffer[choice] = 0;
                }
                break;
            }

            if (attempts % 20 == 0) {
                min_dist_param -= 10;
            }
        }
    }

    void __cdecl Generate_Nebulas() {
        if (current_state.geometry.nebula_count == 0) return;
        allocate::Push_Block(MOX::screen_seg);
        auto* points = static_cast<int16_t*>(allocate::Allocate_Next_Block(MOX::screen_seg, sizeof(int16_t) * POINT_BUFFER_VALUES));
        auto* coords = static_cast<int16_t*>(allocate::Allocate_Next_Block(MOX::screen_seg, sizeof(int16_t) * COORD_BUFFER_VALUES));
        auto* weights = static_cast<uint16_t*>(allocate::Allocate_Next_Block(MOX::screen_seg, sizeof(uint16_t) * WEIGHT_BUFFER_VALUES));
        RUSS::Mox_Update();
        s_nebula_extent extent{};
        for (int i = 0; i < 12; ++i) {
            auto* anim = static_cast<s_animation_header*>(farload::Far_Reload("starbg.lbx", i * 4 + 6, MOX::nebula_screen_seg));
            if (i == 0) extent = {static_cast<int16_t>(animate::Get_Width(anim)), static_cast<int16_t>(animate::Get_Height(anim))};
        }
        const s_layout_parameters parameters{.star_count = static_cast<int16_t>(std::ssize(current_state.stars)),
            .columns = 0, .rows = 0, .scale = MOX::cur_map_scale};
        Place_Nebulas(current_state, parameters, extent, points, coords, weights, RUSS::Mox_Update);
        RUSS::Mox_Update();
        allocate::Pop_Block(MOX::screen_seg);
        Load_Nebula_Pictures();
    }

    std::optional<s_galaxy_preset> Resolve_Galaxy_Preset(int16_t gal_size) {
        if (gal_size < 0 || gal_size >= GALAXY_SIZE_COUNT) return std::nullopt;
        const auto& configured = layout[gal_size];
        s_galaxy_preset preset{
            .layout = {.star_count = star_count_by_galaxy_size[gal_size], .columns = 0, .rows = 0,
                .scale = static_cast<int16_t>(configured.star_spacing)},
            .width = static_cast<int16_t>(configured.width),
            .height = static_cast<int16_t>(configured.height),
            .maximum_display_scale = static_cast<int16_t>(configured.maximum_display_scale),
            .maximum_zoom = static_cast<int16_t>(configured.maximum_zoom_level),
            .initial_zoom = static_cast<int16_t>(configured.initial_zoom_level),
        };
        auto& grid = preset.layout;
        switch (Galaxy_Size_For_Classic_Rules_(gal_size)) {
            case GALAXY_SIZE_SMALL: grid.columns = 5; grid.rows = 4; break;
            case GALAXY_SIZE_MEDIUM: grid.columns = 6; grid.rows = 6; break;
            case GALAXY_SIZE_LARGE: grid.columns = 9; grid.rows = 6; break;
            case GALAXY_SIZE_HUGE: grid.columns = 9; grid.rows = 8; break;
#if MAX_STARS > ORIGINAL_MAX_STARS
            case GALAXY_SIZE_MAXIMUM: grid.columns = Maximum_Galaxy_Grid_X(); grid.rows = Maximum_Galaxy_Grid_Y(); break;
#endif
            default: return std::nullopt;
        }

#if MAX_STARS > ORIGINAL_MAX_STARS
        if (gal_size == GALAXY_SIZE_MAXIMUM && configured.automatic) {
            const int16_t raw_cell_size = (MAXIMUM_GALAXY_CELL_SIZE * MAXIMUM_GALAXY_MAP_SCALE) / 10;
            preset.width = grid.columns * raw_cell_size;
            preset.height = grid.rows * raw_cell_size;
            grid.scale = MAXIMUM_GALAXY_MAP_SCALE;
            preset.maximum_display_scale = Maximum_Galaxy_Display_Scale();
            preset.maximum_zoom = 3;
            preset.initial_zoom = 3;
        }
#endif
        return preset;
    }

    static void Set_Map_Bounds(game::s_game_state& state, const s_galaxy_preset& preset) {
        state.geometry.max_x = preset.width;
        state.geometry.max_y = preset.height;
    }

    std::optional<s_galaxy_preset> Prepare_Native_Galaxy(game::s_game_state& state, s_map_generation& generation,
        const s_star_vocabulary& vocabulary, std::optional<s_nebula_extent> nebula_extent) {
        if (&state == &current_state || !state.stars.empty() || !state.planets.empty() ||
            !state.colonies.empty() || !state.ships.empty()) return std::nullopt;
        const auto preset = Resolve_Galaxy_Preset(state.rules.galaxy_size);
        if (!preset) return std::nullopt;
        const auto& grid = preset->layout;
        if (grid.star_count <= 0 || grid.star_count > MAX_STARS || grid.scale <= 0 ||
            preset->width < grid.columns || preset->height < grid.rows) return std::nullopt;
        const int scaled_x = preset->width * 10 / grid.scale;
        const int scaled_y = preset->height * 10 / grid.scale;
        if (scaled_x > INT16_MAX || scaled_y > INT16_MAX) return std::nullopt;

        const auto& count = nebula_count[state.rules.galaxy_size];
        const bool place = nebula_extent && special_generation_config.generate_nebulas && (count.minimum || count.maximum);
        std::unique_ptr<int16_t[]> points, coords;
        std::unique_ptr<uint16_t[]> weights;
        if (place) {
            for (const auto& frames : MOX::nebula_pict_seg) {
                if (!frames[3]) return std::nullopt;
            }
            if (grid.star_count <= ORIGINAL_MAX_STARS) {
                if (nebula_extent->width <= 0 || nebula_extent->width >= 506 || nebula_extent->height <= 0 ||
                    nebula_extent->height >= 400 || scaled_x < 506 || scaled_y < 400) return std::nullopt;
                points = std::make_unique<int16_t[]>(POINT_BUFFER_VALUES);
                coords = std::make_unique<int16_t[]>(COORD_BUFFER_VALUES);
                weights = std::make_unique<uint16_t[]>(WEIGHT_BUFFER_VALUES);
            } else if (scaled_x - Scale_Coordinate(0xA5, grid.scale) < 10 ||
                       scaled_y - Scale_Coordinate(0x82, grid.scale) < 10) {
                return std::nullopt;
            }
        }

        uint16_t indices[STAR_NAME_COUNT];
        Randomize_Star_Names(state, indices);
        Prepare_Generated_Star_Names(generation, vocabulary.data(), indices);
        Set_Map_Bounds(state, *preset);
        state.geometry.nebulas.fill({});
        Generate_Number_Of_Nebulas(state, state.rules.galaxy_size, grid.star_count, place);
        if (state.geometry.nebula_count != 0) {
            Place_Nebulas(state, grid, *nebula_extent, points.get(), coords.get(), weights.get(), nullptr);
        }
        return preset;
    }

    static void Apply_Live_Map_Preset(const s_galaxy_preset& preset) {
        Set_Map_Bounds(current_state, preset);
        MOX::cur_map_scale = preset.layout.scale;
        MOX::max_map_scale = preset.maximum_display_scale;
        MOX::max_zoom_count = preset.maximum_zoom;
        MOX::zoom_count = preset.initial_zoom;
    }

    /** Initializes main-screen map dimensions and zoom levels for a galaxy preset. */
    void __cdecl Init_Main_Screen(uint8_t gal_size) {
        if (const auto preset = Resolve_Galaxy_Preset(gal_size)) Apply_Live_Map_Preset(*preset);
    }

    void __cdecl Load_Nebula_Pictures() {
        bool first_load = true;

        if (current_state.geometry.nebula_count == 0) {
            return;
        }

        for (int16_t type_val = 0; type_val < 12; ++type_val) {
            for (int16_t frame_idx = 0; frame_idx < 4; ++frame_idx) {
                RUSS::Mox_Update();
                int entry_num = type_val * 4 + frame_idx + 6;

                if (first_load) {
                    MOX::nebula_pict_seg[type_val][frame_idx] =
                        (s_animation_header*)farload::Far_Reload("starbg.lbx", entry_num, MOX::nebula_screen_seg);
                    first_load = false;
                } else {
                    MOX::nebula_pict_seg[type_val][frame_idx] =
                        (s_animation_header*)farload::Far_Reload_Next("starbg.lbx", entry_num, MOX::nebula_screen_seg);
                }
            }
        }
    }

    static bool Star_XY_Invalid(const game::s_game_state& state, int16_t scale,
        int16_t target_idx, int16_t limit_x, int16_t limit_y, int16_t offset_val) {
        const auto scaled_max_x = Scale_Coordinate(state.geometry.max_x, scale);

        bool is_invalid = false;
        if (target_idx <= 0) {
            return false;
        }

        for (int16_t i = 0; i < target_idx; ++i) {
            if (is_invalid) {
                break;
            }

            const auto& star_current = state.stars.at(state.star_order[i]);
            const auto& star_target = state.stars.at(state.star_order[target_idx]);

            if (star_current.spectral_class == STAR_CLASS_BLACK_HOLE || star_target.spectral_class == STAR_CLASS_BLACK_HOLE) {
                if (GEO::Parsecs_Between_Stars(state, target_idx, i) < 5) {
                    is_invalid = true;
                }
            } else {
                int32_t x1 = Scale_Coordinate(star_current.x, scale);
                int32_t x2 = Scale_Coordinate(star_target.x, scale);
                int32_t y1 = Scale_Coordinate(star_current.y, scale);
                int32_t y2 = Scale_Coordinate(star_target.y, scale);

                int32_t dx = x1 - x2;
                int32_t dy = y1 - y2;
                int32_t dist_sq = dx * dx + dy * dy;

                int32_t abs_dx = (dx < 0) ? -dx : dx;
                int32_t abs_dy = (dy < 0) ? -dy : dy;

                int16_t scaled_60 = Scale_Coordinate(60, scale);

                bool test0 = (dist_sq <= 800);
                bool test1 = (abs_dy < limit_y && abs_dx < limit_x);
                bool test2 = (abs_dy < 15 && abs_dx < scaled_60);
                bool test3 = ((limit_x * 2 / 3) + offset_val > scaled_max_x);

                if (test0 || test1 || test2 || test3) {
                    is_invalid = true;
                }
            }
        }

        return is_invalid;
    }

    /**
     * Corrects black holes that overlap nebulae by converting them to habitable stars.
     */
    void Black_Hole_Fix(game::s_game_state& state, int16_t galaxy_age) {
        Black_Hole_Fix(state, galaxy_age, GEO::Session_Nebulas_For(state));
    }

    void Black_Hole_Fix(game::s_game_state& state, int16_t galaxy_age, std::span<const s_nebula> nebulas, bool* companion_star) {
        for (const auto star_id : state.star_order) {
            s_star_data& star = state.stars.at(star_id);

            if (star.spectral_class == STAR_CLASS_BLACK_HOLE) {
                int16_t x = star.x;
                int16_t y = star.y;

                bool in_nebula_1 = GEO::Point_Is_In_Some_Nebula(x, y, nebulas);
                bool in_nebula_2 = GEO::Point_Is_In_Some_Nebula(x + 24, y, nebulas);
                bool in_nebula_3 = GEO::Point_Is_In_Some_Nebula(x, y + 24, nebulas);
                bool in_nebula_4 = GEO::Point_Is_In_Some_Nebula(x + 24, y + 24, nebulas);
                bool in_nebula_5 = GEO::Point_Is_In_Some_Nebula(x + 12, y, nebulas);
                bool in_nebula_6 = GEO::Point_Is_In_Some_Nebula(x + 24, y + 12, nebulas);
                bool in_nebula_7 = GEO::Point_Is_In_Some_Nebula(x + 12, y + 24, nebulas);
                bool in_nebula_8 = GEO::Point_Is_In_Some_Nebula(x, y + 12, nebulas);

                if (in_nebula_1 || in_nebula_2 || in_nebula_3 || in_nebula_4 ||
                    in_nebula_5 || in_nebula_6 || in_nebula_7 || in_nebula_8) {
                    star.spectral_class = Generate_Non_Black_Hole_Spectral_Class(state, galaxy_age);

                    int16_t satellite_count = Generate_Number_Of_Satellites(state, star);
                    for (int16_t satellite = 0; satellite < satellite_count; ++satellite) {
                        bool local = false;
                        Planet_Generation(state, star_id, companion_star ? *companion_star : local);
                    }
                    star.visited.reset();
                }
            }
        }
    }

    static void Build_Min_Point_Distances(game::s_game_state& state, int16_t x, int16_t y,
        int16_t min_x, int16_t min_y, int16_t max_x, int16_t max_y, int32_t dist_sq,
        int16_t* out_points, int16_t* count, int16_t max_count) {
        int16_t x_coords[640];
        int16_t y_coords[480];
        bool finished = false;

        memset(x_coords, 0xFF, sizeof(x_coords));
        memset(y_coords, 0xFF, sizeof(y_coords));

        for (int16_t i = min_x; i < max_x; ++i) {
            x_coords[i] = i;
        }
        for (int16_t i = min_y; i < max_y; ++i) {
            y_coords[i] = i;
        }

        HAROLD::Randomize_List(state, x_coords, 640, 0);
        HAROLD::Randomize_List(state, y_coords, 480, 0);

        for (int i = 0; i < 640; ++i) {
            if (finished) break;

            int16_t rx = x_coords[i];
            if (rx > -1) {
                for (int j = 0; j < 480; ++j) {
                    int16_t ry = y_coords[j];
                    if (ry > -1) {
                        int32_t dist = HOMEGEN::Dist_Between_Points(x, y, rx, ry);
                        if (dist >= dist_sq) {
                            int16_t current_count = *count;
                            out_points[current_count * 2] = rx;
                            out_points[current_count * 2 + 1] = ry;

                            *count = current_count + 1;

                            if (*count >= max_count) {
                                finished = true;
                                break;
                            }
                        }
                    }
                }
            }
        }
    }
    static void Reset_Layout_Stars(game::s_game_state& state, int16_t count) {
        game::Reset_Stars(state);
        for (int i = 0; i < count; ++i) game::Create_Star(state);
    }

    static bool Generate_Layout_Attempt(game::s_game_state& state, s_map_generation& generation,
        const s_layout_parameters& parameters, int16_t galaxy_age, s_layout_work* live,
        bool show_progress, s_colors* colors1, s_colors* colors2) {
        game::Reset_Planets(state);
        Reset_Layout_Stars(state, parameters.star_count);
        if (Set_Star_XYs(state, live, generation, parameters, galaxy_age, true, true)) return false;

        for (int16_t row = 0; row < std::ssize(state.star_order); ++row) {
            if (live) RUSS::Mox_Update();
            auto& star = state.stars.at(state.star_order[row]);
            memset(star.relocate_ship_to, 0xFF, sizeof(star.relocate_ship_to));
            std::ranges::fill(star.officer_id, game::NO_LEADER);
            star.wormhole_star_id = game::NO_STAR;
            if (live && show_progress && Should_Update_Generation_Progress(row)) {
                fonts::Set_Font_Style(4, colors1);
                const auto width = fonts::Get_String_Width(live->progress_message);
                MISC::Draw_Advancing_Fill_Message(4, &live->progress_count, Generation_Progress_Max(),
                    colors1, colors2, (640 - width) / 2, 215, live->progress_message, live->progress_bitmap, 0);
                RUSS::Mox_Sync_Update();
            }
            const bool allow_monsters = live ? MOX2::user_wants_n_space_monsters != 0 : parameters.allow_monster_specials;
            Populate_Planetary_System(state, row, generation.rolls, allow_monsters,
                live ? RUSS::Mox_Update : nullptr);
        }

        for (int retries = 0; ; ++retries) {
            if (state.geometry.nebula_count != 0) {
                Black_Hole_Fix(state, galaxy_age, GEO::Session_Nebulas_For(state), live ? &generation.rolls.companion_star : nullptr);
            }
            GEO::Initialize_Black_Hole_Blocks(state, 45);
            if (GEO::Map_Is_Connected(state)) return true;
            if (!live && retries >= 100) return false;
            const bool fit_failed = Set_Star_XYs(state, live, generation, parameters, galaxy_age, false, false);
            if (fit_failed && !live) return false;
        }
    }

    bool Generate_Galaxy_Layout(game::s_game_state& state, s_map_generation& generation,
        const s_layout_parameters& parameters) {
        if (&state == &current_state || !generation.names_ready || !state.colonies.empty() || !state.ships.empty() ||
            parameters.star_count <= 0 || parameters.star_count > MAX_STARS || parameters.columns <= 0 ||
            parameters.rows <= 0 || parameters.scale <= 0 || parameters.star_width <= 0 ||
            parameters.star_height <= 0 || parameters.name_width < 0 ||
            state.geometry.max_x < parameters.columns || state.geometry.max_y < parameters.rows ||
            state.geometry.max_x * 10 / parameters.scale > INT16_MAX || state.geometry.max_y * 10 / parameters.scale > INT16_MAX ||
            state.geometry.nebula_count > MAX_NEBULAS || state.rules.galaxy_age >= GALAXY_AGE_COUNT ||
            state.rules.game_difficulty >= GAME_DIFFICULTY_COUNT) return false;
        for (const auto& nebula : GEO::Session_Nebulas_For(state)) {
            if (!MOX::nebula_pict_seg[static_cast<uint8_t>(nebula.type) % 12][3]) return false;
        }
        generation.rolls = {};
        return Generate_Layout_Attempt(state, generation, parameters, state.rules.galaxy_age, nullptr, false, nullptr, nullptr);
    }

    void Universe_Generation(s_map_generation& generation, uint8_t gal_size, uint8_t gal_age, int8_t nebula_freq) {
        static bool first_generation = true;
        generation.names_ready = false;
        s_layout_work work;
        s_colors local_colors1;
        s_colors local_colors2;
        uint32_t last_stat_clock;
        uint32_t stats_start_clock = 0;
        char error_buf[80];
        int32_t galaxy_size = (int32_t)gal_size;

        s_colors* font_colors_ptr = MISC::Font_Colors2(4, 'w', 'y');
        local_colors1 = *font_colors_ptr;

        font_colors_ptr = MISC::Font_Colors2(4, 'w', '|');
        local_colors2 = *font_colors_ptr;
        RUSS::Mox_Update();

        last_stat_clock = clock();
        MOX::g_galaxy_size = Galaxy_Size_For_Classic_Rules_(gal_size);
        MOX::g_galaxy_age = gal_age;
        RUSS::Mox_Update();

        while (true) {
            work.maps_to_generate = 1;
            ++work.attempts;
            RUSS::Mox_Update();
            RUSS::Mox_Update();
            RUSS::Mox_Update();

            MOX::star_width = 37;
            MOX::star_height = 37;
            generation.rolls.companion_star = false;
            RUSS::Mox_Update();

            auto* name_seg = static_cast<char*>(farload::Far_Reload_Data("starname.lbx", 1, MOX::screen_seg, 0, 0x33D, 0xF));
            for (int i = 0; i < STAR_NAME_COUNT; ++i) {
                string_overrides::Apply_String("starname.lbx", 13 + i + 1, name_seg + i * 15, 15);
            }
            RUSS::Mox_Update();
            auto* name_index = static_cast<uint16_t*>(allocate::Allocate_Next_Block(MOX::screen_seg, 0xCF4));
            RUSS::Mox_Update();
            RUSS::Mox_Update();

            if (MOX::n_stats_to_generate != 0) {
                work.maps_to_generate = MOX::n_stats_to_generate;
                stats_start_clock = clock();
            }

            RUSS::Mox_Update();
            Randomize_Star_Names(name_index);
            Prepare_Generated_Star_Names(generation, name_seg, name_index);

            if (work.maps_to_generate == 1) {
                if (ERIC::Get_Fade_Percent() != 0) {
                    ERIC::Fast_Fade_In();
                }
                video::Set_Page_Back();
                RUSS::Mox_Update();
                s_animation_header* raceopt_ptr = (s_animation_header*)buffer::Buffer_Reload("raceopt.lbx", 0, MOX::global_cache_seg);
                animate::Draw(0, 0, raceopt_ptr);
                RUSS::Mox_Update();
                video::Copy_Back_To_Off();

                char* msg = (char*)HAROLD::H_Message(0xF2);
                strlcpy(work.progress_message, msg, sizeof(work.progress_message));

                uint32_t bsize = bitmap::Get_Bitmap_Size(325, 30);
                work.progress_bitmap = (s_animation_header*)allocate::Allocate_Next_Block(MOX::screen_seg, bsize);
                bitmap::Create_Blank_Bitmap(325, 30, work.progress_bitmap);
                work.progress_count = 0;
                RUSS::Mox_Update();
                fonts::Set_Font_Style_Outline_Heavy(4, &local_colors1);
                fonts::Set_Outline_Color(2, 1);
                fonts::Print_To_Bitmap(0, 0, work.progress_message, work.progress_bitmap);
                RUSS::Mox_Update();
            }

            if (first_generation) {
                game_random::Set_Random_Seed(game::current_state.rules.start_of_game_seed);
                first_generation = false;
            }

            const auto preset = Resolve_Galaxy_Preset(gal_size);
            if (!preset) {
                snprintf(error_buf, sizeof(error_buf), "Galaxy size %d is undefined", galaxy_size);
                exitm::Exit_With_Message(error_buf);
                return;
            }

            const auto planned_stars = preset->layout.star_count;
            Reset_Layout_Stars(current_state, planned_stars);
            Apply_Live_Map_Preset(*preset);
            RUSS::Mox_Update();
            RUSS::Mox_Update();

            Generate_Number_Of_Nebulas(gal_size, nebula_freq);
            if (current_state.geometry.nebula_count != 0) {
                Generate_Nebulas();
            }

            HAROLD::Get_Scaled_Value(current_state.geometry.max_x);
            HAROLD::Get_Scaled_Value(current_state.geometry.max_y);

            int16_t map_idx = 0;
            bool restart_setup = false;

            while ((int32_t)map_idx < (int32_t)work.maps_to_generate) {
                if (work.maps_to_generate != 1) {
                    game::current_state.rules.start_of_game_seed = game_random::Get_Random_Seed();
                }

                generation.rolls = {};
                if (MOX::n_stats_to_generate != 0) {
                    Generate_Number_Of_Nebulas(gal_size, nebula_freq);
                }

                auto parameters = preset->layout;
                parameters.scale = MOX::cur_map_scale;
                parameters.star_width = MOX::star_width;
                parameters.star_height = MOX::star_height;
                if (!Generate_Layout_Attempt(current_state, generation, parameters, gal_age, &work,
                        work.maps_to_generate == 1 && map_idx < 1, &local_colors1, &local_colors2)) {
                    fonts::Set_Font_Style(4, &local_colors1);
                    int16_t swidth = fonts::Get_String_Width(work.progress_message);
                    MISC::Draw_Advancing_Fill_Message(4, &work.progress_count, std::ssize(current_state.stars) * 2, &local_colors1, &local_colors2, (640 - swidth) / 2, 215, work.progress_message, work.progress_bitmap, 1);
                    RUSS::Mox_Sync_Update();
                    restart_setup = true;
                    break;
                }

                if (MOX::n_stats_to_generate != 0) {
                    if (MOX::n_stats_to_generate < 100 ||
                        (map_idx % (MOX::n_stats_to_generate / 100)) == 0) {
                        uint32_t prev_stat_clock = last_stat_clock;
                        last_stat_clock = clock();
                        RUSS::PFMT(0, 0, "                                                                      ");

                        uint32_t total_time = last_stat_clock - stats_start_clock;
                        RUSS::PFMT(0, 0, "Stat %d  (start: %d)  (diff %d)  (total: %d.%d)", (int32_t)map_idx, (int32_t)stats_start_clock, (int32_t)(last_stat_clock - prev_stat_clock), (int32_t)(total_time / 100), (int32_t)(total_time % 100));
                    }
                }

                ++map_idx;
            }

            if (!restart_setup) {
                return;
            }
        }
    }
} // namespace MAPGEN
