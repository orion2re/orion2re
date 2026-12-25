#include "pch.h"

namespace aibomb {

    bool AI_Invasion_Will_Succeed(game::s_game_state& state, game::id_player attacker,
        std::span<const game::id_ship> ship_list, game::id_colony colony_id, int16_t incoming_transports) {
        if (attacker.id >= MAX_PLAYERS) return false;
        s_invasion_side_info invader;
        s_invasion_side_info defender;

        invasion::Get_Invasion_Info(state, attacker, ship_list, colony_id, &invader, &defender);

        if (incoming_transports > 0) {
            invader.current_troop_type_idx = UNIT_MARINES;
            invader.unit_counts[UNIT_MARINES] += incoming_transports * 4 - 2;
        }

        if (invader.unit_counts[UNIT_MARINES] > 0) {
            s_invasion_side_info backup_invader = invader;
            s_invasion_side_info backup_defender = defender;

            int32_t remaining_tries = 10;
            int32_t invader_wins = 0;

            do {
                if (invader_wins >= 7 || invader_wins + remaining_tries < 7) {
                    break;
                }

                remaining_tries--;

                invasion::Resolve_Ground_Combat(state, &invader, &defender, invasion::settings.roll_random_bonus);

                if ((uint8_t)invader.current_troop_type_idx < UNIT_COUNT) {
                    invader_wins++;
                }

                invader = backup_invader;
                defender = backup_defender;

            } while (remaining_tries > 0);

            return invader_wins >= 7;
        }

        return false;
    }

} // namespace aibomb