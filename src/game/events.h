#pragma once
#include <cstdint>
#include <functional>
#include <optional>
#include "planning_context.h"
namespace game { struct s_game_state; struct s_tech_grant_context; }
namespace SHIPS { struct s_nonplayer_placement; }

struct s_colors;
struct s_mouse_list;
struct s_animation_header;
struct s_combat_bomb_result;

namespace EVENTS {
    game::s_planning_context Planning_Context_For(const game::s_game_state& world);
    // In keyed unstable-wormhole events, the otherwise unused amount tags Antares.
    inline constexpr int16_t UNSTABLE_WORMHOLE_ANTARES = 1;

    struct s_event_roll {
        uint32_t all_events;
        uint32_t lucky_player;
    };

    struct s_donation_bc {
        uint8_t turn_divisor;
        uint8_t multiplier;
        uint8_t base;
    };

    struct s_pirate_raid {
        uint8_t random_percent;
        uint8_t fixed_percent;
    };

    struct s_computer_virus {
        uint16_t random_research;
        uint8_t fixed_research;
    };

    struct s_supernova {
        uint16_t minimum_research_per_turn;
    };

    extern uint8_t current_event;
    extern s_animation_header* event_display_seg;
    extern MOX2::action_func_t jim_saved_autofunction;
    extern int8_t event_good_array[EVENT_COUNT];
    extern uint8_t force_event_type;
    extern uint8_t all_events_delay;
    extern uint8_t between_events_delay;
    extern uint16_t event_delay[EVENT_RANDOM_COUNT];
    extern s_event_roll event_roll;
    extern s_donation_bc donation_bc;
    extern s_pirate_raid pirate_raid;
    extern s_supernova supernova;
    extern s_computer_virus computer_virus;

    struct s_event_duration {
        uint8_t anomaly_min;
        uint8_t beast_min;
        uint8_t flux_min;
        uint8_t anomaly_chance;
        uint8_t beast_chance;
        uint8_t flux_chance;
    };

    extern s_event_duration duration;

    game::id_player __cdecl Get_Antaran_Victim();
    game::id_player Get_Antaran_Victim(game::s_game_state& state);
    void Init_Events(game::s_game_state& state, uint32_t stardate);
    int32_t __cdecl Event_Get_Fleet_Strength(game::id_player player_idx);

    int16_t Event_Check_Comet(const game::s_game_state& state, game::id_colony colony_id);

    int16_t Event_Check_Space_Anomaly(const game::s_game_state& state, game::id_colony colony_id);
    int16_t Event_Check_Space_Anomaly_At_Star(const game::s_game_state& state, int16_t star_idx);

    int16_t Event_Check_Population_Boom(const game::s_game_state& state, game::id_colony colony_id);
    int16_t Event_Check_Plague(const game::s_game_state& state, game::id_colony colony_id);

    int16_t Event_Check_Pirate_Activity(const game::s_game_state& state, game::id_player player_idx);
    int16_t Event_Check_Colony_Researching(const game::s_game_state& state, game::id_colony colony_id);

    int16_t Event_Check_Hyperspace_Flux(const game::s_game_state& state);

    void Event_Surrender(game::s_game_state& state, game::id_player player_idx, game::id_player target_id);

    int16_t Colony_Has_Event(const game::s_game_state& state, game::id_colony colony_id);

    /** Clears a monster target retained for all players in a hotseat report pass. */
    void __cdecl Clear_Deferred_Monster_Event_Target();

    bool __cdecl Player_Has_Bad_Event(game::id_player player_idx);

    void __cdecl Determine_Event();
    void Determine_Event(game::s_game_state& state, uint8_t forced_event = 0);

    struct s_event_effects {
        std::function<void(game::s_game_state&, int16_t, game::id_star)> spawn_monster;
        void (*attack_with_warp_beast)(game::s_game_state&, game::id_player);
    };

    void __cdecl Event_Twiddle();
    void Event_Twiddle(game::s_game_state& state, const game::s_tech_grant_context& tech_grant,
        const s_event_effects& effects);
    void Event_Twiddle(game::s_game_state& state, const game::s_tech_grant_context& tech_grant,
        const SHIPS::s_nonplayer_placement& placement);

    void __cdecl Update_Lucky_Players_Events();

    game::id_player __cdecl Determine_Lucky_Players_Events();

    /** Calculates a Donation event award for the given elapsed game turn. */
    int16_t __cdecl Donation_Amount(int32_t game_turn);

    /** Calculates a Pirate Raid loss from the selected player's treasury. */
    int16_t __cdecl Pirate_Raid_Amount(int32_t bc);

    /** Calculates the total research required to prevent a Supernova. */
    int16_t __cdecl Supernova_Research_Requirement(int16_t star_idx,
        int16_t turn_count);

    game::id_colony __cdecl Get_Event_Climate_Change_Colony(game::id_player player_idx);

    game::id_player __cdecl Pick_Random_Player_In_Contact(game::id_player player);

    game::id_ship __cdecl Pick_Random_Ship(game::id_player player);

    game::id_colony __cdecl Get_Event_Industrial_Accident_Colony(game::id_player player_idx);

    game::id_colony __cdecl Get_Event_Mineral_Depletion_Colony(game::id_player player_idx);
    game::id_colony __cdecl Get_Event_Mineral_Deposit_Colony(game::id_player player_idx);

    game::id_colony __cdecl Pick_Random_Colony_No_Capitol(game::id_player player_idx);

    game::id_colony __cdecl Pick_Random_Colony_No_Outpost(game::id_player player_idx);

    int16_t __cdecl Pick_Random_Star(game::id_player player_idx);

    int16_t __cdecl Star_Has_Event(int16_t star_idx);

    int16_t __cdecl Event_Pirate_Activity_Strength(int16_t star_idx);

    int16_t __cdecl Pick_Completely_Random_Star();

    void __cdecl Event_Check_Planet_Warning();

    void __cdecl Event_Check_General_Status();

    extern uint8_t event_status_flag;

    extern uint8_t* event_mouse_bitmap;

    extern char event_message[300];

    int16_t __cdecl Colony_Research_Points(game::id_colony colony_id);


    game::id_player __cdecl Get_Event_Victim(int8_t type);

    void Event_Orion_Discovered(game::s_game_state& state, game::id_player player_idx);
    void __cdecl Event_Race_Eliminated(game::id_player player_idx);
    void Event_Race_Eliminated(game::s_game_state& state, game::id_player player);
    int16_t Event_Check_Warp_Beast(const game::s_game_state& state);

    void Kill_All_Events_At_Colony(game::s_game_state& state, game::id_colony colony_id);

    bool __cdecl Check_For_Event_Message();

    /** Advances event processing and queues any reportable events for display. */
    void __cdecl Check_For_Event();

    /** Initializes the event-report screen state, music, and drawing hooks. */
    void __cdecl Start_Main_Event();

    extern s_colors event_normal_colors;

    extern s_mouse_list event_blank_mouse;

    /** Fades in the event screen and primes its animation and mouse buffers. */
    void __cdecl Event_Fade_In();

    /** Draws the current event illustration and formatted report text. */
    void __cdecl Draw_Event_Screen();

    // The numeric LBX substitutions can also be lookup indices, depending on the token.
    struct s_gnn_template_inputs {
        game::id_colony colony = game::NO_COLONY;
        game::id_planet planet = game::NO_PLANET;
        int16_t primary_value = 0;
        int16_t secondary_value = 0;
        game::id_player subject = game::NO_PLAYER;
        int16_t tech_field = 0;
        game::id_player named_player{0};
        int16_t leader_slot = 0;
        game::id_player other_race{0};
        int16_t star_row = 0;
        int16_t first_tech_app = 0;
        int16_t second_tech_app = 0;
    };

    void __cdecl Get_Event_Message(
        int16_t event_type,
        int16_t event_subtype,
        const s_gnn_template_inputs& text,
        char* out_str,
        uint32_t out_str_size);

    /** Runs the event-report input loop until the player dismisses the screen. */
    void __cdecl Drive_Event_Screen();

    /** Loads the event illustration for the specified event. */
    void __cdecl Load_Event_Picture(int16_t event_id);

    /** Prepares and presents the next pending event report. */
    struct s_event_ack {
        int16_t event;
        int8_t status;
        int32_t date;
        game::id_planet planet;
        game::id_star star;
    };
    struct s_event_report {
        int16_t subtype;
        s_gnn_template_inputs text;
        std::optional<s_event_ack> acknowledgment;
    };
    std::optional<s_event_report> Prepare_Event_Report(game::s_game_state& world, int16_t event_id);
    bool Acknowledge_Event_Report(game::s_game_state& world, const s_event_ack& acknowledgment);
    void __cdecl Setup_Next_Event(int16_t event_id);

    /** Reinitializes the event table after a full cleanup checkpoint. */
    void __cdecl Reset_Events();

    /**
     * Updates monster-event state after a monster move or resolution step.
     * @param monster_type Nonplayer monster ship type used to select the event slot.
     * @param target_id Target index for a location update, or -1 for a payload-only update.
     * @param player_idx_or_amount Player index for target updates, or amount for payload updates.
     */
    void Event_Monster_Update(game::s_game_state& state, game::owner_slot monster, game::id_planet target, game::owner_slot victor = game::NO_OWNER);
} // namespace EVENTS
