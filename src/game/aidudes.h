#pragma once

#include <optional>

#include "aidata_state.h"

struct s_colony;

namespace aidudes {
    void Do_Blockaded_Colony(game::s_game_state& world, AIDATA::s_colony_assignment* info, int16_t difficulty);
    void Do_Unblockaded_Colony(game::s_game_state& world, AIDATA::s_colony_assignment* info, int16_t difficulty);
    void Make_First_Unassigned_Into_Farmer(game::s_game_state& world, AIDATA::s_colony_assignment* info, int16_t difficulty);

    struct s_ai_colony_context {
        game::id_player i_ai;
        s_player* p_ai;
        AIDATA::s_colony_workspace* work;
        game::s_game_state& world;
        int16_t difficulty;
        int16_t strategic_combat;
        int32_t stardate;
        int16_t combat_x;
    };

    struct s_population_sort_context {
        const game::s_game_state& world;
        const s_colony* colony;
        const AIDATA::s_colony_assignment* info = nullptr;
    };

    /**
     * Sorts colony-info entries so blockaded colonies are processed first.
     * @param a First colony-info entry.
     * @param b Second colony-info entry.
     */
    int __cdecl Sort_Colonies_Blockaded(void* context, const void* a, const void* b);

    /**
     * Collects the current AI player's owned, non-outpost colonies into the working lists.
     */
    void __cdecl Collect_AI_Colonies(s_ai_colony_context* ctx);

    /**
     * Clears build queues after a tech change when the colony is on a rebuild-eligible project.
     * @param force_clear Nonzero to force reevaluation immediately.
     */
    void __cdecl Clear_Build_Queues_If_New_Tech(s_ai_colony_context* ctx, bool force_clear);

    /**
     * Refreshes ships under construction so they use the current design template.
     */
    void Keep_Ship_Designs_Up_To_Date(game::s_game& owner, s_ai_colony_context* ctx);

    /**
     * Grants emergency freighters to an AI empire that is short on food logistics.
     * @param player_idx Player receiving the freighter check.
     */
    void Freighter_Cheat(game::s_game_state& world, int16_t difficulty, game::id_player player_idx);

    /**
     * Opportunistically upgrades eligible AI ships using the current refit tables.
     */
    void Do_Ship_Upgrade_Cheats(AIDATA::s_state& ai, game::s_game& owner, s_ai_colony_context* ctx);

    /**
     * Runs the colony-allocation passes after tax policy has already been chosen.
     */
    void Colony_AI_Given_Tax(AIDATA::s_state& ai, game::s_game& owner, s_ai_colony_context* ctx,
        std::optional<game::id_player> allocation_peer = std::nullopt);


    int __cdecl Sort_Pops_F_IR(void* context, const void* a, const void* b);


    int __cdecl F_IR_Worthiness(game::s_game_state& world, AIDATA::s_colony_assignment* info, s_colony_pop* flags);

    /**
     * Processes a blockaded colony's farmer and worker assignments.
     * @param colony_info Working colony-info record for the colony.
     */
    void __cdecl Do_Blockaded_Colony(game::s_game_state& world, AIDATA::s_colony_assignment* colony_info);

    /**
     * Processes an unblockaded colony's worker and researcher assignments.
     * @param info Working colony-info record for the colony.
     */
    void __cdecl Do_Unblockaded_Colony(game::s_game_state& world, AIDATA::s_colony_assignment* info);

    /**
     * Assigns required fixed colonists before the colony-specific AI pass runs.
     * @param colony_info Working colony-info record to populate.
     */
    void __cdecl Assign_Required_Colonists(game::s_game_state& world, AIDATA::s_colony_assignment* colony_info);

    void __cdecl Make_First_Unassigned_Into_Farmer(game::s_game_state& world, AIDATA::s_colony_assignment* info);

    int __cdecl Sort_Pops_Fixed(const void* a, const void* b);

    void __cdecl Compute_Max_Min_R_I_Worthiness(game::s_game_state& world, AIDATA::s_colony_assignment* info);

    int __cdecl Sort_Pops_FR_I(void* context, const void* a, const void* b);

    /**
     * Balances empire-wide worker and scientist assignments across unblockaded colonies.
     */
    void Assign_Additional_Research_Industry(game::s_game& owner, s_ai_colony_context* ctx);

    void __cdecl Grab_Scientist(game::s_game_state& world, AIDATA::s_colony_assignment* colony);

    void __cdecl Grab_Worker(game::s_game_state& world, AIDATA::s_colony_assignment* info);

    /**
     * Selects a shared emergency build project for colonies with open queues.
     * @param player_idx Player whose colonies are being updated.
     */
    void Assign_Empire_Building(AIDATA::s_state& ai, game::s_game& owner, int16_t difficulty, int16_t strategic_combat,
        int32_t stardate, int16_t combat_x, game::id_player player_idx, std::optional<game::id_player> allocation_peer = std::nullopt);

    /**
     * Revalidates researching colonies after assignment changes.
     */
    void Industry_Sanity_Check(game::s_game& owner, s_ai_colony_context* ctx);

    /**
     * Adds extra farmers until the empire's food and freighter shortages are resolved.
     */
    void Assign_Additional_Unblockaded_Farmers(game::s_game& owner, s_ai_colony_context* ctx);

    /**
     * Runs the full colony-AI pass for one player.
     * @param player_idx AI player index to process.
     */
    void Colony_AI(AIDATA::s_state& ai, game::s_game& owner, int16_t difficulty, int16_t strategic_combat,
        int32_t stardate, int16_t combat_x, game::id_player player_idx, std::optional<game::id_player> allocation_peer = std::nullopt);

    /**
     * Runs colony AI for every active player.
     */
    void All_Colony_AI(AIDATA::s_state& ai, game::s_game& owner, int16_t difficulty, int16_t strategic_combat,
        int32_t stardate, int16_t combat_x, std::optional<game::id_player> allocation_peer = std::nullopt);

    void Run_Colony_AI(game::s_game& owner, AIDATA::s_state& ai, int16_t combat_x,
        std::optional<game::id_player> allocation_peer = std::nullopt);

    /**
     * Lets the building AI finalize per-colony build choices after empire-wide decisions.
     */
    void __cdecl Assign_Buildings(AIDATA::t_colony_assessments& colony_assessments, AIDATA::t_star_assessments& star_assessments,
        const AIDATA::t_player_assessments& players, game::s_game_state& world, int16_t difficulty, const AIDATA::s_colony_workspace* work);

    int __cdecl Sort_Pops_R_I(void* context, const void* p1, const void* p2);
} // namespace aidudes
