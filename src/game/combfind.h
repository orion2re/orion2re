#pragma once

#include <cstddef>
#include <span>

namespace AIDATA { struct s_state; }
namespace SERIAL { class Reader_; class Writer_; }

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
    struct s_combfind_star_has_player {
        int8_t ship_sizes[5];
        int8_t has_transport;
        int8_t has_player;
        int8_t colony_count;
        int16_t transport_count;
        int8_t transport_unk;
    };
    static_assert(alignof(s_combfind_star_has_player) >= alignof(int16_t));

    // Legacy combat presence packet: 11 bytes per roster slot and one nonplayer byte.
    inline constexpr std::size_t STAR_PLAYER_PRESENCE_WIRE_BYTES = 11;
    inline constexpr std::size_t STAR_PRESENCE_WIRE_BYTES = MAX_PLAYERS * STAR_PLAYER_PRESENCE_WIRE_BYTES + 1;

    struct s_star_presence {
        s_combfind_star_has_player players[MAX_PLAYERS]{};
        uint8_t nonplayer = 0;
    };

    struct s_battle_search {
        s_star_presence stars[MAX_STARS + 1];
        game::owner_bitmap pending[MAX_STARS + 1]{};
        int16_t battle_stars[MAX_STARS + 2];
        int16_t count = 0;
        int16_t current_row = -1; // The host's current combat presence, if selected.
    };

    // Resolve an already-won encounter. Off the live world, bombardment is strategic.
    bool Resolve_Automated_Colony_Victory(game::s_game_state& world, std::span<const game::id_ship> fleet,
        game::owner_slot attacker, game::id_colony colony, s_star_presence& presence, s_battle_results& results,
        const game::s_tech_grant_context& tech_grant);

    enum class e_colony_choice { stellar, bombing_result, invasion, mind_control };
    struct s_colony_target {
        game::id_colony colony;
        game::id_planet planet;
        game::id_star star;
        game::id_player defender;
    };
    bool Apply_Chosen_Colony_Outcome(game::s_game_state& world, s_colony_target target,
        game::id_player attacker, std::span<const game::id_ship> fleet, e_colony_choice choice,
        s_star_presence& presence, s_battle_results& results, const game::s_tech_grant_context& tech_grant);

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

    struct s_scheduled_encounter {
        game::s_star_destination destination;
        game::owner_slot attacker;
        game::owner_slot defender;
        game::id_colony colony;
        int8_t sneak_attack;
    };

    enum class e_search_progress { continue_search, stop_search };
    // Detached strategic search: human attackers are skipped. Stopping ends
    // encounter selection, but still runs retreat, discovery, and elimination.
    void Resolve_Automated_Battles(game::s_game_state& world, AIDATA::s_state& ai,
        const game::s_tech_grant_context& tech_grant);

    void __cdecl Process_Retreating_Ships();
    void Process_Retreating_Ships(game::s_game_state& world);

    bool Wandering_Monster_Retires(
        game::s_game_state& world, int8_t monster_type, bool amoeba_toxicized_colony = false);
    bool Wandering_Monster_Retires(
        int8_t monster_type, bool amoeba_toxicized_colony = false);

    bool Is_Star_Or_Antares_Location(int16_t location, int16_t star_count);

    game::id_star Closest_Other_Colony_Star(const game::s_game_state& state, game::id_player player, game::id_star source);


    void __cdecl Reset_One_Shot_System_Special(s_star_data* star);
    void Reset_One_Shot_System_Special(game::s_game_state& state, s_star_data& star);

    // Resolve discoveries from current orbital presence without running battles.
    void Resolve_System_Discoveries(game::s_game_state& state, const game::s_tech_grant_context& tech_grant);





    struct s_automated_target {
        game::owner_slot defender = game::NO_OWNER;
        game::id_colony colony = game::NO_COLONY;
        int8_t sneak_attack = 0;
    };

    // Select an automated attack at one location from current orbital presence.
    // May consume a sneak-attack order; does not start combat or prompt humans.
    s_automated_target Choose_Automated_Target(game::s_game_state& world, AIDATA::s_state& ai,
        game::s_star_destination destination, game::owner_slot attacker);

    bool Apply_Dragon_Bribe(game::s_game_state& world, game::id_player player, game::s_star_destination origin,
        game::s_star_destination destination);

    void Client_Combat_Loop(s_combfind_target& targets, s_star_presence* received_presence, s_battle_search* search = nullptr);

    void __cdecl Bomb_Results_Popups(s_battle_results* res);

    void __cdecl Strategic_Results_Popup(s_battle_results* battle_results);

    /**
     * Marks a defeated fleet to retreat or be destroyed when no colony can shelter it.
     * @param star_idx Star where combat ended.
     * @param player_idx Owner of the retreating fleet.
     * @param colony_idx Colony that can still anchor the fleet, or -1.
     */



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

    int8_t __cdecl AI_Can_Retreat(game::id_player player, game::id_colony excluded_colony_idx);


    game::owner_slot Pick_Attacker_At_Star(game::s_star_destination destination,
        std::span<const game::owner_bitmap, MAX_STARS + 1> pending);
    game::owner_slot Pick_Attacker_At_Star(game::s_game_state& world, game::s_star_destination destination,
        std::span<const game::owner_bitmap, MAX_STARS + 1> pending);


    void Decode_Star_Player_Presence(SERIAL::Reader_* reader, s_star_presence* presence);

    int32_t __cdecl Do_Bombardment(game::owner_slot attacker, game::id_colony colony_idx);



    void __cdecl GNN_Reports_Combat(game::owner_slot first, game::owner_slot second);


    /** Advances multiplayer combat synchronization state. */
    void Do_Net_Combat_Update(s_battle_search& search, s_combfind_target& targets);

    void Send_Star_Player_Presence(SERIAL::Writer_* writer, const s_star_presence& presence);
} // namespace COMBFIND
