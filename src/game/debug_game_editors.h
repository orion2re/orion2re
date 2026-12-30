#pragma once

struct s_ship_data;

namespace debug_game_editors {
    enum e_planet_operation_result {
        PLANET_OPERATION_OK,
        PLANET_OPERATION_INVALID_RELATION,
        PLANET_OPERATION_NO_FREE_ORBIT,
        PLANET_OPERATION_NO_CAPACITY,
        PLANET_OPERATION_NOT_DENSE_TAIL,
        PLANET_OPERATION_HAS_COLONY,
        PLANET_OPERATION_IS_REFERENCED,
        PLANET_OPERATION_NO_COLONY_CAPACITY,
    };

    e_planet_operation_result Add_Planet(game::s_game_state& world, int16_t star_index, int16_t orbit, game::id_planet* new_planet_index);
    e_planet_operation_result Duplicate_Planet(game::s_game_state& world,
        game::id_planet source_planet_index,
        int16_t target_star_index,
        int16_t orbit,
        game::id_planet* new_planet_index);
    e_planet_operation_result Delete_Planet(game::s_game_state& world, game::id_planet planet_index);
    const char* Planet_Operation_Message(e_planet_operation_result result);

    void Open_Star(const game::s_game_state& world, int16_t star_index);
    void Open_Planet(const game::s_game_state& world, game::id_planet planet_index);
    void Open_Ship(const game::s_game_state& world, game::id_ship ship);
    // Stores an already validated and merged edit. Returns NO_SHIP on failure.
    game::id_ship Store_Ship_Edit(game::s_game_state& world, game::id_ship key, s_ship_data merged);
    void Open_Colony(const game::s_game_state& world, game::id_colony colony_index);
    void Open_Player(const game::s_game_state& world, game::id_player player);
    void Open_Antaran(const game::s_game_state& world);
} // namespace debug_game_editors
