#pragma once

#include "game/ground_combat_rolls.h"
#include <span>
#include "object_ids.h"

namespace game {
    struct s_tech_grant_context;
    struct s_satellite_capture_state;
}

namespace invasion {
    extern uint8_t ground_commando_defender_x5;
    extern uint8_t ground_commando_attacker_x2;

    struct s_technology_capture_chance {
        uint16_t building_player;
        uint8_t building_ai;
        uint16_t population_player;
        uint8_t population_ai;
    };

    struct s_settings {
        s_technology_capture_chance technology_chance;
        s_ground_combat_roll_caps roll_random_bonus;
    };

    extern s_settings settings;

    struct s_troop_type {
        uint8_t tanks;
        int8_t militia;
        int8_t rebels;
    };

    struct s_troop_bonus {
        int8_t low_g;
        uint8_t subterranean;
        uint8_t security_stations;
        uint8_t anti_grav_harness;
        uint8_t personal_shield;
        uint8_t powered_armor;
        uint8_t battleoids;
        uint8_t high_g_hits;
        uint8_t powered_armor_hits;
        uint8_t battleoids_hits;
    };

    struct s_troop_rules {
        s_troop_type type;
        s_troop_bonus bonus;
    };

    extern s_troop_rules troop;

    /// Unloads transport ships into a colony until its infantry cap is reached.
    int Unload_Transports(game::s_game_state& state, s_colony& colony, std::span<const game::id_ship> transports);

    /// Returns the maximum infantry garrison the colony can support.
    int32_t Colony_Infantry_Limit(const game::s_game_state& state, const s_colony* colony);

    /// Computes player-wide ground combat modifiers for either the attacker or defender role.
    void Compute_Player_Ground_Combat_Bonuses(const game::s_game_state& world, game::owner_slot owner,
        s_invasion_player_bonuses* bonuses, int8_t is_defender, int16_t difficulty);

    /// Checks whether a colony triggers a rebellion this turn.
    void Check_Rebellion(game::s_game_state& state, game::id_colony colony_id, s_colony* colony,
        game::s_satellite_capture_state* satellites = nullptr);

    /// Returns the number of militia units a colony can field from its population.
    int __cdecl Colony_N_Militia(const s_colony* colony);

    /// Applies the best eligible officer bonus from the attacking ships.
    void Compute_Attacker_Officer_Bonus(const game::s_game_state& state, std::span<const game::id_ship> keys, s_invasion_player_bonuses* bonuses);

    /// Applies the defending colony officer bonus, if present.
    void Compute_Colony_Officer_Bonus(const game::s_game_state& state, const s_colony* colony, s_invasion_player_bonuses* bonuses);

    /// Transfers a colony to a new owner and records battle-result side effects.
    void Change_Colony_Ownership(game::s_game_state& state, game::id_colony colony_id, s_colony* colony,
        game::id_player new_owner, s_battle_results_info* results, const game::s_tech_grant_context* tech_grant,
        game::s_satellite_capture_state* satellites = nullptr);

    /// Updates colony population ownership flags after a capture.
    void Change_Pop_Ownership(game::s_game_state& state, game::id_colony colony_idx, game::id_player new_owner);

    /// Removes excess population entries until the colony satisfies race limits.
    void Enforce_Population_Limits_At_Colony(game::s_game_state& world, s_colony& colony);

    /// Runs rebellion checks across all active colonies.
    void Check_All_Rebellions(game::s_game_state& state, game::s_satellite_capture_state* satellites = nullptr);

    /// Advances the side's active troop type to the next available unit.
    void __cdecl Find_Troops(s_invasion_side_info* side_info);

    /// Reassigns a player's home planet after losing their current one.
    void __cdecl Assign_New_Home_Planet(game::s_game_state& state, game::id_player player, game::id_colony excluded_colony);

    /// Converts combat modifiers into per-unit ground combat strength and hit point values.
    void __cdecl Compute_Ground_Combat_Info(s_invasion_side_info* side, s_invasion_player_bonuses* own_mods, s_invasion_player_bonuses* opponent_mods);

    /// Builds attacker and defender combat state for a boarding action.
    void Get_Boarding_Info(const game::s_game_state& world, game::owner_slot attacker, int16_t attacker_unit_count, int16_t attacker_additional_modifier, game::owner_slot defender, int16_t defender_unit_count, int16_t defender_additional_modifier, s_invasion_side_info* side_a, s_invasion_side_info* side_b);

    /// Resolves one simultaneous round of ground combat.
    void Ground_Combat_Round(game::s_game_state& state, s_invasion_side_info* side1, s_invasion_side_info* side2, s_ground_combat_roll_caps roll_caps);

    /// Resolves ground combat until one side runs out of available troop types.
    void Resolve_Ground_Combat(game::s_game_state& state, s_invasion_side_info* side_a, s_invasion_side_info* side_b, s_ground_combat_roll_caps roll_caps);

    /// Returns the tank cap imposed by tank-barracks-style colony limits.
    int Colony_Tank_Barracks_Limit(const game::s_game_state& state, const s_colony* colony);

    /// Returns the maximum tank garrison the colony can support.
    int32_t Colony_Tank_Limit(const game::s_game_state& state, const s_colony* colony);

    /// Returns the infantry cap imposed by infantry-barracks-style colony limits.
    int16_t Colony_Infantry_Barracks_Limit(const game::s_game_state& state, const s_colony* colony);

    /// Builds attacker and defender combat state for a colony invasion.
    void Get_Invasion_Info(const game::s_game_state& state, game::id_player attacker,
        std::span<const game::id_ship> keys, game::id_colony colony_id,
        s_invasion_side_info* attacker_side, s_invasion_side_info* defender_side);

    /// Resolves a full colony invasion and applies the result.
    bool Invade(game::s_game_state& state, game::id_player attacker, std::span<const game::id_ship> keys,
        game::id_colony colony_id, s_battle_results_info& results, const game::s_tech_grant_context* tech_grant,
        game::s_satellite_capture_state* satellites = nullptr);

    /// Builds ground combat state for an existing colony garrison.
    void Compute_Colony_Ground_Combat_Info(const game::s_game_state& state, game::id_colony colony_id, const s_colony* colony, s_invasion_side_info* side_info, bool include_rebels);
} // namespace invasion
