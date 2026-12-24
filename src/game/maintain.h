#pragma once

#include <span>

namespace game { struct s_game_state; }

namespace maintain {
    /// Destroys ships that were already marked for scrapping.
    void Make_Scrap_Ships_Dead(game::s_game_state& state);

    /// Scraps player assets until the maintenance deficit is resolved.
    /// @param player Player whose upkeep is being processed.
    void Player_Maintenance(game::s_game_state& state, game::id_player player);

    extern uint8_t ship_scrap_refund_percent;

    /// Returns the BC refund for scrapping a ship at an owned colony.
    /// @param ship Ship being evaluated for scrapping.
    int16_t Ship_Scrap_Value(const game::s_game_state& state, const s_ship_data& ship);

    extern uint8_t research_building_table[4];

    /// Scraps eligible ships until the player's deficit is resolved.
    /// @param player Player whose ships may be scrapped.
    /// @param at_colony_only Whether ships must be at an owned colony.
    /// @param restricted_mission Whether only a restricted set of missions is allowed.
    /// @param ship_type Ship class to target.
    void Kill_Ships(game::s_game_state& state, game::id_player player, bool at_colony_only, bool restricted_mission, int16_t ship_type,
        std::span<const int32_t, MAX_SHIPS> worths);
} // namespace maintain