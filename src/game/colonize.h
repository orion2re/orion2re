#pragma once
#include <cstdint>
#include "object_ids.h"

namespace game { struct s_game_state; }
struct s_ship_move_info;

namespace COLONIZE {
    extern uint8_t first_pop_to_production;

    // Allocates free colony slots to players based on pending colonization opportunities.
    void Allocate_New_Colony_Slots();
    void Allocate_New_Colony_Slots(game::s_game_state& state);
    // Runs AI colonization for every active AI player.
    void __cdecl All_AI_Colonize();
    void All_AI_Colonize(game::s_game_state& state);

    // Determines which player, if any, has colonization priority at each star.
    void Find_Colonize_Players();
    void Find_Colonize_Players(game::s_game_state& state);

    // Removes a colony's finished colony base, refunds half its cost and tells the owner in the
    // turn summary.
    void Scrap_Colony_Base(s_colony* colony);
    void Scrap_Colony_Base(game::s_game_state& world, s_colony& colony);

    // Counts planets at a star that the specified player can colonize.
    int16_t Star_N_Colonizable_Planets_For_Player(s_star_data* star, game::id_player player_idx);
    int16_t Star_N_Colonizable_Planets_For_Player(const game::s_game_state& world, const s_star_data& star, game::id_player player);

    // Counts uncolonized planets at a star that are valid outpost targets.
    int16_t Star_N_Outpostable_Planets(s_star_data* star);

    // Counts uncolonized planets present at a star.
    int16_t Star_N_Uncolonized_Planets(s_star_data* star);

    // Performs colonization decisions for one AI player.
    void __cdecl AI_Colonize(game::id_player player_idx);
    void AI_Colonize(game::s_game_state& state, game::id_player player);

    // Creates a new colony for the specified player on the target planet.
    bool __cdecl Make_New_Colony(game::id_planet planet_id, game::id_player player_idx);
    // Creates a new outpost for the specified player on the target planet.
    bool __cdecl Make_New_Outpost(game::id_planet planet_id, game::id_player player_idx);
    bool Found_Settlement(game::s_game_state& world, game::id_planet site, game::id_player player, bool outpost);
    bool Order_Settlement(game::s_game_state& world, game::id_ship key, game::id_planet site,
        game::id_player player, const s_ship_move_info& route);
    bool Found_From_Ship(game::id_ship key, game::id_star source, game::id_planet site, game::id_player player_idx, bool outpost);
    bool Found_From_Ship(game::s_game_state& state, game::id_ship key, game::id_star source, game::id_planet site, game::id_player player_idx, bool outpost);
    void Make_Debug_Colony(game::id_planet planet_id, game::id_player player_idx);
} // namespace COLONIZE
