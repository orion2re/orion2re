#include "pch.h"

namespace COMBFIND {
    void Bomb_Results_Popups(game::s_game& owner, s_battle_results* res) {
        if (res->outpost_destroyed_flag == 0) {
            if (res->info.planet_destroyed_flag == 0) {
                if (res->bomb.damage_occurred != 0) {
                    if (res->bomb.attacker.get().code == NONPLAYER_SHIP_TYPE_AMOEBA) {
                        ERIC::Play_Amoeba_Flic(owner);
                    }
                    COLBOMB::Colony_Bombing_Screen(owner, &res->bomb);
                }
            } else {
                ERIC::Play_Planetary_Destruction_Flic(owner);
                messed_up_fleet_palette = 1;
            }
        } else {
            TEXTBOX::Timed_Text_Box(owner,
                nullptr,
                outpost_destroyed_msg,
                confirm_battle_message_timeout);
        }

        if (res->info.attacker_invasion.unit_counts[1] != 0) {
            uint32_t seed = owner.world.random_seed;

            COLGCBT::Colony_Combat_Screen(
                owner,
                &res->info.attacker_invasion,
                &res->info.defender_invasion,
                res->info.ground_defense_strength,
                owner.world.planets.at(res->player_info.combat_planet_id.get()).colony_id);

            MULTPLAY::Load_Net_Next_Turn_Screen(owner, 1);
            owner.world.random_seed = seed;
        }

        if (res->info.is_mind_controlled != 0) {
            TEXTBOX::Timed_Text_Box(owner,
                nullptr,
                colony_seized_by_mind_control_msg,
                confirm_battle_message_timeout);
        }
    }
} // namespace COMBFIND
