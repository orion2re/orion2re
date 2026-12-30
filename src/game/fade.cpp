#include "pch.h"

namespace fade {
    void Blinds_Fade(game::s_game& owner, int16_t x1, int16_t y1, int16_t x2, int16_t y2, int16_t step) {
        if (step < 1) {
            return;
        }

        video::Save_Refresh();
        video::Set_Refresh_Differential_No_Full();

        for (int16_t i = 0; i < step; ++i) {
            video::Clear_Scan_List();

            for (int16_t y = y1 + i; y <= y2; y += step) {
                setvesa::Add_Square_To_Scan_List(x1, y, x2, y);
            }

            platform::Toggle_Pages_Stub(owner);
        }

        video::Restore_Refresh();
    }
} // namespace fade