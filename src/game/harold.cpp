#include "pch.h"
#include "string_overrides.h"

namespace HAROLD {
    s_mouse_list saved_mouse_list[10];
    uint16_t saved_mouse_list_count;
    uint8_t set_fade_for_first_fltpop;

    const char s_after_home_world_gen[] = "after home world gen";

    const char s___s__00556ae4[] = "(%s)";
    const char s_in_next_turn[] = "in next-turn";

    uint32_t __cdecl Is_Colony_Star(int16_t star_idx) {
        return Is_Colony_Star(game::current_state, star_idx);
    }

    uint32_t Is_Colony_Star(const game::s_game_state& state, int16_t star_idx) {
        uint32_t has_colony = 0;

        for (int i = 0; i < 5; ++i) {
            const auto planet_idx = state.stars.at(game::Star_Key_At_Row(state, star_idx)).orbit_planet_ids[i];

            if (planet_idx != game::NO_PLANET) {
                if (state.planets.at(planet_idx).colony_id != game::NO_COLONY) {
                    has_colony = 1;
                }
            }
        }

        return has_colony;
    }

    uint8_t __cdecl N_Planets_In_System(int16_t star_idx) {
        return N_Planets_In_System(game::current_state, star_idx);
    }

    uint8_t N_Planets_In_System(const game::s_game_state& state, int16_t star_idx) {
        uint8_t count = 0;

        for (int16_t i = 0; i < 5; ++i) {
            const auto planet_idx = state.stars.at(game::Star_Key_At_Row(state, star_idx)).orbit_planet_ids[i];

            if (planet_idx != game::NO_PLANET) {
                if (state.planets.at(planet_idx).planet_type == PLANET_TYPE_PLANET) {
                    count++;
                }
            }
        }

        return count;
    }

    void __cdecl Get_Officer_Data_LBX_Name(char* out_name) {
        const char* lbx_name;

        switch (MOX::settings.language) {
            case 1: // German
                lbx_name = "HERODATG.LBX";
                break;
            case 2: // French
                lbx_name = "HERODATF.LBX";
                break;
            case 3: // Spanish
                lbx_name = "HERODATS.LBX";
                break;
            case 4: // Italian
                lbx_name = "HERODATI.LBX";
                break;
            default: // English / Standard
                lbx_name = "HERODATA.LBX";
                break;
        }

        memcpy(out_name, lbx_name, sizeof("HERODATA.LBX"));
    }

    /** Returns whether the star's name matches Orion. */
    bool __cdecl Star_Is_Orion(int16_t star_idx) {
        const char* orion_str = HOMEGEN::s_Orion;
        const char* star_name = game::current_state.stars.at(game::Star_Key_At_Row(game::current_state, star_idx)).name;

        for (int i = 0; i < 6; ++i) {
            if (star_name[i] != orion_str[i]) {
                return false;
            }
        }
        return true;
    }

    /** Returns whether the star's spectral class falls in the habitable range. */
    bool __cdecl Habitable_Spectral_Class(int16_t star_idx) {
        return game::current_state.stars.at(game::Star_Key_At_Row(game::current_state, star_idx)).spectral_class < STAR_CLASS_BLACK_HOLE;
    }

    /** Returns whether the system contains outposts but no full colonies. */
    bool __cdecl Star_Is_Outpost_Star(int16_t star_idx) {
        return Star_Is_Outpost_Star(game::current_state, star_idx);
    }

    bool Star_Is_Outpost_Star(const game::s_game_state& world, int16_t star_idx) {
        int8_t outpost_count = 0;
        int8_t colony_count = 0;

        for (int32_t i = 0; i < 5; ++i) {
            const auto planet_idx = world.stars.at(game::Star_Key_At_Row(world, star_idx)).orbit_planet_ids[i];

            if (planet_idx != game::NO_PLANET) {
                game::id_colony colony_idx = world.planets.at(planet_idx).colony_id;

                if (colony_idx != game::NO_COLONY) {
                    if (world.colonies.at(colony_idx).outpost_flag == 0) {
                        colony_count++;
                    } else {
                        outpost_count++;
                    }
                }
            }
        }

        // Returns true only if the star system is occupied solely by outposts
        if (outpost_count > 0 && colony_count == 0) {
            return true;
        }

        return false;
    }

    int8_t Planet_Number(const game::s_game_state& state, game::id_planet id) {
        // Callers use this as a Roman-numeral index, so fall back to planet I.
        const auto planet = state.planets.find(id);
        if (planet == state.planets.end()) return 0;
        const auto star = state.stars.find(planet->second.star_id);
        if (star == state.stars.end()) return 0;

        int8_t relative_planet_num = 0;
        for (const auto& link : star->second.orbit_planet_ids) {
            const auto orbit_id = link;
            if (orbit_id == id) return relative_planet_num;
            if (orbit_id != game::NO_PLANET) ++relative_planet_num;
        }

        return relative_planet_num;
    }

    void __cdecl Get_Font_File(char* buffer) {
        switch (MOX::settings.language) {
            case 1: // German
                memcpy(buffer, "fontsg.lbx", sizeof("fontsg.lbx"));
                return;
            case 2: // French
                memcpy(buffer, "fontsf.lbx", sizeof("fontsf.lbx"));
                return;
            case 3: // Spanish
                memcpy(buffer, "fontss.lbx", sizeof("fontss.lbx"));
                return;
            case 4: // Italian
                memcpy(buffer, "fontsi.lbx", sizeof("fontsi.lbx"));
                return;
            default: // English or Other
                memcpy(buffer, "fonts.lbx", sizeof("fonts.lbx"));
                return;
        }
    }

    void __cdecl Load_Language_Fonts() {
        char font_file_path[20];
        font_file_path[0] = '\0';
        Get_Font_File(font_file_path);
        fonts::Load_Font_File(font_file_path);
    }

    int16_t __cdecl Get_Scaled_Value(int16_t value) {
        return (int16_t)(((int32_t)value * 10) / (int32_t)MOX::cur_map_scale);
    }

    int32_t __cdecl Get_Up_Scaled_Value(int16_t value) {
        return ((int32_t)value * (int32_t)MOX::cur_map_scale) / 10;
    }

    uint8_t __cdecl N_Satellites(int16_t star_index) {
        return N_Satellites(game::current_state, star_index);
    }

    uint8_t N_Satellites(const game::s_game_state& state, int16_t star_index) {
        uint8_t count = 0;

        for (int i = 0; i < 5; ++i) {
            if (state.stars.at(game::Star_Key_At_Row(state, star_index)).orbit_planet_ids[i] != game::NO_PLANET) {
                count++;
            }
        }

        return count;
    }

    int16_t N_Colony_Owners(const game::s_game_state& world, int16_t star_idx) {
        uint8_t owners_seen[MAX_PLAYERS];
        int16_t unique_count = 0;

        for (int i = 0; i < MAX_PLAYERS; ++i) {
            owners_seen[i] = 0;
        }

        for (int16_t i = 0; i < 5; ++i) {
            const auto planet_idx = world.stars.at(game::Star_Key_At_Row(world, star_idx)).orbit_planet_ids[i];

            if (planet_idx != game::NO_PLANET) {
                game::id_colony colony_idx = world.planets.at(planet_idx).colony_id;

                if (colony_idx != game::NO_COLONY) {
                    int8_t owner_id = legacy_world::Encode_Player_Slot(world.colonies.at(colony_idx).owner);

                    if (owners_seen[owner_id] == 0) {
                        unique_count++;
                        owners_seen[owner_id] = 1;
                    }
                }
            }
        }

        return unique_count;
    }

    void __cdecl Set_Wormhole_Id(int16_t star_idx, uint8_t* star_bitmap) {
        Set_Wormhole_Id(game::current_state, star_idx, star_bitmap);
    }

    void Set_Wormhole_Id(game::s_game_state& state, int16_t star_idx, const uint8_t* star_bitmap) {
        int16_t candidates[20];
        for (int i = 0; i < 20; ++i) {
            candidates[i] = -1;
        }

        int16_t count = 0;
        bool buffer_full = false;

        for (int16_t i = 0; i < std::ssize(state.star_order); ++i) {
            const auto& star_record = state.stars.at(state.star_order[i]);
            if (buffer_full) break;

            uint32_t distance = (uint32_t)GEO::Parsecs_Between_Stars(state, star_idx, i);

            if (distance > (uint32_t)Galaxy_Size_For_Classic_Rules_(
                               state.rules.galaxy_size) +
                        3 &&
                star_bitmap[i] == 0 &&
                game::Star_Row(state, star_record.wormhole_star_id) == -1 &&
                star_record.spectral_class != STAR_CLASS_BLACK_HOLE &&
                star_record.system_special == SYSTEM_SPECIAL_NO_SPECIAL &&
                i != star_idx) {
                candidates[count++] = i;
                if (count == 19) {
                    buffer_full = true;
                }
            }
        }

        if (count > 0) {
            int16_t invalidated_count = 0;
            for (int i = 0; i < count; ++i) {
                int16_t star_id = candidates[i];
                if (game::Star_Row(state, state.stars.at(state.star_order[star_id]).wormhole_star_id) > 0 || N_Satellites(state, star_id) == 0) {
                    candidates[i] = -1;
                    invalidated_count++;
                }
            }

            if (invalidated_count < count) {
                int32_t iters = ((int32_t)count * 5) / 3;
                for (int32_t i = 0; i < iters; ++i) {
                    int16_t idx1 = (int16_t)game_random::Random(state, count);
                    int16_t idx2 = (int16_t)game_random::Random(state, count);
                    if (idx1 != idx2 && candidates[idx1] != -1 && candidates[idx2] != -1) {
                        int16_t swapped_candidate = candidates[idx1];
                        candidates[idx1] = candidates[idx2];
                        candidates[idx2] = swapped_candidate;
                    }
                }

                int16_t wormhole_exit_id = -1;
                int16_t pick_counter = 1;
                for (int i = 0; i < count; ++i) {
                    if (candidates[i] != -1) {
                        if (game_random::Random(state, pick_counter) == 1) {
                            wormhole_exit_id = candidates[i];
                            pick_counter++;
                        }
                    }
                }

                if (wormhole_exit_id != -1) {
                    const auto source = state.star_order[star_idx], exit = state.star_order[wormhole_exit_id];
                    state.stars.at(exit).wormhole_star_id = source;
                    state.stars.at(source).wormhole_star_id = exit;
                    return;
                }
            }
        }

        state.stars.at(state.star_order[star_idx]).wormhole_star_id = game::NO_STAR;
    }

    bool __cdecl Empty_System(int16_t star_idx) {
        return N_Satellites(star_idx) == 0;
    }

    bool __cdecl Is_Home_Star(int16_t star_idx) {
        return Home_Player_At_Star(star_idx) != game::NO_PLAYER;
    }

    int16_t __cdecl N_Food_Planets_In_System(int16_t system_index) {
        return N_Food_Planets_In_System(game::current_state, system_index);
    }

    int16_t N_Food_Planets_In_System(const game::s_game_state& state, int16_t system_index) {
        int16_t food_planet_count = 0;

        if (system_index < 0) {
            return 0;
        }

        for (int16_t i = 0; i < 5; ++i) {
            const auto planet_idx = state.stars.at(game::Star_Key_At_Row(state, system_index)).orbit_planet_ids[i];

            if (planet_idx != game::NO_PLANET &&
                state.planets.at(planet_idx).planet_type == PLANET_TYPE_PLANET &&
                state.planets.at(planet_idx).food_per_farmer > 0) {
                food_planet_count++;
            }
        }

        return food_planet_count;
    }

    void __cdecl Set_Player_Font_Style(game::owner_slot owner, bool apply_selected_color_offset) {
        s_colors style;

        int16_t style_idx = Zoom_Level_Font_Style();

        Get_Player_Font_Colors(owner, style_idx, &style, apply_selected_color_offset);

        fonts::Set_Font_Style(style_idx, &style);
    }

    void __cdecl Set_Sound_Volume_To_Settings() {
        int8_t music_lvl = MOX::settings.music_level;
        if (music_lvl >= 100) {
            music_lvl = 100;
        }

        if (MOX::settings.music_on == 0) {
            sound::Stop_Stream();
        } else {
            sound::Stream_On();
        }

        int32_t volume_param = music_lvl;
        sound::Set_Stream_Max_Volume(volume_param);
        sound::Set_Stream_Volume(volume_param);

        if (MOX::settings.sound_fx_on == 0) {
            sound::Stop_All_Sounds();
        } else {
            sound::Sound_On();
            sound::Resume_Sound(-1);
        }

        sound::Set_Sound_Max_Volume(MOX::settings.sound_fx_level);
    }

    void __cdecl Init_Fleet_Movement_Box() {
        auto& box = MOX::moveable_box[2];

        box.width = 200;
        box.height = 0x110;
        box.x = 0x16;
        box.y = 0x16;

        box.unselected_width = box.width;
        box.unselected_height = 0x27;
    }

    void __cdecl Init_System_Display_Box() {
        MOX::moveable_box_pict[0] = (s_animation_header*)buffer::Buffer_Reload("BUFFER0.LBX", 0, MOX::global_cache_seg);

        MOX::moveable_box[0].width = animate::Get_Width(MOX::moveable_box_pict[0]);
        MOX::moveable_box[0].height = animate::Get_Height(MOX::moveable_box_pict[0]);

        if (MOX::moveable_box[0].x < 0) {
            MOX::moveable_box[0].x = 22;
        }

        if (MOX::moveable_box[0].y < 0) {
            MOX::moveable_box[0].y = 22;
        }
    }

    void __cdecl Init_Moving_Boxes() {
        std::ranges::fill(MOX::moveable_box, s_movable_box{});

        for (int i = 0; i < 5; ++i) {
            MOX::moveable_box[i].index = (uint16_t)i;
            MOX::moveable_box_order[i] = (uint16_t)i;

            MOX::moveable_box[i].id = (int16_t)MOX::box_off_flag[i];

            MOX::moveable_box[i].x = -1;
            MOX::moveable_box[i].y = -1;
        }

        Init_Fleet_Movement_Box();
        Init_System_Display_Box();
    }

    bool __cdecl Player_Has_Colony(game::id_player player, int16_t star_idx) {
        return game::current_state.stars.at(game::Star_Key_At_Row(game::current_state, star_idx)).has_colony.test(player);
    }

    bool __cdecl Player_Has_Jumpgate(game::id_player player, int16_t star_idx) {
        const auto jumpgate_bits = game::current_state.stars.at(game::Star_Key_At_Row(game::current_state, star_idx)).has_jumpgate;

        return jumpgate_bits.test(player);
    }

    bool __cdecl Player_Has_Stargate(game::id_player player, int16_t star_idx) {
        const auto stargate_bits = game::current_state.stars.at(game::Star_Key_At_Row(game::current_state, star_idx)).has_stargate;

        return stargate_bits.test(player);
    }

    /**
     * @brief Checks if a player has sighted a monster at a specific star system.
     *
     * A monster is sighted if the star system has a special type of 9 (monster)
     * and the player has visited the star system.
     *
     * @param player_id The ID of the player.
     * @param star_id The ID of the star system.
     * @return true if the monster is sighted, false otherwise.
     */
    bool __cdecl Player_Sighted_Monster(game::id_player player, int16_t star_id) {
        int8_t system_special = game::current_state.stars.at(game::Star_Key_At_Row(game::current_state, star_id)).system_special;
        bool has_visited = HAROLD::Player_Has_Visited(player, star_id);

        if (system_special == SYSTEM_SPECIAL_SPACE_MONSTER && has_visited) {
            return true;
        }

        return false;
    }

    /**
     * Finds the player whose home planet is in the specified star system.
     */
    game::id_player __cdecl Home_Player_At_Star(int16_t star_idx) {
        return Home_Player_At_Star(game::current_state, star_idx);
    }

    game::id_player Home_Player_At_Star(const game::s_game_state& state, int16_t star_idx) {
        auto found = game::NO_PLAYER;

        for (int planet_slot = 0; planet_slot < 5; ++planet_slot) {
            // Early exit if a home planet was already identified in an earlier slot
            if (found != game::NO_PLAYER) {
                break;
            }

            const auto planet_id = state.stars.at(game::Star_Key_At_Row(state, star_idx)).orbit_planet_ids[planet_slot];
            if (planet_id != game::NO_PLANET) {
                for (int16_t p = 0; p < state.player_count; ++p) {
                    if (state.players[p].home_planet_id == planet_id) {
                        found = state.players[p].id;
                    }
                }
            }
        }

        return found;
    }

    int16_t __cdecl Planet_Type(int16_t star_idx, int16_t star_planet) {
        const auto planet_idx = game::current_state.stars.at(game::Star_Key_At_Row(game::current_state, star_idx)).orbit_planet_ids[star_planet];
        return (int16_t)game::current_state.planets.at(planet_idx).planet_type;
    }

    /**
     * Calculates how many colonies each player owns in a specific star system.
     *
     * @param star_idx Index of the star system to check.
     * @param player_counts Array of size MAX_PLAYERS that receives colony count per player index.
     * @param total_count Pointer to variable that receives the number of unique players owning colonies in this system.
     * @param have_contact If true, only counts owners that the current player has diplomatic contact with.
     */
    void __cdecl Colony_Owners(int16_t star_idx, int16_t* player_counts, int16_t* total_count, bool have_contact) {
        Colony_Owners(game::current_state, star_idx, player_counts, total_count, have_contact);
    }

    void Colony_Owners(const game::s_game_state& world, int16_t star_idx, int16_t* player_counts, int16_t* total_count, bool have_contact) {
        *total_count = 0;
        for (int i = 0; i < MAX_PLAYERS; ++i) {
            player_counts[i] = 0;
        }

        // A star system in Master of Orion 2 has up to 5 planets.
        for (int i = 0; i < 5; ++i) {
            const auto planet_idx = world.stars.at(game::Star_Key_At_Row(world, star_idx)).orbit_planet_ids[i];
            if (planet_idx != game::NO_PLANET) {
                game::id_colony colony_idx = world.planets.at(planet_idx).colony_id;
                if (colony_idx != game::NO_COLONY) {
                    const auto owner_key = world.colonies.at(colony_idx).owner;
                    int8_t owner = legacy_world::Encode_Player_Slot(owner_key);
                    if (owner > -1) {
                        bool visible = true;
                        if (have_contact && owner != MOX::Legacy_Local_Player_Slot()) {
                            visible = Contact_With_Player(world, MOX::local_player, owner_key);
                        }

                        if (visible) {
                            if (player_counts[owner] == 0) {
                                *total_count += 1;
                            }
                            player_counts[owner] += 1;
                        }
                    }
                }
            }
        }
    }

    /**
     * Checks if the specified star system has a dimensional portal.
     * @param star Pointer to the star data structure.
     * @return True if a dimensional portal is present, false otherwise.
     */
    bool __cdecl Star_Has_Dimensional_Portal(s_star_data* star) {
        return star->has_dimensional_portal.any();
    }

    bool __cdecl Star_Has_Artemis_Net(s_star_data* star) {
        return star->has_artemis_net.any();
    }

    bool __cdecl Player_Has_Artemis_Net(s_player* player, s_star_data* star) {
        int32_t player_index = static_cast<int32_t>(player->id.id);
        return (bool)(star->has_artemis_net.test_slot(player_index & 0x1f));
    }

    bool __cdecl Player_Has_Dimensional_Portal(s_player* player, s_star_data* star) {
        int32_t player_index = static_cast<int32_t>(player->id.id);
        return (bool)(star->has_dimensional_portal.test_slot(player_index & 0x1f));
    }

    /**
     * @brief Randomizes the elements of a list using either a PRNG or the system clock.
     *
     * @param list Pointer to the array of shorts to be shuffled.
     * @param size The number of elements in the list.
     * @param use_clock If non-zero, uses clock() % size for indices; otherwise uses Random_(size) - 1.
     */
    void __cdecl Randomize_List(int16_t* list, int16_t size, uint8_t use_clock) {
        Randomize_List(game::current_state, list, size, use_clock);
    }

    void Randomize_List(game::s_game_state& state, int16_t* list, int16_t size, uint8_t use_clock) {
        // The number of shuffle iterations is 1.5 * size
        int32_t iterations = (static_cast<int32_t>(size) * 3) / 2;

        if (iterations <= 0) {
            return;
        }

        int16_t count = 0;
        do {
            int16_t idx1, idx2;

            if (use_clock == 0) {
                // Binary returns a 1-based random index here; convert to 0-based with -1
                idx1 = static_cast<int16_t>(game_random::Random(state, size)) - 1;
                idx2 = static_cast<int16_t>(game_random::Random(state, size)) - 1;
            } else {
                idx1 = (int16_t)(clock() % (int32_t)size);
                idx2 = (int16_t)(clock() % (int32_t)size);
            }

            if (idx1 != idx2) {
                int16_t swapped_entry = list[idx1];
                list[idx1] = list[idx2];
                list[idx2] = swapped_entry;
            }

            count++;
            // Note: If iterations > 32767, this comparison will exhibit
            // unexpected behavior due to the 16-bit sign extension of count.
        } while (static_cast<int32_t>(count) < iterations);
    }

    void __cdecl Set_All_Visited_Flags() {
        for (auto& [id, star] : game::current_state.stars) {
            star.visited.set(MOX::local_player);
        }
    }

    void __cdecl Save_Mouse_List() {
        HAROLD::saved_mouse_list_count = mouse::Copy_Current_Mouse_List(saved_mouse_list, 10);
    }

    void __cdecl Restore_Mouse_List() {
        mouse::Set_Mouse_List(saved_mouse_list, saved_mouse_list_count);
        saved_mouse_list_count = 0;
    }

    void Confirm_Planet_And_Star_Index_Link(const char* unused_context) {
        (void)unused_context;

        for (int16_t star_idx = 0; star_idx < std::ssize(game::current_state.star_order); ++star_idx) {
            const auto star_id = game::current_state.star_order[star_idx];
            int16_t orbit_taken[5] = {0, 0, 0, 0, 0}; /* keep exact 5-entry bitmap, indexed by planet->orbit */
            s_star_data* star = &game::current_state.stars.at(star_id);

            for (const auto& link : star->orbit_planet_ids) {
                const auto planet = game::current_state.planets.find(link);
                if (planet != game::current_state.planets.end()) {
                    const auto planet_orbit = planet->second.orbit;
                    if (planet_orbit < 0 || planet_orbit >= 5) continue;

                    if (orbit_taken[planet_orbit] != 0) {
                        RUSS::PFMT(0, 1, "orbit %d of star %d has more than 1 planet in it", (int32_t)planet_orbit, star_idx);
                        RUSS::PFMT(0, 2, "relate game conditions EXACTLY as they just happened");
                        RUSS::PFMT(0, 3, s___s__00556ae4, star->name);
                        key::Wait_For_Key();
                    }
                    orbit_taken[planet_orbit] = 1;
                }
            }
        }
    }

    void __cdecl Load_Leader_Titles() {
        if (MOX::screen_seg != NULL) {
            char lbx_filename[20];
            Get_Officer_Data_LBX_Name(lbx_filename);

            for (int16_t i = 0; i < MAX_LEADERS; ++i) {
                allocate::Push_Block(MOX::screen_seg);

                void* record_ptr = farload::Far_Reload_Next_Data(
                    lbx_filename,
                    0,
                    MOX::screen_seg,
                    static_cast<uint32_t>(i),
                    1,
                    59);

                if (record_ptr != nullptr) {
                    char* src_title = (char*)record_ptr + 15;
                    auto& state = game::current_state;
                    char* dest_title = state.leaders.at(i).title;

                    while ((*dest_title++ = *src_title++) != '\0');
                }

                allocate::Pop_Block(MOX::screen_seg);
            }
        }
    }

    bool __cdecl Contact_With_Player(game::id_player player, game::id_player target) {
        return Contact_With_Player(game::current_state, player, target);
    }

    bool Contact_With_Player(const game::s_game_state& world, game::id_player player, game::id_player target) {
        return player.id < MAX_PLAYERS && target.id < MAX_PLAYERS &&
            target.id < world.player_count && world.players[player.id].contact[target.id] != 0;
    }

    char __cdecl Contact_With_One_Colony(int16_t star_idx) {
        return Contact_With_One_Colony(game::current_state, star_idx);
    }

    char Contact_With_One_Colony(const game::s_game_state& world, int16_t star_idx) {
        for (int16_t i = 0; i < 5; ++i) {
            const auto planet_idx = world.stars.at(game::Star_Key_At_Row(world, star_idx)).orbit_planet_ids[i];

            if (planet_idx != game::NO_PLANET) {
                game::id_colony colony_idx = world.planets.at(planet_idx).colony_id;

                if (colony_idx != game::NO_COLONY) {
                    if (Contact_With_Player(world, MOX::local_player, world.colonies.at(colony_idx).owner)) {
                        return 1;
                    }
                }
            }
        }

        return 0;
    }

    /**
     * Counts the number of non-eliminated players with human objectives.
     */
    int16_t __cdecl Get_N_Remaining_Humans() {
        return Get_N_Remaining_Humans(game::current_state);
    }

    int16_t Get_N_Remaining_Humans(const game::s_game_state& world) {
        int16_t count = 0;

        for (int16_t i = 0; i < (int16_t)world.player_count; ++i) {
            if (world.players[i].objectives == PLAYER_OBJECTIVE_HUMAN && world.players[i].eliminated == 0) {
                count++;
            }
        }

        return count;
    }

    bool __cdecl Star_Guarded_By_Monster(int16_t location_idx, int16_t* monster_owner) {
        *monster_owner = 0;
        bool found = false;

        for (int16_t i = 0; i < (int16_t)MOX::ship_stack_count; ++i) {
            if (found) {
                break;
            }

            int16_t node_idx = MOX::ship_stack_start[i];
            while (node_idx != -1) {
                int16_t ship_idx = MOX::ship_node[node_idx].ship_idx;
                s_ship_data* ship = &ship_slots::At(game::current_state, ship_idx);

                // Status 0 indicates the ship is active/available.
                // Owners >= MAX_PLAYERS (specifically owner 8) are typically neutral monsters (Orion Guardians, etc).
                if (ship->status == 0 && factions::Legacy_Code(ship->owner) >= MAX_PLAYERS && game::Ship_Orbit_Row(game::current_state, ship->position) == location_idx) {
                    found = true;
                    *monster_owner = (int16_t)factions::Legacy_Code(ship->owner);
                    break;
                }

                node_idx = MOX::ship_node[node_idx].next_node;
            }
        }

        return found;
    }

    static game::id_player Dominant_Star_Owner(const game::s_game_state& state, const int16_t* player_counts,
        game::id_player preferred) {
        if (preferred.id < MAX_PLAYERS && player_counts[preferred.id] > 0) {
            return preferred;
        }

        int16_t max_colonies = 0;
        auto winner = game::NO_PLAYER;

        for (int16_t i = 0; i < state.player_count; ++i) {
            if (player_counts[i] > max_colonies) {
                max_colonies = player_counts[i];
                winner = state.players[i].id;
            }
        }

        return winner;
    }

    game::id_player __cdecl Star_Owner(int16_t star_idx, game::id_player viewer) {
        return Star_Owner(game::current_state, star_idx, viewer);
    }

    game::id_player Star_Owner(const game::s_game_state& world, int16_t star_idx, game::id_player viewer) {
        int16_t player_counts[MAX_PLAYERS];
        int16_t visible_owner_count;
        Colony_Owners(world, star_idx, player_counts, &visible_owner_count, !HAROLD::Player_Is_Omniscient(world, viewer));
        return Dominant_Star_Owner(world, player_counts, MOX::local_player);
    }

    game::id_player Star_Owner(const game::s_game_state& state, game::id_star star, game::id_player preferred) {
        int16_t player_counts[MAX_PLAYERS]{};
        for (const auto planet : state.stars.at(star).orbit_planet_ids) {
            if (planet == game::NO_PLANET) continue;
            const auto colony = state.colonies.find(state.planets.at(planet).colony_id);
            if (colony != state.colonies.end() && colony->second.owner.id < MAX_PLAYERS) {
                ++player_counts[colony->second.owner.id];
            }
        }
        return Dominant_Star_Owner(state, player_counts, preferred);
    }

    int16_t First_Monster_Orbiting_Star(game::id_star star_id) {
        if (!game::current_state.stars.contains(star_id)) return -1;
        for (int16_t i = 0; i < static_cast<int16_t>(game::current_state.ship_slots.size()); ++i) {
            if (game::current_state.ship_slots[i] == ::game::NO_SHIP) continue;
            const auto& ship = ship_slots::At(game::current_state, i);
            if (ship.status == 0 && factions::Legacy_Code(ship.owner) >= MAX_PLAYERS &&
                ship.position.kind == game::e_ship_location::at_star &&
                ship.position.target == game::e_ship_target::star && ship.position.star_id == star_id) {
                return i;
            }
        }
        return -1;
    }

    int16_t __cdecl Zoom_Level_Font_Style() {
        int16_t scale = MOX::cur_map_scale;

        if (scale == 10) {
            return 3;
        }

        if (scale == 15 || scale == 20) {
            return 2;
        }

        if (scale >= 30) {
            return 1;
        }

        // The original binary returns an uninitialized stack word here for unexpected scale values.
        // Preserve defined behavior in the restored source and fall back to style 0 instead.
        return 0;
    }

    uint8_t* __cdecl Harold_Init() {
        MOX::box_off_flag[0] = -1;
        MOX::box_off_flag[1] = 0x0000;
        MOX::box_off_flag[2] = -1;
        MOX::box_off_flag[3] = 0x0000;
        MOX::box_off_flag[4] = 0x0000;

        Init_Moving_Boxes();

        // Zero out the MAX_PLAYERS-sized array tracking home star rename status
        for (int i = 0; i < MAX_PLAYERS; ++i) {
            MOX::given_chance_to_rename_home_star[i] = 0x00;
        }

        return MOX::given_chance_to_rename_home_star;
    }

    /**
     * @brief Checks if a player has an outpost in a specific star system.
     * 
     * @param player_num Unused in original binary.
     * @param star_idx Index of the star system to check.
     * @return true if an outpost is found on any planet in the system, false otherwise.
     */
    bool __cdecl Star_Has_Outpost(int16_t star_idx) {
        bool has_outpost = false;

        for (int16_t i = 0; i < 5; ++i) {
            // The binary checks result flag at the start of the loop block
            if (has_outpost) {
                break;
            }

            const auto planet_idx = game::current_state.stars.at(game::Star_Key_At_Row(game::current_state, star_idx)).orbit_planet_ids[i];
            if (planet_idx != game::NO_PLANET) {
                game::id_colony colony_idx = game::current_state.planets.at(planet_idx).colony_id;
                if (colony_idx != game::NO_COLONY) {
                    // Offset 0x6 in s_colony is outpost_flag
                    if (game::current_state.colonies.at(colony_idx).outpost_flag != 0) {
                        has_outpost = true;
                    }
                }
            }
        }

        return has_outpost;
    }

    int8_t __cdecl Planet_Has_Outpost(game::id_planet planet_idx) {
        int8_t has_outpost = 0;

        if (planet_idx != game::NO_PLANET) {
            const game::id_colony colony_idx = game::current_state.planets.at(planet_idx).colony_id;
            if (colony_idx != game::NO_COLONY) {
                if (game::current_state.colonies.at(colony_idx).outpost_flag != 0) {
                    has_outpost = 1;
                }
            }
        }

        return has_outpost;
    }

    int16_t __cdecl Galaxy_Size_From_N_Stars() {
        int16_t default_galaxy_size = game::current_state.rules.galaxy_size;

        if (std::ssize(game::current_state.stars) <= MAPGEN::star_count_by_galaxy_size[GALAXY_SIZE_SMALL]) {
            return GALAXY_SIZE_SMALL;
        }
        if (std::ssize(game::current_state.stars) <= MAPGEN::star_count_by_galaxy_size[GALAXY_SIZE_MEDIUM]) {
            return GALAXY_SIZE_MEDIUM;
        }
        if (std::ssize(game::current_state.stars) <= MAPGEN::star_count_by_galaxy_size[GALAXY_SIZE_LARGE]) {
            return GALAXY_SIZE_LARGE;
        }
        if (std::ssize(game::current_state.stars) <= ORIGINAL_MAX_STARS) {
            return GALAXY_SIZE_HUGE;
        }

        return default_galaxy_size;
    }

    bool __cdecl Has_Massive_Star_Count() {
        return MAP_SCALE::Uses_Extended_Scaling_(std::ssize(game::current_state.stars), ORIGINAL_MAX_STARS);
    }

    int16_t __cdecl Map_Scale_Star_Size_To_Zoom_Level(int16_t star_idx) {
        return Map_Scale_Star_Size_To_Zoom_Level(game::current_state, star_idx);
    }

    int16_t Map_Scale_Star_Size_To_Zoom_Level(const game::s_game_state& world, int16_t star_idx) {
        int8_t star_size = world.stars.at(game::Star_Key_At_Row(world, star_idx)).size;
        int16_t zoom_offset = Map_Scale_To_Zoom_Level();

        int16_t combined_index = (int16_t)(zoom_offset + (int16_t)star_size);
        return static_cast<int16_t>(MOX::star_fields_dim[combined_index]);
    }

    void __cdecl Decrement_Zoom_Count() {
        MOX::zoom_count--;

        if (MOX::zoom_count < 1) {
            MOX::zoom_count = 0;
        }
    }

    int16_t __cdecl Map_Scale_To_Zoom_Level() {
        int16_t max_zoom = MOX::max_zoom_count;
        int16_t scale = MOX::cur_map_scale;

        return MAP_SCALE::Classic_Zoom_Level_For_Scale_(scale, max_zoom);
    }

    int16_t __cdecl Map_Scale_To_Zoom_Count() {
        if (Has_Massive_Star_Count()) {
            return MAP_SCALE::Extended_Zoom_Level_For_Scale_(
                MOX::cur_map_scale,
                MOX::max_map_scale,
                MOX::max_zoom_count,
                MAP_SCALE::maximum_galaxy_zoom_mode);
        }

        return Map_Scale_To_Zoom_Level();
    }

    void __cdecl Increment_Zoom_Count() {
        MOX::zoom_count++;
        if (MOX::zoom_count >= MOX::max_zoom_count) {
            MOX::zoom_count = MOX::max_zoom_count;
        }
    }

    int16_t __cdecl Increment_Zoom_Count_With_Limit() {
        int32_t next_zoom = (int32_t)MOX::zoom_count + 1;

        if (next_zoom >= (int32_t)MOX::max_zoom_count) {
            next_zoom = (int32_t)MOX::max_zoom_count;
        }

        MOX::zoom_count = (int16_t)next_zoom;

        int16_t mapped_zoom = Map_Scale_To_Zoom_Count();

        // Check if the mapped zoom level is lower or equal to the incremented zoom count
        if (mapped_zoom <= MOX::zoom_count) {
            MOX::zoom_count = mapped_zoom;
            return 0;
        }

        return 1;
    }

    int16_t __cdecl Get_Map_Scale(int16_t layer_type) {
        int16_t scale;

        if (Has_Massive_Star_Count()) {
            scale = MAP_SCALE::Extended_Scale_For_Zoom_Level_(
                MOX::max_map_scale,
                MOX::max_zoom_count,
                layer_type,
                MAP_SCALE::maximum_galaxy_zoom_mode);
        } else if (layer_type == 0) {
            scale = MOX::max_map_scale;
            if (scale >= 10) {
                scale = 10;
            }
        } else if (layer_type == 1) {
            scale = MOX::max_map_scale;
            if (scale >= 15) {
                scale = 15;
            }
        } else if (layer_type == 2) {
            scale = MOX::max_map_scale;
            if (scale >= 20) {
                scale = 20;
            }
        } else {
            scale = MOX::max_map_scale;
            if (scale >= 30) {
                scale = 30;
            }
        }

        // If the resulting scale is unconstrained (equals the max), reset background star shifts
        if (scale == MOX::max_map_scale) {
            MOX::far_star_x = 0;
            MOX::far_star_y = 0;
            MOX::mid_star_x = 0;
            MOX::mid_star_y = 0;
            MOX::near_star_x = 0;
            MOX::near_star_y = 0;
            scale = MOX::max_map_scale;
        }

        return scale;
    }

    /**
     * Copies the currency unit string (e.g., "MC" or "BC") into the provided buffer.
     * The currency unit depends on the current game language setting.
     */
    void __cdecl Get_Monetary_Unit_String(char* buffer) {
        const char* unit_text;

        switch (MOX::settings.language) {
            case 1:
                unit_text = "MC";
                break;
            case 2:
            case 3:
            case 4:
            default:
                unit_text = "BC";
                break;
        }

        memcpy(buffer, unit_text, sizeof("MC"));
    }

    void __cdecl Planet_Data_Screen() {
    }

    int16_t __cdecl N_Player_Ships(game::owner_slot owner) {
        int16_t ship_count = 0;
        auto& state = game::current_state;
        ship_slots::Visit_Records(state, [&](const s_ship_data& ship) {
            if (ship.owner == owner && ship.status < 3) ++ship_count;
        });
        return ship_count;
    }

    void __cdecl Get_Player_Font_Colors(game::owner_slot owner, int16_t style_idx, s_colors* style_buf, bool apply_selected_color_offset) {
        uint8_t base_color_idx = 1;
        uint8_t mode = 0;
        int16_t limit_color = 14;
        int16_t offset = apply_selected_color_offset ? (int16_t)(int8_t)MOX::selected_star_color_offset : 0;

        if (owner.code >= MAX_PLAYERS && owner.code < 15) {
            base_color_idx = 4;
            mode = 1;
            limit_color = 11;
        } else if (const auto player = factions::Player(owner); player != game::NO_PLAYER) {
            uint8_t p_color = game::current_state.players[player.id].color;
            if (p_color == 3) {
                base_color_idx = 12;
                mode = 2;
                limit_color = 22;
            } else {
                uint8_t palette_val = MOX::main_palette_player_colors[p_color];
                base_color_idx = palette_val + 1;
                limit_color = palette_val + 6;
                if (p_color == 4) {
                    limit_color = palette_val + 5;
                }
            }
        }

        MISC::Get_Mox_Font_Colors(style_idx, static_cast<char>(base_color_idx), static_cast<char>(limit_color), style_buf);

        for (int i = 1; i < 8; ++i) {
            int8_t adj;
            if (mode == 1) {
                adj = static_cast<int8_t>(offset);
            } else if (mode == 2) {
                adj = static_cast<int8_t>((offset * 7) / 4);
            } else {
                adj = static_cast<int8_t>((offset * 3) / 2);
            }

            int8_t color_val = static_cast<int8_t>(style_buf->colors[i]) + adj;
            int16_t limit = limit_color + 8;
            if (static_cast<int16_t>(color_val) > limit) {
                color_val = static_cast<int8_t>(limit);
            }
            style_buf->colors[i] = static_cast<uint8_t>(color_val);
        }
    }

    int16_t __cdecl User_Box(uint8_t* refresh_flag, const char* message, int16_t type) {
        char buffer[100];
        int16_t result = -1;

        switch (type) {
            case 1:
                video::Set_Refresh_Full();
                *refresh_flag = 1;
                result = GENDRAW::Confirmation_Box(message);
                *refresh_flag = 1;
                video::Set_Refresh_Stencil();
                break;

            case 2:
                strlcpy(buffer, MOX::temp_string, sizeof(buffer));
                video::Set_Refresh_Full();
                *refresh_flag = 1;
                TEXTBOX::Text_Box(buffer, message);
                *refresh_flag = 1;
                video::Set_Refresh_Stencil();
                break;

            case 3:
                video::Set_Refresh_Full();
                *refresh_flag = 1;
                GENDRAW::Warning_Box(message);
                *refresh_flag = 1;
                video::Set_Refresh_Stencil();
                break;

            case 4:
                if (MOX::global_var < 0) {
                    MOX::global_var = 0x7E; /* '~' */
                }
                video::Set_Refresh_Full();
                *refresh_flag = 1;
                TEXTBOX::Timed_Text_Box(buffer, message, static_cast<int16_t>(MOX::global_var));
                *refresh_flag = 1;
                video::Set_Refresh_Stencil();
                break;

            case 5:
                if (MOX::global_var < 0) {
                    MOX::global_var = 0x7E; /* '~' */
                }
                video::Set_Refresh_Full();
                *refresh_flag = 1;
                TEXTBOX::Timed_Text_Box(nullptr, message, static_cast<int16_t>(MOX::global_var));
                *refresh_flag = 1;
                video::Set_Refresh_Stencil();
                MOX::global_var = 0;
                break;

            default:
                video::Set_Refresh_Full();
                *refresh_flag = 1;
                GENDRAW::Message_Box(message);
                *refresh_flag = 1;
                video::Set_Refresh_Stencil();
                break;
        }

        return result;
    }

    int8_t __cdecl Was_Mouse_List_Saved() {
        return saved_mouse_list_count != 0;
    }

    void __cdecl Draw_Multi_Colored_Box(int16_t x1, int16_t y1, int16_t x2, int16_t y2, s_colors* colors, int16_t color_offset) {
        int16_t inv_offset = 7 - color_offset;
        if (inv_offset <= 0) {
            inv_offset = 0;
        }

        s_colors rev_colors;
        for (int i = 0; i < 8; ++i) {
            rev_colors.colors[7 - i] = colors->colors[i];
        }

        // Top edges
        line::Multi_Colored_Line(x1, y1, x2, y1, colors, color_offset);
        line::Multi_Colored_Line(x1 + 1, y1 + 1, x2 - 1, y1 + 1, colors, inv_offset);
        line::Multi_Colored_Line(x1 + 2, y1 + 2, x2 - 2, y1 + 2, colors, color_offset);

        // Right edges
        line::Multi_Colored_Line(x2, y1, x2, y2, colors, color_offset);
        line::Multi_Colored_Line(x2 - 1, y1 + 1, x2 - 1, y2 - 1, colors, inv_offset);
        line::Multi_Colored_Line(x2 - 2, y1 + 2, x2 - 2, y2 - 2, colors, color_offset);

        // Bottom edges
        line::Multi_Colored_Line(x1, y2, x2, y2, &rev_colors, color_offset);
        line::Multi_Colored_Line(x1 + 1, y2 - 1, x2 - 1, y2 - 1, &rev_colors, inv_offset);
        line::Multi_Colored_Line(x1 + 2, y2 - 2, x2 - 2, y2 - 2, &rev_colors, color_offset);

        // Left edges
        line::Multi_Colored_Line(x1, y1, x1, y2, &rev_colors, color_offset);
        line::Multi_Colored_Line(x1 + 1, y1 + 1, x1 + 1, y2 - 1, &rev_colors, inv_offset);
        line::Multi_Colored_Line(x1 + 2, y1 + 2, x1 + 2, y2 - 2, &rev_colors, color_offset);
    }

    void __cdecl Set_Language_Race_Names() {
        for (int16_t player_index = 0; player_index < game::current_state.player_count; ++player_index) {
            s_player* const player = &game::current_state.players[player_index];

            if (player->objectives != PLAYER_OBJECTIVE_HUMAN) {
                const int16_t race_index =
                    static_cast<int16_t>(static_cast<uint8_t>(player->race));

                if ((race_index > -1) && (race_index < 20)) {
                    const char* const race_name = MOX::race_names[race_index];
                    memcpy(player->race_name, race_name, strlen(race_name) + 1);
                }
            }
        }
    }

    void __cdecl Write_Language_Setting_File() {
        char language_text[80];
        FILE* file = fopen_case(MOX2::s_language_ini, MOX2::s_language_ini_write_mode);

        if (file != nullptr) {
            snprintf(language_text, sizeof(language_text), "%u", (uint32_t)(uint8_t)MOX::settings.language);
            fputs(language_text, file);
            fclose(file);
        }
    }

    void __cdecl Harold_Defaults() {
        SYS::remap_gray_percentages[0] = 0;
        SYS::remap_gray_percentages[1] = 4;
        SYS::remap_gray_percentages[2] = 9;
        SYS::remap_gray_percentages[3] = 15;
        SYS::remap_gray_percentages[4] = 22;
        SYS::remap_gray_percentages[5] = 30;
        SYS::remap_gray_percentages[6] = 39;
        SYS::remap_gray_percentages[7] = 48;
        SYS::remap_gray_percentages[8] = 56;
        SYS::remap_gray_percentages[9] = 64;

        MOX::multi_colored_line_start = 0;
        MOX::multi_colored_box_color_start = 0;
        MOX::far_star_x = 0;
        MOX::far_star_y = 0;
        MOX::box_off_flag[0] = -1;
        MOX::mid_star_x = 0;
        MOX::mid_star_y = 0;
        MOX::near_star_x = 0;
        MOX::near_star_y = 0;
        MOX::box_off_flag[1] = 0;
        MOX::box_off_flag[2] = 0;
        MOX::box_off_flag[3] = 0;
        MOX::box_off_flag[4] = 0;

        if (MOX::game_type == 1) {
            std::fill_n(MAINSCR::hotseat_fleet_box, MAX_PLAYERS, s_hotseat_fleet_box_state{});
            memset(MAINSCR::hotseat_system_box, 0, sizeof(MAINSCR::hotseat_system_box));
            memset(MAINSCR::hotseat_map_scale, 0, sizeof(MAINSCR::hotseat_map_scale));
        }

        MOX::selected_star_color_mod = 1;
        MOX::selected_star_color_offset = 0;

        for (int16_t i = 0; i < MAX_PLAYERS; ++i) {
            MAINSCR::hotseat_system_box[i].system_id = game::NO_STAR;
        }

        for (int16_t i = 0; i < 5; ++i) {
            MOX::saved_boxes[i].field_id = -1000;
            MOX::saved_boxes[i].is_open = 0;
            MOX::moveable_box[i].id = MOX::box_off_flag[i];
        }

        MOX::cur_map_scale = MOX::max_map_scale;
        MOX::galaxy_map_scanned_star = game::NO_STAR;
        MOX::previous_report = 0;
        OFFICER::officer_star_displayed = game::NO_STAR;
        MAINSCR::already_faded_into_main_screen = 0;
        MOX::star_bg_index = 2;
        MOX::screen_data = 0;
        MOX::first_fleet_movement_icon = 0;
        MOX::fleet_movement_bar_value = 0x66;
        MOX::first_node_ptr_in_stack_ = -1;
        MOX::eta_star_id = game::NO_STAR;
        MOX::global_var = 0;
        MOX::stencil_box_id = -1;
        MOX::mainscr_palette = 0xFF;
        MOX::draw_main_screen_stencilled = 0;
        MOX::draw_expanding_box = 0;
        MOX::fleet_ship_scanned = -1;
        MOX::just_moved_stack = 0;
        MOX::system_icon_scanned = -1;
        MOX::draw_system_display_without_button = 0;
        MOX::stardate_at_beg_of_turn = 0;
        MOX::fltscrn_support_button_status = 1;
        MOX::player_has_ship_in_system = 0;
        MOX::fltscrn_combat_button_status = 1;
        MAINSCR::next_turn_hit = 0;
        MAINSCR::main_screen_ship_icon_scanned = -1;
        MOX::officer_scrn_type = 1;
        MAINSCR2::main_screen_fade_in_flag = 0;
        HAROLD::set_fade_for_first_fltpop = 1;
        MOX::star_fields_dim[0] = 0x21;
        MOX::add_help_fields = 0xFF;
        MOX::star_fields_dim[1] = 0x1D;
        MOX::star_fields_dim[2] = 0x19;
        MOX::star_fields_dim[3] = 0x17;
        MOX::star_fields_dim[5] = 0x11;
        MOX::system_display_ring_radius[2] = 0x2D;
        MOX::system_display_ring_radius[3] = 0x39;
        MOX::rot_plan_dim[0] = 0x13;
        MOX::rot_plan_dim[1] = 0x14;
        MOX::system_display_ring_radius[4] = 0x45;
        MOX::rot_plan_dim[4] = 0x18;
        MOX::galaxy_map_height = 0xA0;
        MOX::galaxy_map_width = 0x75;
        MOX::special_scroll_up_button[1] = 0x3B;
        MOX::star_fields_dim[4] = 0x15;
        MOX::system_display_ring_radius[0] = 0x15;
        MOX::system_display_ring_radius[1] = 0x21;
        MOX::rot_plan_dim[2] = 0x16;
        MOX::rot_plan_dim[3] = 0x16;
        MOX::blue_color2 = 0x3D;
        MOX::red_color_pulse_value = 0;
        MOX::red_color_pulse_incr = 1;
        MOX::red_color1 = 0x49;
        MOX::red_color2 = 0x4C;

        for (int16_t i = 0; i < MAX_STARS; ++i) {
            MOX::black_hole_anim_count[i] = (int8_t)((i % 10) * 2);
        }
        MAINSCR::Clear_Twinkling_Star_Data();
        MOX::fleet_selected_ships.clear();
    }

    void __cdecl Load_H_Strings() {
        uint32_t load_size = 0;
        char strings_file[13];

        if (static_cast<uint8_t>(MOX::settings.language) >= 6) {
            MOX::settings.language = 0;
        }

        switch (MOX::settings.language) {
            case 1:
                memcpy(strings_file, "HGSTRNGS.LBX", sizeof(strings_file));
                load_size = 0x3D01;
                break;

            case 2:
                memcpy(strings_file, "HFSTRNGS.LBX", sizeof(strings_file));
                load_size = 0x408D;
                break;

            case 3:
                memcpy(strings_file, "HSSTRNGS.LBX", sizeof(strings_file));
                load_size = 0x3CE8;
                break;

            case 4:
                memcpy(strings_file, "HISTRNGS.LBX", sizeof(strings_file));
                load_size = 0x36F0;
                break;

            default:
                memcpy(strings_file, "HESTRNGS.LBX", sizeof(strings_file));
                load_size = 0x34D1;
                break;
        }

        std::vector<char> loaded(load_size);
        farload::Farload_Data_Static(strings_file, 0, loaded.data(), 0, 1, (int32_t)load_size);
        string_overrides::Apply_Table(strings_file, &loaded, 397);
        MOX::h_strings.swap(loaded);
        size_t offset = 0;
        for (int i = 0; i < 397; ++i) {
            MOX::h_string_ix[i] = offset;
            offset += strlen(MOX::h_strings.data() + offset) + 1;
        }
    }
} // namespace HAROLD
