#pragma once

#include <cstdint>

namespace TEST_BUILD_QUEUE {
    extern int16_t rejected_product;
    extern int16_t next_ship;
    extern int colony_calculations;
    extern int player_calculations;

    void Reset_(game::s_game_state& world);
}