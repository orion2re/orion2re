#include "pch.h"

#include <cstring>

namespace test_geo_runtime {
    void Reset_() {
        game::current_state.geometry = {};
        game::current_state.geometry.nebula_count = 1;
        std::memset(MOX::nebula_pict_seg, 0, sizeof(MOX::nebula_pict_seg));
    }

    s_nebula* Nebula_(int index) {
        return &game::current_state.geometry.nebulas[index];
    }

    void Set_Nebula_Picture_(int type, s_animation_header* animation) {
        MOX::nebula_pict_seg[type][3] = animation;
    }
}