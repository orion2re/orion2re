#pragma once

#include <cstdint>

#include "object_ids.h"
#include "unaligned.h"

#pragma pack(push, 1)
struct s_movable_box {
    int16_t index;
    int16_t id;
    int16_t height;
    int16_t width;
    int16_t x;
    int16_t y;
    int16_t active;
    int16_t drag_field;
    int16_t close_btn;
    int16_t window_field_id;
    int16_t unselected_width;
    int16_t unselected_height;
    int16_t content_offset_x;
    int16_t content_offset_y;
    unaligned::field<game::id_star> star_id = game::NO_STAR;

    bool operator==(const s_movable_box&) const = default;
};
#pragma pack(pop)

namespace game {
    struct s_map_presentation {
        s_movable_box moveable_box[5]{};
        int16_t moveable_box_order[5]{};
        int16_t cur_map_scale = 0;
        int16_t cur_map_x = 0;
        int16_t cur_map_y = 0;
        int16_t max_map_scale = 0;
        int16_t max_zoom_count = 0;
        uint8_t star_bg_index = 0;
        uint16_t fleet_icon_button_count = 0;

        bool operator==(const s_map_presentation&) const = default;
    };

    struct s_session_state {
        id_player local_player{0};
        int8_t game_type = 0; // Live execution mode, not a saved world's authority.
        uint16_t save_load_ui_lock_code = 0;
        s_map_presentation map;

        bool Is_Networked() const { return game_type == 2 || game_type == 3; }
        bool Save_Load_UI_Locked() const { return save_load_ui_lock_code != 0; }
        bool operator==(const s_session_state&) const = default;
    };

    inline s_session_state current_session;
}
