#include "pch.h"
#include "combat_fleets.h"
#include "officer_orders.h"
#include "legacy_ids.h"
#include "ship_ids.h"
#include "officer_roster.h"
#include "string_overrides.h"

#include "lua/lua_game_ship_identity.h"

namespace OFFICER {
    using game::current_state;
    // Legacy galaxy-map UI encoding for race-only fleet labels. The first tagged
    // value represents ship-stack head node 9; subsequent values are contiguous.
    constexpr int16_t RACE_ONLY_SHIP_NODE_FIRST_INDEX = MAX_PLAYERS + 1;

    char s_OFFICER_LBX_00556980[16] = "OFFICER.LBX";
    s_colors normal_text_colors = {{61, 68, 67, 68, 68, 68, 68, 68}};
    s_colors red_colors = {{75, 129, 77, 129, 129, 129, 129, 129}};
    s_colors selected_text_colors = {{0x3E, 0x47, 0x45, 0x47, 0x47, 0x47, 0x47, 0x47}};
    int16_t officer_dismiss_btn;
    uint8_t offscrn_skip_draw_ships;
    uint8_t full_draw;
    int8_t officer_button_mode;
    int16_t officer_pool_btn;
    uint8_t offscrn_flash_incr;
    uint8_t offscrn_ask_for_hire_popup;
    game::id_ship fleet_icon_ship_id_to_move = game::NO_SHIP;
    int8_t offscrn_flash_dir;
    game::id_star officer_star_displayed = game::NO_STAR;
    uint8_t offscrn_flash_value;
    game::id_star officer_star_chosen = game::NO_STAR;
    static game::id_ship officer_ship_chosen = game::NO_SHIP;

    static int16_t Chosen_Ship_Icon() {
        if (officer_ship_chosen == game::NO_SHIP) return -1;
        for (int16_t icon = 0; icon < MOX::n_fltscrn_big_icons; ++icon) {
            if (MOX::fltscrn_big_icon[icon].ship_key.get() == officer_ship_chosen) return icon;
        }
        return -1;
    }

    static void Clear_Chosen_Ship() {
        if (const auto icon = Chosen_Ship_Icon(); icon >= 0) MOX::fltscrn_big_icon[icon].selected = 0;
        officer_ship_chosen = game::NO_SHIP;
    }
    s_prev_leader_data* prev_leaders;
    s_officer_picture_slot* ldrpict;
    const char* PTR_s_OFFICER_LBX = s_OFFICER_LBX_00556980;
    char* officer_skill_description_string[27];
    char* officer_skill_name_string[27];
    s_officer_skill_help officer_skill_help[4];
    const char s__00551100[1] = "";

    namespace {
        int16_t Displayed_Leader_Count() {
            int16_t count = 0;
            for (int16_t leader_idx = 0; leader_idx < MAX_LEADERS; ++leader_idx) {
                if (Leader_Is_Displayed(current_state.leaders.at(leader_idx))) {
                    ++count;
                }
            }
            return count;
        }

        void Add_Leader_Page_Fields(int16_t* up_btn, int16_t* down_btn) {
            *up_btn = -1000;
            *down_btn = -1000;
            if (leaders_no_limit == 0) {
                return;
            }

            *up_btn = fields::Add_Button_Field(
                0, 30, s__00551100, MOX::officer_up_button_seg, "[", 0x28);
            *down_btn = fields::Add_Button_Field(
                0, 450, s__00551100, MOX::officer_dn_button_seg, "]", 0x28);
        }

        void Change_Leader_Page(int16_t direction) {
            const int16_t leader_count = Displayed_Leader_Count();
            const int16_t last_page = leader_count > 0
                ? static_cast<int16_t>((leader_count - 1) / LEADERS_PER_PAGE)
                : 0;

            leader_page = static_cast<int16_t>(leader_page + direction);
            if (leader_page < 0) {
                leader_page = last_page;
            } else if (leader_page > last_page) {
                leader_page = 0;
            }

            Build_Captain_Id_List();
            Get_Officer_Pictures();
            EVANHELP::Set_Officer_Screen_Help();
            MOX::officer_selected = -1;
            MOX::officer_scanned = -1;
            MOX::draw_officer_to_back = 1;
        }
    } // namespace

    void __cdecl Get_Random_Skills(uint32_t* primary_mask, uint32_t* secondary_mask, int16_t skill_class, int16_t count, int8_t randomize_class) {
        *primary_mask = 0;
        *secondary_mask = 0;

        if (count <= 0) {
            return;
        }

        int16_t remaining_count = count;
        do {
            int16_t selected_idx = 0;
            int16_t options_found = 0;
            int16_t current_class = skill_class;

            if (randomize_class != 0) {
                if (game_random::Random(7) < 3) {
                    current_class = 0;
                }
            }

            for (int j = 0; j < 54; j += 2) {
                if (current_class == 0) {
                    // Search for secondary skills
                    if (MOX::skill_data[j].skill_type == 0 &&
                        ((*secondary_mask & MOX::skill_data[j].skill_mask) == 0) &&
                        ((*secondary_mask & MOX::skill_data[j + 1].skill_mask) == 0)) {
                        options_found++;
                        if (game_random::Random(options_found) == 1) {
                            if (game_random::Random(2) == 1) {
                                selected_idx = (int16_t)j;
                            } else {
                                selected_idx = (int16_t)(j + 1);
                            }
                        }
                    }
                } else {
                    // Search for primary skills of specific class
                    if ((int16_t)MOX::skill_data[j].skill_type == skill_class &&
                        ((*primary_mask & MOX::skill_data[j].skill_mask) == 0) &&
                        ((*primary_mask & MOX::skill_data[j + 1].skill_mask) == 0)) {
                        options_found++;
                        if (game_random::Random(options_found) == 1) {
                            if (game_random::Random(2) == 1) {
                                selected_idx = (int16_t)j;
                            } else {
                                selected_idx = (int16_t)(j + 1);
                            }
                        }
                    }
                }
            }

            if (current_class == 0) {
                *secondary_mask += MOX::skill_data[selected_idx].skill_mask;
            } else {
                *primary_mask += MOX::skill_data[selected_idx].skill_mask;
            }

            remaining_count--;
        } while (remaining_count != 0);
    }

    bool __cdecl One_Leader_With_Galactic_Lore(game::id_player player_key) {
        int player_idx = legacy_world::Encode_Player_Slot(player_key);
        return (bool)game::current_state.players[player_idx].has_galactic_lore;
    }

    /**
     * Deassigns an officer and advances their experience if another tier is available.
     */
    void __cdecl Deassign_Officer(game::id_leader key) {
        Deassign_Officer(current_state, key);
    }

    void Deassign_Officer(game::s_game_state& state, game::id_leader key) {
        if (key.id >= state.leaders.size()) return;
        auto& leader = state.leaders.at(key.id);
        const auto owner = leader.employer;

        if (&state == &current_state) NETMOX::Mark_Leader_Deassigned(leader_slots::Encode(key));
        OFFICER::Increase_Officer_Level_By_One(leader);

        if (leader.type == LEADER_TYPE_COLONY) {
            const auto star = state.stars.find(leader.star_location);
            if (star != state.stars.end()) {
                if (leader.status == 5) { // Active/Assigned status
                    star->second.system_special = SYSTEM_SPECIAL_NO_SPECIAL;
                }
                if (owner.id < MAX_PLAYERS && star->second.officer_id[owner.id] == key) {
                    star->second.officer_id[owner.id] = game::NO_LEADER;
                }
            }
        } else if (leader.type == LEADER_TYPE_SHIP && owner.id < MAX_PLAYERS) {
            if (auto* ship = game::Find_Leader_Ship(state, leader);
                ship && ship->owner == factions::From_Player(owner) && ship->officer_id == key) {
                ship->officer_id = game::NO_LEADER;
            }
        }

        // Reset leader state to unassigned
        leader.eta = 0;
        leader.status = -1;
        leader.Clear_Location();
        leader.employer = game::NO_PLAYER;
    }

    void __cdecl Allocate_Adv_Civ_Game_Officers() {
        Allocate_Adv_Civ_Game_Officers(current_state);
    }

    void Allocate_Adv_Civ_Game_Officers(game::s_game_state& state) {
        int16_t leader_indices[MAX_LEADERS];
        uint8_t is_leader_assigned[MAX_LEADERS];

        for (int i = 0; i < MAX_LEADERS; ++i) {
            is_leader_assigned[i] = 0;
        }

        // Phase 1: Assign one leader to each Repulsive player from a shuffled pool of 10
        for (int16_t i = 0; i < MAX_LEADERS; ++i) {
            leader_indices[i] = i;
        }

        for (int i = 0; i < 10; ++i) {
            int16_t idx1 = (int16_t)game_random::Random(state, 10) - 1;
            int16_t idx2 = (int16_t)game_random::Random(state, 10) - 1;
            if (idx1 != idx2) {
                int16_t swapped_leader_idx = leader_indices[idx1];
                leader_indices[idx1] = leader_indices[idx2];
                leader_indices[idx2] = swapped_leader_idx;
            }
        }

        int16_t repulsive_pool_idx = 0;
        for (int16_t player_idx = 0; player_idx < state.player_count; ++player_idx) {
            if (state.players[player_idx].traits[TRAIT_REPULSIVE] != 0) {
                int16_t leader_idx = leader_indices[repulsive_pool_idx++];
                if (leader_idx >= 0) {
                    auto& leader = state.leaders.at(leader_idx);
                    leader.status = 4;
                    leader.employer = state.players[player_idx].id;
                    is_leader_assigned[leader_idx] = 1;
                }
            }
        }

        // Phase 2: Assign two leaders to each non-Repulsive player from a shuffled pool of 25
        for (int16_t i = 0; i < MAX_LEADERS; ++i) {
            leader_indices[i] = i;
        }

        for (int i = 0; i < 25; ++i) {
            int16_t idx1 = (int16_t)game_random::Random(state, 25) - 1;
            int16_t idx2 = (int16_t)game_random::Random(state, 25) - 1;
            if (idx1 != idx2) {
                int16_t swapped_leader_idx = leader_indices[idx1];
                leader_indices[idx1] = leader_indices[idx2];
                leader_indices[idx2] = swapped_leader_idx;
            }
        }

        for (int16_t player_idx = 0; player_idx < state.player_count; ++player_idx) {
            if (state.players[player_idx].traits[TRAIT_REPULSIVE] == 0) {
                for (int count = 0; count < 2; ++count) {
                    int16_t pool_idx = 0;
                    int16_t leader_idx;
                    while (true) {
                        leader_idx = leader_indices[pool_idx];
                        if (is_leader_assigned[leader_idx] == 0) break;
                        pool_idx++;
                    }

                    if (leader_idx >= 0) {
                        auto& leader = state.leaders.at(leader_idx);
                        leader.status = 4;
                        leader.employer = state.players[player_idx].id;
                        is_leader_assigned[leader_idx] = 1;
                    }
                }
            }
        }
    }

    /**
     * Calculates the maintenance cost for an officer in a specific slot.
     * Logic: (cost + 99) / 100, clamped to minimum 1, unless the officer has
     * specific skills or is in a specific slot (0x41).
     */
    int16_t __cdecl Officer_Maintenance(game::id_player player_key, game::id_leader leader_idx) {
        return Officer_Maintenance(current_state, player_key, leader_idx);
    }

    int16_t Officer_Maintenance(const game::s_game_state& world, game::id_player player_key, game::id_leader leader_idx) {
        if (leader_idx.id >= world.leaders.size()) return 0;
        int32_t cost = OFFICER::Officer_Cost(world, player_key, leader_idx);
        int16_t maintenance = static_cast<int16_t>((cost + 99) / 100);

        const bool has_free_maintenance_skill = (world.leaders.at(leader_idx.id).general_skills &
            (MOX::skill_data[28].skill_mask | MOX::skill_data[29].skill_mask)) != 0;

        // Slot 0x41 or maintenance skills result in 0 maintenance
        if (leader_idx == game::id_leader{65} || has_free_maintenance_skill) {
            return 0;
        }

        // Clamp maintenance to a minimum of 1
        if (maintenance <= 1) {
            maintenance = 1;
        }

        return maintenance;
    }

    /**
     * Attempts to initiate the hiring process for an officer/leader.
     * Checks if the leader is available (status 4) and if the player has sufficient funds.
     */
    std::optional<s_hire_plan> Plan_Hire(const game::s_game_state& world, game::id_player player,
        game::id_leader officer, bool offer) {
        if (player.id >= MAX_PLAYERS || officer.id >= world.leaders.size()) return std::nullopt;
        const auto& leader = world.leaders[officer.id];
        if (offer ? world.players[player.id].officer_for_hire != officer
                  : leader.status != 4 || leader.employer != player) return std::nullopt;
        return s_hire_plan{player, officer, leader, world.stardate, Officer_Cost(world, player, officer), offer};
    }

    bool Apply_Hire(game::s_game_state& world, const s_hire_plan& plan, bool accept,
        const game::s_tech_grant_context& context) {
        if (Plan_Hire(world, plan.player, plan.officer, plan.offer) != plan || (!plan.offer && !accept)) return false;
        auto& player = world.players[plan.player.id];
        if (accept && player.bc < plan.cost) return false;
        int owned = 0;
        bool can_replace = false;
        for (size_t i = 0; i < world.leaders.size(); ++i) {
            const auto& leader = world.leaders[i];
            if (i == plan.officer.id || leader.employer != plan.player || leader.type != plan.incoming.type ||
                leader.status == -2 || leader.status == -1) continue;
            ++owned;
            can_replace |= leader.status == 4 && leader.eta > 0 && leader.id.id < world.leaders.size();
        }
        if (owned >= Leader_Type_Limit() && !can_replace) return false;
        // Report offers historically apply the leader effects before charging;
        // the officer-screen hire charges first.
        if (!plan.offer) player.bc -= plan.cost;
        Set_Officer_To_Player(world, plan.officer, plan.player, accept, context);
        if (plan.offer) {
            if (accept) {
                player.bc -= plan.cost;
                COLCALC::Do_Player_Colony_Calculations(world, plan.player, world.rules.game_difficulty);
                if (rejected_offer_keeps_timer != 0) player.stardate_last_offered_hero = static_cast<uint16_t>(world.stardate - 1);
            }
            player.officer_for_hire = game::NO_LEADER;
        }
        return true;
    }

    uint8_t Ask_For_Hire(game::s_game& owner, int16_t leader_idx) {
        fields::Deactivate_Help_List();
        full_draw = 1;

        const auto player = MOX::local_player;
        const auto plan = Plan_Hire(owner.world, player, leader_slots::Decode(leader_idx), false);
        const bool approved = plan && Hire_Officer_Popup(owner, player, leader_idx) != 0;
        const bool result = approved && MOX::local_player == player && Apply_Hire(owner.world, *plan, true, MOX::Tech_Grant_Context());

        if (result != 0) {
            officer_button_mode = -1;
        } else {
            if (officer_button_mode == 0) {
                mouse::Set_Mouse_List(&DIP_SCRN::diplomacy_hand_mouse, 1);
                MOX::officer_selected = -1;
            }
        }

        EVANHELP::Set_Officer_Screen_Help();
        full_draw = 0;
        fields::Assign_Auto_Function(Draw_Officer_Screen, 1);
        MOX::draw_officer_to_back = 1;

        return result;
    }

    int16_t Do_Hire_Officer(game::s_game& owner, int16_t leader_idx) {
        int16_t result = 0;
        int32_t cost = Officer_Cost(owner.world, MOX::local_player, leader_slots::Decode(leader_idx));

        mouse::Set_Mouse_List(&MOX::mouse_list_arrow, 1);

        // Leader status 4 (0x4) generally represents being available for hire.
        auto* leader = &owner.world.leaders.at(leader_idx);

        if (leader->status == 4) {
            const auto* player = &owner.world.players.at(MOX::local_player.id);
            if (player->bc < cost) {
                Not_Enough_BCs_Message(leader_idx, cost);
            } else {
                result = (int16_t)Ask_For_Hire(owner, leader_idx);
            }
        } else {
            Already_Hired_Message(leader_idx);
        }

        return result;
    }

    void Leader_Cheat_Popup(game::s_game& owner) {
        char prompt[200];
        char message[200];

        for (;;) {
            video::Set_Page_Off();
            MAINSCR::Draw_Mini_Main_Screen(owner);
            video::Copy_Back_To_Off();
            video::Set_Refresh_Stencil();

            snprintf(
                prompt,
                sizeof(prompt),
                HAROLD::H_Message(HESTR_11C_CHOOSE_HERO_TO_ASSIGN_),
                owner.world.players.at(MOX::local_player.id).name);
            const int16_t leader_idx = MAINPUPS::Slider_Popup(
                owner, 0, MAX_LEADERS - 1, 0, prompt, 0);
            if (leader_idx < 0) {
                MOX::FULL_DRAW_SCREEN_FLAG = 1;
                return;
            }

            const auto& leader = current_state.leaders.at(leader_idx);
            if (leader.status != -1) {
                snprintf(
                    message,
                    sizeof(message),
                    HAROLD::H_Message(0x117),
                    Leader_Name(leader_idx, 0));
                HAROLD::User_Box(
                    &MOX::draw_main_screen_to_back, message, 3);
                return;
            }

            const int16_t owned = leader.type == LEADER_TYPE_COLONY
                ? N_Star_Officers_Owned_By_Player(MOX::local_player)
                : N_Fleet_Officers_Owned_By_Player(MOX::local_player);
            if (owned >= Leader_Type_Limit()) {
                const int16_t message_id = leader.type == LEADER_TYPE_COLONY
                    ? HESTR_11E_YOU_CANNOT_HAVE_S_AS_Y
                    : HESTR_11F_YOU_CANNOT_HAVE_S_AS_Y;
                snprintf(
                    message,
                    sizeof(message),
                    HAROLD::H_Message(message_id),
                    Leader_Name(leader_idx, 0));
                HAROLD::User_Box(
                    &MOX::draw_main_screen_to_back, message, 3);
                return;
            }

            for (int16_t player_idx = 0;
                 player_idx < game::current_state.player_count;
                 ++player_idx) {
                if (game::current_state.players[player_idx].officer_for_hire != leader_slots::Decode(leader_idx)) {
                    continue;
                }
                snprintf(
                    message,
                    sizeof(message),
                    HAROLD::H_Message(HESTR_120_S_IS_IN_SS_HIRING_QUEU),
                    Leader_Name(leader_idx, 0),
                    game::current_state.players[player_idx].name);
                HAROLD::User_Box(
                    &MOX::draw_main_screen_to_back, message, 3);
                return;
            }

            snprintf(
                message,
                sizeof(message),
                HAROLD::H_Message(HESTR_132_MAKE_S_AVAILABLE_TO_S),
                Leader_Name(leader_idx, 1),
                game::current_state.players.at(MOX::local_player.id).name);
            if (HAROLD::User_Box(
                    &MOX::draw_main_screen_to_back, message, 1) != 0) {
                game::current_state.players.at(MOX::local_player.id).officer_for_hire =
                    leader_slots::Decode(leader_idx);
                MOX::FULL_DRAW_SCREEN_FLAG = 1;
                return;
            }
        }
    }

    void __cdecl Not_Enough_BCs_Message(int16_t leader_idx, int32_t cost) {
        char format_string[200];
        char output_buffer[256];

        const char* msg = HAROLD::H_Message(HESTR_123_YOU_HAVE_D_BC_IN_YOUR_);
        strlcpy(format_string, msg, sizeof(format_string));

        char* leader_name = Leader_Name(leader_idx, 1);

        snprintf(output_buffer, sizeof(output_buffer), format_string, game::current_state.players.at(MOX::local_player.id).bc, leader_name, (int32_t)cost);

        Officer_Screen_User_Box(output_buffer, 0);

        MOX::officer_selected = -1;
    }

    void __cdecl Already_Hired_Message(int16_t officer_id) {
        char format_buffer[200];
        char output_buffer[200];

        const char* localized_format = HAROLD::H_Message(HESTR_122_S_IS_ALREADY_IN_YOUR_S);

        strlcpy(format_buffer, localized_format, sizeof(format_buffer));

        char* leader_name = Leader_Name(officer_id, 1);

        snprintf(output_buffer, sizeof(output_buffer), format_buffer, leader_name);

        Officer_Screen_User_Box(output_buffer, 0);

        MOX::officer_selected = -1;
    }

    void __cdecl Check_For_Colony_Calculation_Update() {
        for (int16_t i = 0; i < MAX_LEADERS; ++i) {
            auto& leader = current_state.leaders.at(i);

            if (leader.type == LEADER_TYPE_COLONY) {
                const auto original_star_id = MOX::officers_original_star_id[i];

                if (leader.star_location != original_star_id && leader.status == 0) {
                    COLCALC::Star_Colony_Calculation(game::Star_Row(current_state, original_star_id), MOX::local_player);
                }
            }
        }
    }

    void __cdecl Move_From_Limbo_To_Pool() {
        for (auto& leader : current_state.leaders) {
            if (leader.status == 2) {
                leader.status = 0;
                leader.eta = 0;
            }
        }
    }

    void __cdecl Save_Officers_Original_Colony_Id() {
        for (int32_t i = 0; i < MAX_LEADERS; ++i) {
            MOX::officers_original_star_id[i] = current_state.leaders.at(i).star_location;
        }
    }

    static void Draw_Officer_Screen_In_World(const game::s_game_state& world);

    void Draw_Officer_Screen_To_Back(const game::s_game_state& world) {
        bool is_fleet_screen = OFFICER::Is_Fleet_Officer_Screen();
        video::Set_Page_Back();
        graphics::Reset_Window();
        video::Clip_Off();
        graphics::Fill(0, 0, 639, 479, 0);

        if (MOX::n_fltscrn_officers > 0) {
            int16_t y_screen_offset = 0;
            for (int16_t i = 0; i < MOX::n_fltscrn_officers; ++i) {
                int16_t leader_id = MOX::officer_id_list[i];
                if (leader_id > -1) {
                    s_animation_header* portrait_anim = OFFICER::ldrpict[i].pic;

                    int16_t anim_w = animate::Get_Width(portrait_anim);
                    int16_t anim_h = animate::Get_Height(portrait_anim);

                    const auto& leader = world.leaders.at(leader_id);
                    s_animation_header* draw_anim;

                    if (leader.eta <= 0 && leader.status != 4) {
                        draw_anim = portrait_anim;
                    } else {
                        draw_anim = OFFICER::ldrpict[i + 4].pic;
                    }

                    int16_t x = (75 - anim_w) / 2 + 12;
                    int16_t y = y_screen_offset + 37 + (90 - anim_h) / 2;
                    animate::Draw(x, y, draw_anim);
                }
                y_screen_offset += 109;
            }
        }

        animate::Draw(0, 0, MOX::officer_main_seg);

        if (is_fleet_screen) {
            OFFICER::Draw_Fleet_Box();
        } else {
            OFFICER::Draw_Colony_Box();
        }

        video::Copy_Back_To_Off();
        MOX::draw_officer_to_back = 0;
        if (MOX::FULL_DRAW_SCREEN_FLAG != 0) {
            MOX::FULL_DRAW_SCREEN_FLAG = 0;
        }
        video::Set_Page_Off();
    }

    void Fade_Into_Leaders_Screen(game::s_game& owner) {
        fields::Disable_Draw_All_Fields();

        MOX::refresh_mode = 2;
        video::Set_Refresh_Stencil();
        MOX::draw_officer_to_back = 1;

        mouse::Set_Mouse_List(&MOX::mouse_list_none, 1);
        ERIC::Fast_Fade_Out();

        fonts::Load_Palette(8, 0, 0xFF);
        palette::Set_Palette_Changes(0, 0xFF);

        if (Is_Fleet_Officer_Screen() && MOX::small_ship_stack_ptr > -1) {
            int16_t ship_id = MOX::ship_stack_start[MOX::small_ship_stack_ptr];
            KEN::Load_Player_Ship_Palette(HACCESS::Ship_Stack_Owner(ship_id));
        }

        palstore::Darken_Palette(100);
        video::Set_Page_Off();
        Draw_Officer_Screen_In_World(owner.world);
        palette::Clear_Palette_Changes(0, 0xFF);
        RUSS::Mox_Sync_Update(owner);

        mouse::Set_Mouse_List(&MOX::mouse_list_arrow, 1);
        ERIC::Fast_Fade_In();

        fields::Enable_Draw_All_Fields();
    }

    void Print_Scanned_Ship_Name(const game::s_game_state& world) {
        char buffer[80];

        if (MOX::scanned_big_ship < 0 || MOX::scanned_big_ship >= MOX::n_fltscrn_big_icons) return;
        const auto ship_entry = world.ships.find(MOX::fltscrn_big_icon[MOX::scanned_big_ship].ship_key.get());
        const auto* ship = ship_entry == world.ships.end() ? nullptr : &ship_entry->second;
        if (!ship) return;
        const auto officer = ship->officer_id;

        fonts::Set_Outline_Color(0, 0);

        if (officer.id >= MAX_LEADERS) {
            strlcpy(buffer, ship->d.name, sizeof(buffer));
        } else {
            const auto* leader = &world.leaders.at(officer.id);
            int8_t eta = leader->eta;

            if (eta < 1) {
                snprintf(buffer, sizeof(buffer), MOX::s_fmt_scanned_star_info, ship->d.name, leader->name);
            } else {
                const char* format;
                if (eta == 1) {
                    format = HAROLD::H_Message(HESTR_092_S_S_D_TURN);
                } else {
                    format = HAROLD::H_Message(HESTR_093_S_S_D_TURNS);
                }
                snprintf(buffer, sizeof(buffer), format, ship->d.name, leader->name, (int)eta);
            }
        }

        MISC::Set_Fitted_Font_Style(buffer, &OFFICER::normal_text_colors, 3, 2, 4, 204, 1);
        fonts::Print_Centered(466, 211, buffer);
    }

    void __cdecl Draw_Officer_Screen(game::s_game& owner) {
        Draw_Officer_Screen_In_World(owner.world);
    }

    static void Draw_Officer_Screen_In_World(const game::s_game_state& world) {
        char buffer[100];
        int32_t hire_cost;
        int16_t maint_cost;
        bool is_fleet_screen = Is_Fleet_Officer_Screen();

        if (MOX::draw_officer_to_back || MOX::FULL_DRAW_SCREEN_FLAG != 0 || OFFICER::full_draw) {
            Draw_Officer_Screen_To_Back(world);
        }

        graphics::Reset_Window();
        video::Clip_Off();

        if (is_fleet_screen) {
            if (!OFFICER::offscrn_skip_draw_ships) {
                if (SCROLL::Draw_Generic_Vertical_Scroll_Bar(MOX::scroll_bar, FLT1::Fill_FltScrn_Scroll_Bar)) {
                    MOX::scanned_big_ship = -1;
                }
                if (MOX::small_ship_stack_ptr > -1) {
                    FLT1::Draw_Fltscrn_Big_Ship_Icons(29);
                }
            } else {
                OFFICER::offscrn_skip_draw_ships = 0;
            }
        } else {
            Wrapper_For_Offscrn_System_Popup(game::Star_Row(world, officer_star_displayed));
        }

        MOVEBOX::Draw_Galaxy_Map_Box(nullptr, 0, 306, 235, 318, 169, 0, 0, 0, 0, 1, 0);
        FLT1::Draw_Fltscrn_Ship_Destination_Lines(29);
        FLT1::Draw_Fltscrn_Small_Ship_Icons();

        if (MOX::scanned_small_ship > -1) {
            Print_Galmap_Scanned_Ship(MOX::scanned_small_ship);
        }

        if (MOX::small_ship_stack_ptr > -1 && is_fleet_screen) {
            FLT1::Draw_Flashing_Small_Ship_Icon();
        }

        if (MOX::scanned_big_ship > -1 && is_fleet_screen) {
            Print_Scanned_Ship_Name(world);
        }

        for (int16_t i = 0; i < MOX::n_fltscrn_officers; ++i) {
            if (MOX::officer_id_list[i] > -1) {
                Wrapper_For_Offscrn_Data(i, MOX::officer_id_list[i]);
            }
        }

        if (OFFICER::officer_button_mode == 2) {
            animate::Set_Animation_Frame(MOX::officer_dismiss_button_seg, 1);
            animate::Draw(463, 441, MOX::officer_dismiss_button_seg);
        } else if (OFFICER::officer_dismiss_btn == -1000) {
            animate::Draw(463, 441, MOX::dull_officer_dismiss_button_seg);
        }

        if (OFFICER::officer_button_mode == 1) {
            animate::Set_Animation_Frame(MOX::officer_pool_button_seg, 1);
            animate::Draw(388, 441, MOX::officer_pool_button_seg);
        } else if (OFFICER::officer_pool_btn == -1000) {
            animate::Draw(388, 441, MOX::dull_officer_pool_button_seg);
        }

        if (!Leaders_In_Hiring_Pool(world)) {
            animate::Draw(313, 441, MOX::dull_officer_hire_button_seg);
        }

        if (OFFICER::officer_button_mode == 0) {
            animate::Draw(300, 441, MOX::officer_hire_replace_seg);
            if (MOX::officer_scanned > -1) {
                Get_Officer_Costs(world, MOX::officer_scanned, &hire_cost, &maint_cost);
                if (maint_cost == 0) {
                    snprintf(buffer, sizeof(buffer), HAROLD::H_Message(HESTR_129_D_BCS_NO_MAINTENANCE), (int)hire_cost);
                } else {
                    snprintf(buffer, sizeof(buffer), HAROLD::H_Message(HESTR_121_D_BCS_AND_D_BC_TURN), (int)hire_cost, (int)maint_cost);
                }
                MISC::Set_Fitted_Font_Style(buffer, &OFFICER::normal_text_colors, 4, 2, 0, 132, 1);
                fonts::Print(315, 450, buffer);
            }
        }

        if (!is_fleet_screen && OFFICER::officer_star_displayed != game::NO_STAR) {
            const auto star_id = officer_star_displayed;
            const auto& star = world.stars.at(star_id);
            const auto leader_idx = leader_slots::Encode(star.officer_id[MOX::local_player.id]);
            if (leader_idx == -1) {
                strlcpy(buffer, star.name, sizeof(buffer));
            } else {
                const auto* leader = &world.leaders.at(leader_idx);
                if (leader->eta < 1) {
                    snprintf(buffer, sizeof(buffer), MOX::s_fmt_scanned_star_info, star.name, leader->name);
                } else {
                    int msg_id = (leader->eta == 1) ? HESTR_092_S_S_D_TURN : HESTR_093_S_S_D_TURNS;
                    snprintf(buffer, sizeof(buffer), HAROLD::H_Message(msg_id), star.name, leader->name, (int)leader->eta);
                }
            }
            MISC::Set_Fitted_Font_Style(buffer, &OFFICER::normal_text_colors, 3, 2, 0, 203, 1);
            fonts::Print_Centered(466, 210, buffer);
        }

        if (MOX::global_var == 'c') {
            s_animation_header* seg = is_fleet_screen ? MOX::officer_ship_ldrs_button_seg : MOX::officer_colony_ldrs_button_seg;
            animate::Set_Animation_Frame(seg, 1);
            animate::Draw(is_fleet_screen ? 156 : 10, 11, seg);
        }

        bool type_not_one = MOX::officer_scrn_type != LEADER_TYPE_COLONY;
        animate::Set_Animation_Frame(MOX::officer_ship_ldrs_button_seg, type_not_one);
        animate::Draw(160, 10, MOX::officer_ship_ldrs_button_seg);

        animate::Set_Animation_Frame(MOX::officer_colony_ldrs_button_seg, !type_not_one);
        animate::Draw(7, 10, MOX::officer_colony_ldrs_button_seg);

        OFFICER::offscrn_flash_incr++;
        if (OFFICER::offscrn_flash_incr % 25 == 0) {
            OFFICER::offscrn_flash_dir = -OFFICER::offscrn_flash_dir;
            OFFICER::offscrn_flash_incr = 0;
        }
        if (OFFICER::offscrn_flash_incr % 5 == 0) {
            OFFICER::offscrn_flash_value += OFFICER::offscrn_flash_dir;
        }

        int32_t next_idx = (int32_t)MOX::multi_colored_line_start + 1;
        int32_t sign = next_idx >> 31;
        MOX::multi_colored_line_start =
            (int16_t)(((((next_idx ^ sign) - sign) & 7) ^ sign) - sign);
    }

    void Officers_Screen(game::s_game& owner) {
        auto& world = owner.world;
        uint16_t saved_map_scale = (uint16_t)MOX::cur_map_scale;
        int8_t needs_help_reset = 0;
        int16_t hire_btn, cancel_btn, fleet_view_btn, colony_view_btn, ok_btn, scroll_up_btn, scroll_down_btn, prev_btn, next_btn, dummy_field;
        int16_t leader_page_up_btn, leader_page_down_btn;
        int16_t big_icons_scanned[4], big_icons_ids[4];

        leader_page = 0;
        graphics::Reset_Window();
        video::Clip_Off();
        fields::Clear_Fields();

        COLONY::using_colony_screen_palette = 0;
        offscrn_flash_incr = 0;
        offscrn_skip_draw_ships = 0;
        full_draw = 0;
        offscrn_flash_value = 2;
        MOX::n_fltscrn_big_icons_added = 0;
        offscrn_ask_for_hire_popup = 0;
        MOX::n_fltscrn_big_icons = 0;
        MOX::n_fltscrn_rows = 0;
        offscrn_flash_dir = 1;
        officer_button_mode = -1;
        fleet_icon_ship_id_to_move = game::NO_SHIP;
        MOX::small_ship_stack_ptr = -1;
        MOX::old_small_ship_stack_ptr = -1;
        MOX::old_first_fltscrn_icon = -1;
        MOX::galaxy_map_scanned_star = game::NO_STAR;
        MOX::n_big_icons_selected = 0;
        MOX::galaxy_star_anim_count = 0;
        MOX::system_icon_scanned = -1;
        MOX::scanned_big_ship = -1;
        MOX::scanned_small_ship = -1;
        MOX::fltscrn_bar_value = -1;

        SYS::Clear_System_Display_Loaded_Flag();
        palette::Clear_Palette_Changes(0, 0xFF);
        ERIC::Fast_Fade_Out();

        if (MOX::previous_screen == SCREEN_COLONY) {
            MOX::officer_scrn_type = LEADER_TYPE_COLONY;
        } else if (MOX::previous_screen == SCREEN_FLEET) {
            MOX::officer_scrn_type = LEADER_TYPE_SHIP;
            MOX::small_ship_stack_ptr = MOX::temp_star_handle;
        }
        if (MOX::officer_scrn_type == -1) {
            MOX::officer_scrn_type = LEADER_TYPE_SHIP;
        }

        Reload_Officer_Screen_Pictures();
        SHIPS::Build_Ship_Icons(world);
        FLT::Set_Fltscrn_Small_Ship_Icon_XYs(0x132, 0xEB, 0x13E, 0xA9);

        if (Is_Fleet_Officer_Screen()) {
            if (MOX::small_ship_stack_ptr < 0) {
                FLT2::Set_Initial_Stack_Pointer();
            }

            if (MOX::small_ship_stack_ptr != -1 &&
                HACCESS::Ship_Stack_Owner(
                    MOX::ship_stack_start[MOX::small_ship_stack_ptr]) !=
                    factions::From_Player(MOX::local_player)) {
                MOX::small_ship_stack_ptr = -1;
            }

            FLT1::Restore_Current_Fleet_Summary();
        } else {
            int16_t star_idx = game::Star_Row(world, MOX::screen_handoff_star);
            if (star_idx == -1) {
                star_idx = MAINSCR::Get_Star_Id_For_Officers_Screen(world);
            }
            officer_star_displayed = game::Star_Key_At_Row(world, star_idx);
            officer_star_chosen = game::Star_Key_At_Row(world, star_idx);
            if (star_idx >= 0) SYS::Init_System_Display(star_idx);
        }

        MOX::draw_officer_to_back = 1;

        fields::Assign_Auto_Function(Draw_Officer_Screen, 1);
        MOX::big_icon_display_columns = 5;
        MOX::big_icon_display_rows = 3;
        MOX::big_icon_display_max_icons = 0x0F;
        MOX::big_icon_x_offset = 0x12E;
        MOX::big_icon_y_offset = 0x13;

        Add_Leader_Page_Fields(&leader_page_up_btn, &leader_page_down_btn);
        Add_Officer_Screen_Fields(world, &hire_btn, &cancel_btn, &fleet_view_btn, &colony_view_btn, &ok_btn, big_icons_scanned, big_icons_ids, &scroll_up_btn, &scroll_down_btn, &prev_btn, &next_btn, &dummy_field);
        OFFICER::Initialize_Scroll_Bar(MOX::scroll_bar);

        officer_ship_chosen = game::NO_SHIP;
        MOX::system_star_id = game::NO_STAR;
        MOX::officer_selected = -1;
        MOX::drawing_officer_popup = 1;
        MOX::officer_scanned = 0;

        SYS::Clear_System_Display_Loaded_Flag();
        Save_Officers_Original_Colony_Id();
        MOX::draw_officer_to_back = 1;
        MOX::global_var = 1;
        MOX::return_screen = (int16_t)MOX::previous_screen;
        Fade_Into_Leaders_Screen(owner);
        MOX::global_var = 0;

        int16_t exit_screen = 0;
        EVANHELP::Set_Officer_Screen_Help();

        do {
            bool is_fleet = Is_Fleet_Officer_Screen();
            timer::Mark_Time();
            int16_t input = fields::Get_Input(owner);
            int16_t scanned_id = fields::Scan_Input();

            if (leaders_no_limit != 0 && input == leader_page_up_btn) {
                Change_Leader_Page(-1);
            } else if (leaders_no_limit != 0 && input == leader_page_down_btn) {
                Change_Leader_Page(1);
            }

            if (cancel_btn == input) {
                mouse::Set_Mouse_List(&MOX::mouse_list_arrow, 1);
                Clear_Chosen_Ship();
                officer_button_mode = -1;
                MOX::officer_selected = -1;
                MOX::draw_officer_to_back = 1;
            }

            if (hire_btn == input) {
                if (MOX::officer_selected < 0) {
                    if (officer_button_mode == 0) {
                        mouse::Set_Mouse_List(&MOX::mouse_list_arrow, 1);
                        Clear_Chosen_Ship();
                        MOX::draw_officer_to_back = 1;
                        officer_button_mode = -1;
                    } else {
                        mouse::Set_Mouse_List(&DIP_SCRN::diplomacy_hand_mouse, 1);
                        Clear_Chosen_Ship();
                        officer_button_mode = 0;
                        MOX::officer_selected = -1;
                    }
                } else {
                    Do_Hire_Officer(owner, (int16_t)MOX::officer_selected);
                }
            }

            Check_Officer_Fields(owner, input, scanned_id, (int16_t*)big_icons_scanned, (int16_t*)big_icons_ids);

            if (officer_button_mode == -1) {
                int16_t scanned_ship_id, scanned_ship_idx;
                if (FLT1::Scan_Small_Ship_Icons(scanned_id, input, &scanned_ship_id, &scanned_ship_idx) != 0) {
                    if (scanned_ship_id > -1) {
                        MOX::scanned_small_ship = scanned_ship_id;
                        MOX::galaxy_map_scanned_star = game::NO_STAR;
                        MOX::scanned_big_ship = -1;
                    }
                } else if (is_fleet) {
                    MOX::draw_officer_to_back = 1;
                    if (scanned_ship_idx != -1) {
                        Clear_Chosen_Ship();
                        needs_help_reset = 1;
                    }
                    Reload_Officer_Screen_Pictures();
                }
            }
            if (officer_button_mode == -1 && is_fleet) {
                int16_t b_scanned_id;
                int16_t b_idx;
                uint32_t scan_res = Scan_Offscrn_Big_Icon_Fields(scanned_id, input, &b_scanned_id, &b_idx);
                MOX::scanned_big_ship = b_scanned_id;
                if (b_scanned_id > -1) {
                    FLT1::Restore_Current_Fleet_Summary();
                }
                if (scan_res == 0) {
                    MOX::draw_officer_to_back = 1;
                    if (b_idx >= 0 && b_idx < MOX::n_fltscrn_big_icons) {
                        const auto key = MOX::fltscrn_big_icon[b_idx].ship_key.get();
                        const auto ship_entry = world.ships.find(key);
                        const auto* ship = ship_entry == world.ships.end() ? nullptr : &ship_entry->second;
                        if (key != game::NO_SHIP && key == officer_ship_chosen) {
                            Clear_Chosen_Ship();
                        } else if (ship && ship->d.ship_type == SHIP_TYPE_COMBAT) {
                            officer_ship_chosen = key;
                            FLT2::Clear_All_Selection_Status();
                            MOX::fltscrn_big_icon[b_idx].selected = 1;
                            if (MOX::officer_selected > -1 && MOX::officer_selected < MAX_LEADERS) {
                                if (Leader_Can_Be_Assigned((int16_t)MOX::officer_selected) == 0) {
                                    char buffer[200];
                                    const char* fmt = HAROLD::H_Message(0x12D /* HESTR_12D_S_CANNOT_BE_PUT_INTO_S */);
                                    snprintf(buffer, sizeof(buffer), fmt, Leader_Name((int16_t)MOX::officer_selected, 0));
                                    Officer_Screen_User_Box(buffer, 0);
                                } else {
                                    Assign_Captain(leader_slots::Decode(MOX::officer_selected), key);
                                    MOX::draw_officer_to_back = 1;
                                    Deselect_Offpop_Icons();
                                }
                                if (const auto icon = Chosen_Ship_Icon(); icon >= 0) MOX::fltscrn_big_icon[icon].selected = 0;
                            }
                        } else {
                            Officer_Screen_User_Box(HAROLD::H_Message(0x12C /* HESTR_12C_YOU_MAY_NOT_PLACE_LEAD */), 3);
                        }
                    }
                } else if (scan_res == 1) {
                    fields::Deactivate_Help_List();
                    if (b_idx >= 0 && b_idx < MOX::n_fltscrn_big_icons) {
                        CMBTDRW1::Detailed_View_Ship(owner, MOX::fltscrn_big_icon[b_idx].ship_key.get());
                    }
                    EVANHELP::Set_Officer_Screen_Help();
                    MOX::draw_officer_to_back = 1;
                }
            }
            if (officer_button_mode == -1) {
                int16_t star_scan_id, star_id;
                int map_res = MAINSCR::Scan_Galaxy_Map_Fields(scanned_id, input, &star_scan_id, &star_id);
                if (star_scan_id > -1) {
                    MOX::galaxy_map_scanned_star = game::Star_Key_At_Row(world, star_scan_id);
                    MOX::scanned_small_ship = -1;
                    MOX::scanned_big_ship = -1;
                }
                if (map_res == 0 && !is_fleet && star_id > -1 && HACCESS::Player_Has_Colony_In_System(world, MOX::local_player, game::Star_Key_At_Slot(world, star_id))) {
                    if (game::Star_Key_At_Row(world, star_id) == officer_star_chosen) {
                        officer_star_chosen = game::NO_STAR;
                    } else {
                        MOX::officer_selected = -1;
                        MOX::draw_officer_to_back = 1;
                        officer_star_chosen = game::Star_Key_At_Row(world, star_id);
                    }
                    officer_star_displayed = game::Star_Key_At_Row(world, star_id);
                }
            }

            if (officer_button_mode == -1 && !is_fleet) {
                game::id_planet clicked_planet;
                int16_t hovered_ship_idx, clicked_ship_idx, hovered_system_icon;
                int16_t sys_res = MAINSCR::Scan_System_Display_Fields(scanned_id, input, MOX::planet_buttons, &clicked_planet, &hovered_ship_idx, &clicked_ship_idx, &hovered_system_icon);
                MOX::system_display_ship_scanned = hovered_ship_idx;
                if (hovered_system_icon > -1) {
                    MOX::system_icon_scanned = hovered_system_icon;
                }
                if (sys_res == 0 && clicked_planet != game::NO_PLANET) {
                    const auto colony = world.planets.at(clicked_planet).colony_id;
                    if (world.colonies.contains(colony) && MAINSCR::officer_screen_return_screen == 0x27) {
                        Officer_Screen_User_Box(HAROLD::H_Message(0x12E), 0);
                    }
                }
            }

            if (officer_button_mode == -1) {
                if (input == next_btn) {
                    if (Is_Fleet_Officer_Screen()) {
                        int16_t dummy_out;
                        MAINSCR::Cycle_Ship_Icons(&MOX::small_ship_stack_ptr, &dummy_out, 1);
                        FLT1::Restore_Current_Fleet_Summary();
                        needs_help_reset = 1;
                        MOX::scanned_big_ship = -1;
                    } else {
                        officer_star_displayed = MAINSCR::Cycle_Star_Icons(world, officer_star_displayed, MOX::local_player, true);
                        officer_star_chosen = officer_star_displayed;
                    }
                } else if (input == prev_btn) {
                    if (Is_Fleet_Officer_Screen()) {
                        int16_t dummy_out;
                        MAINSCR::Cycle_Ship_Icons(&MOX::small_ship_stack_ptr, &dummy_out, 0);
                        FLT1::Restore_Current_Fleet_Summary();
                        needs_help_reset = 1;
                        MOX::scanned_big_ship = -1;
                    } else {
                        officer_star_displayed = MAINSCR::Cycle_Star_Icons(world, officer_star_displayed, MOX::local_player, false);
                        officer_star_chosen = officer_star_displayed;
                    }
                }
            }

            if (officer_dismiss_btn == input) {
                if (officer_button_mode == 2) {
                    officer_button_mode = -1;
                    mouse::Set_Mouse_List(&MOX::mouse_list_arrow, 1);
                } else {
                    officer_button_mode = 2;
                    mouse::Set_Mouse_List(&DIP_SCRN::diplomacy_hand_mouse, 1);
                }
            }

            if (officer_pool_btn == input) {
                if (officer_button_mode == 1) {
                    officer_button_mode = -1;
                    mouse::Set_Mouse_List(&MOX::mouse_list_arrow, 1);
                } else {
                    if (MOX::officer_selected > -1) {
                        Move_Officer_To_Limbo((int16_t)MOX::officer_selected);
                    } else {
                        officer_button_mode = 1;
                        mouse::Set_Mouse_List(&DIP_SCRN::diplomacy_hand_mouse, 1);
                    }
                }
            }

            if (officer_button_mode == -1) {
                if (scroll_down_btn == input) {
                    SCROLL::Scroll_Down_One_Item(MOX::scroll_bar);
                } else if (scroll_up_btn == input) {
                    SCROLL::Scroll_Up_One_Item(MOX::scroll_bar);
                }
            }

            if (officer_button_mode == -1) {
                bool screen_toggle = false;
                if (colony_view_btn == input) {
                    if (MOX::officer_scrn_type != LEADER_TYPE_COLONY) {
                        MOX::officer_scrn_type = LEADER_TYPE_COLONY;
                        screen_toggle = true;
                    }
                } else if (fleet_view_btn == input) {
                    if (MOX::officer_scrn_type != LEADER_TYPE_SHIP) {
                        MOX::officer_scrn_type = LEADER_TYPE_SHIP;
                        screen_toggle = true;
                    }
                }
                if (screen_toggle) {
                    Change_Screen_Type(owner, &needs_help_reset);
                }
            }

            if (ok_btn == input) {
                exit_screen = 1;
                MOX::current_screen = MOX::return_screen;
            }

            fields::Clear_Fields();
            Add_Leader_Page_Fields(&leader_page_up_btn, &leader_page_down_btn);
            Add_Officer_Screen_Fields(world, &hire_btn, &cancel_btn, &fleet_view_btn, &colony_view_btn, &ok_btn, big_icons_scanned, big_icons_ids, &scroll_up_btn, &scroll_down_btn, &prev_btn, &next_btn, &dummy_field);

            if (needs_help_reset != 0) {
                needs_help_reset = 0;
                EVANHELP::Set_Officer_Screen_Help();
                if (MOX::officer_scrn_type == LEADER_TYPE_SHIP) {
                    OFFICER::Initialize_Scroll_Bar(MOX::scroll_bar);
                }
            }

            if (exit_screen == 0) {
                video::Set_Page_Off();
                Draw_Officer_Screen_In_World(world);
                RUSS::Mox_Sync_Update(owner);
            }

            timer::Release_Time(1);

        } while (exit_screen == 0);

        fields::Clear_Fields();
        fields::Deactivate_Auto_Function();
        mouse::Set_Mouse_List(&MOX::mouse_list_arrow, 1);
        Move_From_Limbo_To_Pool();
        Check_For_Colony_Calculation_Update();
        COLCALC::Do_Player_Colony_Calculations(MOX::local_player);

        MOX::cur_map_scale = (int16_t)saved_map_scale;
        MOX::reloaded_ship_palette = 0;
        prev_leaders = 0;
        MOX::scroll_bar = nullptr;
    }

    void __cdecl Draw_Colony_Box() {
        animate::Draw(300, 12, MOX::officer_colony_box_seg);
    }

    void __cdecl Draw_Fleet_Box() {
        animate::Draw(300, 12, MOX::officer_fleet_box_seg);
    }

    void __cdecl Text_Box_With_Refresh(const char* title, const char* body) {
        TEXTBOX::Text_Box(title, body);

        if (OFFICER::full_draw == 0) {
            video::Set_Page_Off();
            MOX::draw_officer_to_back = 1;
            Draw_Officer_Screen_In_World(current_state);
            RUSS::Mox_Sync_Update();
        }
    }

    static void Assign_Leader_To_Star(game::s_game_state& state, game::id_player player, game::id_leader key, s_star_data* star, int8_t eta) {
        if (player.id >= MAX_PLAYERS || key.id >= state.leaders.size()) return;
        const auto player_index = player.id;
        auto* leader = &state.leaders.at(key.id);

        // Check if there's already an officer assigned to this star for the player
        const auto current_leader = star->officer_id[player_index];
        if (current_leader.id < MAX_LEADERS) {
            s_leader_data* prev_leader = &state.leaders.at(current_leader.id);
            prev_leader->eta = 0;
            prev_leader->status = 0;
            prev_leader->Clear_Location();
        }

        // If the leader was already at another location, clear that assignment
        const auto previous = state.stars.find(leader->star_location);
        if (previous != state.stars.end() && previous->second.officer_id[player_index] == leader->id) {
            previous->second.officer_id[player_index] = game::NO_LEADER;
        }

        // Set the leader's new assignment details
        leader->Set_Star_Location(star->id);
        leader->eta = eta;
        leader->status = 1;

        // Record the leader's index at the star system for the player
        star->officer_id[player_index] = key;
    }

    void __cdecl Assign_Leader_To_Star(game::s_game_state& state, s_player* player, game::id_leader key, s_star_data* star, int8_t eta) {
        Assign_Leader_To_Star(state, player->id, key, star, eta);
    }

    void __cdecl Assign_Leader_To_Ship(game::s_game_state& state, game::id_leader key, s_ship_data* ship, int8_t eta) {
        if (key.id >= state.leaders.size()) return;
        auto* leader = &state.leaders.at(key.id);
        const auto ship_idx = ship->id == game::NO_SHIP ? ship_slots::Row_Of(state, *ship) : -1;

        // If the ship already has an officer, clear that officer's assignment data.
        const auto current_officer = ship->officer_id;
        if (current_officer.id < MAX_LEADERS) {
            s_leader_data* old_officer = &state.leaders.at(current_officer.id);
            old_officer->status = 0;
            old_officer->Clear_Location();
            old_officer->eta = 0;
        }

        // If this leader was already assigned to another ship, clear that ship's officer index.
        if (auto* previous = game::Find_Leader_Ship(state, *leader); previous && previous->officer_id == key) {
            previous->officer_id = game::NO_LEADER;
        }

        // Apply new assignment
        game::Set_Leader_Ship(*leader, *ship, ship_idx);
        leader->eta = eta;
        leader->status = 1;
        ship->officer_id = key;
    }

    std::optional<s_assignment_plan> Plan_Assignment(game::s_game_state& world, game::id_player player,
        game::id_leader officer, t_assignment_target destination, int8_t eta) {
        if (player.id >= MAX_PLAYERS || player.id >= world.player_count || officer.id >= world.leaders.size() || eta < 0) {
            return std::nullopt;
        }
        const auto& leader = world.leaders[officer.id];
        if (leader.employer != player || leader.status < 0 || leader.status > 2) return std::nullopt;

        s_assignment_plan plan{.player = player, .officer = officer, .destination = destination,
            .eta = eta, .stardate = world.stardate, .incoming = leader};
        if (const auto* ship_id = std::get_if<game::id_ship>(&destination)) {
            const auto target = world.ships.find(*ship_id);
            if (leader.type != LEADER_TYPE_SHIP || target == world.ships.end() || *ship_id == game::NO_SHIP ||
                target->second.owner != factions::From_Player(player) || target->second.status < 0 ||
                target->second.status >= 3 || target->second.d.ship_type != SHIP_TYPE_COMBAT) return std::nullopt;
            if (const auto* source = game::Find_Leader_Ship(world, leader)) plan.source_ship = *source;
            plan.target_ship = target->second;
            plan.incumbent = target->second.officer_id;
            plan.routes = SHIPMOVE::Preview_Officer_Change(world, officer, &target->second, eta);
        } else {
            const auto target = world.stars.find(std::get<game::id_star>(destination));
            if (leader.type != LEADER_TYPE_COLONY || target == world.stars.end() || !target->second.has_colony.test(player)) {
                return std::nullopt;
            }
            plan.incumbent = target->second.officer_id[player.id];
            if (const auto source = world.stars.find(leader.star_location); source != world.stars.end()) {
                plan.source_governor = source->second.officer_id[player.id];
            }
        }
        if (plan.incumbent != game::NO_LEADER && plan.incumbent != officer) {
            if (plan.incumbent.id >= world.leaders.size()) return std::nullopt;
            const auto& incumbent = world.leaders[plan.incumbent.id];
            if (incumbent.employer != player || incumbent.type != leader.type) return std::nullopt;
            plan.outgoing = incumbent;
        }
        return plan;
    }

    bool Assignment_Is_Current(game::s_game_state& world, const s_assignment_plan& plan) {
        if (world.stardate != plan.stardate) return false;
        const auto fresh = Plan_Assignment(world, plan.player, plan.officer, plan.destination, plan.eta);
        return fresh && *fresh == plan;
    }

    bool Apply_Assignment(game::s_game_state& world, const s_assignment_plan& plan, s_assignment_approval approval) {
        if ((plan.outgoing && !approval.replace_incumbent) || (plan.routes.requires_approval() && !approval.accept_route_warnings) ||
            !Assignment_Is_Current(world, plan)) return false;

        if (const auto* ship_id = std::get_if<game::id_ship>(&plan.destination)) {
            auto& target = world.ships.at(*ship_id);
            const auto* source = game::Find_Leader_Ship(world, world.leaders[plan.officer.id]);
            Assign_Leader_To_Ship(world, plan.officer, &target, plan.eta);
            SHIPMOVE::Recalculate_Moving_Fleet(world, source);
            SHIPMOVE::Recalculate_Moving_Fleet(world, &target);
        } else {
            auto& target = world.stars.at(std::get<game::id_star>(plan.destination));
            Assign_Leader_To_Star(world, plan.player, plan.officer, &target, plan.eta);
        }
        return true;
    }

    std::optional<s_release_plan> Plan_Release(game::s_game_state& world, game::id_leader officer) {
        if (officer.id >= world.leaders.size()) return std::nullopt;
        const auto& leader = world.leaders[officer.id];
        if (leader.employer.id >= MAX_PLAYERS || leader.status < 0) return std::nullopt;
        s_release_plan plan{.officer = officer, .leader = leader, .governor_slot = game::NO_LEADER, .date = world.stardate};
        const auto* ship = leader.type == LEADER_TYPE_SHIP ? game::Find_Leader_Ship(world, leader)
            : game::Find_Legacy_Ship_At_Row(world, game::Leader_Assignment_Row(world, leader));
        if (ship) plan.fleet = *ship;
        if (leader.type == LEADER_TYPE_SHIP) plan.routes = SHIPMOVE::Preview_Officer_Change(world, officer, nullptr, 0);
        else if (const auto star = world.stars.find(leader.star_location); star != world.stars.end()) {
            plan.governor_slot = star->second.officer_id[leader.employer.id];
        }
        return plan;
    }

    bool Apply_Release(game::s_game_state& world, const s_release_plan& plan, bool dismiss, bool accept_route_warning) {
        if ((!dismiss && plan.leader.status == 4) || (plan.routes.requires_approval() && !accept_route_warning) ||
            Plan_Release(world, plan.officer) != plan) return false;
        auto& leader = world.leaders[plan.officer.id];
        if (leader.type == LEADER_TYPE_SHIP) {
            if (auto* ship = game::Find_Leader_Ship(world, leader); ship && ship->officer_id == plan.officer) ship->officer_id = game::NO_LEADER;
        } else if (const auto star = world.stars.find(leader.star_location); star != world.stars.end() &&
            star->second.officer_id[leader.employer.id] == plan.officer) {
            star->second.officer_id[leader.employer.id] = game::NO_LEADER;
        }
        if (dismiss) Deassign_Officer(world, plan.officer);
        else {
            leader.status = 2;
            leader.Clear_Location();
        }
        if (plan.fleet) {
            const auto ship = world.ships.find(plan.fleet->id);
            if (ship != world.ships.end()) SHIPMOVE::Recalculate_Moving_Fleet(world, &ship->second);
        }
        return true;
    }

    int16_t __cdecl Scan_Officer_Fields(
        int16_t* field_x_a,
        int16_t* field_x_b,
        int16_t current_x,
        int16_t scan_x,
        int8_t* out_current_officer_id,
        int16_t* out_scanned_officer_id,
        int16_t* out_skill_id) {
        int16_t match_type = -1;

        *out_current_officer_id = -1;
        *out_scanned_officer_id = -1;
        *out_skill_id = -1;

        for (int16_t officer_slot = 0; officer_slot < 4 && match_type == -1; ++officer_slot) {
            for (int16_t skill_slot = 0; skill_slot < 5 && match_type == -1; ++skill_slot) {
                if (OFFICER::officer_skill_help[officer_slot].skill_help_x[skill_slot] == scan_x) {
                    match_type = 0;
                    *out_scanned_officer_id = MOX::officer_id_list[officer_slot];
                } else if (scan_x + OFFICER::officer_skill_help[officer_slot].skill_help_x[skill_slot] == 0) {
                    match_type = 1;
                    *out_scanned_officer_id = MOX::officer_id_list[officer_slot];
                    *out_skill_id = OFFICER::officer_skill_help[officer_slot].skill_id[skill_slot];
                }
            }
        }

        for (int16_t officer_slot = 0; officer_slot < 4 && match_type == -1; ++officer_slot) {
            if (field_x_a[officer_slot] == scan_x || field_x_b[officer_slot] == scan_x) {
                match_type = 0;
                *out_scanned_officer_id = MOX::officer_id_list[officer_slot];
            } else if (scan_x + field_x_b[officer_slot] == 0) {
                match_type = 1;
                *out_scanned_officer_id = MOX::officer_id_list[officer_slot];
            }
        }

        if (match_type == -1) {
            for (int16_t officer_slot = 0; officer_slot < 4; ++officer_slot) {
                if (field_x_a[officer_slot] == current_x || field_x_b[officer_slot] == current_x) {
                    match_type = 4;
                    *out_current_officer_id = static_cast<int8_t>(MOX::officer_id_list[officer_slot]);
                }

                if (match_type == -1) {
                    for (int16_t skill_slot = 0; skill_slot < 5 && match_type == -1; ++skill_slot) {
                        if (OFFICER::officer_skill_help[officer_slot].skill_help_x[skill_slot] == current_x) {
                            match_type = 4;
                            *out_current_officer_id = static_cast<int8_t>(MOX::officer_id_list[officer_slot]);
                        }
                    }
                }
            }
        }

        return match_type;
    }

    uint32_t __cdecl Scan_Offscrn_Big_Icon_Fields(int16_t current_field_id, int16_t scanned_field_id, int16_t* out_current_icon_idx, int16_t* out_scanned_icon_idx) {
        int16_t start_idx = MOX::scroll_bar->first_visible_row * MOX::big_icon_display_columns;
        int16_t end_idx = start_idx + 0x14;

        if (end_idx > static_cast<int16_t>(MOX::n_fltscrn_big_icons)) {
            end_idx = static_cast<int16_t>(MOX::n_fltscrn_big_icons);
        }

        uint16_t result = 0xFFFF;
        bool stop = false;
        *out_current_icon_idx = -1;
        *out_scanned_icon_idx = -1;

        if (start_idx < 0 || end_idx < 0) {
            stop = true;
        }

        if (start_idx < end_idx) {
            for (int16_t i = start_idx; i < end_idx; ++i) {
                if (stop) break;

                auto& icon = MOX::fltscrn_big_icon[i];
                if (current_state.ships.contains(icon.ship_key.get())) {
                    if (icon.button_id == scanned_field_id) {
                        result = 0;
                        stop = true;
                        *out_scanned_icon_idx = i;
                    } else if ((int32_t)icon.button_id + (int32_t)scanned_field_id == 0) {
                        result = 1;
                        stop = true;
                        *out_scanned_icon_idx = i;
                    }
                }
            }
        }

        if (result == 0xFFFF) {
            if (start_idx < end_idx && !stop) {
                for (int16_t i = start_idx; i < end_idx; ++i) {
                    auto& icon = MOX::fltscrn_big_icon[i];
                    if (icon.button_id == current_field_id && current_state.ships.contains(icon.ship_key.get())) {
                        result = 4;
                        *out_current_icon_idx = i;
                        break;
                    }
                }
            }
        }

        return result;
    }

    void Check_Officer_Fields(game::s_game& owner, int16_t input, int16_t scanned, int16_t* officer_fields, int16_t* portrait_fields) {
        auto& world = owner.world;
        bool is_fleet_screen = Is_Fleet_Officer_Screen();
        int16_t field1, field2;
        int16_t scan_result = Scan_Officer_Fields(officer_fields, portrait_fields, scanned, input, &MOX::officer_scanned, &field2, &field1);

        if (scan_result == 0) {
            if (static_cast<int16_t>(MOX::officer_selected) == field2) {
                MOX::officer_selected = -1;
                return;
            }

            if (field2 >= 0) {
                MOX::officer_selected = static_cast<int8_t>(field2);
                int8_t mode = officer_button_mode;

                if (mode == 0 || (mode == -1 && world.leaders.at(field2).status == 4 /* Limbo */)) {
                    Do_Hire_Officer(owner, field2);
                    MOX::draw_officer_to_back = 1;
                    if (officer_button_mode != 0) {
                        MOX::officer_selected = -1;
                    }
                } else if (mode == 2 /* Dismiss */) {
                    const auto plan = Plan_Release(world, leader_slots::Decode(MOX::officer_selected));
                    char format_str[200];
                    char final_msg[200];
                    strlcpy(format_str, HAROLD::H_Message(HESTR_126_DISMISS_S), sizeof(format_str));
                    mouse::Set_Mouse_List(&MOX::mouse_list_arrow, 1);
                    snprintf(final_msg, sizeof(final_msg), format_str, Leader_Name(MOX::officer_selected, 1));

                    if (plan && Officer_Screen_User_Box(final_msg, 1) != 0 && MOX::local_player == plan->leader.employer &&
                        SHIPMOVE::Confirm_Officer_Routes(plan->routes) && MOX::local_player == plan->leader.employer &&
                        Apply_Release(world, *plan, true, true)) {
                        Build_Captain_Id_List();
                        Get_Officer_Pictures();
                        EVANHELP::Set_Officer_Screen_Help();
                        officer_button_mode = -1;
                        MOX::officer_selected = -1;
                    } else {
                        mouse::Set_Mouse_List(&DIP_SCRN::diplomacy_hand_mouse, 1);
                    }
                    MOX::draw_officer_to_back = 1;
                } else if (mode == 1 /* Relocate */) {
                    const auto status = world.leaders.at(field2).status;
                    if (status == 0 || status == 2) {
                        MOX::officer_selected = -1;
                        officer_button_mode = -1;
                        mouse::Set_Mouse_List(&MOX::mouse_list_arrow, 1);
                    } else {
                        Move_Officer_To_Limbo(field2);
                    }
                    MOX::draw_officer_to_back = 1;
                } else if (is_fleet_screen) {
                    if (Chosen_Ship_Icon() >= 0) {
                        const auto key = officer_ship_chosen;
                        if (Leader_Can_Be_Assigned(field2) != 0) {
                            Assign_Captain(leader_slots::Decode(MOX::officer_selected), key);
                            MOX::draw_officer_to_back = 1;
                            Deselect_Offpop_Icons();
                        } else {
                            char format_str[200];
                            char final_msg[200];
                            strlcpy(format_str, HAROLD::H_Message(HESTR_127_S_MUST_BE_HIRED_BEFORE), sizeof(format_str));
                            snprintf(final_msg, sizeof(final_msg), format_str, Leader_Name(MOX::officer_selected, 0));
                            Officer_Screen_User_Box(final_msg, 0);
                        }
                        MOX::officer_selected = -1;
                    }
                } else if (officer_star_chosen != game::NO_STAR && HAROLD::Player_Has_Colony(MOX::local_player, game::Star_Row(world, officer_star_chosen))) {
                    if (Leader_Can_Be_Assigned(MOX::officer_selected) != 0) {
                        const auto& leader = world.leaders.at(static_cast<uint8_t>(MOX::officer_selected));
                        if (leader.star_location != officer_star_chosen) {
                            Assign_Governor(leader_slots::Decode(MOX::officer_selected), officer_star_chosen);
                            MOX::draw_officer_to_back = 1;
                        }
                    } else {
                        char format_str[200];
                        char final_msg[200];
                        if (world.leaders.at(static_cast<uint8_t>(MOX::officer_selected)).status == 4) {
                            strlcpy(format_str, HAROLD::H_Message(HESTR_127_S_MUST_BE_HIRED_BEFORE), sizeof(format_str));
                            snprintf(final_msg, sizeof(final_msg), format_str, Leader_Name(MOX::officer_selected, 0));
                        } else {
                            strlcpy(format_str, HAROLD::H_Message(HESTR_128_YOU_CANNOT_ASSIGN_S_TO), sizeof(format_str));
                            snprintf(final_msg, sizeof(final_msg), format_str, Leader_Name(MOX::officer_selected, 0), world.stars.at(officer_star_chosen).name);
                        }
                        Officer_Screen_User_Box(final_msg, 0);
                    }
                    MOX::officer_selected = -1;
                }
            }
        } else if (scan_result == 1) {
            if (field1 != -1) {
                int32_t bonus = Officer_Skill_Bonus(MOX::Legacy_Local_Player_Slot(), field2, field1);
                Print_Officer_Skill_Help(field1, static_cast<int16_t>(bonus), field2);
            } else {
                Find_Selected_Leader(field2);
            }
        }
    }

    void __cdecl Dismiss_Officer(int16_t officer_idx) {
        const auto plan = Plan_Release(current_state, leader_slots::Decode(officer_idx));
        if (!plan || !Apply_Release(current_state, *plan, true, true)) return;
        Build_Captain_Id_List();
        Get_Officer_Pictures();
        EVANHELP::Set_Officer_Screen_Help();

        OFFICER::officer_button_mode = -1;
    }

    bool __cdecl Leader_Can_Be_Assigned(int16_t leader_idx) {
        int8_t status = current_state.leaders.at(leader_idx).status;

        if (status == 0 || status == 1 || status == 2) {
            return true;
        }

        return false;
    }

    void __cdecl Hire_Officer(game::id_player player_key, int16_t leader_idx) {
        if (const auto plan = Plan_Hire(current_state, player_key, leader_slots::Decode(leader_idx), false)) {
            Apply_Hire(current_state, *plan, true, MOX::Tech_Grant_Context());
        }
    }

    int8_t Get_Ship_Leader_ETA(game::s_game_state& state, const s_player& player, game::id_leader key, const s_ship_data& ship) {
        if (key.id >= state.leaders.size()) return 5;
        const auto* previous = &state == &current_state && prev_leaders ? &prev_leaders[key.id] : nullptr;
        auto& world = state;
        const auto* source = previous ? [&] { const auto entry = world.ships.find(previous->ship_location.get()); return entry == world.ships.end() ? nullptr : &entry->second; }()
            : game::Find_Leader_Ship(state, state.leaders.at(key.id));
        const bool at_same_place = source && source->x == ship.x && source->y == ship.y;
        if (!previous) {
            return at_same_place ? 0 : 5;
        }

        const auto status = previous->status;
        if (status != 0 && status != 4) {
            if (at_same_place) {
                return static_cast<int8_t>(previous->eta);
            }
            return 5;
        }

        const auto home = state.planets.find(player.home_planet_id);
        if (home == state.planets.end()) return 5;
        const auto home_star_id = game::Star_Row(state, home->second.star_id);
        if (home_star_id < 0) return 5;
        if (ship.position.Get() == game::s_ship_location{game::e_ship_location::at_star, home->second.star_id}) {
            return 0;
        }

        if (HAROLD::XY_To_Star_Id(ship.x, ship.y) == home_star_id) {
            return 0;
        }

        return 5;
    }

    static int8_t Get_Star_Leader_ETA(const game::s_game_state& state, const s_player& player, game::id_leader key, game::id_star target) {
        const auto home = state.planets.find(player.home_planet_id);
        const auto home_star = home == state.planets.end() ? game::NO_STAR : home->second.star_id;
        if (target == game::NO_STAR || key.id >= state.leaders.size()) return 5;
        if (&state != &current_state || OFFICER::prev_leaders == nullptr) {
            if (target == home_star && state.leaders.at(key.id).status == 0) {
                return 0;
            }
        } else {
            auto& prev = OFFICER::prev_leaders[key.id];
            if (prev.status == 0 || prev.status == 4) {
                if (target == home_star) {
                    return 0;
                }
            } else if (prev.star_location.get() == target) {
                return (int8_t)prev.eta;
            }
        }

        return 5;
    }

    int8_t __cdecl Get_Star_Leader_ETA(const game::s_game_state& state, game::id_player player_key, game::id_leader leader, int16_t target_star_index) {
        return Get_Star_Leader_ETA(state, state.players.at(player_key.id), leader, game::Star_Key_At_Slot(state, target_star_index));
    }

    void Assign_Captain(game::id_leader officer, game::id_ship key) {
        if (officer.id >= current_state.leaders.size()) return;
        const auto leader_idx = leader_slots::Encode(officer); // Dialogue catalog slot.
        char format_buf[200];
        char display_buf[200];
        int8_t eta;

        {
            const auto target_ship_entry = current_state.ships.find(key);
            auto* target_ship = target_ship_entry == current_state.ships.end() ? nullptr : &target_ship_entry->second;
            if (!target_ship || target_ship->status >= 3 || target_ship->d.ship_type != SHIP_TYPE_COMBAT) return;
            if (factions::Legacy_Code(target_ship->owner) != MOX::Legacy_Local_Player_Slot()) {
                strlcpy(format_buf, HAROLD::H_Message(HESTR_117_YOU_MAY_NOT_ASSIGN_S_T), sizeof(format_buf));
                snprintf(display_buf, sizeof(display_buf), format_buf, Leader_Name(leader_idx, 0));
                Officer_Screen_User_Box(display_buf, 3);
                return;
            }

            auto& world = current_state;
            const auto player = MOX::local_player;
            eta = Get_Ship_Leader_ETA(world, world.players.at(player.id), officer, *target_ship);
            const auto plan = Plan_Assignment(world, player, officer, key, eta);
            if (!plan) return;
            const auto* target_name = plan->target_ship->d.name;

            if (eta == 0) {
                strlcpy(format_buf, HAROLD::H_Message(HESTR_119_ASSIGN_S_TO_S), sizeof(format_buf));
                snprintf(display_buf, sizeof(display_buf), format_buf, Leader_Name(leader_idx, 0), target_name);
            } else {
                strlcpy(format_buf, HAROLD::H_Message(HESTR_118_IT_WILL_TAKE_D_TURNS_F), sizeof(format_buf));
                if (MOX::settings.language == 4) {
                    snprintf(display_buf, sizeof(display_buf), format_buf, Leader_Name(leader_idx, 0), (int)eta, target_name);
                } else {
                    snprintf(display_buf, sizeof(display_buf), format_buf, (int)eta, Leader_Name(leader_idx, 0), target_name);
                }
            }

            if (Officer_Screen_User_Box(display_buf, 1)) {
                if (MOX::local_player != player || !Assignment_Is_Current(world, *plan)) return;
                const auto existing_leader = leader_slots::Encode(plan->incumbent);
                bool proceed = true;

                if (existing_leader != -1) {
                    auto* leader = &current_state.leaders.at(existing_leader);
                    int16_t msg_id = (leader->eta < 1) ? HESTR_11B_S_CURRENTLY_ON_S_WILL_ : HESTR_11A_S_IN_ROUTE_TO_S_WILL_B;

                    strlcpy(format_buf, HAROLD::H_Message(msg_id), sizeof(format_buf));
                    snprintf(display_buf, sizeof(display_buf), format_buf, Leader_Name(existing_leader, 1), target_name);
                    proceed = Officer_Screen_User_Box(display_buf, 1) != 0;
                }

                if (proceed && MOX::local_player == player && Assignment_Is_Current(world, *plan) &&
                    SHIPMOVE::Confirm_Officer_Routes(plan->routes) && MOX::local_player == player) {
                    Apply_Assignment(world, *plan, {.replace_incumbent = true, .accept_route_warnings = true});
                }
            }
        }
    }

    void Assign_Governor(game::id_leader officer, game::id_star key) {
        auto& world = current_state;
        const auto player = MOX::local_player;
        if (player.id >= MAX_PLAYERS || officer.id >= world.leaders.size() || !world.stars.contains(key)) return;
        const auto leader_idx = leader_slots::Encode(officer); // Dialogue catalog slot.
        char format_buf[200];
        char display_buf[200];
        const auto eta = Get_Star_Leader_ETA(world, world.players.at(player.id), officer, key);
        const auto plan = Plan_Assignment(world, player, officer, key, eta);
        if (!plan) return;
        {
            char target_name[sizeof(s_star_data::name)];
            strlcpy(target_name, world.stars.at(key).name, sizeof(target_name));

            if (eta == 0) {
                strlcpy(format_buf, HAROLD::H_Message(HESTR_119_ASSIGN_S_TO_S), sizeof(format_buf));
                snprintf(display_buf, sizeof(display_buf), format_buf, Leader_Name(leader_idx, 0), target_name);
            } else {
                strlcpy(format_buf, HAROLD::H_Message(HESTR_118_IT_WILL_TAKE_D_TURNS_F), sizeof(format_buf));
                if (MOX::settings.language == 4) {
                    snprintf(display_buf, sizeof(display_buf), format_buf, Leader_Name(leader_idx, 0), (int)eta, target_name);
                } else {
                    snprintf(display_buf, sizeof(display_buf), format_buf, (int)eta, Leader_Name(leader_idx, 0), target_name);
                }
            }

            if (Officer_Screen_User_Box(display_buf, 1)) {
                if (MOX::local_player != player || !Assignment_Is_Current(world, *plan)) return;
                const auto existing_leader = leader_slots::Encode(plan->incumbent);
                bool proceed = true;

                if (leader_idx != existing_leader && existing_leader != -1) {
                    auto* leader = &current_state.leaders.at(existing_leader);
                    int16_t msg_id = (leader->eta < 1) ? HESTR_11B_S_CURRENTLY_ON_S_WILL_ : HESTR_11A_S_IN_ROUTE_TO_S_WILL_B;

                    strlcpy(format_buf, HAROLD::H_Message(msg_id), sizeof(format_buf));
                    snprintf(display_buf, sizeof(display_buf), format_buf, Leader_Name(existing_leader, 1), target_name);
                    proceed = Officer_Screen_User_Box(display_buf, 1) != 0;
                }

                if (proceed && MOX::local_player == player) {
                    Apply_Assignment(world, *plan, {.replace_incumbent = true});
                }
            }
        }
    }

    int16_t __cdecl Officer_Screen_User_Box(const char* message, int16_t type) {
        int16_t result = -1;

        if (type == 1) {
            result = GENDRAW::Confirmation_Box(message);
        } else if (type == 3) {
            GENDRAW::Warning_Box(message);
        } else if (type == 5) {
            int8_t duration = MOX::global_var;
            if (duration < 0) {
                duration = 0x7E;
            }

            MOX::global_var = duration;
            TEXTBOX::Timed_Text_Box(nullptr, message, static_cast<int16_t>(duration));
            MOX::global_var = 0;
        } else {
            GENDRAW::Message_Box(message);
        }

        video::Set_Page_Off();
        MOX::draw_officer_to_back = 1;
        Draw_Officer_Screen_In_World(current_state);
        RUSS::Mox_Sync_Update();

        return result;
    }

    /**
     * Updates the status and estimated time of arrival (ETA) for all officers.
     * Decrements ETA for traveling officers and increments it for those in a pending/cooldown state.
     */
    void __cdecl Decrement_Officer_ETA() {
        Decrement_Officer_ETA(current_state);
    }

    void Decrement_Officer_ETA(game::s_game_state& state) {
        for (int16_t leader_idx = 0; leader_idx < MAX_LEADERS; ++leader_idx) {
            auto& leader = state.leaders.at(leader_idx);

            if (leader.status == 4) {
                // Officer is likely in a cooldown or "killed" state
                leader.eta++;
                if (leader.eta >= 30 /* 0x1e */) {
                    Deassign_Officer(state, leader_slots::Decode(leader_idx));
                }
            } else if (leader.status == 1) {
                // Officer is traveling or active
                if (leader.eta > 0) {
                    leader.eta--;
                    if (leader.eta == 0 && leader.type == LEADER_TYPE_COLONY) {
                        // Recalculate colony effects once the leader arrives
                        const auto row = game::Leader_Assignment_Row(state, leader);
                        COLCALC::Star_Colony_Calculation(state, game::Star_Key_At_Row(state, row), leader.employer);
                    }
                }
            }
        }
    }

    void __cdecl Deselect_Offpop_Icons() {
        MOX::officer_selected = -1;
        Clear_Chosen_Ship();
    }

    void __cdecl Print_Officer_Skill_Help(int16_t skill_id, int16_t bonus, int16_t leader_idx) {
        char leader_name_buf[80];
        char skill_desc_buf[256];
        char skill_name_buf[80];

        char* leader_raw_name = Leader_Name(leader_idx, 1);
        snprintf(leader_name_buf, sizeof(leader_name_buf), MOX::s_fmt_s, leader_raw_name);

        if (MOX::settings.language != 4 && current_state.leaders.at(leader_idx).title[0] != '\0') {
            strlcat(leader_name_buf, ",", sizeof(leader_name_buf));
        }

        int16_t skill_value;
        if (skill_id == 28) {
            skill_value = 10;
        } else if (skill_id == 29) {
            skill_value = 15;
        } else {
            skill_value = bonus;
        }

        snprintf(skill_desc_buf, sizeof(skill_desc_buf), officer_skill_description_string[skill_id / 2], leader_name_buf, (int)skill_value);

        strlcpy(skill_name_buf, officer_skill_name_string[skill_id / 2], sizeof(skill_name_buf));
        MISC::Replace_Char(skill_name_buf, '_', ' ');

        if (MOX::current_screen == SCREEN_OFFICERS) {
            Text_Box_With_Refresh(skill_name_buf, skill_desc_buf);
        } else {
            TEXTBOX::Text_Box(skill_name_buf, skill_desc_buf);
        }
    }

    void __cdecl Move_Officer_To_Limbo(int16_t leader_idx) {
        auto& leader = current_state.leaders.at(leader_idx);

        if (leader.status == 4 /* CAPTURED/PRISONER */) {
            const char* message_template = HAROLD::H_Message(HESTR_12B_YOU_MAY_NOT_PLACE_S_IN);
            char template_buffer[200];
            strlcpy(template_buffer, message_template, sizeof(template_buffer));

            char* leader_name = Leader_Name(leader_idx, 0);
            char final_message[200];

            snprintf(final_message, sizeof(final_message), template_buffer, leader_name);

            Officer_Screen_User_Box(final_message, 3);
            return;
        }

        const auto plan = Plan_Release(current_state, leader_slots::Decode(leader_idx));
        if (!plan || !SHIPMOVE::Confirm_Officer_Routes(plan->routes) || MOX::local_player != plan->leader.employer ||
            !Apply_Release(current_state, *plan, false, true)) return;
        mouse::Set_Mouse_List(&MOX::mouse_list_arrow, 1);
        officer_button_mode = -1;
        MOX::officer_selected = -1;
    }

    void Change_Screen_Type(game::s_game& owner, int8_t* out_flag) {
        const auto& world = owner.world;
        leader_page = 0;
        MOX::small_ship_stack_ptr = -1;
        MOX::system_icon_scanned = -1;
        MOX::scanned_big_ship = -1;
        MOX::scanned_small_ship = -1;
        MOX::system_star_id = game::NO_STAR;

        SYS::Clear_System_Display_Loaded_Flag();

        if (MOX::officer_scrn_type == LEADER_TYPE_COLONY) {
            if (OFFICER::officer_star_displayed == game::NO_STAR) {
                if (static_cast<uint8_t>(MOX::previous_screen) == SCREEN_COLONY) {
                    MOX::officer_selected = -1;
                    OFFICER::officer_star_displayed = MOX::screen_handoff_star;
                } else {
                    OFFICER::officer_star_displayed = game::Star_Key_At_Row(world, MAINSCR::Get_Star_Id_For_Officers_Screen(world));
                    MOX::officer_selected = -1;
                }
            }

            const auto star_idx = game::Star_Row(world, officer_star_displayed);
            if (star_idx >= 0) SYS::Init_System_Display(star_idx);
            MOX::draw_officer_to_back = 1;
            OFFICER::officer_star_chosen = OFFICER::officer_star_displayed;
            OFFICER::Reload_Officer_Screen_Pictures();

            *out_flag = 1;
            MOX::draw_officer_to_back = 1;
            return;
        }

        FLT1::Set_Small_Ship_Stack_Pointer(0);

        if (MOX::small_ship_stack_ptr != -1) {
            int16_t stack_id = MOX::ship_stack_start[MOX::small_ship_stack_ptr];
            if (HACCESS::Ship_Stack_Owner(stack_id) != factions::From_Player(MOX::local_player)) {
                MOX::small_ship_stack_ptr = -1;
            }
        }

        FLT2::Build_Fltscrn_Big_Icon_Fields(
            MOX::small_ship_stack_ptr,
            MOX::scroll_bar->first_visible_row);
        OFFICER::Reload_Officer_Screen_Pictures();

        MOX::draw_officer_to_back = 1;
        OFFICER::offscrn_skip_draw_ships = 1;
        OFFICER::Draw_Officer_Screen(owner);
        RUSS::Mox_Sync_Update(owner);
        KEN::Load_Player_Ship_Palette(factions::From_Player(MOX::local_player));

        *out_flag = 1;
        MOX::old_small_ship_stack_ptr = -1;
        MOX::draw_officer_to_back = 1;
        MOX::officer_selected = -1;
    }

    void __cdecl Wrapper_For_Offscrn_Help_Fields() {
        int16_t officer_slot = 0;
        int16_t y = 0x32;

        while (officer_slot < 4) {
            const int16_t officer_id = MOX::officer_id_list[officer_slot];

            if (officer_id < 0) {
                for (int16_t skill_index = 0; skill_index < 5; ++skill_index) {
                    OFFICER::officer_skill_help[officer_slot].skill_help_x[skill_index] = -1000;
                    OFFICER::officer_skill_help[officer_slot].skill_id[skill_index] = 0;
                }
            } else {
                OFFICER::Add_Skill_Description_Help_Fields(
                    0x5e,
                    y,
                    (uint32_t)MOX::Legacy_Local_Player_Slot(),
                    officer_id,
                    (int16_t*)&OFFICER::officer_skill_help[officer_slot]);
            }

            y = static_cast<int16_t>(y + 0x6d);
            ++officer_slot;
        }
    }

    void __cdecl Wrapper_For_Offscrn_System_Popup(int16_t system_id) {
        if (system_id < 0) return;
        if (SYS::Ok_To_View_System(system_id, MOX::local_player)) {
            SYS::Init_System_Display(system_id);
        }

        SYS::Draw_System_Display_Popup(
            system_id,
            0,
            s__00551100,
            306 /* 0x132 */,
            17 /* 0x11 */,
            0,
            0,
            3,
            3);
    }

    bool Leaders_In_Hiring_Pool(const game::s_game_state& world) {
        bool is_fleet_screen = Is_Fleet_Officer_Screen();
        bool found = false;

        for (const auto& leader : world.leaders) {
            bool type_match;
            if (is_fleet_screen) {
                type_match = (leader.type == LEADER_TYPE_SHIP);
            } else {
                type_match = (leader.type == LEADER_TYPE_COLONY);
            }

            if (type_match && leader.status == 4 &&
                leader.employer == MOX::local_player) {
                found = true;
                break;
            }
        }

        return found;
    }

    void __cdecl Wrapper_For_Offscrn_Data(int16_t officer_list_index, int16_t officer_id) {
        // Calculations use 16-bit intermediate as per IMUL CX, ADD CX sequence
        int16_t scaled = officer_list_index * 0x6D;

        Print_Officer_Data(
            officer_list_index,
            officer_id,
            0x5C,
            (int32_t)(scaled + 0x26),
            8,
            (int32_t)(scaled + 0x22),
            0x53,
            0x60,
            0xCC,
            3);
    }

    void Get_Officer_Costs(const game::s_game_state& world, int16_t officer_idx, int32_t* out_cost, int16_t* out_maintenance) {
        const auto player = MOX::local_player;
        const auto leader = leader_slots::Decode(officer_idx);

        *out_cost = Officer_Cost(world, player, leader);

        *out_maintenance = Officer_Maintenance(world, player, leader);

        if (Officer_Has_General_Skill(world, leader, 0x1c) ||
            Officer_Has_General_Skill(world, leader, 0x1d)) {
            *out_maintenance = 0;
        }
    }

    static int16_t Advanced_Government_Type(const s_player& player);

    static void Give_Leader_Specials_To_Player_Impl(game::s_game_state& state,
        int16_t leader_idx, game::id_player player, int16_t* granted_tech_apps, int16_t* granted_tech_app_count, const game::s_tech_grant_context& context) {
        if (player.id >= MAX_PLAYERS) return;
        auto& recipient = state.players[player.id];
        const auto& leader = state.leaders.at(leader_idx);
        if (leader_idx == progression.special_leaders.advanced_government_leader_id) {
            int16_t gov_type = Advanced_Government_Type(recipient);
            int16_t tech_app = COLCALC::Get_Govt_Type_Tech_App(gov_type);

            if (COLCALC::Player_May_Get_Tech_App(&recipient, tech_app,
                    state.rules.strategic_combat_flag != 0, state.rules.xenons_exist != 0)) {
                COLCALC::Player_Gets_Tech_App(state, &recipient, tech_app, context);
                if (granted_tech_apps != nullptr && granted_tech_app_count != nullptr) {
                    granted_tech_apps[*granted_tech_app_count] = tech_app;
                    ++(*granted_tech_app_count);
                }
            }
        } else {
            for (int i = 0; i < 3; ++i) {
                uint8_t tech_app = leader.tech_application[i];
                if (tech_app != 0) {
                    if (COLCALC::Player_May_Get_Tech_App(&recipient, tech_app,
                            state.rules.strategic_combat_flag != 0, state.rules.xenons_exist != 0)) {
                        COLCALC::Player_Gets_Tech_App(state, &recipient, tech_app, context);
                        if (granted_tech_apps != nullptr && granted_tech_app_count != nullptr) {
                            granted_tech_apps[*granted_tech_app_count] = tech_app;
                            ++(*granted_tech_app_count);
                        }
                    }
                }
            }
        }

        if (leader.type == LEADER_TYPE_SHIP &&
            (leader.special_skills & (MOX::skill_data[18].skill_mask | MOX::skill_data[19].skill_mask))) {
            recipient.has_galactic_lore = 1;
        }
    }

    void __cdecl Give_Leader_Specials_To_Player(int16_t leader_idx, game::id_player player_key) {
        Give_Leader_Specials_To_Player_Impl(current_state, leader_idx, player_key, nullptr, nullptr, MOX::Tech_Grant_Context());
    }

    void __cdecl Set_Officer_To_Player(game::id_leader officer, game::id_player player_key, uint8_t is_instant) {
        Set_Officer_To_Player(current_state, officer, player_key, is_instant, MOX::Tech_Grant_Context());
    }

    void Set_Officer_To_Player(game::s_game_state& state, game::id_leader officer, game::id_player player_key, uint8_t is_instant, const game::s_tech_grant_context& context) {
        if (player_key.id >= MAX_PLAYERS || officer.id >= state.leaders.size()) return;
        auto& target = state.leaders.at(officer.id);
        int16_t count = 0;
        auto replacement = game::NO_LEADER;
        int16_t max_eta = 0;

        for (int16_t i = 0; i < MAX_LEADERS; ++i) {
            if (i != officer.id) {
                auto& leader = state.leaders.at(i);
                if (leader.employer == player_key) {
                    if (leader.status != -2 && leader.status != -1) {
                        if (target.type == leader.type) {
                            if (leader.status == 4 && (int16_t)leader.eta > max_eta) {
                                replacement = leader.id;
                                max_eta = (int16_t)leader.eta;
                            }
                            count++;
                        }
                    }
                }
            }
        }

        if (count >= Leader_Type_Limit()) {
            if (replacement == game::NO_LEADER) {
                return;
            }
            Deassign_Officer(state, replacement);
        }

        target.eta = 0;
        target.employer = player_key;
        target.status = (is_instant == 0) ? 4 : 0;

        if (is_instant != 0) {
            Give_Leader_Specials_To_Player_Impl(state, leader_slots::Encode(officer), player_key, nullptr, nullptr, context);
        }

        if (target.type == LEADER_TYPE_COLONY) {
            COLCALC::Do_Player_Colony_Calculations(state, player_key, state.rules.game_difficulty);
        }
    }

    void __cdecl Print_Galmap_Scanned_Ship(int16_t icon_idx) {
        int16_t ship_stack_head_node_idx = MOX::ship_icon[icon_idx].node_idx;
        int16_t ship_idx = MOX::ship_node[ship_stack_head_node_idx].ship_idx;
        int16_t owner = static_cast<int16_t>(factions::Legacy_Code(ship_slots::At(game::current_state, ship_idx).owner));

        fonts::Set_Outline_Color(0, 0);

        int16_t print_x, print_y, print_width;
        if (MOX::current_screen == SCREEN_OFFICERS) {
            print_x = 0x16C;
            print_y = 0x19C;
            print_width = 0xCB;
        } else {
            print_x = 0x43;
            print_y = 0xF8;
            print_width = 0xC7;
        }

        char race_name[256];
        race_name[0] = '\0';

        if (ship_stack_head_node_idx >= SHIP_NODE_UI_TAG_BASE) {
            int16_t decoded_node_idx = ship_stack_head_node_idx - SHIP_NODE_UI_TAG_BASE +
                RACE_ONLY_SHIP_NODE_FIRST_INDEX;
            HACCESS::Race_Name(HACCESS::Ship_Stack_Owner(decoded_node_idx), race_name, sizeof(race_name));
        } else if (owner > 8) {
            HACCESS::Race_Name(HACCESS::Ship_Stack_Owner(ship_stack_head_node_idx), race_name, sizeof(race_name));
        }

        if (race_name[0] != '\0') {
            strings::String_To_Upper(race_name);

            s_colors local_colors = *MISC::Font_Colors2(4, 'L', 'O');

            fonts::Set_Font_Style_Outline(4, &local_colors);
            fonts::Print_Centered(print_x + 102, print_y + 5, race_name);
        } else {
            int16_t n_unknown, n_colony_ships, n_outposts, n_transports;
            int16_t hull_counts[6];

            SYS::N_Ships_By_Type_In_Stack(current_state, MOX::ship_node, ship_stack_head_node_idx,
                &n_unknown, &n_colony_ships, &n_outposts, &n_transports, hull_counts);

            uint8_t player_palette_color = 0x49; // 'I'
            if (owner < MAX_PLAYERS) {
                uint8_t player_color = game::current_state.players[owner].color;
                player_palette_color = MOX::main_palette_player_colors[player_color];
            }

            s_colors mox_colors;
            MISC::Get_Mox_Font_Colors(1, player_palette_color, player_palette_color + 5, &mox_colors);

            s_colors special_colors;
            for (int i = 1; i < 8; ++i) {
                mox_colors.colors[i] += 2;
                special_colors.colors[i] = mox_colors.colors[i] + 2;
            }

            fonts::Set_Font_Special_Colors(&special_colors);
            fonts::Set_Font_Style_Outline(1, &mox_colors);
            fonts::Set_Font_Spacing(1);

            HACCESS::Race_Name(factions::From_Legacy(owner), race_name, sizeof(race_name));

            char construction_buffer[512];
            char temp_sprintf_buf[256];

            snprintf(construction_buffer, sizeof(construction_buffer), HAROLD::H_Message(HESTR_131_S_FLEET), race_name);
            strings::String_To_Upper(construction_buffer);

            if (n_outposts > 0) {
                int16_t msg_id = (n_outposts == 1) ? HESTR_102_D_OUTPOST : HESTR_103_D_OUTPOSTS;
                snprintf(temp_sprintf_buf, sizeof(temp_sprintf_buf), HAROLD::H_Message(msg_id), (int)n_outposts);
                strlcat(construction_buffer, temp_sprintf_buf, sizeof(construction_buffer));
            }

            if (n_transports > 0) {
                int16_t msg_id = (n_transports == 1) ? HESTR_104_D_TRANSPORT : HESTR_105_D_TRANSPORTS;
                snprintf(temp_sprintf_buf, sizeof(temp_sprintf_buf), HAROLD::H_Message(msg_id), (int)n_transports);
                strlcat(construction_buffer, temp_sprintf_buf, sizeof(construction_buffer));
            }

            if (n_colony_ships > 0) {
                int16_t msg_id = (n_colony_ships == 1) ? HESTR_106_D_COLONY_SHIP : HESTR_107_D_COLONY_SHIPS;
                snprintf(temp_sprintf_buf, sizeof(temp_sprintf_buf), HAROLD::H_Message(msg_id), (int)n_colony_ships);
                strlcat(construction_buffer, temp_sprintf_buf, sizeof(construction_buffer));
            }

            for (int i = 0; i < 6; ++i) {
                if (hull_counts[i] > 0) {
                    const char* hull_name = (hull_counts[i] == 1) ? TECHDATA::hull_data[i].name : TECHDATA::hull_data[i].size_name;
                    snprintf(temp_sprintf_buf, sizeof(temp_sprintf_buf), "%d %s, ", (int)hull_counts[i], hull_name);
                    strlcat(construction_buffer, temp_sprintf_buf, sizeof(construction_buffer));
                }
            }

            size_t len = strlen(construction_buffer);
            if (len > 2) {
                construction_buffer[len - 2] = '\0';
            }

            int16_t text_height = FMTPARA::Get_Formatted_Paragraph_Max_Height(print_width, construction_buffer);
            if (text_height > 21) {
                fonts::Set_Font_Special_Colors(&special_colors);
                fonts::Set_Font_Style_Outline(0, &mox_colors);
            }

            ERIC::Print_Paragraph_Centered(print_x, print_y, print_width, 22, construction_buffer);
        }
    }

    void __cdecl Load_Fleet_Galaxy_Stars() {
        for (int i = 0; i < 11; ++i) {
            MOX::fleet_galaxy_star_seg[i] = (s_animation_header*)farload::Far_Reload_Next(
                PTR_s_OFFICER_LBX,
                0x82 + i,
                MOX::screen_seg);
        }
    }

    /**
     * Loads 27 skill icons from the OFFICER.LBX starting at entry 0x58 (88).
     * These icons are stored in the global officer_skill_icon_seg array.
     */
    void __cdecl Load_Officer_Skill_Icons(void* buffer) {
        for (int i = 0; i < 27; ++i) {
            MOX::officer_skill_icon_seg[i] = (s_animation_header*)(farload::Far_Reload_Next(
                (const char*)PTR_s_OFFICER_LBX,
                0x58 + i,
                buffer));
        }
    }

    void __cdecl Reload_Officer_Screen_Pictures() {
        bitmap::Get_Bitmap_Size(100, 100);

        auto& player = game::current_state.players.at(MOX::local_player.id);

        RUSS::Mox_Update();
        MAINSCR::Allocate_First_Screen_Seg(5);
        FLT1::Allocate_Fltscrn_Next_Screen_Seg();

        MOX::officer_pictures_screen_seg = allocate::Allocate_Next_Block(MOX::screen_seg, 85000);

        ldrpict = static_cast<s_officer_picture_slot*>(allocate::Allocate_Next_Block_Aligned(
            MOX::screen_seg, sizeof(*ldrpict) * 8, alignof(s_officer_picture_slot)));
        memset(ldrpict, 0, sizeof(*ldrpict) * 8);

        prev_leaders = static_cast<s_prev_leader_data*>(allocate::Allocate_Next_Block(MOX::screen_seg,
            MAX_LEADERS * sizeof(s_prev_leader_data)));

        for (int16_t i = 0; i < MAX_LEADERS; ++i) {
            const auto& leader = current_state.leaders.at(i);
            prev_leaders[i].status = leader.status;
            const auto* ship = leader.type == LEADER_TYPE_SHIP ? game::Find_Leader_Ship(current_state, leader) : nullptr;
            prev_leaders[i].ship_location = ship ? ship->id : game::NO_SHIP;
            prev_leaders[i].eta = static_cast<short>(leader.eta);
            prev_leaders[i].star_location = leader.star_location;

            if (leader.type == LEADER_TYPE_COLONY) {
                if (prev_leaders[i].status == 0 || prev_leaders[i].status == 4) {
                    prev_leaders[i].star_location = current_state.planets.at(player.home_planet_id).star_id;
                }
            }
        }

        Build_Captain_Id_List();
        RUSS::Mox_Update();

        const char* lbx = PTR_s_OFFICER_LBX;
        MOX::officer_main_seg = reinterpret_cast<s_animation_header*>(farload::Far_Reload_Next(lbx, 0, MOX::screen_seg));
        MOX::officer_fleet_box_seg = reinterpret_cast<s_animation_header*>(farload::Far_Reload_Next(lbx, 1, MOX::screen_seg));
        MOX::officer_colony_box_seg = reinterpret_cast<s_animation_header*>(farload::Far_Reload_Next(lbx, 2, MOX::screen_seg));
        MOX::officer_colony_ldrs_button_seg = reinterpret_cast<s_animation_header*>(farload::Far_Reload_Next(lbx, 3, MOX::screen_seg));
        MOX::officer_ship_ldrs_button_seg = reinterpret_cast<s_animation_header*>(farload::Far_Reload_Next(lbx, 4, MOX::screen_seg));
        MOX::officer_up_button_seg = reinterpret_cast<s_animation_header*>(farload::Far_Reload_Next(lbx, 5, MOX::screen_seg));

        RUSS::Mox_Update();

        MOX::officer_dn_button_seg = reinterpret_cast<s_animation_header*>(farload::Far_Reload_Next(lbx, 6, MOX::screen_seg));
        MOX::officer_prev_button_seg = reinterpret_cast<s_animation_header*>(farload::Far_Reload_Next(lbx, 7, MOX::screen_seg));
        MOX::officer_next_button_seg = reinterpret_cast<s_animation_header*>(farload::Far_Reload_Next(lbx, 8, MOX::screen_seg));
        MOX::officer_hire_button_seg = reinterpret_cast<s_animation_header*>(farload::Far_Reload_Next(lbx, 9, MOX::screen_seg));
        MOX::officer_pool_button_seg = reinterpret_cast<s_animation_header*>(farload::Far_Reload_Next(lbx, 10, MOX::screen_seg));
        MOX::officer_dismiss_button_seg = reinterpret_cast<s_animation_header*>(farload::Far_Reload_Next(lbx, 11, MOX::screen_seg));
        MOX::officer_return_button_seg = reinterpret_cast<s_animation_header*>(farload::Far_Reload_Next(lbx, 12, MOX::screen_seg));
        MOX::officer_cancel_hire_button_seg = reinterpret_cast<s_animation_header*>(farload::Far_Reload_Next(lbx, 13, MOX::screen_seg));

        RUSS::Mox_Update();

        MOX::selected_box_seg = (s_animation_header*)farload::Far_Reload_Next(lbx, 14, MOX::screen_seg);
        MOX::scanned_box_seg = (s_animation_header*)farload::Far_Reload_Next(lbx, 15, MOX::screen_seg);
        MOX::fleet_scroll_anim_seg = (s_animation_header*)farload::Far_Reload_Next(lbx, 16, MOX::screen_seg);
        MOX::officer_hire_replace_seg = reinterpret_cast<s_animation_header*>(farload::Far_Reload_Next(lbx, 17, MOX::screen_seg));
        MOX::dull_officer_hire_button_seg = reinterpret_cast<s_animation_header*>(farload::Far_Reload_Next(lbx, 18, MOX::screen_seg));
        MOX::dull_officer_pool_button_seg = reinterpret_cast<s_animation_header*>(farload::Far_Reload_Next(lbx, 19, MOX::screen_seg));
        MOX::dull_officer_dismiss_button_seg = reinterpret_cast<s_animation_header*>(farload::Far_Reload_Next(lbx, 20, MOX::screen_seg));

        RUSS::Mox_Update();

        MOX::officer_normal_window_seg = (s_animation_header*)farload::Far_Reload_Next(lbx, 0x8D, MOX::screen_seg);
        MOX::officer_bright_window_seg = (s_animation_header*)farload::Far_Reload_Next(lbx, 0x8E, MOX::screen_seg);

        RUSS::Mox_Update();

        MOX::temp_officers_pict = (s_animation_header**)allocate::Allocate_Next_Block(MOX::screen_seg, 0x30);

        Get_Officer_Pictures();
        Load_Officer_Skill_Name_Descriptions();
        Load_Officer_Skill_Icons(MOX::screen_seg);
        Reload_Offscrn_Small_Ship_Icons();
        Load_Fleet_Galaxy_Stars();
    }

    static game::id_leader Select_Leader_For_Hire(game::s_game_state& state, game::id_player player);
    static int16_t Chance_To_Hire_Hero(const game::s_game_state& state, game::id_player player);
    static int8_t Leader_Available_For_Hire(const game::s_game_state& state, int16_t leader_idx);

    static void Generate_Random_Officer(game::s_game_state& state, game::id_player player_key) {
        auto& player = state.players[legacy_world::Encode_Player_Slot(player_key)];
        const auto leader = Select_Leader_For_Hire(state, player_key);

        player.officer_for_hire = leader;

        if (leader != game::NO_LEADER) {
            if (rejected_offer_keeps_timer == 0 ||
                player.objectives != PLAYER_OBJECTIVE_HUMAN) {
                player.stardate_last_offered_hero = static_cast<uint16_t>(state.stardate);
            }

            state.leaders.at(leader.id).employer = player_key;
        }
    }

    void __cdecl Generate_Random_Officer(game::id_player player_key) {
        Generate_Random_Officer(current_state, player_key);
    }

    void __cdecl Random_Officer_Check(game::id_player player_key) {
        Random_Officer_Check(current_state, player_key);
    }

    void Random_Officer_Check(game::s_game_state& state, game::id_player player_key) {
        const int16_t chance = Chance_To_Hire_Hero(state, player_key);
        if (Player_Can_Hire_More_Officers(state, player_key) && chance > 0 &&
            (static_cast<int16_t>(game_random::Random(state, 100)) - 1) < chance) {
            Generate_Random_Officer(state, player_key);
        }
    }

    /**
     * Checks if the officer's status is valid/active.
     *
     * @param officer_index The index into the leaders array.
     * @return True if the officer status is 0, 1, 3, or 4; false otherwise.
     */
    /**
     * @brief Asserts or validates that leaders who are marooned at special systems 
     * (Orion or Antares-type systems) are correctly associated with their location.
     */
    void Assert_Marooned_Leaders(const game::s_game_state& world) {
        for (int16_t star_idx = 0; star_idx < std::ssize(world.star_order); ++star_idx) {
            const auto star_id = world.star_order[star_idx];
            int8_t special = world.stars.at(star_id).system_special;

            // Checks for Orion (8) or specific player-range systems (80 to 80 + NUM_PLAYERS)
            if (special == SYSTEM_SPECIAL_MAROONED_HERO || (special >= 80 && (special - 80) < world.player_count)) {
                bool found = false;
                // Iterate through all possible leaders (67 slots)
                for (int leader_idx = 0; leader_idx < MAX_LEADERS; ++leader_idx) {
                    if (found) {
                        break;
                    }

                    // Check if leader status is 5 (marooned) and location matches current star
                    const auto& leader = world.leaders.at(leader_idx);
                    if (leader.status == 5 && game::Leader_Assignment_Row(world, leader) == star_idx) {
                        found = true;
                    }
                }
            }
        }
    }

    /**
     * Counts the number of fleet officers owned by a specific player whose status is OK.
     * @param player_index The index of the player to check for.
     * @return The count of matching fleet officers.
     */
    /**
     * Counts the number of star officers owned by a specific player that have a valid status.
     * @param player_index The index of the player to check for.
     * @return The count of valid star officers owned by the player.
     */
    /**
     * Iterates through all officers and grants a level/XP increment if they are hired.
     */
    int8_t Officer_Made_Level_Report(game::s_game& owner, game::id_player player_key, int8_t process_popups) {
        auto& world = owner.world;
        int player_idx = legacy_world::Encode_Player_Slot(player_key);
        int8_t found = 0;

        for (int16_t i = 0; i < MAX_LEADERS; ++i) {
            // Check if a report was found in previous iteration
            if (found != 0) {
                return 1;
            }

            auto* leader = &world.leaders.at(i);
            bool is_active = false;

            // Logic to determine if the officer/leader is active or in a pool
            if (((leader->status == 1) && (game::Leader_Assignment_Row(world, *leader) != -1)) || (leader->status == 0)) {
                is_active = true;
            }

                if (is_active && leader->employer == player_key && player_key != game::NO_PLAYER && leader->display_level_popup != 0) {
                if (process_popups != 0) {
                    int16_t loc = game::Leader_Assignment_Row(world, *leader);

                    // If leader is an Officer (type 0) and assigned to a ship
                    if (leader->type == LEADER_TYPE_SHIP && loc > -1) {
                        const auto& position = ship_slots::At(world, loc).position;
                        loc = position.kind == game::e_ship_location::in_flight ? -1 : game::Ship_Target_Row(world, position, -1);
                    }

                    MAINPUPS::Officer_Gains_Level_Popup(owner, loc, i);
                    leader->display_level_popup = 0;
                }
                found = 1;
            }
        }

        return found;
    }

    void __cdecl Check_For_Officer_Level() {
        Check_For_Officer_Level(current_state);
    }

    void Check_For_Officer_Level(game::s_game_state& state) {
        const auto [numerator, denominator] = instructor_xp_ratio;
        int16_t instructor_bonuses[MAX_PLAYERS] = {};
        const bool instructor_trains_leaders = numerator > 0 && denominator > 0;
        if (instructor_trains_leaders) {
            // Take the bonuses before any Instructor can level up this turn.
            ERICNET::Best_Instructor_Bonus(state, instructor_bonuses);
        }

        for (int16_t i = 0; i < MAX_LEADERS; ++i) {
            const auto& leader = state.leaders.at(i);
            const auto owner = leader.employer;

            // A status of 0 or 1 indicates the leader is in active service (hired or standby)
            if ((leader.status == 1 || leader.status == 0) && owner.id < MAX_PLAYERS) {
                const int32_t bonus_xp = instructor_trains_leaders
                    ? static_cast<int32_t>(instructor_bonuses[owner.id]) * numerator / denominator : 0;
                const auto turn_xp = static_cast<int16_t>(std::min<int32_t>(1 + bonus_xp, xp_cap));
                Give_Officer_XP(state, owner, leader_slots::Decode(i), turn_xp);
            }
        }
    }

    game::id_leader __cdecl Select_Leader_For_Hire(game::id_player player_key) {
        return Select_Leader_For_Hire(current_state, player_key);
    }

    static game::id_leader Select_Leader_For_Hire(game::s_game_state& state, game::id_player player_key) {
        int player_idx = legacy_world::Encode_Player_Slot(player_key);
        auto selected_leader = game::NO_LEADER;
        int16_t attempts = 0;
        bool found = false;
        const int16_t leader_type_limit = Leader_Type_Limit();

        int16_t n_fleet_officers = N_Fleet_Officers_Owned_By_Player(state, player_key);
        int16_t n_star_officers = N_Star_Officers_Owned_By_Player(state, player_key);
        int32_t delta_stardate = state.stardate - 35000;

        // Initial candidate pool limit calculation
        int16_t limit = (int16_t)state.player_count +
            progression.availability.base_amount +
            (int16_t)(delta_stardate / progression.availability.increment_step);

        const auto* player = &state.players[player_idx];

        // Trait modifiers: Charismatic adds to the pool, Repulsive halves it.
        if (player->traits[TRAIT_CHARISMATIC] != 0) {
            limit += progression.availability.charismatic_bonus;
        } else if (player->traits[TRAIT_REPULSIVE] != 0) {
            limit /= 2;
        }

        // Limit is capped at 67 (typically the total number of hireable leaders)
        if (limit > MAX_LEADERS) {
            limit = MAX_LEADERS;
        }

        do {
            int32_t roll = game_random::Random(state, (int32_t)limit);
            int16_t leader_idx = (int16_t)roll - 1;

            bool type_match = false;
            char leader_type = state.leaders.at(leader_idx).type;

            // Check if leader type (Fleet=0 or Star=1) fits current player slots (max 4 of each)
            if ((leader_type == LEADER_TYPE_SHIP &&
                    n_fleet_officers < leader_type_limit) ||
                (leader_type == LEADER_TYPE_COLONY &&
                    n_star_officers < leader_type_limit)) {
                type_match = true;
            }

            if (type_match) {
                if (Leader_Available_For_Hire(state, leader_idx)) {
                    found = true;
                    selected_leader = state.leaders.at(leader_idx).id;
                }
            }

            attempts++;
            if (attempts > 100) {
                found = true;
            }
        } while (!found);

        return selected_leader;
    }

    /**
     * Calculates the indices of the player, leader, and ship pointers,
     * determines the ETA for assigning the leader to the ship,
     * and performs the assignment.
     */
    void __cdecl Ai_Assign_Leader_To_Ship(game::s_game_state& state, s_player* player, game::id_leader leader, s_ship_data* ship) {
        const auto eta = Get_Ship_Leader_ETA(state, *player, leader, *ship);
        Assign_Leader_To_Ship(state, leader, ship, eta);
    }

    int16_t __cdecl Chance_To_Hire_Hero(game::id_player player_key) {
        return Chance_To_Hire_Hero(current_state, player_key);
    }

    static int16_t Chance_To_Hire_Hero(const game::s_game_state& state, game::id_player player_key) {
        int player_idx = legacy_world::Encode_Player_Slot(player_key);
        int16_t n_fleet_officers = N_Fleet_Officers_Owned_By_Player(state, player_key);
        int16_t n_star_officers = N_Star_Officers_Owned_By_Player(state, player_key);
        const int32_t delta_stardate = state.stardate - 35000;

        if (delta_stardate < progression.hire_chance.initial_delay) {
            return 0;
        }

        int16_t chance;
        const auto& player = state.players[player_idx];
        uint16_t last_offered = player.stardate_last_offered_hero;
        if (last_offered == 0) {
            chance = (int16_t)delta_stardate + 1;
        } else {
            chance = (int16_t)state.stardate - (int16_t)last_offered + 1;
        }

        if (player.traits[TRAIT_CHARISMATIC]) {
            chance += progression.hire_chance.charismatic_bonus;
        }
        if (player.traits[TRAIT_REPULSIVE]) {
            chance -= progression.hire_chance.repulsive_penalty;
        }

        for (int16_t leader_idx = 0; leader_idx < MAX_LEADERS; ++leader_idx) {
            const auto& leader = state.leaders.at(leader_idx);

            if (leader.employer == player_key && player_key != game::NO_PLAYER) {
                int8_t status = leader.status;
                if (status == 0 || status == 1) {
                    const auto key = leader_slots::Decode(leader_idx);
                    const int16_t level_plus_1 = Owned_Officer_Level(state, key) + 1;
                    if (Officer_Has_General_Skill(state, key, 10 /* Famous */)) {
                        chance += level_plus_1;
                    } else if (Officer_Has_General_Skill(state, key, 11 /* Reputation */)) {
                        chance += (level_plus_1 * 15) / 10;
                    }
                }
            }
        }

        int32_t n_officers = (int32_t)n_star_officers + (int32_t)n_fleet_officers + 1;
        if (n_officers < 1) {
            n_officers = 1;
        }

        return (int16_t)((int32_t)chance / n_officers);
    }

    void __cdecl Kill_Officer(game::id_leader key) {
        Kill_Officer(current_state, key);
    }

    void Kill_Officer(game::s_game_state& state, game::id_leader key) {
        if (key.id >= state.leaders.size()) return;
        auto* leader = &state.leaders.at(key.id);

        if (leader->type == LEADER_TYPE_COLONY) {
            const auto star = state.stars.find(leader->star_location);
            const auto owner = leader->employer;
            if (star != state.stars.end() && owner.id < MAX_PLAYERS && star->second.officer_id[owner.id] == key) {
                star->second.officer_id[owner.id] = game::NO_LEADER;
            }
        } else if (auto* ship = game::Find_Leader_Ship(state, *leader); ship && ship->officer_id == key) {
            ship->officer_id = game::NO_LEADER;
        }

        leader->status = -2;
        leader->eta = 0;
        leader->Clear_Location();

        if (leader->type == LEADER_TYPE_COLONY) {
            COLCALC::Do_Player_Colony_Calculations(state, leader->employer);
        }
    }

    s_animation_header* __cdecl Load_Officer_Picture(
        int32_t unused,
        int16_t leader_idx,
        s_animation_header* dest,
        uint8_t use_far_reload,
        int16_t pic_type) {
        int16_t pic_offset = 0;

        if (pic_type == 0) {
            pic_offset = 0x15;
        } else if (pic_type == 1) {
            pic_offset = 0xD2;
        } else if (pic_type == 2) {
            pic_offset = 0x115;
        }

        int32_t frame_index = pic_offset + current_state.leaders.at(leader_idx).pict_num;

        if (use_far_reload == 0) {
            return (s_animation_header*)farload::Far_Reload_Next(PTR_s_OFFICER_LBX, frame_index, dest);
        } else {
            return (s_animation_header*)farload::Far_Reload(PTR_s_OFFICER_LBX, frame_index, dest);
        }
    }

    void __cdecl Initialize_Scroll_Bar(s_scroll_bar* sb) {
        sb->visible_rows = 3;
        sb->track_len_px = 0x79;

        int16_t height = SCROLL::Get_Vertical_Scroll_Bar_Height(sb);

        sb->thumb_height_px = height;
        sb->last_thumb_center_y = -1;
        sb->type = 2;
        sb->row_step = 1;

        // Division logic (CDQ; SUB EAX, EDX; SAR EAX, 1) implements signed height / 2
        sb->thumb_center_y = sb->track_len_px - (height / 2);
    }

    void __cdecl Move_Officer_To_Pool(game::id_leader key) {
        Move_Officer_To_Pool(current_state, key);
    }

    void Move_Officer_To_Pool(game::s_game_state& state, game::id_leader key) {
        if (key.id >= state.leaders.size()) return;
        auto& leader = state.leaders.at(key.id);
        auto* ship = leader.type == LEADER_TYPE_SHIP ? game::Find_Leader_Ship(state, leader) : nullptr;

        if (leader.status != 5) {
            if (ship && ship->officer_id == key) ship->officer_id = game::NO_LEADER;
            if (leader.type == LEADER_TYPE_COLONY) {
                const auto star = state.stars.find(leader.star_location);
                const auto owner = leader.employer;
                if (star != state.stars.end() && owner.id < MAX_PLAYERS && star->second.officer_id[owner.id] == key) {
                    star->second.officer_id[owner.id] = game::NO_LEADER;
                }
            }
        }

        leader.status = 0;
        leader.eta = 0;
        leader.Clear_Location();

        if (leader.type == LEADER_TYPE_COLONY) {
            COLCALC::Do_Player_Colony_Calculations(state, leader.employer);
        } else {
            SHIPMOVE::Recalculate_Moving_Fleet(state, ship);
        }
    }

    void __cdecl Get_Officer_Pictures() {
        int16_t picture_slot_index = 0;

        if (MOX::n_fltscrn_officers > 0) {
            do {
                const int16_t officer_id = MOX::officer_id_list[picture_slot_index];

                if (officer_id > -1) {
                    s_animation_header* picture = OFFICER::Load_Officer_Picture(
                        (int32_t)MOX::Legacy_Local_Player_Slot(),
                        officer_id,
                        reinterpret_cast<s_animation_header*>(MOX::officer_pictures_screen_seg),
                        static_cast<uint8_t>(picture_slot_index == 0),
                        0);

                    OFFICER::ldrpict[picture_slot_index].pic = picture;
                    OFFICER::ldrpict[picture_slot_index].officer_id = MOX::officer_id_list[picture_slot_index];

                    picture = OFFICER::Load_Darkened_Officer_Picture(
                        MOX::local_player,
                        officer_id,
                        MOX::officer_pictures_screen_seg,
                        0);

                    OFFICER::ldrpict[picture_slot_index + 4].pic = picture;
                    OFFICER::ldrpict[picture_slot_index + 4].officer_id = MOX::officer_id_list[picture_slot_index];
                }

                ++picture_slot_index;
            } while (picture_slot_index < MOX::n_fltscrn_officers);
        }
    }

    void __cdecl Reload_Offscrn_Small_Ship_Icons() {
        allocate::Get_Remaining_Block_Space(MOX::screen_seg);

        int16_t resource_idx = 0x73;

        for (int i = 0; i < 8; ++i) {
            int32_t current_idx = resource_idx;
            resource_idx++;

            MOX::fltscrn_small_ship_icon_seg[i] = (s_animation_header*)farload::Far_Reload_Next(
                PTR_s_OFFICER_LBX, current_idx, MOX::screen_seg);

            MOX::fltscrn_flashing_ship_pict_seg[i] = (s_animation_header*)farload::Far_Reload_Next(
                PTR_s_OFFICER_LBX, current_idx, MOX::screen_seg);
        }

        for (int j = 0; j < 7; ++j) {
            int32_t current_idx = resource_idx;
            resource_idx++;

            MOX::fltscrn_monster_ship_icon[j] = (s_animation_header*)farload::Far_Reload_Next(
                PTR_s_OFFICER_LBX, current_idx, MOX::screen_seg);

            MOX::fltscrn_flashing_monster_ship_icon[j] = (s_animation_header*)farload::Far_Reload_Next(
                PTR_s_OFFICER_LBX, current_idx, MOX::screen_seg);
        }

        allocate::Get_Remaining_Block_Space(MOX::screen_seg);
    }

    void __cdecl Load_Officer_Skill_Name_Descriptions() {
        char lbx_name[20];

        Get_Skill_Description_LBX_Name(lbx_name, sizeof(lbx_name));

        for (int16_t i = 0; i < 27; ++i) {
            officer_skill_name_string[i] = (char*)farload::Far_Reload_Next_Data(
                lbx_name, 0, MOX::screen_seg, i, 1, 0x26);
            string_overrides::Apply_String(lbx_name, i + 1, officer_skill_name_string[i], 0x26);
        }

        RUSS::Mox_Update();

        for (int16_t i = 0; i < 27; ++i) {
            officer_skill_description_string[i] = (char*)farload::Far_Reload_Next_Data(
                lbx_name, 1, MOX::screen_seg, i, 1, 0xFF);
            string_overrides::Apply_String(lbx_name, 27 + i + 1, officer_skill_description_string[i], 0xFF);
        }
    }

    void Add_Officer_Screen_Fields(const game::s_game_state& world,
        int16_t* hire_btn,
        int16_t* cancel_hire_btn,
        int16_t* ship_ldrs_btn,
        int16_t* colony_ldrs_btn,
        int16_t* return_btn,
        int16_t* help_field_1,
        int16_t* help_field_2,
        int16_t* up_btn,
        int16_t* dn_btn,
        int16_t* next_btn,
        int16_t* prev_btn,
        int16_t* big_icon_fields) {
        bool is_fleet_officer_screen = Is_Fleet_Officer_Screen();
        bool leaders_in_pool = Leaders_In_Hiring_Pool(world);
        bool has_officers = MOX::n_fltscrn_officers > 0;

        if (officer_button_mode != 0 && has_officers) {
            officer_dismiss_btn = fields::Add_Hidden_Field(
                0x1cf,
                0x1b9,
                animate::Get_Width(MOX::officer_dismiss_button_seg) + 0x1cf,
                animate::Get_Height(MOX::officer_dismiss_button_seg) + 0x1b9,
                "D",
                0x29);
        } else {
            officer_dismiss_btn = -1000;
        }

        if (officer_button_mode != 0 && has_officers) {
            officer_pool_btn = fields::Add_Hidden_Field(
                0x184,
                0x1b9,
                animate::Get_Width(MOX::officer_pool_button_seg) + 0x184,
                animate::Get_Height(MOX::officer_pool_button_seg) + 0x1b9,
                "P",
                0x29);
        } else {
            officer_pool_btn = -1000;
        }

        if (leaders_in_pool && officer_button_mode != 0) {
            *hire_btn = fields::Add_Button_Field(
                0x139,
                0x1b9,
                s__00551100,
                MOX::officer_hire_button_seg,
                "H",
                0x28);
        } else {
            *hire_btn = -1000;
        }

        if (officer_button_mode == 0 && leaders_in_pool) {
            *cancel_hire_btn = fields::Add_Button_Field(
                0x1cc,
                0x1b7,
                s__00551100,
                MOX::officer_cancel_hire_button_seg,
                "X",
                0x28);
        } else {
            *cancel_hire_btn = -1000;
        }

        *ship_ldrs_btn = fields::Add_Hidden_Field(
            0x9c,
            0xb,
            animate::Get_Width((s_animation_header*)MOX::officer_ship_ldrs_button_seg) + 0x9c,
            animate::Get_Height((s_animation_header*)MOX::officer_ship_ldrs_button_seg) + 0xb,
            "S",
            0x29);

        *colony_ldrs_btn = fields::Add_Hidden_Field(
            0x9,
            0xb,
            animate::Get_Width((s_animation_header*)MOX::officer_colony_ldrs_button_seg) + 0x9,
            animate::Get_Height((s_animation_header*)MOX::officer_colony_ldrs_button_seg) + 0xb,
            "C",
            0x29);

        *return_btn = fields::Add_Button_Field(
            0x21a,
            0x1b9,
            s__00551100,
            MOX::officer_return_button_seg,
            "\x1B",
            0x28);

        Wrapper_For_Offscrn_Help_Fields();

        int16_t y = 0x22;
        for (int16_t i = 0; i < 4; i++) {
            if (i < MOX::n_fltscrn_officers) {
                help_field_1[i] = fields::Add_Hidden_Field(
                    0x5c,
                    y,
                    0x128,
                    y + 0x6c,
                    s__00551100,
                    0x29);
                help_field_2[i] = fields::Add_Hidden_Field(
                    0x8,
                    y,
                    0x5b,
                    y + 0x60,
                    s__00551100,
                    0x29);
            } else {
                help_field_1[i] = -1000;
                help_field_2[i] = -1000;
            }
            y += 0x6d;
        }

        *up_btn = -1000;
        *dn_btn = -1000;
        *big_icon_fields = -1000;

        if (is_fleet_officer_screen) {
            *up_btn = fields::Add_Button_Field(
                0x265,
                0x16,
                s__00551100,
                MOX::officer_up_button_seg,
                "-",
                0x28);
            *dn_btn = fields::Add_Button_Field(
                0x265,
                0xaa,
                s__00551100,
                MOX::officer_dn_button_seg,
                "+",
                0x28);
            FLT2::Fleet_Screen_Big_Icon_Fields(big_icon_fields, 0x264, 0x2d, 0xa, 0x79);
            MOX::scroll_bar->total_rows = (short)MOX::n_fltscrn_rows;
        } else {
            Add_Display_Popup_Fields(game::Star_Row(current_state, officer_star_displayed));
        }

        MOX::scroll_bar->up_btn = *up_btn;
        MOX::scroll_bar->dn_btn = *dn_btn;

        *next_btn = fields::Add_Button_Field(
            0x238,
            0xcd,
            s__00551100,
            MOX::officer_next_button_seg,
            ".",
            0x28);

        *prev_btn = fields::Add_Button_Field(
            0x147,
            0xcd,
            s__00551100,
            MOX::officer_prev_button_seg,
            ",",
            0x28);

        MAINSCR::debug_field = fields::Add_Hidden_Field(
            0x0,
            0x1d6,
            0xa,
            0x1df,
            s__00551100,
            0x29);

        FLT2::Add_Fltscrn_Small_Icon_Fields();

        int16_t galaxy_map_name_field;
        MOVEBOX::Add_Galaxy_Map_Fields_2(
            0x132,
            0xeb,
            0x13e,
            0xa9,
            0,
            0,
            0,
            0,
            1,
            &galaxy_map_name_field,
            MOX::galaxy_map_star_field,
            &MOX::galaxy_map_grid_field);

        fields::Add_Hidden_Field(
            0x0,
            0x0,
            0x27f,
            0x1df,
            s__00551100,
            0x0);
    }

    void __cdecl Give_Officer_XP(game::id_player player_key, game::id_leader key, int16_t xp_amount) {
        Give_Officer_XP(current_state, player_key, key, xp_amount);
    }

    void Give_Officer_XP(game::s_game_state& state, game::id_player player_key, game::id_leader key, int16_t xp_amount) {
        if (key.id >= state.leaders.size()) return;
        auto& leader = state.leaders.at(key.id);
        const auto level = [&] {
            return leader.employer == game::NO_PLAYER
                ? Get_Officer_Base_Level(leader.xp, 0)
                : Owned_Officer_Level(state, key);
        };
        const auto current_level = level();

        const int32_t total_xp = static_cast<int32_t>(leader.xp) + xp_amount;
        leader.xp = static_cast<int16_t>(std::clamp<int32_t>(
            total_xp, std::numeric_limits<int16_t>::min(), xp_cap));

        if (level() != current_level) {
            if (leader.type == LEADER_TYPE_COLONY) {
                const auto row = game::Leader_Assignment_Row(state, leader);
                if (row != -1) {
                    COLCALC::Star_Colony_Calculation(state, game::Star_Key_At_Row(state, row), player_key);
                }
            }
            leader.display_level_popup = 1;
        }
    }

    bool __cdecl Officer_Is_Female(int16_t officer_idx) {
        if (officer_idx == 10 ||
            officer_idx == 22 ||
            officer_idx == 34 ||
            officer_idx == 37 ||
            officer_idx == 39 ||
            officer_idx == 60) {
            return true;
        }

        return false;
    }

    void __cdecl Add_Display_Popup_Fields(int16_t system_id) {
        int16_t popup_close_field;
        int16_t popup_name_field;

        SYS::Add_System_Display_Popup_Fields(system_id, 0x132, 0x11, 0, 0, 0, 0, &popup_close_field, nullptr, &popup_name_field);
    }

    void __cdecl Print_ETA_On_Officer_Picture(int16_t leader_idx, int16_t x, int16_t y, int16_t w) {
        char buffer[20];

        int8_t eta = current_state.leaders.at(leader_idx).eta;

        fonts::Set_Font_Style_Outline_Heavy(2, &red_colors);
        fonts::Set_Outline_Color(0, 0);

        int16_t font_height = fonts::Get_Font_Height();
        int16_t text_y = y - (font_height / 2) + 45;

        const char* format = HAROLD::H_Message(303); /* 0x12F */
        snprintf(buffer, sizeof(buffer), format, static_cast<int>(eta));

        int16_t text_w = fonts::Get_String_Width(buffer);
        int16_t text_x = x + (w / 2 - text_w / 2);
        int16_t text_end_x = text_x + text_w;

        fonts::Print(text_x, text_y, buffer);

        line::Line(text_x, text_y - 4, text_end_x, text_y - 4, 129);
        line::Line(text_x, text_y - 3, text_end_x, text_y - 3, 75);
        line::Line(text_x, text_y + font_height, text_end_x, text_y + font_height, 75);
        line::Line(text_x, text_y + font_height + 1, text_end_x, text_y + font_height + 1, 129);
    }

    char* __cdecl Leader_Name(int16_t leader_idx, char include_title, void* star_ptr) {
        (void)star_ptr;
        char title_prefix[200];
        int16_t level;

        if (current_state.leaders.at(leader_idx).employer == game::NO_PLAYER) {
            level = Get_Officer_Level(leader_idx);
        } else {
            level = Owned_Officer_Level(leader_idx);
        }

        MOX::temp_string[0] = '\0';

        if (current_state.leaders.at(leader_idx).type == LEADER_TYPE_SHIP) {
            strlcpy(MOX::temp_string, MOX::officer_level_names[level], sizeof(MOX::temp_string));
        } else {
            strlcpy(MOX::temp_string, MOX::star_officer_level_names[level], sizeof(MOX::temp_string));
        }

        strlcat(MOX::temp_string, " ", sizeof(MOX::temp_string));
        strlcat(MOX::temp_string, current_state.leaders.at(leader_idx).name, sizeof(MOX::temp_string));

        if (include_title == '\0') {
            return MOX::temp_string;
        }

        const auto& leader = current_state.leaders.at(leader_idx);
        if (leader.title[0] == '\0') {
            return MOX::temp_string;
        }

        if (MOX::settings.language == 4) {
            Get_Italian_The(leader_idx, title_prefix, sizeof(title_prefix));
        } else {
            if (MOX::settings.language == 2 && MISC::Is_Vowel(leader.title[0])) {
                MISC::Get_LBX_Message(0x186, title_prefix);
            } else {
                if (!Officer_Is_Female(leader_idx)) {
                    MISC::Get_LBX_Message(0x110, title_prefix);
                } else {
                    MISC::Get_LBX_Message(0x182, title_prefix);
                }
            }
        }

        strlcat(MOX::temp_string, title_prefix, sizeof(MOX::temp_string));
        strlcat(MOX::temp_string, leader.title, sizeof(MOX::temp_string));

        return MOX::temp_string;
    }

    void __cdecl Officer_Name(char* dst, uint32_t dst_size, game::id_player player_key, int16_t officer_idx) {
        int player_id = legacy_world::Encode_Player_Slot(player_key);
        (void)player_id;

        if (dst == nullptr || dst_size == 0) {
            return;
        }

        strlcpy(dst, Leader_Name(officer_idx, 0), dst_size);
    }

    void __cdecl Find_Selected_Leader(int16_t leader_idx) {
        char msg_buf1[200];
        char msg_buf2[200];
        char msg_buf3[200];

        const auto& leader = current_state.leaders.at(leader_idx);
        const bool captain = leader.type == LEADER_TYPE_SHIP;
        const auto* ship = captain ? game::Find_Leader_Ship(current_state, leader) : nullptr;
        const auto location = captain ? -1 : game::Leader_Assignment_Row(current_state, leader);

        msg_buf2[0] = '\0';
        msg_buf3[0] = '\0';

        if (captain ? !ship : location == -1) {
            int16_t msg_idx;
            if (leader.status == 0) {
                msg_idx = HESTR_111_S_IS_IN_THE_OFFICER_PO;
            } else {
                msg_idx = HESTR_112_S_DOES_NOT_HAVE_A_LOCA;
            }
            strlcpy(msg_buf1, HAROLD::H_Message(msg_idx), sizeof(msg_buf1));
            snprintf(msg_buf2, sizeof(msg_buf2), msg_buf1, Leader_Name(leader_idx, 0));
        }

        if (msg_buf2[0] == '\0') {
            if (ship) {
                const auto key = ship->id;
                const auto target = current_state.stars.find(ship->position.star_id);
                if (ship->status == 4 && ship->position.target == game::e_ship_target::star && target != current_state.stars.end()) {
                    strlcpy(msg_buf1, HAROLD::H_Message(HESTR_113_S_IS_LOCATED_ON_S_WHIC), sizeof(msg_buf1));
                    snprintf(msg_buf2, sizeof(msg_buf2), msg_buf1, Leader_Name(leader_idx, 0), ship, &target->second);
                } else {
                    int16_t stack_id = HACCESS::Ship_Stack_From_Ship_Key(key);
                    if (stack_id == -1) {
                        strlcpy(msg_buf1, HAROLD::H_Message(HESTR_114_S_CANNOT_BE_LOCATED), sizeof(msg_buf1));
                        snprintf(msg_buf2, sizeof(msg_buf2), msg_buf1, Leader_Name(leader_idx, 0));
                    } else {
                        bool diff = MOX::small_ship_stack_ptr != stack_id;
                        MOX::small_ship_stack_ptr = stack_id;
                        FLT1::Restore_Current_Fleet_Summary();
                        fleet_icon_ship_id_to_move = key;
                        if (const auto* focused = [&] { const auto entry = current_state.ships.find(key); return entry == current_state.ships.end() ? nullptr : &entry->second; }(); diff && focused) {
                            snprintf(msg_buf3, sizeof(msg_buf3), HAROLD::H_Message(HESTR_115_TRANSFERING_DISPLAY_TO), focused);
                        }
                    }
                }
            } else {
                officer_star_chosen = game::Star_Key_At_Row(current_state, location);
                bool diff = officer_star_displayed != officer_star_chosen;
                officer_star_displayed = officer_star_chosen;
                if (diff) {
                    snprintf(msg_buf3, sizeof(msg_buf3), HAROLD::H_Message(HESTR_116_TRANSFERING_DISPLAY_TO), &game::current_state.stars.at(officer_star_chosen));
                }
            }
        }

        if (msg_buf2[0] != '\0') {
            Officer_Screen_User_Box(msg_buf2, 3);
        } else if (msg_buf3[0] != '\0') {
            MOX::global_var = 0;
            if (game::current_state.rules.game_difficulty != GAME_DIFFICULTY_TUTOR) {
                MOX::global_var = 0xf;
            }
            Officer_Screen_User_Box(msg_buf3, 5);
        }
    }

    static game::id_ship Assign_Loknar_Ship_To_Player(game::s_game_state& state, game::id_player player, int16_t combat_star) {
        auto id = game::NO_SHIP;
        // Match the first Guardian in the same roster view used during combat.
        // Its record can already be retired when the reward is granted.
        if (const auto* order = game::Received_Combat_Order(state, combat_star)) {
            for (const auto key : order->keys) {
                if (const auto* ship = [&] { const auto entry = state.ships.find(key); return entry == state.ships.end() ? nullptr : &entry->second; }(); ship && factions::Legacy_Code(ship->owner) == NONPLAYER_SHIP_TYPE_GUARDIAN) {
                    id = key;
                    break;
                }
            }
        } else {
            for (int row = 0; row < static_cast<int16_t>(state.ship_slots.size()); ++row) {
                if (state.ship_slots[row] == ::game::NO_SHIP) continue;
                const auto& ship = ship_slots::At(std::as_const(state), row);
                if (ship.id != game::NO_SHIP && factions::Legacy_Code(ship.owner) == NONPLAYER_SHIP_TYPE_GUARDIAN) {
                    id = ship.id;
                    break;
                }
            }
        }

        const auto ship_idx = game::Ship_Slot(state, id);
        if (ship_idx >= 0) {
            const auto owner = factions::From_Player(player);
            auto& budget = state.creation_budget;
            const bool retired = ship_slots::At(state, ship_idx).status == 5;
            const bool transfer_credit = budget.enabled && retired && budget.nonplayer_ships != 0;
            if (budget.enabled && retired &&
                (transfer_credit ? player.id >= state.player_count || budget.peer.id >= state.player_count ||
                     entity_allocation::Ship_Count(state) >= MAX_SHIPS
                 : !entity_allocation::Can_Create_Ship(state, owner))) return game::NO_SHIP;
            const auto reward_key = ship_slots::Allocate_Key(state, std::nullopt);
            if (reward_key == game::NO_SHIP) return game::NO_SHIP;
            if (!orion2re::lua::game::Advance_Ship_Generation(state, ship_idx)) return game::NO_SHIP;
            s_ship_design design;
            INITSHIP::Load_Loknar_Ship_Design(state, &design);

            s_ship_data new_ship;
            new_ship = {};
            new_ship.id = reward_key;

            new_ship.d = design;

            new_ship.d.previous_owner = new_ship.owner = owner;
            game::Set_Ship_Orbit_At_Row(state, new_ship.position, 0, game::ANTARES_POSITION);
            const auto& first_star = state.stars.at(game::Star_Key_At_Row(state, 0));
            new_ship.x = first_star.x;
            new_ship.y = first_star.y;
            new_ship.status = 0;
            new_ship.officer_id = game::id_leader{0x41};

            if (transfer_credit) {
                --budget.nonplayer_ships;
                ++budget.ships[player.id];
            }
            try {
                ship_slots::Put(state, ship_idx, new_ship);
            } catch (...) {
                if (transfer_credit) {
                    ++budget.nonplayer_ships;
                    --budget.ships[player.id];
                }
                throw;
            }
            return reward_key;
        }

        return game::NO_SHIP;
    }

    int16_t __cdecl Get_Advanced_Government_Type(game::id_player player_key) {
        return Advanced_Government_Type(current_state.players.at(player_key.id));
    }

    static int16_t Advanced_Government_Type(const s_player& player) {
        switch (static_cast<int32_t>(player.traits[TRAIT_CURRENT_GOVERNMENT]) / 2) {
            case GOVERNMENT_FEUDAL / 2:
                return GOVERNMENT_CONFEDERATION;
            case GOVERNMENT_DICTATORSHIP / 2:
                return GOVERNMENT_IMPERIUM;
            case GOVERNMENT_DEMOCRACY / 2:
                return GOVERNMENT_FEDERATION;
            case GOVERNMENT_UNIFICATION / 2:
                return GOVERNMENT_GALACTIC_UNIFICATION;
            default:
                return GOVERNMENT_FEUDAL;
        }
    }

    static void Get_Random_Antaran_Tech(game::s_game_state& state, game::id_player player, int16_t count,
        int16_t* tech_list, int16_t* num_techs, const game::s_tech_grant_context& tech_grant);

    void Give_Player_Loknar_Special(game::id_player player_key, int16_t combat_star, int16_t* techs, int16_t* num_techs) {
        Give_Player_Loknar_Special(current_state, player_key, combat_star, techs, num_techs, MOX::Tech_Grant_Context());
    }

    void Give_Player_Loknar_Special(game::s_game_state& state, game::id_player player_key, int16_t combat_star,
        int16_t* techs, int16_t* num_techs, const game::s_tech_grant_context& tech_grant) {
        const bool live = &state == &current_state;
        auto& player = state.players.at(player_key.id);
        // Battle-result outputs can point into packed storage.
        int16_t granted_techs[7];
        int16_t granted_tech_count = 0;
        int16_t loknar_techs[3];
        int16_t num_loknar_techs = 0;
        bool dont_assign = false;
        const auto key = Assign_Loknar_Ship_To_Player(state, player_key, combat_star);
        const auto ship_entry = state.ships.find(key);
        auto* ship = ship_entry == state.ships.end() ? nullptr : &ship_entry->second;

        if (!ship) {
            dont_assign = true;
        }

        if (N_Fleet_Officers_Owned_By_Player(state, player_key) >=
            Leader_Type_Limit()) {
            dont_assign = true;
        }

        if (dont_assign) {
            auto& leader = state.leaders.at(0x41);
            leader.Clear_Location();
            leader.employer = game::NO_PLAYER;
            leader.status = 6;
            if (ship) {
                ship->officer_id = game::NO_LEADER;
            }
        } else {
            if (ship) {
                auto& leader = state.leaders.at(0x41);
                game::Set_Leader_Ship(leader, *ship, -1);
                leader.employer = player_key;
                leader.status = 1;
                if (loknar_gives_no_tech == 0) {
                    Give_Leader_Specials_To_Player_Impl(state,
                        0x41, player_key, loknar_techs, &num_loknar_techs, live ? MOX::Tech_Grant_Context() : tech_grant);
                }
            }
        }

        if (COLCALC::Player_May_Get_Tech_App(&player, orion_reward_technology.application,
                state.rules.strategic_combat_flag != 0, state.rules.xenons_exist != 0)) {
            COLCALC::Player_Gets_Tech_App(state, &player, orion_reward_technology.application,
                live ? MOX::Tech_Grant_Context() : tech_grant);
            granted_techs[granted_tech_count++] = orion_reward_technology.application;
        }

        Get_Random_Antaran_Tech(state, player_key, 3, granted_techs, &granted_tech_count, tech_grant);

        for (int16_t i = 0; i < num_loknar_techs; ++i) {
            granted_techs[granted_tech_count++] = loknar_techs[i];
        }

        memcpy(techs, granted_techs, granted_tech_count * sizeof(granted_techs[0]));
        unaligned::Store<int16_t>(num_techs, granted_tech_count);

        if (live) MAINSCR::Update_Ship_Icons_In_Between_Turns(state);
    }

    void __cdecl Make_Loknar_Message(char* output, uint32_t output_size, const int16_t* tech_app_ids, int16_t tech_app_count) {
        const int16_t message_id = (current_state.leaders.at(0x41).status == 6) ? 0x25 : 0x26;

        if (output == nullptr || output_size == 0) {
            return;
        }

        strlcpy(output, HAROLD::H_Message(message_id), output_size);

        if (tech_app_count > 0) {
            /* fmtpara \x1A0 restores left alignment before each bullet line in the reward list. */
            for (int16_t tech_index = 0; tech_index < tech_app_count; ++tech_index) {
                strlcat(output, "\x1A"
                                "0",
                    output_size);
                strlcat(output, "^ ", output_size);
                strlcat(output, TECHDATA::technology_applications[tech_app_ids[tech_index]].name, output_size);
                strlcat(output, string::s_Newline, output_size);
            }
        }
    }

    void __cdecl Rescued_Loknar_Popup(int16_t* tech_app_ids, int16_t tech_app_count) {
        char buffer[500];

        Make_Loknar_Message(buffer, sizeof(buffer), tech_app_ids, tech_app_count);
        HAROLD::User_Box(&MOX::draw_main_screen_to_back, buffer, 0);
        MOX::FULL_DRAW_SCREEN_FLAG = 1;
    }

    static void Get_Available_Antaran_Tech(const game::s_game_state& state, game::id_player player,
        int16_t* available_techs, int16_t* available_count);

    void __cdecl Get_Random_Antaran_Tech(game::id_player player_key, int16_t count, int16_t* tech_list, int16_t* num_techs) {
        Get_Random_Antaran_Tech(current_state, player_key, count, tech_list, num_techs, MOX::Tech_Grant_Context());
    }

    static void Get_Random_Antaran_Tech(game::s_game_state& state, game::id_player player_key, int16_t count,
        int16_t* tech_list, int16_t* num_techs, const game::s_tech_grant_context& tech_grant) {
        const bool live = &state == &current_state;
        int16_t available_techs[TECH_APP_COUNT];
        int16_t available_count = 0;

        memset(available_techs, -1, sizeof(available_techs));

        Get_Available_Antaran_Tech(state, player_key, available_techs, &available_count);

        if (available_count < count) {
            count = available_count;
        }

        while (count != 0) {
            int32_t rnd = (int32_t)game_random::Random(state, (uint32_t)available_count);
            int16_t tech_id = available_techs[rnd - 1];

            COLCALC::Player_Gets_Tech_App(state, &state.players[player_key.id], tech_id,
                live ? MOX::Tech_Grant_Context() : tech_grant);

            available_count--;
            int16_t last_tech = available_techs[available_count];

            tech_list[*num_techs] = tech_id;
            (*num_techs)++;
            count--;

            available_techs[rnd - 1] = last_tech;
        }
    }

    int8_t __cdecl Leader_Available_For_Hire(int16_t leader_idx) {
        return Leader_Available_For_Hire(current_state, leader_idx);
    }

    static int8_t Leader_Available_For_Hire(const game::s_game_state& state, int16_t leader_idx) {
        const auto& leader = state.leaders.at(leader_idx);
        if (leader.employer == game::NO_PLAYER &&
            leader_idx != 0x41 &&
            leader_idx != 0x42 &&
            leader.status == -1) {
            return 1;
        }
        return 0;
    }

    uint8_t Hire_Officer_Popup(game::s_game& owner, game::id_player player_key, int16_t officer_id) {
        MAINPUPS::g_officer = officer_id;
        MAINPUPS::on_officer_screen_flag = 1;

        uint8_t result = (uint8_t)MAINPUPS::Random_New_Officer_Popup(owner, player_key);

        MAINPUPS::on_officer_screen_flag = 0;
        return result;
    }

    int32_t __cdecl Calculate_Officer_Cost(game::id_player player_key, game::id_leader leader) {
        return Officer_Cost(player_key, leader);
    }

    bool __cdecl Marooned_Hero_At_Star_Can_Join(game::id_star star, game::id_leader* hero, game::id_player player_key) {
        return Marooned_Hero_At_Star_Can_Join(current_state, star, hero, player_key, MOX::Tech_Grant_Context());
    }

    bool Marooned_Hero_At_Star_Can_Join(game::s_game_state& state, game::id_star star, game::id_leader* hero, game::id_player player_key, const game::s_tech_grant_context& context) {
        bool found = false;
        auto deassign_id = game::NO_LEADER;
        bool can_join = false;

        *hero = game::NO_LEADER;
        if (star == game::NO_STAR) return false;

        for (int16_t i = 0; i < MAX_LEADERS; i++) {
            if (found) {
                break;
            }

            const auto& leader = state.leaders.at(i);
            if (leader.status == 5 && leader.star_location == star) {
                const auto count = std::ranges::count_if(state.leaders, [&](const auto& entry) {
                    return entry.employer == player_key && entry.type == leader.type &&
                        (entry.status == 0 || entry.status == 1 || entry.status == 3 || entry.status == 4);
                });

                *hero = leader.id;
                can_join = true;
                found = true;

                if (count >= Leader_Type_Limit()) {
                    can_join = false;
                    deassign_id = leader.id;
                }
            }
        }

        if (deassign_id != game::NO_LEADER) {
            Deassign_Officer(state, deassign_id);
            return can_join;
        }

        if (*hero != game::NO_LEADER) {
            auto& leader = state.leaders.at(hero->id);
            leader.employer = player_key;
            leader.Clear_Location();
            Set_Officer_To_Player(state, *hero, player_key, 1, context);
            Move_Officer_To_Pool(state, *hero);
        }

        return can_join;
    }

    void Ai_Assign_Leader_To_Star(game::s_game_state& world, game::id_player player_key, game::id_leader leader, s_star_data& star) {
        const auto eta = Get_Star_Leader_ETA(world, world.players.at(player_key.id), leader, star.id);
        Assign_Leader_To_Star(world, player_key, leader, &star, eta);
    }

    /**
 * Select the localized LBX file name for officer skill text.
 * @param lbx_name Receives the selected 8.3 LBX file name.
 */
    void __cdecl Get_Skill_Description_LBX_Name(char* lbx_name, uint32_t lbx_name_size) {
        const char* skill_description_lbx_name = "SKILDESC.LBX";

        if (lbx_name == nullptr || lbx_name_size == 0) {
            return;
        }

        switch (MOX::settings.language) {
            case 1:
                skill_description_lbx_name = "GERSKLLS.LBX";
                break;
            case 2:
                skill_description_lbx_name = "FRESKLLS.LBX";
                break;
            case 3:
                skill_description_lbx_name = "SPASKLLS.LBX";
                break;
            case 4:
                skill_description_lbx_name = "ITASKLLS.LBX";
                break;
            default:
                break;
        }

        strlcpy(lbx_name, skill_description_lbx_name, lbx_name_size);
    }

    void __cdecl Get_Available_Antaran_Tech(game::id_player player_key,
        int16_t* available_techs,
        int16_t* available_count) {
        Get_Available_Antaran_Tech(current_state, player_key, available_techs, available_count);
    }

    static void Get_Available_Antaran_Tech(const game::s_game_state& state, game::id_player player_key,
        int16_t* available_techs, int16_t* available_count) {
        *available_count = 0;

        for (int16_t tech_idx = 0; tech_idx < TECH_APP_COUNT; ++tech_idx) {
            if (TECHDATA::technology_applications[tech_idx].tech_field_id == TECH_FIELD_XENON_TECHNOLOGY) {
                if (COLCALC::Player_May_Get_Tech_App(&state.players[player_key.id], tech_idx,
                        state.rules.strategic_combat_flag != 0, state.rules.xenons_exist != 0)) {
                    available_techs[*available_count] = tech_idx;
                    ++(*available_count);
                }
            }
        }
    }

    void __cdecl Get_Italian_The(int16_t leader_idx, char* output, uint32_t output_size) {
        if (output == nullptr || output_size == 0) {
            return;
        }

        output[0] = '\0';

        if (MISC::Is_Vowel(current_state.leaders.at(leader_idx).title[0])) {
            strlcpy(output, HAROLD::H_Message(HESTR_186_S), output_size);
            return;
        }

        if (leader_idx == 0x1a || leader_idx == 0x2b || leader_idx == 0x34) {
            strlcpy(output, ", lo ", output_size);
            return;
        }

        if (Officer_Is_Female(leader_idx)) {
            strlcpy(output, HAROLD::H_Message(0x182 /* HESTR_182_THE */), output_size);
            return;
        }

        strlcpy(output, HAROLD::H_Message(0x110 /* HESTR_110_THE */), output_size);
    }

    s_animation_header* __cdecl Load_Darkened_Officer_Picture(game::id_player player_key, int16_t leader_idx, void* buffer, uint8_t load_now) {
        const int16_t image_id = static_cast<int16_t>(current_state.leaders.at(leader_idx).pict_num + 0x8f);

        if (load_now != 0) {
            return (s_animation_header*)farload::Far_Reload(PTR_s_OFFICER_LBX, image_id, buffer);
        }

        return (s_animation_header*)farload::Far_Reload_Next(PTR_s_OFFICER_LBX, (int)image_id, buffer);
    }

    void __cdecl Wrapper_For_Colony_Officer_Popup_Data(int16_t x, int16_t y, int16_t officer_idx) {
        offscrn_ask_for_hire_popup = 1;
        Print_Officer_Data(-1, officer_idx, x + 0x5f, y + 5, x + 10, y + 2, 0x50, 0x5a, 0xc3, 0xe);
        offscrn_ask_for_hire_popup = 0;
    }

    void __cdecl Get_N_Skills_Per_Officer_Displayed(int16_t* skill_counts) {
        for (int16_t i = 0; i < 4; ++i) {
            int16_t officer_idx = MOX::officer_id_list[i];
            if (officer_idx > -1) {
                const auto& leader = current_state.leaders.at(officer_idx);
                int16_t player_idx = legacy_world::Encode_Player_Slot(leader.employer);
                char type = leader.type;

                if (type == LEADER_TYPE_SHIP) {
                    for (int16_t skill_idx = 0; skill_idx < 54; ++skill_idx) {
                        if ((MOX::skill_data[skill_idx].skill_type == 0 && OFFICER::Officer_Has_General_Skill(leader.employer, officer_idx, skill_idx)) ||
                            (MOX::skill_data[skill_idx].skill_type == 1 && OFFICER::Officer_Has_Special_Skill(leader.employer, officer_idx, skill_idx))) {
                            skill_counts[i]++;
                        }
                    }
                } else if (type == LEADER_TYPE_COLONY) {
                    for (int16_t skill_idx = 0; skill_idx < 54; ++skill_idx) {
                        if ((MOX::skill_data[skill_idx].skill_type == 0 && OFFICER::Officer_Has_General_Skill(leader.employer, officer_idx, skill_idx)) ||
                            (MOX::skill_data[skill_idx].skill_type == 2 && OFFICER::Officer_Has_Special_Skill(leader.employer, officer_idx, skill_idx))) {
                            skill_counts[i]++;
                        }
                    }
                }
            }
        }
    }

    void __cdecl Draw_Officer_Skill_Icon(int16_t x, int16_t y, int16_t skill_idx) {
        animate::Draw(x, static_cast<int16_t>(y - 4), MOX::officer_skill_icon_seg[skill_idx]);
    }

    void __cdecl Print_Officer_Data(
        int16_t officer_list_index,
        int16_t officer_id,
        int16_t text_x,
        int16_t text_y,
        int16_t portrait_x,
        int16_t portrait_y,
        int16_t portrait_width,
        int16_t portrait_status_offset_y,
        int16_t right_column_offset_x,
        int16_t unk_10) {
        auto& leader = current_state.leaders.at(officer_id);
        const int16_t leader_location = game::Leader_Assignment_Row(current_state, leader);
        const int16_t officer_status = static_cast<int16_t>(leader.status);
        const uint16_t officer_type = leader.type;
        const int16_t officer_eta = static_cast<int16_t>(leader.eta);

        int32_t status4_cost = 0;
        int16_t other_cost = 0;
        s_colors text_colors{};
        char text_buffer[80];
        char status_text[80];
        char money_unit[24];
        char dot_text[3];
        int16_t current_y = text_y;

        OFFICER::Get_Officer_Costs(current_state, officer_id, &status4_cost, &other_cost);
        fonts::Set_Outline_Color(0, 0);

        if (MOX::current_screen == SCREEN_OFFICERS) {
            if (officer_list_index > -1 &&
                MOX::officer_id_list[officer_list_index] ==
                    static_cast<int16_t>(MOX::officer_scanned)) {
                text_colors = OFFICER::selected_text_colors;
            } else if (officer_list_index > -1 &&
                MOX::officer_id_list[officer_list_index] ==
                    static_cast<int16_t>(MOX::officer_selected)) {
                text_colors = OFFICER::selected_text_colors;
            } else {
                text_colors = OFFICER::normal_text_colors;
            }
        } else {
            text_colors = OFFICER::normal_text_colors;
        }

        if (MOX::current_screen == SCREEN_OFFICERS && OFFICER::offscrn_ask_for_hire_popup == 0) {
            snprintf(text_buffer, sizeof(text_buffer), "%s", OFFICER::Leader_Name(officer_id, false));
            fonts::Set_Font_Style_Outline(3, &text_colors);
            fonts::Set_Font_Spacing(1);

            const int16_t name_width = fonts::Get_String_Width(text_buffer);
            const int16_t name_x =
                static_cast<int16_t>((0xa0 - name_width) / 2 + 0x16 + text_x);

            fonts::Print(name_x, current_y, text_buffer);
        }

        if (MOX::current_screen == SCREEN_OFFICERS && OFFICER::offscrn_ask_for_hire_popup == 0) {
            text_colors.colors[0] = ';';
            fonts::Set_Font_Style(0, &text_colors);

            if (officer_status == 4) {
                const char* label = HAROLD::H_Message(0x108);
                const int16_t label_width = fonts::Get_String_Width(label);

                HAROLD::Get_Monetary_Unit_String(money_unit);
                snprintf(text_buffer, sizeof(text_buffer), "%d %s", static_cast<int32_t>(status4_cost), money_unit);

                fonts::Print_Right(
                    static_cast<int16_t>(text_x + right_column_offset_x - 2),
                    current_y,
                    text_buffer);

                fonts::Print(
                    static_cast<int16_t>(text_x + right_column_offset_x - label_width - 2),
                    static_cast<int16_t>(current_y + fonts::Get_Font_Height()),
                    label);
            } else {
                const char* label = HAROLD::H_Message(0x109);
                const int16_t label_width = fonts::Get_String_Width(label);

                if (other_cost == 0) {
                    strlcpy(text_buffer, HAROLD::H_Message(0x10a), sizeof(text_buffer));
                } else {
                    HAROLD::Get_Monetary_Unit_String(money_unit);
                    snprintf(text_buffer, sizeof(text_buffer), "%d %s", static_cast<int32_t>(other_cost), money_unit);
                }

                const int16_t label_x =
                    static_cast<int16_t>(text_x + right_column_offset_x - label_width - 2);
                const int16_t label_y =
                    (int16_t)(current_y + fonts::Get_Font_Height());

                fonts::Print(label_x, current_y, text_buffer);
                fonts::Print(label_x, label_y, label);
            }

            const bool lower_cap = progression.max_level < CLASSIC_LEADER_MAX_LEVEL;
            const int16_t last_threshold = (lower_cap ? progression.max_level : MAX_LEADER_LEVEL) - 2;
            if (last_threshold >= 0) {
                const int16_t level = lower_cap
                    ? Get_Officer_Level(officer_id) : Owned_Officer_Level(officer_id);
                const STRBUILD::s_named_argument arguments[] = {
                    STRBUILD::Named_Argument("XP", leader.xp),
                    STRBUILD::Named_Argument("NEXTLVL",
                        progression.experience_thresholds[std::min(level, last_threshold)]),
                };
                TEXT_FORMAT::Print(
                    TEXT_FORMAT::format[TEXT_FORMAT::ROW_LEADER_XP],
                    arguments,
                    sizeof(arguments) / sizeof(arguments[0]),
                    static_cast<int16_t>(current_y + fonts::Get_Font_Height()));
            }

            text_colors.colors[0] = '=';
        }

        status_text[0] = '\0';

        if (officer_status == 0) {
            fonts::Set_Font_Style(2, &text_colors);
            strlcpy(status_text, HAROLD::H_Message(0x10b), sizeof(status_text));
        } else if (officer_status == 2) {
            fonts::Set_Font_Style(2, &text_colors);
            strlcpy(status_text, HAROLD::H_Message(0x10c), sizeof(status_text));
        } else if (officer_status == 1) {
            fonts::Set_Font_Style(2, &text_colors);

            if (officer_type == LEADER_TYPE_SHIP && leader_location > -1) {
                strlcpy(status_text, ship_slots::At(game::current_state, leader_location).d.name, sizeof(status_text));
            } else if (officer_type == LEADER_TYPE_COLONY && leader_location > -1) {
                strlcpy(status_text, game::current_state.stars.at(game::Star_Key_At_Row(current_state, leader_location)).name, sizeof(status_text));
            }
        } else if (officer_status == 4) {
            int32_t unused_cost_a = 0;
            int16_t unused_cost_b = 0;

            OFFICER::Get_Officer_Costs(current_state, officer_id, &unused_cost_a, &unused_cost_b);

            if (MOX::current_screen == SCREEN_OFFICERS) {
                snprintf(
                    status_text,
                    sizeof(status_text),
                    HAROLD::H_Message(0x10d),
                    0x1e - static_cast<int32_t>(leader.eta));
            } else {
                strlcpy(status_text, HAROLD::H_Message(0x10e), sizeof(status_text));
            }

            fonts::Set_Font_Style(2, &OFFICER::red_colors);
        }

        if (MOX::current_screen == SCREEN_OFFICERS && OFFICER::offscrn_ask_for_hire_popup == 0) {
            int16_t centered_status_y =
                static_cast<int16_t>(portrait_y + portrait_status_offset_y + 1);
            s_colors saved_colors{};

            fonts::Get_Colors(&saved_colors);
            const int16_t fitted_spacing = MISC::Get_Font_Spacing();
            MISC::Set_Fitted_Font_Style(
                status_text,
                &saved_colors,
                fonts::current_font_style,
                fitted_spacing,
                4,
                0x4A,
                1);

            const int32_t vertical_adjust = ((-12 - fonts::Get_Font_Height()) / 2) + 12;
            if (vertical_adjust < 0) {
                centered_status_y =
                    static_cast<int16_t>(centered_status_y + vertical_adjust);
            }

            fonts::Print_Centered(
                static_cast<int16_t>(portrait_x + portrait_width / 2),
                centered_status_y,
                status_text);
        }

        status_text[0] = '\0';

        if (officer_eta > 0 && officer_status == 1) {
            OFFICER::Print_ETA_On_Officer_Picture(
                officer_id, portrait_x, portrait_y, portrait_width);
        }

        fonts::Set_Font_Style_Outline(3, &text_colors);
        fonts::Set_Font_Spacing(1);

        if (MOX::current_screen == SCREEN_OFFICERS && OFFICER::offscrn_ask_for_hire_popup == 0) {
            current_y = static_cast<int16_t>(current_y + 0x10);
        }

        strlcpy(dot_text, " .", sizeof(dot_text));
        fonts::Get_String_Width(dot_text);
        OFFICER::Get_Skill_Data_Max_Pixel_Width(officer_id);

        const int16_t skill_column_x = static_cast<int16_t>(text_x + 2);

        for (int16_t skill_idx = 0; skill_idx < 0x36; ++skill_idx) {
            bool has_skill = false;

            if (officer_type == LEADER_TYPE_SHIP) {
                if (MOX::skill_data[skill_idx].skill_type == 1 &&
                    OFFICER::Officer_Has_Special_Skill(MOX::local_player, officer_id, skill_idx)) {
                    has_skill = true;
                }
            } else if (officer_type == LEADER_TYPE_COLONY) {
                if (MOX::skill_data[skill_idx].skill_type == 2 &&
                    OFFICER::Officer_Has_Special_Skill(MOX::local_player, officer_id, skill_idx)) {
                    has_skill = true;
                }
            }

            if (has_skill) {
                OFFICER::Draw_Officer_Skill_Icon(skill_column_x, current_y, skill_idx / 2);

                const int16_t name_x = static_cast<int16_t>(skill_column_x + 0x16);
                snprintf(text_buffer, sizeof(text_buffer), "%s ", MOX::skill_data[skill_idx].name);
                fonts::Print(name_x, current_y, text_buffer);
                fonts::Get_String_Width(text_buffer);

                const int16_t bonus =
                    static_cast<int16_t>(OFFICER::Officer_Skill_Bonus(MOX::Legacy_Local_Player_Slot(), officer_id, skill_idx));

                snprintf(
                    text_buffer,
                    sizeof(text_buffer),
                    MOX::skill_data[skill_idx].format_str,
                    static_cast<int32_t>(bonus));

                const int16_t value_x =
                    (MOX::current_screen == SCREEN_OFFICERS)
                    ? static_cast<int16_t>(text_x + right_column_offset_x - 3)
                    : static_cast<int16_t>(text_x + right_column_offset_x + 3);

                fonts::Print_Right(value_x, current_y, text_buffer);
                fonts::Set_Font_Spacing(1);
                current_y = static_cast<int16_t>(current_y + 0x11);
            }
        }

        for (int16_t skill_idx = 0; skill_idx < 0x36; ++skill_idx) {
            bool has_skill = false;

            if (MOX::skill_data[skill_idx].skill_type == 0 &&
                OFFICER::Officer_Has_General_Skill(MOX::local_player, officer_id, skill_idx)) {
                has_skill = true;
            }

            if (has_skill) {
                OFFICER::Draw_Officer_Skill_Icon(skill_column_x, current_y, skill_idx / 2);

                const int16_t name_x = static_cast<int16_t>(skill_column_x + 0x16);
                snprintf(text_buffer, sizeof(text_buffer), "%s ", MOX::skill_data[skill_idx].name);
                fonts::Print(name_x, current_y, text_buffer);
                fonts::Get_String_Width(text_buffer);

                const int16_t bonus =
                    static_cast<int16_t>(OFFICER::Officer_Skill_Bonus(MOX::Legacy_Local_Player_Slot(), officer_id, skill_idx));

                snprintf(
                    text_buffer,
                    sizeof(text_buffer),
                    MOX::skill_data[skill_idx].format_str,
                    static_cast<int32_t>(bonus));

                const int16_t value_x =
                    (MOX::current_screen == SCREEN_OFFICERS)
                    ? static_cast<int16_t>(text_x + right_column_offset_x - 3)
                    : static_cast<int16_t>(text_x + right_column_offset_x + 3);

                fonts::Print_Right(value_x, current_y, text_buffer);
                fonts::Set_Font_Spacing(1);
                current_y = static_cast<int16_t>(current_y + 0x11);
            }
        }
    }

    int16_t __cdecl Get_Skill_Data_Max_Pixel_Width(int16_t leader_idx) {
        int16_t max_width = 0;
        char formatted_bonus[68];
        const auto player = current_state.leaders.at(leader_idx).employer;

        for (int16_t skill_idx = 0; skill_idx < 54; ++skill_idx) {
            const uint8_t skill_type = MOX::skill_data[skill_idx].skill_type;
            bool has_skill = false;

            if (skill_type == 0) {
                has_skill = OFFICER::Officer_Has_General_Skill(player, leader_idx, skill_idx);
            } else if (skill_type >= 1 && skill_type <= 2) {
                has_skill = OFFICER::Officer_Has_Special_Skill(player, leader_idx, skill_idx);
            }

            if (!has_skill) {
                continue;
            }

            const int16_t bonus = (int16_t)OFFICER::Officer_Skill_Bonus(0, leader_idx, skill_idx);
            snprintf(formatted_bonus, sizeof(formatted_bonus), MOX::skill_data[skill_idx].format_str, static_cast<int>(bonus));

            const int16_t width = fonts::Get_String_Width(formatted_bonus);
            if (width > max_width) {
                max_width = width;
            }
        }

        if (max_width == 0) {
            max_width = 20;
        }

        return max_width;
    }

    void __cdecl Wrapper_To_Add_Officer_Popup_Help_Fields(
        int16_t skill_id_base,
        int16_t skill_count_minus_one,
        int16_t popup_param) {
        memset(OFFICER::officer_skill_help, 0, sizeof(OFFICER::officer_skill_help));

        OFFICER::Add_Skill_Description_Help_Fields(
            skill_id_base + 0x61,
            skill_count_minus_one + 1,
            (uint16_t)MOX::Legacy_Local_Player_Slot(),
            popup_param,
            (int16_t*)OFFICER::officer_skill_help);
    }

    /**
 * Add hidden help fields for each visible officer skill row.
 * @param help_fields Receives five field IDs followed by five skill IDs.
 */
    void __cdecl Add_Skill_Description_Help_Fields(
        int16_t left,
        int16_t top,
        uint32_t unused,
        int16_t leader_index,
        int16_t* help_fields) {
        (void)unused;

        uint16_t leader_type = current_state.leaders.at(leader_index).type;
        int16_t slot = 0;
        int16_t current_y = top;

        for (int16_t skill_index = 0; skill_index < 54; ++skill_index) {
            bool add_field = false;

            if (leader_type == LEADER_TYPE_SHIP) {
                if (MOX::skill_data[skill_index].skill_type == 1) {
                    add_field = OFFICER::Officer_Has_Special_Skill(
                        MOX::local_player,
                        leader_index,
                        skill_index);
                }
            } else if (leader_type == LEADER_TYPE_COLONY) {
                if (MOX::skill_data[skill_index].skill_type == 2) {
                    add_field = OFFICER::Officer_Has_Special_Skill(
                        MOX::local_player,
                        leader_index,
                        skill_index);
                }
            }

            if (add_field) {
                help_fields[slot] = fields::Add_Hidden_Field(
                    left,
                    static_cast<int16_t>(current_y - 1),
                    static_cast<int16_t>(left + 0x00BE),
                    static_cast<int16_t>(current_y + 0x000F),
                    s__00551100,
                    0x29);
                help_fields[slot + 5] = skill_index;
                current_y = static_cast<int16_t>(current_y + 0x11);
                ++slot;
            }
        }

        current_y = static_cast<int16_t>(top + slot * 0x11);

        for (int16_t skill_index = 0; skill_index < 54; ++skill_index) {
            bool add_field = false;

            if (MOX::skill_data[skill_index].skill_type == 0) {
                add_field = OFFICER::Officer_Has_General_Skill(
                    MOX::local_player,
                    leader_index,
                    skill_index);
            }

            if (add_field) {
                help_fields[slot] = fields::Add_Hidden_Field(
                    left,
                    current_y,
                    static_cast<int16_t>(left + 0x00BE),
                    static_cast<int16_t>(current_y + 0x000F),
                    s__00551100,
                    0x29);
                help_fields[slot + 5] = skill_index;
                current_y = static_cast<int16_t>(current_y + 0x11);
                ++slot;
            }
        }

        while (slot < 5) {
            help_fields[slot] = static_cast<int16_t>(0xFC18);
            help_fields[slot + 5] = 0;
            ++slot;
        }
    }

    void __cdecl Wrapper_For_Officer_Popup_Help_Fields(int16_t field_x, int16_t officer_idx) {
        int16_t skill_id = -1;

        for (int16_t skill_index = 0; skill_index < 5; ++skill_index) {
            if (skill_id != -1) {
                break;
            }

            if (static_cast<int32_t>(OFFICER::officer_skill_help[0].skill_help_x[skill_index]) +
                    static_cast<int32_t>(field_x) ==
                0) {
                skill_id = OFFICER::officer_skill_help[0].skill_id[skill_index];
            }
        }

        if (skill_id == -1) {
            return;
        }

        allocate::Push_Block(MOX::screen_seg);
        OFFICER::Load_Officer_Skill_Name_Descriptions();

        const int16_t skill_bonus =
            static_cast<int16_t>(OFFICER::Officer_Skill_Bonus(static_cast<uint32_t>(MOX::Legacy_Local_Player_Slot()), officer_idx, skill_id));

        OFFICER::Print_Officer_Skill_Help(skill_id, skill_bonus, officer_idx);
        allocate::Pop_Block(MOX::screen_seg);
    }

} // namespace OFFICER
