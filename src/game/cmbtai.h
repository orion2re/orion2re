#pragma once
#include <cstdint>

struct s_combat_data;
struct s_missile;

namespace CMBTAI {
    extern uint8_t ships_without_ammo_stay;
    extern uint8_t human_fleet_auto_retreat;

    /** Returns the AI combat posture for the specified player. */
    int8_t Get_Player_Mode(game::s_game& game_owner, game::owner_slot owner);

    /** Checks whether the specified player should retreat from tactical combat. */
    int16_t Retreat_Check(game::s_combat_context& combat_state, const game::s_game_state& world, game::owner_slot owner);

    /** Returns the effective per-shot damage value used by AI weapon scoring. */
    int16_t __cdecl Get_Effective_Weapon_Damage(game::s_combat_context& combat_state, int16_t ship_idx, int16_t slot_idx);

    /** Returns the total remaining survivability score for a combat unit. */
    int32_t Get_Total_Hits(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t ship_idx);

    /** Estimates total missile pressure for a player and reports leftover beam strength. */
    int16_t Get_Effective_Missile_Strength(game::s_game& game_owner, game::owner_slot owner, int16_t* beam_strength);

    /** Estimates how many missiles a point-defense weapon can remove from a volley. */
    int16_t Average_Missile_Kills(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t ship_idx, int16_t weapon_slot_idx, int16_t missile_count, int16_t missile_type, int16_t* remaining_pd_count, int16_t missile_idx);

    int16_t Get_Long_Range_Beam_Strength(game::s_game& game_owner, game::owner_slot owner);

    int16_t Get_Effective_Beam_Strength(game::s_game& game_owner, game::owner_slot owner);

    void Toggle_Auto_Combat_Flags(game::s_game& owner);

    void Do_Auto_Ship_Turn(game::s_game& owner);

    int16_t __cdecl Is_Ship_Out_Of_Ammo(game::s_combat_context& combat_state, int16_t ship_idx);

    int16_t __cdecl Check_For_Launched_Fighters(game::s_combat_context& combat_state, int16_t source_unit_idx);

    void __cdecl Release_Smallest_Ship_From_Stasis(game::s_combat_context& combat_state, game::owner_slot owner);

    int16_t Ai_Stasis_Check(game::s_combat_context& combat_state, const game::s_game_state& world, game::owner_slot owner);

    int16_t Select_Ship_To_Target(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t ship_idx);

    int32_t Target_Ship_Value(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t attacker_idx, int16_t target_idx, int16_t distance_flag);

    int16_t Missile_Overkill_Check(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t target_idx);

    int16_t Choose_Target(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t ship_idx);

    int8_t Combat_Ship_Class(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t ship_idx, int16_t target_idx);

    int16_t Auto_Move_Ship(game::s_game& owner, int16_t ship_idx, int16_t target_idx);

    bool Does_Ship_Have_Missiles_Incoming(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t ship_idx);

    /** Selects the best current target, preferring either ships or missiles by score. */
    int16_t Get_Current_Target(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t ship_idx, int16_t reference_target_idx);

    int16_t Boarding_Action_Type(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t attacker_idx, int16_t target_idx);

    void Resolve_Ai_Boarding(game::s_game& owner, int16_t attacker_idx, int16_t target_idx, int16_t action_type);

    int16_t __cdecl Is_Ship_Targeted_By_Missile(game::s_combat_context& combat_state, int16_t ship_idx);

    void Crystal_Control(game::s_game& owner, int16_t ship_idx);

    int8_t Ai_Self_Destruct_Check(game::s_combat_context& combat_state, game::s_game_state& world, int16_t ship_idx);

    /** Returns ship edge-to-edge distance in tactical squares. */
    int16_t Range_To_Ship_Squares(const game::s_game_state& world, const game::s_combat_context& combat,
        int16_t ship1_idx, int16_t ship2_idx);

    int16_t Range_To_Ship(const game::s_game_state& world, const game::s_combat_context& combat, int16_t ship1_idx, int16_t ship2_idx);

    int16_t Range_To_XY(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t ship_idx, int16_t target_x_px, int16_t target_y_px);
    int16_t Range_To_XY_With_Offset(const s_combat_data& ship, int16_t target_x_px, int16_t target_y_px,
        int16_t offset_x_px, int16_t offset_y_px);

    /** Returns corner-origin ship-to-point distance in legacy tactical range units. */
    int16_t __cdecl Range_To_XY_From_Corner(game::s_combat_context& combat_state, int16_t ship_idx, int16_t target_x_px, int16_t target_y_px);

    int16_t Range_To_Missile(const game::s_game_state& world, const game::s_combat_context& combat,
        int16_t unit_idx, int16_t missile_idx);

    int16_t Will_Missile_Do_Damage(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t target_idx, int16_t missile_idx);
    struct s_flyer_loadout {
        const int16_t (&ordnance)[15];
        const int16_t (&fighter_beams)[9];
        const int16_t (&fighter_bombs)[9];
    };
    bool Missile_Can_Damage_Unit(const s_combat_data& target, const s_missile& missile,
        bool is_planet, bool planet_has_defenses, bool in_nebula, const s_flyer_loadout& loadout);

    bool Safe_To_Fire_Sphere_Weapon(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t source_ship_idx);

    /** Scores a missile target for interception priority. */
    int32_t Target_Missile_Value(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t unit_idx, int32_t missile_idx, int16_t range_sensitive);

    extern int16_t fleet_target;

    /** Returns the best missile target and writes its priority score. */
    int16_t Get_Current_Missile_Target(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t unit_idx, int32_t* value_out);

    /** Returns the best ship target and writes its priority score. */
    int16_t Get_Current_Ship_Target(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t current_ship_idx, int16_t reference_target_idx, int32_t* out_value);

    int32_t Expected_Beam_Bomb_Damage(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t attacker_idx, int16_t weapon_slot, int16_t target_idx, int16_t count, int16_t distance, int16_t target_type_flag);

    /** Estimates the damage a missile volley is expected to inflict on a target ship. */
    int16_t Expected_Missile_Damage(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t target_ship_idx, int16_t weapon_id, int16_t weapon_count, uint16_t weapon_specials, game::owner_slot attacker);

    int16_t Expected_Weapon_Damage(game::s_combat_context& combat_state, const game::s_game_state& world, int16_t source_idx, int16_t weapon_slot, int16_t target_idx, int16_t target_type, int16_t range, bool use_actual_range = false);

    /** Tracks the best-scoring move coordinates found for the current AI move search. */
    int16_t __cdecl Evaluate_Possible_Move(int16_t score, int16_t move_x, int16_t move_y, int16_t move_type, int16_t* best_move_count, int16_t* best_move_xs, int16_t* best_move_ys, int16_t best_score);

    int16_t __cdecl Convert_Ordinal_To_Msl_Type(int16_t ordinal);
} // namespace CMBTAI