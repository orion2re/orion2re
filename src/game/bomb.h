#pragma once

namespace BOMB {
    extern bool capitol_can_be_bombed;

    enum class e_planetary_impact { comet, earthquake, industrial_accident };

    // Damage only; callers retain their existing colony-removal and reporting policy.
    s_combat_bomb_result Apply_Planetary_Impact(game::s_game_state& state, game::id_colony colony,
        e_planetary_impact impact);

    /**
     * Handles any officer tied to a colony that is being removed.
     * @param state State containing the colony's planet and assigned leader.
     * @param colony_id Colony that is being lost.
     * @return Killed leader index, or -1 if no leader was killed.
     */
    game::id_leader __cdecl Handle_Leader_At_Lost_Colony(game::s_game_state& state, game::id_colony colony_id);

    /**
     * Removes a colony and updates related star, message, and homeworld state.
     * @param state State containing the colony's planet and assigned leader.
     * @param colony_id Colony to destroy.
     * @param capturing_player Player that captured the colony, or -1 if it was only destroyed.
     */
    void __cdecl Destroy_Colony(game::s_game_state& state, game::id_colony colony_id, int32_t capturing_player);

    /**
     * Applies one bomb-hit outcome against a colony.
     * @param colony Colony receiving the hit.
     * @param bomb_result Accumulator for combat damage results.
     * @param available_bomb_strength Remaining bomb strength available for this hit.
     * @return Hit strength consumed, or 0 if no damage can be applied.
     */
    int32_t __cdecl Resolve_Bomb_Hit(s_colony* colony, s_combat_bomb_result* bomb_result, int32_t available_bomb_strength);
    int32_t Resolve_Bomb_Hit(game::s_game_state& state, s_colony* colony, s_combat_bomb_result* result, int32_t strength);

    /**
     * Applies one biological attack hit against a colony.
     * @param colony Colony receiving the hit.
     * @param bomb_result Accumulator for combat damage results.
     */
    void __cdecl Resolve_Biological_Hit(s_colony* colony, s_combat_bomb_result* bomb_result);
    void Resolve_Biological_Hit(game::s_game_state& state, s_colony* colony, s_combat_bomb_result* result);

    /**
     * Resolves all pending bomb and bio hits stored in a combat result.
     * @param bomb_result Combat result that tracks remaining hits and inflicted damage.
     */
    void __cdecl Apply_Bomb_Hits(s_combat_bomb_result* bomb_result);
    void Apply_Bomb_Hits(game::s_game_state& state, s_combat_bomb_result& result);
} // namespace BOMB