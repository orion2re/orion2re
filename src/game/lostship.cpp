#include "pch.h"
#include "player_roster.h"

namespace lostship {
    void Mark_Out_Of_Range_Ships(game::s_game_state& state, game::id_player player) {
        if (!player_roster::Find(state, player)) return;
        SHIPMOVE::s_fuel_range_queries fuel_range(state);

        for (int row = 0; row < static_cast<int16_t>(state.ship_slots.size()); ++row) {
            if (state.ship_slots[row] == ::game::NO_SHIP) continue;
            auto& ship = ship_slots::At(state, row);
            if (ship.status != 0 || player == game::NO_PLAYER || ship.owner != factions::From_Player(player) ||
                ship.position.kind != game::e_ship_location::at_star ||
                ship.position.target != game::e_ship_target::star) continue;
            const auto star = state.stars.find(ship.position.star_id);
            if (star == state.stars.end()) continue;
            const auto reach = fuel_range.Reach(star->second, player);
            if (reach == SHIPMOVE::e_fuel_reach::outside || (reach == SHIPMOVE::e_fuel_reach::extended &&
                !struct_::Test_Bit_Field(ship.d.special_device_flags, SPECIAL_EXTENDED_FUEL_TANKS))) {
                ship.status = 9;
            }
        }
    }

    void Lose_Out_Of_Range_Ships(game::s_game& owner) {
        auto& state = owner.world;
        for (int slot = 0; slot < state.player_count; ++slot) {
            Mark_Out_Of_Range_Ships(state, game::id_player{static_cast<uint32_t>(slot)});
            COMBFIND::Process_Retreating_Ships(owner);
        }
    }
}
