#include "pch.h"

#include "ship_scrap.h"

namespace FLT1 {
    void __cdecl Fill_FltScrn_Scroll_Bar() {
        int16_t thumb_height = MOX::scroll_bar->thumb_height_px;
        int16_t track_len = MOX::scroll_bar->track_len_px;
        int16_t thumb_y = MOX::scroll_bar->thumb_center_y;

        int16_t start_y_offset = track_len - (thumb_height / 2) - thumb_y;

        int16_t x;
        int16_t y;
        int16_t width;
        int16_t anim_x;
        uint8_t color;

        if (MOX::current_screen == SCREEN_FLEET) {
            x = 0x25E;
            y = 0x56;
            width = 0xC;
            anim_x = 0x25D;
            color = 0xA6;
        } else {
            x = 0x267;
            y = 0x2D;
            width = 0x6;
            anim_x = 0x266;
            color = 0xAF;
        }

        graphics::Set_Window(x, y, x + width, y + track_len);
        video::Clip_On();

        if (width > 0) {
            int16_t y1 = y + start_y_offset + 1;
            int16_t y2 = y + start_y_offset + thumb_height;

            for (int16_t i = 0; i < width; ++i) {
                line::Line(x, y1, x, y2, color);

                if ((i % 2) == 0) {
                    color--;
                }

                x++;
            }
        }

        video::Clip_Off();
        graphics::Reset_Window();

        if (MOX::current_screen == SCREEN_FLEET) {
            animate::Draw(anim_x, y, MOX::fleet_scroll_anim_seg);
        }
    }

    int16_t __cdecl F_Ship_Icon_From_Node_Ptr(int16_t node_idx) {
        int16_t found_index = -1;

        for (int16_t i = 0; i < MOX::ship_icon_count; ++i) {
            if (MOX::ship_icon[i].node_idx == node_idx) {
                found_index = i;
                break;
            }
        }

        return found_index;
    }

    void __cdecl Restore_Current_Fleet_Summary() {
        MOX::galaxy_map_scanned_star = game::NO_STAR;
        MOX::scanned_small_ship = -1;

        if (MOX::small_ship_stack_ptr < 0 ||
            MOX::small_ship_stack_ptr >= MOX::ship_stack_count) {
            return;
        }

        int16_t node_idx = MOX::ship_stack_start[MOX::small_ship_stack_ptr];
        MOX::scanned_small_ship = F_Ship_Icon_From_Node_Ptr(node_idx);
    }

    static std::string Salvage_Message(const ship_scrap::s_salvage& salvage) {
        char lbx_message[200], message[500];
        MISC::Get_LBX_Message(116, lbx_message);
        snprintf(message, sizeof(message), lbx_message, salvage.hull_name.c_str());
        for (const auto tech : salvage.applications) {
            strlcat(message, "\x1A" "0^ ", sizeof(message));
            strlcat(message, TECHDATA::technology_applications[tech].name, sizeof(message));
            strlcat(message, string::s_Newline, sizeof(message));
        }
        strlcpy(MOX::temp_string, salvage.hull_name.c_str(), sizeof(MOX::temp_string));
        return message;
    }

    void __cdecl Get_Technology_From_Scrapped_Ship(s_ship_data* ship, game::id_player player, uint8_t show_msg) {
        if (const auto salvage = ship_scrap::Recover_Technology(game::current_state, *ship, player, MOX::Tech_Grant_Context())) {
            const auto message = Salvage_Message(*salvage);
            if (show_msg) HAROLD::User_Box(&MOX::draw_fleet_screen_to_back, message.c_str(), 2);
        }
    }

    bool Scrap_Ships(game::id_player player, std::span<const game::id_ship> keys, bool interactive) {
        auto& world = game::current_state;
        const auto plan = ship_scrap::Prepare(world, player, keys);
        if (!plan) return false;
        const auto& selection = plan->ships;
        const auto unchanged = [&] { return ship_scrap::Is_Current(world, *plan); };
        const auto confirm = [&](const char* message) {
            if (HAROLD::User_Box(&MOX::draw_fleet_screen_to_back, message, 1) != 0) return unchanged();
            char cancelled[200];
            strlcpy(cancelled, HAROLD::H_Message(127), sizeof(cancelled));
            HAROLD::User_Box(&MOX::draw_fleet_screen_to_back, cancelled, 3);
            return false;
        };

        if (!plan->at_owned_colony && interactive) {
            const auto* race = world.players[player.id].race_name;
            const int16_t message_id = (selection.size() == 1 ? 122 : 124) + MISC::Is_Vowel(race[0]);
            char message[300];
            snprintf(message, sizeof(message), HAROLD::H_Message(message_id), race);
            if (!confirm(message)) return false;
        }
        if (interactive) {
            for (const auto& ship : selection) {
                if (ship.officer_id == game::NO_LEADER) continue;
                char leader_name[200];
                strlcpy(leader_name, OFFICER::Leader_Name(leader_slots::Encode(ship.officer_id), 1), sizeof(leader_name));
                char message[300];
                snprintf(message, sizeof(message), HAROLD::H_Message(126), ship.d.name, leader_name);
                if (!confirm(message)) return false;
            }
        }
        for (const auto& ship : selection) {
            if (ship.officer_id == game::NO_LEADER) continue;
            if (!SHIPMOVE::Confirm_Officer_Change(ship.officer_id, nullptr, 0) || !unchanged()) return false;
        }

        if (interactive && plan->quoted_refund > 0) {
            char message[300];
            snprintf(message, sizeof(message), HAROLD::H_Message(selection.size() == 1 ? 128 : 129), plan->quoted_refund);
            if (!confirm(message)) return false;
        }

        const auto recovery = interactive ? ship_scrap::e_recovery::refund_and_salvage : ship_scrap::e_recovery::none;
        const auto result = ship_scrap::Apply(world, *plan, recovery, MOX::Tech_Grant_Context());
        if (!result) return false;
        std::vector<std::string> recovered;
        for (const auto& salvage : result->salvaged) recovered.push_back(Salvage_Message(salvage));
        // Display-only notices can process network updates. Do not hold ship records across them.
        for (const auto& message : recovered) HAROLD::User_Box(&MOX::draw_fleet_screen_to_back, message.c_str(), 2);
        return true;
    }
} // namespace FLT1
