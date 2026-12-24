#pragma once

#include <span>
#include <utility>

namespace COMBFIND {
    struct s_system_discovery_bc {
        uint8_t space_debris;
        uint8_t pirate_cache;
    };

    extern uint16_t confirm_battle_message_timeout;
    extern s_system_discovery_bc system_discovery_bc;
    extern uint32_t dragon_bribe_bc;
    extern bool monsters_stay;
    extern uint8_t monsters_stay_chance;

    extern uint8_t messed_up_fleet_palette;
    extern uint8_t in_net_update;
    struct s_star_presence {
        s_combfind_star_has_player players[MAX_PLAYERS]{};
        uint8_t nonplayer = 0;
    };

    struct s_combat_selection {
        s_combfind_target target{};
        s_star_presence* current_star = nullptr;
        int8_t (*attack_confirmed)[MAX_PLAYERS][MAX_PLAYERS] = nullptr;
    };

    class s_scoped_combat_selection {
        inline static s_combat_selection* active = nullptr;
        s_combat_selection* prior;

    public:
        explicit s_scoped_combat_selection(s_combat_selection& selection) : prior(std::exchange(active, &selection)) {}
        ~s_scoped_combat_selection() { active = prior; }
        s_scoped_combat_selection(const s_scoped_combat_selection&) = delete;
        s_scoped_combat_selection& operator=(const s_scoped_combat_selection&) = delete;

        static s_combat_selection* Get() { return active; }
    };
    extern char* research_treaty_msg;
    extern char* s_attacks_you_at_s_msg;
    extern char* outpost_destroyed_msg;
    extern char* combat_is_reported_between_s_and_s_msg;
    extern char* you_have_following_treaties_msg;
    extern char* receiving_tribute_msg;
    extern char* noncombat_ships_destroyed_msg;
    extern char* colony_seized_by_mind_control_msg;
    extern char* really_risk_war_msg;
    extern char* trade_treaty_msg;

    void __cdecl Search_For_Battles();

    void __cdecl Process_Retreating_Ships();
    void Process_Retreating_Ships(game::s_game_state& world);

    bool Wandering_Monster_Retires(
        game::s_game_state& world, int8_t monster_type, bool amoeba_toxicized_colony = false);
    bool Wandering_Monster_Retires(
        int8_t monster_type, bool amoeba_toxicized_colony = false);

    bool Is_Star_Or_Antares_Location(int16_t location, int16_t star_count);

    game::id_star Closest_Other_Colony_Star(const game::s_game_state& state, game::id_player player, game::id_star source);

    void __cdecl Pick_Star_And_Attacker(int16_t* star_idx, game::owner_slot* attacker);

    void __cdecl Reset_One_Shot_System_Special(s_star_data* star);
    void Reset_One_Shot_System_Special(game::s_game_state& state, s_star_data& star);

    // Resolve discoveries from current orbital presence without running battles.
    void Resolve_System_Discoveries(game::s_game_state& state, const game::s_tech_grant_context& tech_grant);


    void __cdecl Update_Player_Needs_To_Attack(int16_t star_idx, game::owner_slot first, game::owner_slot second);

    void Get_Local_Human_Target(game::s_star_destination destination, game::id_player player, game::owner_slot* target_owner, game::id_colony* target_colony);

    int8_t __cdecl Human_Confirms_Attack(game::id_player player, game::owner_slot target);

    void Get_AI_Target(game::s_star_destination destination, game::id_player player, game::owner_slot* target_owner, game::id_colony* target_colony, int8_t* is_sneak_attack);

    void __cdecl Get_Ship_Strength_Info(uint32_t* enemy_strength, uint32_t* player_strength, uint32_t* shield_strength, int16_t star_idx, game::id_player player);

    void __cdecl Get_Best_Colony_Target(
        uint32_t* enemy_fleet_space_str_arr,
        uint32_t* our_space_str_arr,
        uint32_t* our_ground_str_arr,
        int16_t star_idx,
        game::id_player player,
        uint32_t* best_score,
        game::id_colony* best_colony_idx,
        game::id_player preferred_owner);

    /**
     * Chooses a non-player combat target at a star.
     * @param star_idx Star containing the pending combat.
     * @param attacker_idx Non-player attacker identifier.
     * @param target_player_idx_out Receives the chosen ship-only defender, or -1.
     * @param target_colony_idx_out Receives the chosen colony target, or -1.
     */
    void Get_NPC_Target(game::s_star_destination destination, game::owner_slot attacker, game::owner_slot* target_owner, game::id_colony* target_colony);

    void __cdecl Do_Dragon_Bribe(game::id_player player, game::s_star_destination origin, game::s_star_destination destination);

    void __cdecl Client_Combat_Loop();

    void __cdecl Bomb_Results_Popups(s_battle_results* res);

    void __cdecl Strategic_Results_Popup(s_battle_results* battle_results);

    /**
     * Marks a defeated fleet to retreat or be destroyed when no colony can shelter it.
     * @param star_idx Star where combat ended.
     * @param player_idx Owner of the retreating fleet.
     * @param colony_idx Colony that can still anchor the fleet, or -1.
     */
    void __cdecl Determine_Retreat_Ships(int16_t star_idx, game::id_player player, game::id_colony colony_idx);

    void __cdecl Reset_Combat_Ships_At_Current_Star_Has_Player(game::id_player player);


    char* __cdecl Load_Combfind_Strings(char* strings_block);


    bool __cdecl Planet_Has_Splinter_Colony(s_planet_data* planet);

    game::id_colony __cdecl Target_Planet_To_Colony(game::id_planet planet_idx);

    game::id_planet __cdecl Target_Colony_To_Planet(game::id_colony colony_idx);

    /**
     * Resolves one combat and optionally fills a battle-results record.
     * @param destination Star key or the Antares destination.
     * @param attacker Attacking player or monster.
     * @param defender Defending player or monster, or NO_OWNER to derive from the colony.
     * @param planet_idx Defending planet, or NO_PLANET for ship-only combat.
     * @param result Receives battle results when non-null.
     * @param is_sneak_attack Nonzero when sneak-attack handling applies.
     */
    int16_t __cdecl Do_1_Combat(game::s_star_destination destination, game::owner_slot attacker, game::owner_slot defender, game::id_planet planet_idx, s_battle_results* result, int8_t is_sneak_attack);

    int8_t __cdecl AI_Can_Retreat(game::id_player player, game::id_colony excluded_colony_idx);

    int8_t __cdecl Some_Star_Player_Is_Busy(int16_t star_idx);

    game::owner_slot Pick_Attacker_At_Star(game::s_star_destination destination,
        std::span<const game::owner_bitmap, MAX_STARS + 1> pending);

    void __cdecl Collect_Targets_For_Combat(int16_t star_idx, game::owner_slot attacker);

    int8_t __cdecl Player_May_Attack_Player(game::owner_slot attacker, game::id_player target);

    void __cdecl Copy_Target_Info(s_combfind_target* src);

    void __cdecl Decode_Star_Player_Presence(NETPROTO::Packet_Reader_* reader, int16_t star_idx);

    int32_t __cdecl Do_Bombardment(game::owner_slot attacker, game::id_colony colony_idx);


    int32_t __cdecl N_Enemy_Stars_In_Range(game::id_player player, game::id_player enemy);

    int32_t __cdecl N_Enemy_Stars(game::id_player player);

    bool Player_Owns_Transports(game::id_player player, int16_t star_idx);

    void __cdecl GNN_Reports_Combat(game::owner_slot first, game::owner_slot second);

    void __cdecl Do_Nonhuman_Attack_Against_Human(game::id_player player);

    /** Advances multiplayer combat synchronization state. */
    void __cdecl Do_Net_Combat_Update(bool unused);

    void __cdecl Send_Star_Player_Presence(NETPROTO::Packet_Writer_* writer, int16_t star_idx);
} // namespace COMBFIND
