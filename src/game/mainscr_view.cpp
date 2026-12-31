#include "pch.h"

namespace MAINSCR {
    namespace {
        bool Is_Extended_Max_Map_View(const game::s_game_state& world) {
            return MAP_SCALE::Is_Extended_Max_Map_View_(
                std::ssize(world.stars),
                ORIGINAL_MAX_STARS,
                MOX::cur_map_scale,
                MOX::max_map_scale);
        }
    } // namespace

    s_mouse_list mouse_list_relocation[2] = {
        {2, 0, 0, 0, 639, 479},
        {18, 0, 22, 22, 526, 420},
    };

    void Show_Relocation_Confirmation(game::s_game& owner, int16_t target_star_idx, int16_t message_id, uint8_t* redraw) {
        const auto& world = owner.world;
        char unexplored_label[80];
        const char* destination;
        if (HAROLD::Player_Has_Visited(world, MOX::local_player, target_star_idx)) {
            destination = world.stars.at(game::Star_Key_At_Slot(world, target_star_idx)).name;
        } else {
            snprintf(unexplored_label, sizeof(unexplored_label), "(%s)", HAROLD::H_Message(HESTR_094_UNEXPLORED));
            destination = unexplored_label;
        }

        char message[256];
        snprintf(message, sizeof(message), HAROLD::H_Message(message_id), destination);
        HAROLD::User_Box(owner, redraw, message, 0);
    }

    static bool Use_Classic_Maximum_Galaxy_Display(const game::s_game_state& world) {
        return maximum_galaxy_display == MAXIMUM_GALAXY_DISPLAY_CLASSIC &&
            world.rules.galaxy_size == GALAXY_SIZE_MAXIMUM &&
            Is_Extended_Max_Map_View(world);
    }

    bool Use_Maximum_Galaxy_Overview(const game::s_game_state& world) {
        return Is_Extended_Max_Map_View(world) && !Use_Classic_Maximum_Galaxy_Display(world);
    }

    int16_t __cdecl Get_New_Paralax_XYs(int16_t target_map_x, int16_t target_map_y, int16_t scale) {
        int16_t dx = (static_cast<int32_t>(target_map_x) - MOX::cur_map_x) / scale;
        int16_t dy = (static_cast<int32_t>(target_map_y) - MOX::cur_map_y) / scale;

        int16_t near_x = MOX::near_star_x;
        int16_t mid_x = MOX::mid_star_x;
        int16_t far_x = MOX::far_star_x;

        if (target_map_x != MOX::cur_map_x) {
            // sign_x logic calculates -abs(dx)
            int16_t sign_x = (dx > 0) ? -1 : (dx < 0 ? 1 : 0);
            int16_t step_x = sign_x * dx;

            far_x -= step_x;
            mid_x -= 2 * step_x;
            near_x -= 4 * step_x;
        }

        int16_t near_y = MOX::near_star_y;
        int16_t mid_y = MOX::mid_star_y;
        int16_t far_y = MOX::far_star_y;

        if (target_map_y != MOX::cur_map_y) {
            // sign_y logic calculates -abs(dy)
            int16_t sign_y = (dy > 0) ? -1 : (dy < 0 ? 1 : 0);
            int16_t step_y = sign_y * dy;

            far_y -= step_y;
            mid_y -= 2 * step_y;
            near_y -= 4 * step_y;
        }

        // Apply screen wrap (640x480)
        if (near_x < 0) near_x += 640;
        if (near_y < 0) near_y += 480;
        if (mid_x < 0) mid_x += 640;
        if (mid_y < 0) mid_y += 480;
        if (far_x < 0) far_x += 640;
        if (far_y < 0) far_y += 480;

        MOX::near_star_x = near_x % 640;
        MOX::near_star_y = near_y % 480;
        MOX::mid_star_x = mid_x % 640;
        MOX::mid_star_y = mid_y % 480;
        MOX::far_star_x = far_x % 640;

        int16_t wrap_count_y = far_y / 480;
        MOX::far_star_y = far_y % 480;

        return wrap_count_y;
    }

    void Center_Map(const game::s_game_state& world, int16_t target_x, int16_t target_y) {
        int16_t old_x = MOX::cur_map_x;
        int16_t old_y = MOX::cur_map_y;

        // Calculate top-left corner based on centered target
        MOX::cur_map_x = MAP_SCALE::Clamp_Map_Offset_(target_x - HAROLD::Get_Up_Scaled_Value(253), world.geometry.max_x, HAROLD::Get_Up_Scaled_Value(506));
        MOX::cur_map_y = MAP_SCALE::Clamp_Map_Offset_(target_y - HAROLD::Get_Up_Scaled_Value(200), world.geometry.max_y, HAROLD::Get_Up_Scaled_Value(400));

        // If viewport position changed, update parallax offsets
        if (old_x != MOX::cur_map_x || old_y != MOX::cur_map_y) {
            MAINSCR::Get_New_Paralax_XYs((int16_t)old_x, (int16_t)old_y, 1);
        }

        MOX::draw_main_screen_to_back = 1;
    }
} // namespace MAINSCR
