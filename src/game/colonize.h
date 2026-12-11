#pragma once
#include <cstdint>

namespace COLONIZE {
    extern uint8_t first_pop_to_production;

    // Allocates free colony slots to players based on pending colonization opportunities.
    void Allocate_New_Colony_Slots();
    // Rebuilds omitted reservations using the saved star priorities, without processing the turn.
    void Restore_Colony_Slot_Reservations();
    // Runs AI colonization for every active AI player.
    void __cdecl All_AI_Colonize();

    // Determines which player, if any, has colonization priority at each star.
    void Find_Colonize_Players();

    // Removes a colony's finished colony base, refunds half its cost and tells the owner in the
    // turn summary.
    void Scrap_Colony_Base(s_colony* colony);

    // Counts planets at a star that the specified player can colonize.
    int16_t Star_N_Colonizable_Planets_For_Player(s_star_data* star, int16_t player_idx);

    // Counts uncolonized planets at a star that are valid outpost targets.
    int16_t Star_N_Outpostable_Planets(s_star_data* star);

    // Counts uncolonized planets present at a star.
    int16_t Star_N_Uncolonized_Planets(s_star_data* star);

    // Performs colonization decisions for one AI player.
    void __cdecl AI_Colonize(int16_t player_idx);

    // Creates a new colony for the specified player on the target planet.
    void __cdecl Make_New_Colony(int16_t planet_idx, int16_t player_idx);
    // Creates either a colony or an outpost for the specified player on the target planet.
    void __cdecl Make_New_Colony_Or_Outpost(int16_t planet_idx, int16_t player_idx, int16_t is_outpost);
    // Creates a new outpost for the specified player on the target planet.
    void __cdecl Make_New_Outpost(int16_t planet_idx, int16_t player_idx);
} // namespace COLONIZE