#include "pch.h"

namespace SCORE {
    s_hiscore* hi;

    static int16_t Get_Elimination_Score(int16_t player_count, const s_player& player, s_hiscore& score_record) {
        int16_t score = 0;
        score_record.num_opponents_defeated = 0;

        for (int16_t i = 0; i < player_count; ++i) {
            uint16_t defeated = player.player_defeated[i];
            if (defeated != 0) {
                score += 50;
                score_record.num_opponents_defeated++;
            }
        }

        return score;
    }

    static int32_t Get_Captured_Colonist_Score(const s_player& player, int16_t galaxy_size, s_hiscore& score_record) {
        int16_t captured_pop = player.captured_population;

        score_record.raw_captured_colonies = captured_pop;

        int32_t product = (int32_t)((uint32_t)(uint16_t)captured_pop * 2);

        return product / (int32_t)(Galaxy_Size_For_Classic_Rules_(galaxy_size) + 1);
    }

    static int16_t Get_Technology_Score(const s_player& player);
    static int16_t Get_Time_Score(const game::s_game_state& world, int16_t raw_population);

    void Calculate_Hi_Scores(const game::s_game_state& world, game::id_player player, s_hiscore& score) {
        score.player = player;
        const auto& record = world.players.at(player.id);
        score.score_elimination = Get_Elimination_Score(world.player_count, record, score);
        score.score_technology = Get_Technology_Score(record);
        score.score_antares = record.captured_antares != 0 ? (int16_t)victory_bonus.antares : 0;
        score.score_orion = record.captured_orion != 0 ? (int16_t)victory_bonus.orion : 0;
        score.score_council = record.won_council_vote != 0 ? (int16_t)victory_bonus.council : 0;
        score.score_captured_colonists = Get_Captured_Colonist_Score(record, world.rules.galaxy_size, score);
        score.raw_population = Get_Total_Population(world, player);
        score.score_population = score.raw_population;
        score.score_time = Get_Time_Score(world, score.raw_population);

        uint16_t raw_subtotal = (uint16_t)score.score_time;
        raw_subtotal = (uint16_t)(raw_subtotal + (uint16_t)score.score_antares);
        raw_subtotal = (uint16_t)(raw_subtotal + (uint16_t)score.score_council);
        raw_subtotal = (uint16_t)(raw_subtotal + (uint16_t)score.score_captured_colonists);
        raw_subtotal = (uint16_t)(raw_subtotal + (uint16_t)score.score_orion);
        raw_subtotal = (uint16_t)(raw_subtotal + (uint16_t)score.score_population);
        raw_subtotal = (uint16_t)(raw_subtotal + (uint16_t)score.score_technology);
        raw_subtotal = (uint16_t)(raw_subtotal + (uint16_t)score.score_elimination);
        score.score_raw_subtotal = (int16_t)raw_subtotal;

        score.score_modifier_pct = raceopt::Player_Score_Modifier(record);
        int32_t product = (int32_t)score.score_modifier_pct * (int32_t)score.score_raw_subtotal;
        score.score_final = (int16_t)((product + 50) / 100);
    }

    /**
     * Calculates the time-based score component.
     * The score depends on the galaxy size, the number of players, and the current stardate.
     * Returns 0 if the player has no population.
     */
    static int16_t Get_Time_Score(const game::s_game_state& world, int16_t raw_population) {
        int32_t time_score =
            ((Galaxy_Size_For_Classic_Rules_(world.rules.galaxy_size) + 5) *
                world.player_count * 20) -
            (int16_t)((uint16_t)world.stardate + 30536);

        return raw_population != 0 ? (int16_t)time_score : 0;
    }

    static int16_t Get_Technology_Score(const s_player& player) {
        int16_t tech_count = 0;
        int16_t hyper_tech_count = 0;

        // Count completed technology fields (value 3 indicates known/researched)
        for (int16_t i = 0; i < TECH_FIELD_COUNT; ++i) {
            if (player.tech_fields[i] == 3) {
                ++tech_count;
            }
        }

        // Count active hyper advanced technologies
        for (int16_t i = 0; i < 8; ++i) {
            if (player.hyper_advanced_tech[i] != 0) {
                ++hyper_tech_count;
            }
        }
        return (tech_count * 3) + (hyper_tech_count * 5);
    }

    int16_t Get_Total_Population(const game::s_game_state& world, game::id_player player) {
        int16_t total_pop = 0;

        for (const auto& [roster_id, roster_colony] : world.colonies) {
            if (roster_colony.owner == player) {
                // Assembly zero-extends the n_pops byte into CX before adding to AX
                total_pop += (uint8_t)roster_colony.n_pops;
            }
        }

        return total_pop;
    }

    int16_t Player_Score(const game::s_game_state& world, game::id_player player) {
        allocate::Push_Block(MOX::screen_seg);
        hi = (s_hiscore*)allocate::Allocate_Next_Block_Aligned(
            MOX::screen_seg, sizeof(s_hiscore), alignof(s_hiscore));
        memset(hi, 0, sizeof(s_hiscore));
        Calculate_Hi_Scores(world, player, *hi);
        allocate::Pop_Block(MOX::screen_seg);
        return hi->score_final;
    }
} // namespace SCORE
