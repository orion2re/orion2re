#pragma once

#include <cstdint>

namespace game { struct s_combat_context; struct s_game_state; }
namespace CMBTAI { struct s_flyer_loadout; }
struct s_combat_data;

namespace CMBTFIR2 {
    struct s_combat_bonus {
        uint8_t battle_scanner_beam_offense;
        uint8_t scout_lab_fleet_beam_offense;
        uint8_t starbase_fleet_beam_offense;
        uint8_t battlestation_fleet_beam_offense;
        uint8_t starfortress_fleet_beam_offense;
        uint8_t inertial_stabilizer_beam_defense;
        uint8_t inertial_nullifier_beam_defense;
        uint8_t stealth_field_beam_defense;
        uint8_t cloaking_device_beam_defense;
        uint8_t phasing_cloak_beam_defense;
        uint8_t phasing_cloak_effective_turns;
        uint8_t displacement_device_beam_miss_percent;
        uint8_t displacement_device_affects_stellar_converter;
        uint8_t reflection_field_strength;
    };

    struct s_ship_explosion {
        uint8_t drive_damage_multiplier;
        uint8_t quantum_detonator_damage_multiplier;
    };

    struct s_quantum_detonator {
        uint8_t explode_chance;
    };

    struct s_defensive_fire_config {
        uint8_t initiative_enabled;
        uint8_t maximum_range;
        uint8_t alternate_enabled;
        uint8_t alternate_chance[8];
    };

    struct s_artemis_system_net {
        uint16_t random_total_damage;
        uint16_t minimum_total_damage;
        uint16_t counter;
        uint8_t single_hit_damage;
        uint8_t inherent_modifications;
        uint8_t trigger_chance[SHIP_SIZE_COUNT];
    };

    extern s_artemis_system_net artemis_system_net;
    extern s_combat_bonus combat_bonus;
    extern s_ship_explosion ship_explosion;
    extern s_quantum_detonator quantum_detonator;
    extern uint16_t systems_repair_percent;
    extern s_defensive_fire_config defensive_fire;
    extern bool satellite_racial_defense_bonus;
    extern bool lab_and_lore_against_antarans;

    /** Returns the helmsman combat bonus granted by the specified leader. */
    int16_t __cdecl Helmsman_Bonus(game::id_leader leader_idx);
    int16_t Helmsman_Bonus(const game::s_game_state& world, game::id_leader leader);

    inline int16_t Officer_Ship_Combat_Bonus(uint32_t skills, uint32_t basic, uint32_t advanced, int16_t level) {
        if (skills & basic) return static_cast<int16_t>((level + 1) * 5);
        if (skills & advanced) return static_cast<int16_t>((level + 1) * 15 / 2);
        return 0;
    }

    /** Returns the weaponry combat bonus granted by the specified leader. */
    int16_t __cdecl Weaponry_Bonus(game::id_leader leader_idx);
    int16_t Weaponry_Bonus(const game::s_game_state& world, game::id_leader leader);

    /** Returns the engineer repair bonus granted by the specified leader. */
    int16_t __cdecl Engineer_Bonus(game::id_leader leader_idx);
    int16_t Engineer_Bonus(const game::s_game_state& world, game::id_leader leader);

    /** Returns the fighter-pilot combat bonus granted by the specified leader. */
    int16_t __cdecl Fighter_Pilot_Bonus(game::id_leader leader_idx);

    /** Returns the galactic-lore combat bonus granted by the specified leader. */
    int16_t __cdecl Galactic_Lore_Bonus(game::id_leader leader_idx);
    int16_t Galactic_Lore_Bonus(const game::s_game_state& world, game::id_leader leader_idx);

    /** Recomputes ordnance bonuses for the current combat participants. */
    void __cdecl Set_Combat_Ordnance_Values();
    void Set_Combat_Ordnance_Values(const game::s_game_state& world, const game::s_combat_context& combat,
        int16_t (&ordnance)[15]);

    /** Returns the ordnance bonus granted by the specified leader. */
    int16_t __cdecl Leader_Ordnance_Bonus(game::id_leader leader_idx);
    int16_t Leader_Ordnance_Bonus(const game::s_game_state& world, game::id_leader leader);

    /** Returns the highest ordnance bonus among active ships owned by a player. */
    int16_t __cdecl Get_Fleet_Ordnance_Bonus(game::owner_slot owner);
    int16_t Get_Fleet_Ordnance_Bonus(const game::s_game_state& world, const game::s_combat_context& combat, game::owner_slot owner);

    /** Applies the Artemis Net effect to eligible combat units. */
    bool __cdecl Apply_Combat_Artemis_Net(char strategic);
    bool Apply_Strategic_Artemis_Net(game::s_game_state& world, game::s_combat_context& battle);

    /** Captures the synchronized random seed used by subsequent Artemis Net combats. */
    void __cdecl Save_Artemis_Random_Seed();

    int16_t __cdecl Used_Teleporter(int16_t ship_idx);

    void __cdecl Set_Teleporter_Used(int16_t ship_idx);

    void __cdecl Set_Boarded_Flag(int16_t ship_idx);

    int16_t __cdecl Commando_Bonus(game::id_leader leader_idx);

    int16_t __cdecl Get_Fleet_Commando_Bonus(game::owner_slot owner);

    int16_t __cdecl Crew_Boarding_Combat_Bonus(int16_t ship_idx);

    int16_t __cdecl Security_Bonus(game::id_leader leader_idx);

    int16_t __cdecl Get_Fleet_Security_Bonus(game::owner_slot owner);

    void __cdecl Select_Raid_Internal(int16_t ship_idx, int16_t* raid_type, int16_t* component_idx);

    int16_t __cdecl Get_Combat_Ship_Special_Id(int16_t ship_idx, int16_t occurrence);

    void __cdecl Resolve_Raid(int16_t attacker_idx, int16_t target_idx, int16_t* raiders);

    /** Resolves a boarding capture attempt between two combat ships. */
    void __cdecl Resolve_Capture(int16_t attacker_idx, int16_t defender_idx, int16_t attacker_marines, int16_t target_x, int16_t target_y);

    void __cdecl Capture_Ship(int16_t ship_idx, int16_t x, int16_t y);

    int16_t __cdecl Already_Boarded(int16_t ship_idx);

    void __cdecl Set_Combat_Ship_Done(int16_t ship_idx);

    int16_t __cdecl Max_Defensive_Fire_Range(int16_t ship_idx);
    int16_t Max_Defensive_Fire_Range(const game::s_game_state& world, const game::s_combat_context& combat, int16_t ship_idx);

    void __cdecl Init_Internal_Space(s_combat_data* ship);
    void Init_Internal_Space(s_combat_data& unit, int16_t hull_class);

    int32_t __cdecl Max_Total_Internal_Space(int16_t ship_idx);

    int32_t __cdecl Total_Internal_Space(int16_t ship_idx);
    int32_t Total_Internal_Space(const s_combat_data& ship);

    int16_t __cdecl Crew_Defense_Bonus(int16_t combat_idx);

    int16_t __cdecl Fleet_Defensive_Bonus(game::owner_slot owner, int16_t mode, int16_t* bonus_val_ptr);
    int16_t Fleet_Defensive_Bonus(const game::s_game_state& world, const game::s_combat_context& combat,
        game::owner_slot owner, int16_t mode, int16_t* bonus_val_ptr);

    int16_t __cdecl Fleet_Offensive_Bonus(game::owner_slot owner);
    int16_t Fleet_Offensive_Bonus(const game::s_game_state& world, const game::s_combat_context& combat, game::owner_slot owner);

    int16_t __cdecl Get_Fleet_Pilot_Bonus(game::owner_slot owner);
    int16_t Get_Fleet_Pilot_Bonus(const game::s_game_state& world, const game::s_combat_context& combat, game::owner_slot owner);

    int16_t __cdecl Ship_Specials_Defensive_Bonus(int16_t ship_idx, int16_t target_type, int16_t* field_bonus_out);

    int16_t __cdecl Ship_Specials_Offensive_Bonus(int16_t ship_idx);

    int16_t __cdecl Defensive_Combat_Bonus(int16_t combat_unit_idx, int16_t target_type);
    int16_t Defensive_Combat_Bonus(const game::s_game_state& world, const game::s_combat_context& combat,
        int16_t combat_unit_idx, int16_t target_type);

    int16_t __cdecl Offensive_Combat_Bonus(int16_t ship_idx);
    int16_t Offensive_Combat_Bonus(const game::s_game_state& world, const game::s_combat_context& combat, int16_t ship_idx);
    void Refresh_Combat_Ratings(const game::s_game_state& world, game::s_combat_context& combat, int16_t ship_idx);

    int16_t __cdecl Computer_Bonus(int16_t ship_idx);

    int16_t __cdecl Crew_Attack_Bonus(int16_t ship_idx);

    int16_t __cdecl Get_Fleet_Engineer_Bonus(game::owner_slot owner);

    void __cdecl Repair_Combat_Ship(int16_t ship_idx, int16_t amount);

    void __cdecl Clear_Internal_Space(s_combat_data* combat_data);

    int16_t __cdecl Being_Captured(int16_t ship_idx);

    int16_t __cdecl Combat_Ship_Done(int16_t ship_idx);

    void __cdecl Set_Capturing_Flag(int16_t unit_idx);

    /** Opens the boarding popup and returns the selected boarding action. */
    int16_t __cdecl Init_Boarding_Action(int16_t unit_idx, int16_t* boarding_choice_out);

    void __cdecl Defensive_Fire_Check(int16_t target_idx, int16_t target_x, int16_t target_y, int16_t dest_x, int16_t dest_y);
    struct s_defensive_fire_effects {
        bool (&is_dead)(const game::s_combat_context&, int16_t);
        int16_t (&range)(const game::s_combat_context&, int16_t attacker, int16_t target, int16_t x, int16_t y);
        int16_t (&expected_damage)(const game::s_game_state&, const game::s_combat_context&,
            int16_t attacker, int16_t slot, int16_t target, int16_t range);
        void (&fire)(game::s_game_state&, game::s_combat_context&, int16_t attacker, int16_t target, int16_t x, int16_t y);
    };
    void Defensive_Fire_Check(game::s_game_state& world, game::s_combat_context& combat, bool initiative,
        int16_t target_idx, int16_t target_x, int16_t target_y, const s_defensive_fire_effects& effects);

    void __cdecl Final_Fire(
        int16_t ship_idx,
        int16_t target_x,
        int16_t target_y,
        int16_t missile_idx,
        bool is_seeking);

    // Run the point-defense beam portion of final fire without presentation.
    void Final_Beam_Fire(game::s_game_state& world, game::s_combat_context& combat,
        int16_t ship_idx, int16_t missile_idx, int16_t offset_x, int16_t offset_y, bool seeking,
        bool in_nebula, const CMBTAI::s_flyer_loadout& loadout,
        void (&retarget)(game::s_combat_context&, int16_t));

    void __cdecl Kill_Crew(int16_t combat_data_idx, int16_t kill_count);
    void Kill_Crew(s_combat_data& ship, int16_t kill_count);

    void __cdecl Select_Internal(int16_t ship_idx, int16_t* hit_type, int16_t* target_idx, int16_t heavy_hit, int16_t direct_hit, int16_t armor_piercing, int16_t internal_only);
    void Select_Internal(game::s_game_state& world, const s_combat_data& ship,
        int16_t* hit_type, int16_t* target_idx, int16_t heavy_hit, int16_t direct_hit, int16_t armor_piercing, int16_t internal_only);

    void __cdecl Apply_Internal_Damage(int16_t target_ship_idx, int16_t* remaining_damage, int16_t sys_index, int16_t count, int16_t flag);
    struct s_tactical_damage_environment {
        int16_t in_nebula = 0;
        void (*clear_trace)() = nullptr;
    };
    s_tactical_damage_environment Live_Damage_Environment();
    void Apply_Internal_Damage(game::s_game_state& world, game::s_combat_context& combat,
        int16_t target_ship_idx, int16_t* remaining_damage, int16_t sys_index, int16_t count,
        int16_t flag, const s_tactical_damage_environment& environment);

    void __cdecl Clear_Capturing_Flag(int16_t ship_idx);

    int16_t __cdecl Damage_From_Ship_Exploding(int16_t ship_idx);
    int16_t Damage_From_Ship_Exploding(const s_combat_data& ship);
} // namespace CMBTFIR2