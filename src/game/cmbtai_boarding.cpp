#include "pch.h"

namespace CMBTAI {
    int16_t Boarding_Action_Type(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t attacker_idx, int16_t target_idx) {
        s_invasion_side_info attacker_invasion;
        s_invasion_side_info target_invasion;
        int16_t result = 0;
        bool can_board = true;
        int16_t attacker_owner = combat_state.combat_data[attacker_idx].owner.code;

        if (target_idx == -1) {
            return 0;
        }

        int16_t dist = Range_To_Ship_Squares(world, combat_state, attacker_idx, target_idx);
        bool has_transporters = COMBINIT::Does_Combat_Ship_Have_Special(combat_state,
                                    attacker_idx, SPECIAL_TRANSPORTERS) != 0;
        int16_t reach = has_transporters
            ? BOARDING::board_range.transporters
            : BOARDING::board_range.normal;

        if (combat_state.combat_data[target_idx].owner.code > 8 ||
            attacker_owner > 8 ||
            !COMBAT1::Combat_Ship_Is_Functional(combat_state, target_idx) ||
            BOARDING::Filter_Boarding(world, combat_state, attacker_idx, target_idx) !=
                BOARDING::e_boarding_filter::allowed ||
            combat_state.combat_data[target_idx].special_status_flag == 4 ||
            CMBTFIR2::Already_Boarded(combat_state, attacker_idx) != 0 ||
            target_idx == 0 ||
            combat_state.combat_data[combat_state.cur_ship].owner == combat_state.combat_data[target_idx].owner ||
            dist > reach ||
            (!has_transporters && COMBAT1::Calc_Current_Speed(world, combat_state, target_idx) > 0) ||
            combat_state.combat_data[combat_state.cur_ship].marine_count == 0) {
            can_board = false;
        } else if (has_transporters) {
            const bool uses_transporters =
                dist > BOARDING::board_range.normal ||
                combat_state.combat_data[target_idx].current_speed > 0;
            if (uses_transporters) {
                int16_t bearing = CMBTDRW1::Relative_Bearing(world, combat_state, target_idx, attacker_idx);
                int16_t shield_idx = CMBTFIRE::Facing_Shield(bearing);
                if (combat_state.combat_data[target_idx].shield_arc_current[shield_idx] > 0 ||
                    COMBINIT::Does_Combat_Ship_Have_Special(combat_state,
                        target_idx, SPECIAL_HARD_SHIELDS) != 0 ||
                    (BOARDING::boarding.damper_survival_divisor == 0 &&
                        COMBINIT::Does_Combat_Ship_Have_Special(combat_state,
                            target_idx, SPECIAL_DAMPER_FIELD) != 0)) {
                    can_board = false;
                }
            }
        }

        if (can_board) {
            int16_t opp_player = (attacker_owner == combat_state.attacking_faction.code) ? combat_state.defending_faction.code : combat_state.attacking_faction.code;

            if (combat_state.attacking_faction.code < 9 && combat_state.defending_faction.code < 9 && CMBTFIR2::Already_Boarded(combat_state, attacker_idx) == 0) {
                if (attacker_owner == 8 /* Antarans */) {
                    result = 1;
                } else {
                    invasion::Get_Boarding_Info(world, game::owner_slot{static_cast<int>(attacker_owner)}, 1, 0, game::owner_slot{static_cast<int>(opp_player)}, 1, 0, &attacker_invasion, &target_invasion);

                    int16_t attacker_total = CMBTFIR2::Crew_Boarding_Combat_Bonus(combat_state, attacker_idx) +
                        CMBTFIR2::Get_Fleet_Commando_Bonus(combat_state, world, game::owner_slot{static_cast<int>(attacker_owner)}) +
                        attacker_invasion.unit_strengths[1];

                    int16_t target_total = CMBTFIR2::Crew_Boarding_Combat_Bonus(combat_state, target_idx) +
                        (COMBINIT::Does_Combat_Ship_Have_Special(combat_state, target_idx, SPECIAL_SECURITY_STATIONS)
                                ? invasion::troop.bonus.security_stations
                                : 0) +
                        CMBTFIR2::Get_Fleet_Commando_Bonus(combat_state, world, game::owner_slot{static_cast<int>(opp_player)}) +
                        CMBTFIR2::Get_Fleet_Security_Bonus(combat_state, world, game::owner_slot{static_cast<int>(opp_player)}) +
                        target_invasion.unit_strengths[1];

                    if (target_total - 20 < attacker_total) {
                        if (world.players[attacker_owner].traits[TRAIT_TELEPATHIC] != 0) {
                            result = 2;
                        } else {
                            result = 1;
                            if (combat_state.combat_data[target_idx].marine_count <= combat_state.combat_data[attacker_idx].marine_count &&
                                target_total - 10 < attacker_total) {
                                result = 2;
                            }
                        }
                    }
                }
            } else {
                result = 0;
            }
        }

        return result;
    }

    void Resolve_Ai_Boarding(game::s_game& owner, int16_t attacker_idx, int16_t target_idx, int16_t action_type) {
        if (action_type != 0) {
            int16_t dist = Range_To_Ship_Squares(owner.world, owner.Combat(), attacker_idx, target_idx);
            bool has_transporters = (COMBINIT::Does_Combat_Ship_Have_Special(owner.Combat(), attacker_idx, SPECIAL_TRANSPORTERS) == 1);
            const bool uses_transporters =
                has_transporters &&
                (dist > BOARDING::board_range.normal ||
                    owner.Combat().combat_data[target_idx].current_speed > 0);
            const bool damper_attrition =
                uses_transporters &&
                COMBINIT::Does_Combat_Ship_Have_Special(owner.Combat(),
                    target_idx, SPECIAL_DAMPER_FIELD) != 0;

            if (damper_attrition &&
                BOARDING::boarding.damper_survival_divisor == 0) {
                return;
            }

            s_combat_data* attacker = &owner.Combat().combat_data[attacker_idx];
            int16_t marines_to_send = (uint8_t)attacker->marine_count >> 1;
            if (marines_to_send == 0) {
                marines_to_send = 1;
            }
            attacker->marine_count -= (int8_t)marines_to_send;

            if (damper_attrition) {
                marines_to_send /=
                    BOARDING::boarding.damper_survival_divisor;
                if (marines_to_send < 1) {
                    action_type = 0;
                }
            }

            if (action_type == 1 /* RAID */) {
                CMBTFIR2::Set_Boarded_Flag(owner.Combat(), attacker_idx);
                CMBTFIR2::Resolve_Raid(owner, attacker_idx, target_idx, &marines_to_send);
                attacker->marine_count += (int8_t)marines_to_send;
            } else if (action_type == 2 /* CAPTURE */) {
                CMBTFIR2::Set_Boarded_Flag(owner.Combat(), attacker_idx);
                CMBTFIR2::Set_Capturing_Flag(owner.Combat(), target_idx);
                s_combat_data* target = &owner.Combat().combat_data[target_idx];
                CMBTFIR2::Resolve_Capture(owner, attacker_idx, target_idx, marines_to_send, target->x * 20, target->y * 20);
            }

            MOX::board_flag = 0;
            if (MOX::net_flag != 0) {
                NETMOX::Net_Debug_Log("Wait_Until_Net_Opponent_Finished: caller=%s:%d", __FILE__, __LINE__);
                CMBTMOV1::Wait_Until_Net_Opponent_Finished(owner, 1);
            }
        }
    }
} // namespace CMBTAI
