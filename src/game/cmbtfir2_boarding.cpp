#include "pch.h"

namespace CMBTFIR2 {
    void __cdecl Set_Boarded_Flag(game::s_combat_context& combat_state, int16_t ship_idx) {
        struct_::Set_Bit_Field(&combat_state.combat_data[ship_idx].combat_status_flags, 1);
    }

    int16_t __cdecl Already_Boarded(game::s_combat_context& combat_state, int16_t ship_idx) {
        return (int16_t)struct_::Test_Bit_Field(&combat_state.combat_data[ship_idx].combat_status_flags, 1);
    }

    int16_t Init_Boarding_Action(game::s_game& owner, int16_t unit_idx, int16_t* boarding_choice_out) {
        char message_buffer[80];
        int16_t boarding_strength;

        KEN::Ken_Get_Text_Message(owner, 41 /* 0x29 */, message_buffer, sizeof(message_buffer));

        boarding_strength = (owner.Combat().combat_data[unit_idx].marine_count + 1) / 2;

        return CMBTDRW1::Board_Popup(owner, 0, boarding_strength, message_buffer, boarding_choice_out);
    }

    void Select_Raid_Internal(game::s_combat_context& combat_state, game::s_game_state& world, int16_t ship_idx, int16_t* raid_type, int16_t* component_idx) {
        uint16_t weights[20];
        int32_t total_space;
        int16_t choice;

        game_random::Random(world, 100);
        *raid_type = -1;

        total_space = CMBTFIR2::Total_Internal_Space(combat_state, ship_idx);
        memset(weights, 0, sizeof(weights));

        s_combat_data* ship = &combat_state.combat_data[ship_idx];

        weights[0] = ship->drive_current_hits == 1 ? 1 : ship->drive_current_hits / 2;
        weights[1] = ship->computer_current_hits;

        for (int i = 0; i < 8; ++i) {
            weights[i + 2] = ship->weapon_hits[i];
        }

        for (int i = 0; i < 8; ++i) {
            weights[i + 10] = ship->special_hits[i];
        }

        weights[18] = ship->shield_current_hits;

        for (int i = 0; i < 19; ++i) {
            if (weights[i] != 0) {
                // The extra point keeps a fully intact final subsystem eligible for a raid.
                weights[i] = 101 - ((int32_t)weights[i] * 100 / total_space);
            }
        }

        const auto selected = RUSS::Choose_Weighted_Index_U16(world, weights, 19);
        choice = selected ? static_cast<int16_t>(*selected) : -1;

        if (choice == 0) {
            *raid_type = 5 /* RAID_DRIVE */;
            return;
        }

        if (choice == 1) {
            *raid_type = 8 /* RAID_COMPUTER */;
            return;
        }

        bool found = false;
        for (int i = 0; i < 8; ++i) {
            if (choice == i + 2) {
                found = true;
                *raid_type = 3 /* RAID_WEAPON */;
                *component_idx = i;
                break;
            }
        }

        if (!found) {
            for (int i = 0; i < 8; ++i) {
                if (choice == i + 10) {
                    found = true;
                    *raid_type = 9 /* RAID_SPECIAL */;
                    *component_idx = i;
                    break;
                }
            }
        }

        if (choice == 18) {
            *raid_type = 2 /* RAID_SHIELD */;
        }
    }

    void __cdecl Clear_Capturing_Flag(game::s_combat_context& combat_state, int16_t ship_idx) {
        struct_::Clear_Bit_Field(&combat_state.combat_data[ship_idx].combat_status_flags, 4);
    }

    int16_t __cdecl Get_Combat_Ship_Special_Id(game::s_combat_context& combat_state, int16_t ship_idx, int16_t occurrence) {
        int16_t found_special_id = -1;
        bool is_found = false;
        int16_t current_occurrence_count = 0;

        for (int16_t bit_idx = 0; bit_idx < 39; ++bit_idx) {
            if (is_found) {
                break;
            }

            if (struct_::Test_Bit_Field(combat_state.combat_data[ship_idx].special_device_flags, bit_idx)) {
                if (current_occurrence_count == occurrence) {
                    is_found = true;
                    found_special_id = bit_idx;
                } else {
                    current_occurrence_count++;
                }
            }
        }

        if (!is_found) {
            found_special_id = -1;
        }

        return found_special_id;
    }

    void Capture_Ship(game::s_game& owner, int16_t ship_idx, int16_t x, int16_t y) {
        auto& world = owner.world;
        int16_t new_owner;
        s_combat_data* combat_ship = &owner.Combat().combat_data[ship_idx];

        if (combat_ship->officer_id != game::NO_LEADER) {
            OFFICER::Kill_Officer(owner, combat_ship->officer_id);
            combat_ship->officer_id = game::NO_LEADER;
        }

        if (const auto strategic_entry = world.ships.find(combat_ship->ship_id); strategic_entry != world.ships.end()) {
            const auto* strategic = &strategic_entry->second;
            const auto officer_idx = strategic->officer_id;
            if (officer_idx != game::NO_LEADER) {
                OFFICER::Move_Officer_To_Pool(owner, officer_idx);
            }
        }

        CMBTFIR2::Clear_Capturing_Flag(owner.Combat(), ship_idx);

        if (COMBINIT::Does_Combat_Ship_Have_Special(owner.Combat(), ship_idx, SPECIAL_QUANTUM_DETONATOR)) {
            if (game_random::Random(world, 10) < quantum_detonator.explode_chance) {
                CMBTFIRE::Destroy_Ship(owner.Combat(), owner, ship_idx, x, y, 4);
                return;
            }
        }

        if (combat_ship->owner == owner.Combat().attacking_faction) {
            new_owner = owner.Combat().defending_faction.code;
        } else {
            new_owner = owner.Combat().attacking_faction.code;
        }

        combat_ship->owner = game::owner_slot{(int8_t)new_owner};

        CMBTFIRE::Retarget_Missiles_Aimed_At(world, owner.Combat(), ship_idx);
        COMBAT1::Remove_Continuing_Effect_Specials(owner.Combat(), world, ship_idx);

        if (new_owner >= MAX_PLAYERS || !world.players[new_owner].traits[TRAIT_TELEPATHIC]) {
            combat_ship->is_captured = 1;
        } else if (BOARDING::telepathic_multiple_capture != 0) {
            combat_ship->is_captured = 0;
        }

        combat_ship->is_retreating = 0;
        combat_ship->special_cooldown = COMBAT_SHIP_NONE;

        COMBAT1::Restore_Captured_Ship_To_Turn_Order(
            owner.Combat().ship_turn_order,
            sizeof(owner.Combat().ship_turn_order) / sizeof(owner.Combat().ship_turn_order[0]),
            ship_idx);
        struct_::Clear_Bit_Field(&combat_ship->combat_status_flags, 2);
    }
    void Resolve_Raid(game::s_game& owner, int16_t attacker_idx, int16_t target_idx, int16_t* raiders) {
        auto& world = owner.world;
        int16_t total_damage = 0;

        s_combat_data* target = &owner.Combat().combat_data[target_idx];
        s_combat_data* attacker = &owner.Combat().combat_data[attacker_idx];

        int16_t target_owner = target->owner.code;
        int16_t attacker_owner = attacker->owner.code;

        if (attacker_owner == target_owner) {
            return;
        }

        int16_t raid_results[19];
        for (int i = 0; i < 19; i++) {
            raid_results[i] = 0;
        }

        int16_t marines = (uint8_t)target->marine_count;
        int16_t target_raiders = *raiders;

        int16_t attacker_commando_bonus = Get_Fleet_Commando_Bonus(owner.Combat(), world, game::owner_slot{static_cast<int>(attacker_owner)});
        int16_t attacker_boarding_bonus = Crew_Boarding_Combat_Bonus(owner.Combat(), attacker_idx);
        int16_t target_boarding_bonus = Crew_Boarding_Combat_Bonus(owner.Combat(), target_idx);
        int16_t has_special_1d = COMBINIT::Does_Combat_Ship_Have_Special(owner.Combat(), target_idx, SPECIAL_SECURITY_STATIONS);
        int16_t target_commando_bonus = Get_Fleet_Commando_Bonus(owner.Combat(), world, game::owner_slot{static_cast<int>(target_owner)});
        int16_t target_security_bonus = Get_Fleet_Security_Bonus(owner.Combat(), world, game::owner_slot{static_cast<int>(target_owner)});

        s_invasion_side_info side1;
        s_invasion_side_info side2;
        ;

        invasion::Get_Boarding_Info(world,
            game::owner_slot{static_cast<int>(attacker_owner)},
            *raiders,
            attacker_commando_bonus + attacker_boarding_bonus,
            game::owner_slot{static_cast<int>(target_owner)},
            marines,
            target_boarding_bonus + has_special_1d * invasion::troop.bonus.security_stations + target_commando_bonus + target_security_bonus,
            &side1,
            &side2);

        int16_t attacker_strength = side1.unit_strengths[1];
        int16_t target_strength = side2.unit_strengths[1];
        const auto roll_caps = BOARDING::boarding.raid_roll_random_bonus;

        int16_t j = 0;
        if (*raiders > 0) {
            do {
                int16_t diff = (int16_t)(attacker_strength + invasion::Roll_Ground_Combat_Bonus(world, roll_caps.attacker));
                diff -= (int16_t)(target_strength + invasion::Roll_Ground_Combat_Bonus(world, roll_caps.defender));

                if (diff > BOARDING::boarding.raid_component_damage_margin) {
                    int16_t hits = BOARDING::boarding.raid_items_per_marine;
                    if (hits == 0) {
                        hits = 1;
                    }
                    while (hits > 0) {
                        int16_t raid_target = BOARDING::boarding.raid_damage_per_marine;
                        int16_t subsystem;
                        int16_t status = -1;
                        Select_Raid_Internal(owner.Combat(), world, target_idx, &status, &subsystem);
                        if (status != -1) {
                            switch (status) {
                                case 2: raid_results[1]++; break;
                                case 3: raid_results[subsystem + 3]++; break;
                                case 5: raid_results[0]++; break;
                                case 8: raid_results[2]++; break;
                                case 9: raid_results[subsystem + 11]++; break;
                            }
                            Apply_Internal_Damage(world, owner.Combat(), target_idx, &raid_target, status, subsystem, 0,
                                Live_Damage_Environment());
                        }
                        hits--;
                    }
                }

                if (diff > BOARDING::boarding.raid_defender_casualty_margin && marines > 0) {
                    marines--;
                }
                if (-diff > BOARDING::boarding.raid_attacker_casualty_margin) {
                    target_raiders--;
                }
                j++;
            } while (j < *raiders);
        }

        for (int i = 0; i < 19; i++) {
            total_damage += raid_results[i];
        }

        char title_str[80];
        std::string body_str;
        char temp_str[80];
        const bool build_report = MOX::super_fast_flag == 0;
        const auto append = [&](const char* text) {
            if (build_report && text != nullptr) {
                body_str += text;
            }
        };
        const auto append_number = [&](int16_t value) {
            if (build_report) {
                body_str += std::to_string(value);
            }
        };

        KEN::Ken_Get_Text_Message(owner, 42, temp_str, sizeof(temp_str));
        strlcpy(title_str, temp_str, sizeof(title_str));
        strlcat(title_str, target->name, sizeof(title_str));

        KEN::Ken_Get_Text_Message(owner, 92, temp_str, sizeof(temp_str));
        append(temp_str);

        append_number(attacker_strength);

        append("          ");

        KEN::Ken_Get_Text_Message(owner, 93, temp_str, sizeof(temp_str));
        append(temp_str);

        append_number(target_strength);

        append("\n\n");

        if (total_damage <= 0) {
            KEN::Ken_Get_Text_Message(owner, 47, temp_str, sizeof(temp_str));
            append(temp_str);
        } else {
            int16_t is_dead = CMBTFIRE::Is_Combat_Ship_Dead(owner.Combat(), target_idx);
            if (is_dead > 0) {
                CMBTFIRE::Destroy_Ship(owner.Combat(), owner, target_idx, target->x * 20, target->y * 20, is_dead);
            }

            if (raid_results[0] > 0) {
                KEN::Ken_Get_Text_Message(owner, 43, temp_str, sizeof(temp_str));
                append(temp_str);
            }

            if (raid_results[1] > 0) {
                KEN::Ken_Get_Text_Message(owner, 44, temp_str, sizeof(temp_str));
                append(temp_str);

                if (target->shield_current_hits < 1) {
                    KEN::Ken_Get_Text_Message(owner, 46, temp_str, sizeof(temp_str));
                } else {
                    KEN::Ken_Get_Text_Message(owner, 45, temp_str, sizeof(temp_str));
                }
                append(temp_str);
            }

            if (raid_results[2] > 0) {
                KEN::Ken_Get_Text_Message(owner, 21, temp_str, sizeof(temp_str));
                append(temp_str);
                append(" ");

                if (target->computer_current_hits < 1) {
                    KEN::Ken_Get_Text_Message(owner, 46, temp_str, sizeof(temp_str));
                } else {
                    KEN::Ken_Get_Text_Message(owner, 45, temp_str, sizeof(temp_str));
                }
                append(temp_str);
            }

            for (int k = 0; k < 8; k++) {
                if (raid_results[k + 3] > 0) {
                    append_number(raid_results[k + 3]);
                    append(" ");

                    if (raid_results[k + 3] < 2) {
                        append(TECHDATA::weapons[target->weapons[k].weapon_id].name);
                    } else {
                        append(TECHDATA::weapons[target->weapons[k].weapon_id].name_plural);
                    }
                    append(" ");

                    KEN::Ken_Get_Text_Message(owner, 46, temp_str, sizeof(temp_str));
                    append(temp_str);
                }
            }

            for (int k = 0; k < 8; k++) {
                if (raid_results[k + 11] > 0) {
                    append("1 ");

                    int16_t special_id = Get_Combat_Ship_Special_Id(owner.Combat(), target_idx, k);
                    append(TECHDATA::specials[special_id].name);
                    append(" ");

                    KEN::Ken_Get_Text_Message(owner, target->special_hits[k] > 0 ? 45 : 46, temp_str, sizeof(temp_str));
                    append(temp_str);
                }
            }
        }

        if (target_raiders < *raiders) {
            int16_t lost = *raiders - target_raiders;
            append(string::s_Newline);
            append_number(lost);
            append(" ");

            if (lost < 2) {
                KEN::Ken_Get_Text_Message(owner, 94, temp_str, sizeof(temp_str));
            } else {
                KEN::Ken_Get_Text_Message(owner, 95, temp_str, sizeof(temp_str));
            }
            append(temp_str);
        }

        if (marines < (int16_t)(uint8_t)target->marine_count) {
            int16_t lost = (int16_t)(uint8_t)target->marine_count - marines;
            append(string::s_Newline);
            append_number(lost);
            append(" ");

            if (lost < 2) {
                KEN::Ken_Get_Text_Message(owner, 96, temp_str, sizeof(temp_str));
            } else {
                KEN::Ken_Get_Text_Message(owner, 97, temp_str, sizeof(temp_str));
            }
            append(temp_str);
        }

        int sound_handle = ERICNET::Mox_Play_Sound(67); // 0x43

        int16_t is_auto;
        if (owner.Combat().attacking_faction.code == target_owner) {
            is_auto = MOX::auto_combat_flag[1];
        } else {
            is_auto = MOX::auto_combat_flag[0];
        }

        bool show_timed_box = BOARDING::boarding.auto_close_results != 0;
        if (BOARDING::boarding.auto_close_results == 0 &&
            is_auto == 0 && target_owner < MAX_PLAYERS && world.players[target_owner].objectives == PLAYER_OBJECTIVE_HUMAN) {
            show_timed_box = false;
        } else if (BOARDING::boarding.auto_close_results == 0 &&
            MOX::auto_combat == 0 && attacker_owner < MAX_PLAYERS && world.players[attacker_owner].objectives == PLAYER_OBJECTIVE_HUMAN) {
            show_timed_box = false;
        }

        if (MOX::super_fast_flag == 0) {
            if (show_timed_box) {
                TEXTBOX::Timed_Text_Box(owner, title_str, body_str.c_str(), 54);
            } else {
                TEXTBOX::Text_Box(owner, title_str, body_str.c_str());
            }
        }

        sound::Fadeout_Sound(sound_handle, 10);

        target->marine_count = (int8_t)marines;
        *raiders = target_raiders;

        CMBTDRW1::Refresh_Combat_Screen_Full(owner);
    }

    void Resolve_Capture(game::s_game& owner, int16_t attacker_idx, int16_t defender_idx, int16_t attacker_marines, int16_t target_x, int16_t target_y) {
        auto& world = owner.world;
        s_combat_data* attacker = &owner.Combat().combat_data[attacker_idx];
        s_combat_data* defender = &owner.Combat().combat_data[defender_idx];

        if (attacker->owner == defender->owner) {
            return;
        }

        int16_t defender_marines_start = (uint8_t)defender->marine_count;
        int16_t defender_marines_current = defender_marines_start;
        int16_t attacker_marines_start = attacker_marines;

        int16_t attacker_commando_bonus = Get_Fleet_Commando_Bonus(owner.Combat(), world, attacker->owner);
        int16_t attacker_boarding_bonus = Crew_Boarding_Combat_Bonus(owner.Combat(), attacker_idx);
        int16_t has_dashboards = COMBINIT::Does_Combat_Ship_Have_Special(owner.Combat(), defender_idx, SPECIAL_SECURITY_STATIONS);
        int16_t defender_commando_bonus = Get_Fleet_Commando_Bonus(owner.Combat(), world, defender->owner);
        int16_t defender_boarding_bonus = Crew_Boarding_Combat_Bonus(owner.Combat(), defender_idx);
        int16_t defender_security_bonus = Get_Fleet_Security_Bonus(owner.Combat(), world, defender->owner);
        int16_t defender_total_bonus =
            has_dashboards * invasion::troop.bonus.security_stations + defender_commando_bonus + defender_boarding_bonus + defender_security_bonus;

        s_invasion_side_info side1;
        s_invasion_side_info side2;

        invasion::Get_Boarding_Info(world,
            attacker->owner,
            attacker_marines,
            attacker_commando_bonus + attacker_boarding_bonus,
            defender->owner,
            defender_marines_start,
            defender_total_bonus,
            &side1,
            &side2);

        if (defender_marines_start > 0) {
            while (attacker_marines > 0) {
                invasion::Ground_Combat_Round(world, &side1, &side2, BOARDING::boarding.capture_roll_random_bonus);
                if (side1.round_killed_unit_type > -1) {
                    attacker_marines--;
                }
                if (side2.round_killed_unit_type > -1) {
                    defender_marines_current--;
                }
                if (defender_marines_current <= 0) break;
            }
        }

        int16_t attacker_marines_lost = attacker_marines_start - attacker_marines;
        int16_t defender_marines_lost = defender_marines_start - defender_marines_current;

        char tmp_buf[80];
        char header_buf[80];
        char msg_buf[500];

        KEN::Ken_Get_Text_Message(owner, 0x30, tmp_buf, sizeof(tmp_buf));
        strlcpy(header_buf, tmp_buf, sizeof(header_buf));
        strlcat(header_buf, defender->name, sizeof(header_buf));

        FMTPARA::Set_Paragraph_Sint_Pointer(0, &attacker_marines_start);
        FMTPARA::Set_Paragraph_Sint_Pointer(1, &attacker_marines_lost);
        FMTPARA::Set_Paragraph_Sint_Pointer(2, &attacker_marines);
        FMTPARA::Set_Paragraph_Sint_Pointer(3, &defender_marines_start);
        FMTPARA::Set_Paragraph_Sint_Pointer(4, &defender_marines_lost);
        FMTPARA::Set_Paragraph_Sint_Pointer(5, &defender_marines_current);
        FMTPARA::Set_Paragraph_Sint_Pointer(6, &side1.unit_strengths[1]);
        FMTPARA::Set_Paragraph_Sint_Pointer(7, &side2.unit_strengths[1]);

        // fmtpara 0x1A + '2' switches the paragraph to centered alignment.
        strlcpy(msg_buf, "\0322", sizeof(msg_buf));
        KEN::Ken_Get_Text_Message(owner, 0x5C, tmp_buf, sizeof(tmp_buf));
        strlcat(msg_buf, tmp_buf, sizeof(msg_buf));
        // fmtpara 0x18 + 'B' inserts paragraph variable 6, and \aX175. moves the text cursor horizontally.
        strlcat(msg_buf, "\030B6\aX175.", sizeof(msg_buf));
        KEN::Ken_Get_Text_Message(owner, 0x5D, tmp_buf, sizeof(tmp_buf));
        strlcat(msg_buf, tmp_buf, sizeof(msg_buf));
        KEN::Ken_Get_Text_Message(owner, 0x64, tmp_buf, sizeof(tmp_buf));
        // fmtpara 0x18 + 'B' inserts variables 7, 0, 3, and 1, while the alignment codes and
        // \aX cursor moves lay out the boarding-strength summary across centered columns.
        strlcat(msg_buf, "\030B7\n\0321\030B0\aX80.\0321\030B3\aX255.\0320\n\0321\030B1\aX80.\0320\aX82. ", sizeof(msg_buf));
        strlcat(msg_buf, tmp_buf, sizeof(msg_buf));
        // fmtpara right-aligns variable 4, then restores left alignment and advances the cursor.
        strlcat(msg_buf, "\0321\030B4\aX255.\0320\aX257. ", sizeof(msg_buf));
        strlcat(msg_buf, tmp_buf, sizeof(msg_buf));
        // fmtpara cursor moves place divider lines and the trailing summary fields before restoring centered alignment.
        strlcat(msg_buf, "\n\aX48.-------\aX223.-------\n\0321\030B2\aX80.\0321\030B5\aX255.\0320\n\n\0322", sizeof(msg_buf));

        bool is_timed = BOARDING::boarding.auto_close_results != 0;
        int16_t auto_combat_flag = (defender->owner == owner.Combat().attacking_faction) ? MOX::auto_combat_flag[0] : MOX::auto_combat_flag[1];

        if (BOARDING::boarding.auto_close_results == 0 &&
            auto_combat_flag == 0 && defender->owner.code < MAX_PLAYERS && world.players.at(factions::Player(defender->owner).id).objectives == PLAYER_OBJECTIVE_HUMAN) {
            is_timed = false;
        } else if (BOARDING::boarding.auto_close_results == 0 &&
            MOX::auto_combat == 0 && attacker->owner.code < MAX_PLAYERS && world.players.at(factions::Player(attacker->owner).id).objectives == PLAYER_OBJECTIVE_HUMAN) {
            is_timed = false;
        }

        int16_t result_msg_id;
        if (attacker_marines > 0) {
            int16_t captured_marines =
                attacker_marines - defender_marines_current;
            defender->marine_count = (int8_t)BOARDING::Captured_Marine_Count(owner.Combat(),
                *defender, captured_marines);
            Capture_Ship(owner, defender_idx, target_x, target_y);
            result_msg_id = (defender->unit_status == 0) ? 0x32 : 0x31;
        } else {
            defender->marine_count = (int8_t)defender_marines_current;
            result_msg_id = 0x33;
        }

        KEN::Ken_Get_Text_Message(owner, result_msg_id, tmp_buf, sizeof(tmp_buf));
        strlcat(msg_buf, tmp_buf, sizeof(msg_buf));

        int32_t sound_handle = ERICNET::Mox_Play_Sound(0x43);

        if (MOX::super_fast_flag == 0) {
            if (!is_timed) {
                TEXTBOX::Text_Box(owner, header_buf, msg_buf);
            } else {
                TEXTBOX::Timed_Text_Box(owner, header_buf, msg_buf, 54);
            }
        }

        sound::Fadeout_Sound(sound_handle, 10);
        CMBTDRW1::Refresh_Combat_Screen_Full(owner);
    }
} // namespace CMBTFIR2
