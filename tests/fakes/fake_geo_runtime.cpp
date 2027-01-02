#include "pch.h"

#include <cstring>

namespace test_geo_runtime {
    void Reset_() {
        std::memset(MOX::nebula_pict_seg, 0, sizeof(MOX::nebula_pict_seg));
    }

    void Set_Nebula_Picture_(int type, s_animation_header* animation) {
        MOX::nebula_pict_seg[type][3] = animation;
    }
}