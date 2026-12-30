#include "pch.h"
#include "fleet_movement.h"

namespace HAROLD {
    bool __cdecl Player_Has_Visited(game::id_player player, int16_t star_idx) {
        return Player_Has_Visited(game::current_state, player, star_idx);
    }

    bool Player_Has_Visited(const game::s_game_state& state, game::id_player player, int16_t star_idx) {
        if (star_idx == game::ANTARES_POSITION) return state.antares_destination.visited.test(player);
        const auto star = state.stars.find(game::Star_Key_At_Slot(state, star_idx));
        return star != state.stars.end() && star->second.visited.test(player);
    }

    const char* __cdecl H_Message(int16_t id, int unused_save_slot, const s_save_game_description* unused_save_description) {
        size_t buffer_offset = 0;

        (void)unused_save_slot;
        (void)unused_save_description;

        if (id >= 0 && id < 397) {
            buffer_offset = MOX::h_string_ix[id];
        }

        return &MOX::h_strings[buffer_offset];
    }

    bool __cdecl Player_Is_Omniscient(game::id_player player) {
        return Player_Is_Omniscient(game::current_state, player);
    }

    bool Player_Is_Omniscient(const game::s_game_state& world, game::id_player player) {
        if (player.id >= MAX_PLAYERS) return false;
        const auto& record = world.players[player.id];
        return record.has_galactic_lore || record.traits[TRAIT_OMNISCIENCE] != 0;
    }

    int16_t __cdecl XY_To_Star_Id(int16_t x, int16_t y) {
        return XY_To_Star_Id(game::current_state, x, y);
    }

    int16_t XY_To_Star_Id(const game::s_game_state& state, int16_t x, int16_t y) {
        if (const auto star = game::Find_Star_At_Coordinates(state, x, y)) return game::Star_Row(state, *star);
        if (state.antares_destination.x == x && state.antares_destination.y == y) return game::ANTARES_POSITION;
        return -1;
    }

    int16_t N_Turns_To_Star(game::s_game_state& world, game::id_ship ship, game::s_star_destination destination) {
        const game::id_ship keys[] = {ship};
        s_ship_move_info move_info{};
        SHIPMOVE::Evaluate_Fleet_Move(world, keys, destination, &move_info);
        return move_info.moving ? move_info.turns_left : -1;
    }

} // namespace HAROLD
