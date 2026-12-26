#pragma once
#include <array>
#include <cstdint>
#include <span>
#include "object_ids.h"

struct s_player;
struct s_tech_app_data;
struct s_tech_field_data;

namespace newtech {
    struct s_competition_scores {
        std::array<int16_t, 12> categories{};
    };

    extern int32_t tech_research_level_values[30];

    struct s_ai_tech_priority {
        int16_t double_field_1;
        int16_t double_field_2;
        uint16_t double_application;
        uint16_t quintuple_application;
    };

    extern s_ai_tech_priority tech_priority;

    /**
     * Computes the best competitor field levels for the specified player.
     * @param player_id Player whose competition baseline is being prepared.
     */
    s_competition_scores Competition_Tech_Scores(game::id_player player_id);
    s_competition_scores Competition_Tech_Scores(const game::s_game_state& state, game::id_player player_id);

    /**
     * Calculates the AI desirability score for researching a specific technology application.
     * @param player_id Player whose research priorities are being evaluated.
     * @param tech_app_idx Technology application index to score.
     */
    int32_t __cdecl Calc_Tech_Value(game::id_player player_id, int16_t tech_app_idx);
    int32_t Calc_Tech_Value(game::id_player player_id, int16_t tech_app_idx, const s_competition_scores& scores);
    int32_t Calc_Tech_Value(const game::s_game_state& state, game::id_player player_id, int16_t tech_app_idx, const s_competition_scores& scores);

    /**
     * Checks whether the player's required gray-box tech fields are all fully researched.
     * @param player Player state to inspect.
     */
    int8_t __cdecl All_Gray_Boxes_Researched(const s_player* player);

    /** Randomly selects a fallback hyper-advanced technology application. */
    int32_t __cdecl Choose_Hyper_Advanced_Tech();
    int32_t Choose_Hyper_Advanced_Tech(game::s_game_state& world);

    /**
     * Chooses the next technology application for the player to research.
     * @param player_id Player whose available research choices are being evaluated.
     */
    int16_t __cdecl Choose_Tech_Application(game::id_player player_id);
    struct s_research_context {
        int16_t difficulty = 0;
        bool strategic_combat = false;
        int32_t stardate = 0;
        bool xenons_exist = false;
        const s_tech_app_data* applications = nullptr;
        const s_tech_field_data* fields = nullptr;
        std::span<const int8_t[2]> categories;
        const int32_t* level_values = nullptr;
        s_ai_tech_priority priorities{};
        const uint8_t* hypertech_thresholds = nullptr;
    };
    s_research_context Live_Research_Context(const game::s_game_state& world);
    int16_t Choose_Tech_Application(game::s_game_state& world, game::id_player player_id, const s_research_context& context);
} // namespace newtech
