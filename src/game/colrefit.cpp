#include "pch.h"

namespace COLREFIT {

    int16_t first_ship;
    int16_t slider_bar_position;
    int16_t fields[12];
    int16_t esc;
    int16_t scanned_ship_index = -1;
    s_animation_header* anims[4];
    int16_t scanned_ship_d_index = -1;
    int16_t lscanned_field = -1000;
    int16_t* g_ship_field_list_ptr;
    MOX2::action_func_t saved_autofunction;
    int16_t n_ships_in_list;
    s_scroll_state* g_scroll_ptr;

    namespace {
        std::vector<game::id_ship> refit_choices;
        game::id_ship refit_target = game::NO_SHIP;

        bool Can_List_Ship(const s_ship_data& ship) {
            return ship.owner.code == legacy_world::Encode_Player_Slot(MOX::local_player) && ship.status >= 0 && ship.status < 3 &&
                ship.position.kind == game::e_ship_location::at_star && ship.position.target == game::e_ship_target::star &&
                ship.position.star_id == MOX::screen_star_id && ship.d.ship_type == SHIP_TYPE_COMBAT;
        }

        s_ship_data* Find_Refit_Ship(game::s_game_state& world, game::id_ship key) {
            const auto ship_entry = world.ships.find(key);
            auto* ship = ship_entry == world.ships.end() ? nullptr : &ship_entry->second;
            return ship && Can_List_Ship(*ship) ? ship : nullptr;
        }

    }

    game::id_ship Choice_At(int slot) {
        return slot >= 0 && slot < std::ssize(refit_choices) ? refit_choices[slot] : game::NO_SHIP;
    }

    void __cdecl Update_First_Ship(int16_t* first_ship_ptr, int16_t* slider_pos_ptr) {
        int16_t rounded_ship_count = ((n_ships_in_list + 5) / 5) * 5;

        if (rounded_ship_count < 15) {
            *slider_pos_ptr = -1;
            *first_ship_ptr = 0;
            return;
        }

        if ((rounded_ship_count - *slider_pos_ptr) - *first_ship_ptr != 15) {
            COLONY::full_draw = 1;
            rounded_ship_count = (rounded_ship_count - *slider_pos_ptr) - 15;
            *first_ship_ptr = rounded_ship_count;
            *first_ship_ptr = (rounded_ship_count / 5) * 5;
            slider_bar_position = (((n_ships_in_list + 5) / 5) - 3) * 5 - first_ship;
        }
    }

    void Build_Ship_List(const game::s_game_state& state) {
        refit_choices.clear();
        int16_t rows[MAX_SHIPS];
        int16_t count = 0;
        for (int16_t row = 0; row < std::ssize(state.ship_slots); ++row) {
            if (state.ship_slots[row] == game::NO_SHIP) continue;
            const auto& ship = ship_slots::At(state, row);
            if (Can_List_Ship(ship)) rows[count++] = row;
        }
        SHIPSTAK::Sort_Combat_Ship_List(state, rows, count);
        for (int16_t i = 0; i < count; ++i) refit_choices.push_back(state.ship_slots[rows[i]]);
        n_ships_in_list = static_cast<int16_t>(refit_choices.size());
    }

    game::id_ship Colony_Refit_Popup(game::s_game& owner) {
        int16_t hovered_field_id;
        int16_t selected_field_id;
        s_scroll_state scroll_data = {0};
        int16_t ship_field_list[15];
        auto popup_result = game::NO_SHIP;

        selected_field_id = 0;

        g_scroll_ptr = &scroll_data;
        g_ship_field_list_ptr = ship_field_list;

        Build_Ship_List(owner.world);

        first_ship = 0;
        slider_bar_position = (((n_ships_in_list + 5) / 5) - 3) * 5;

        allocate::Push_Block(MOX::screen_seg);
        COLONY::Set_Colony_Font();

        esc = 0;

        Load_Refit_Ship_Anims();

        MOX2::Get_Auto_Function(&saved_autofunction);
        ::fields::Deactivate_Auto_Function();
        ::fields::Assign_Auto_Function(Draw_Refit_Popup, 1);

        ERICHELP::Set_Refit_Ship_Popup_Help_List();
        Add_Fields();

        graphics::Set_Window(0, 0, 0x27f, 0x1df);
        video::Clip_On();
        Draw_Refit_Popup(owner);
        video::Set_Refresh_Stencil();

        COLONY::full_draw = 1;

        do {
            selected_field_id = ::fields::Get_Input(owner);
            hovered_field_id = ::fields::Scan_Input();

            Draw_Refit_Popup(owner);

            popup_result = Evaluate_Input(owner, &selected_field_id, &hovered_field_id);

            RUSS::Mox_Sync_Update(owner);
        } while (esc == 0);

        ::fields::Clear_Fields();
        ::fields::Deactivate_Help_List();
        ::fields::Deactivate_Auto_Function();

        MOX2::Put_Auto_Function(&saved_autofunction);

        video::Copy_Back_To_Off();

        allocate::Pop_Block(MOX::screen_seg);
        video::Clip_Off();

        refit_choices.clear();
        return Find_Refit_Ship(owner.world, popup_result) ? popup_result : game::NO_SHIP;
    }

    int16_t Colony_Refit2_Popup(game::s_game& owner, game::id_ship key) {
        auto& world = owner.world;
        const auto* ship = Find_Refit_Ship(world, key);
        if (!ship) return -1;
        int16_t match_count = 0;
        int16_t selected_field_id = 0;
        int16_t hovered_field_id;
        for (int16_t design_idx = 0; design_idx < SHIP_SIZE_COUNT; ++design_idx) {
            if (world.players.at(MOX::local_player.id).ship_designs[design_idx].size == ship->d.size) {
                match_count++;
            }
        }

        if (match_count == 0) {
            return -2;
        }

        refit_target = key;
        allocate::Push_Block(MOX::screen_seg);
        COLONY::Set_Colony_Font();
        esc = 0;

        Load_Refit2_Ship_Anims();

        MOX2::Get_Auto_Function(&saved_autofunction);
        ::fields::Deactivate_Auto_Function();
        ::fields::Assign_Auto_Function(Draw_Refit2_Popup, 1);
        Do_Add2_Fields(world);

        graphics::Set_Window(0, 0, 0x27f, 0x1df);
        video::Clip_On();
        Draw_Refit2_Popup(owner);
        video::Set_Refresh_Stencil();
        COLONY::full_draw = 1;

        int16_t popup_result = 0;
        do {
            selected_field_id = ::fields::Get_Input(owner);
            hovered_field_id = ::fields::Scan_Input();
            Draw_Refit2_Popup(owner);
            popup_result = Evaluate2_Input(owner, key, &selected_field_id, &hovered_field_id);
            RUSS::Mox_Sync_Update(owner);
        } while (esc == 0);

        ::fields::Clear_Fields();
        ::fields::Deactivate_Help_List();
        ::fields::Deactivate_Auto_Function();
        MOX2::Put_Auto_Function(&saved_autofunction);

        video::Copy_Back_To_Off();
        allocate::Pop_Block(MOX::screen_seg);
        video::Clip_Off();

        refit_target = game::NO_SHIP;
        if (!Find_Refit_Ship(world, key)) {
            COLBLDG::Clear_Pending_Refit_Design();
            return -1;
        }
        return popup_result;
    }

    game::id_ship Evaluate_Input(game::s_game& owner, int16_t* selected_field_id, int16_t* hovered_field_id) {
        auto& world = owner.world;
        char text[500];

        COLREFIT::scanned_ship_index = -1;

        for (int16_t i = 0; i < 15; i++) {
            const auto key = Choice_At(first_ship + i);
            if (g_ship_field_list_ptr[i] != *selected_field_id) continue;
            auto* ship = Find_Refit_Ship(world, key);

            if (ship) {
                if (ship->d.picture_num == 44) {
                    GENDRAW::Message_Box(owner, ESTRINGS::E_Strings(0x23F));
                    COLONY::full_draw = 1;
                } else {
                    const auto colony = world.colonies.find(COLONY::screen_colony_id);
                    if (colony != world.colonies.end() && COLCALC::Colony_Can_Build_Product(world, &colony->second, game::Queued_Ship_Product(key))) {
                        if (ship->d.previous_owner.code == legacy_world::Encode_Player_Slot(MOX::local_player)) {
                            const auto officer = ship->officer_id;
                            if (officer == game::NO_LEADER) {
                                COLREFIT::esc = 1;
                                return key;
                            } else {
                                char* leader_name = OFFICER::Leader_Name(owner.world, leader_slots::Encode(officer), 0);
                                char* format_str = ESTRINGS::E_Strings(0x212);
                                snprintf(text, sizeof(text), format_str, leader_name);

                                const bool move_officer = GENDRAW::Do_Confirmation_Box(owner, text) != 0;
                                ship = Find_Refit_Ship(world, key);
                                COLREFIT::esc = 1;
                                if (!ship || ship->officer_id != officer || ship->d.previous_owner.code != legacy_world::Encode_Player_Slot(MOX::local_player)) {
                                    return game::NO_SHIP;
                                }
                                if (move_officer) {
                                    OFFICER::Move_Officer_To_Pool(owner, officer);
                                    ship->officer_id = game::NO_LEADER;
                                }
                                return key;
                            }
                        } else {
                            GENDRAW::Message_Box(owner, ESTRINGS::E_Strings(0x23D));
                            COLONY::full_draw = 1;
                        }
                    } else {
                        GENDRAW::Message_Box(owner, ESTRINGS::E_Strings(0x23E));
                        COLONY::full_draw = 1;
                    }
                }
            }
        }

        for (int16_t i = 0; i < 15; i++) {
            if (g_ship_field_list_ptr[i] == *hovered_field_id && Find_Refit_Ship(world, Choice_At(first_ship + i))) {
                ERIC::Pulsing_Box((i % 5) * 60 + 161, (i / 5) * 61 + 49, 55, 56, 1, 1, 2);
                COLREFIT::scanned_ship_index = COLREFIT::first_ship + i;
            }
        }

        int32_t next_page_ship_index = COLREFIT::first_ship + 15;
        if (*selected_field_id == fields[1] && Choice_At(next_page_ship_index) != game::NO_SHIP) {
            int32_t next_first = COLREFIT::first_ship + 5;
            if (next_first >= MAX_SHIPS) {
                next_first = MAX_SHIPS;
            }
            COLREFIT::first_ship = (int16_t)next_first;
            COLONY::full_draw = 1;
            COLREFIT::slider_bar_position = (((COLREFIT::n_ships_in_list + 5) / 5) - 3) * 5 - COLREFIT::first_ship;
            COLREFIT::Update_First_Ship(&COLREFIT::first_ship, &COLREFIT::slider_bar_position);
        }

        if (*selected_field_id == fields[2]) {
            int32_t next_first = COLREFIT::first_ship - 5;
            if (next_first <= 0) {
                next_first = 0;
            }
            COLREFIT::first_ship = (int16_t)next_first;
            COLREFIT::slider_bar_position = (((COLREFIT::n_ships_in_list + 5) / 5) - 3) * 5 - COLREFIT::first_ship;
            COLREFIT::Update_First_Ship(&COLREFIT::first_ship, &COLREFIT::slider_bar_position);
            COLONY::full_draw = 1;
        }

        if (*selected_field_id == fields[3]) {
            COLREFIT::esc = 1;
        }

        if (MOX::FULL_DRAW_SCREEN_FLAG != 0) {
            COLONY::full_draw = 1;
            MOX::FULL_DRAW_SCREEN_FLAG = 0;
        }

        return game::NO_SHIP;
    }

    void __cdecl Draw_Refit2_Popup(game::s_game& owner) {
        auto& world = owner.world;
        if (COLONY::full_draw == 0) {
            Draw_Ship_D_List(world);
        } else {
            COLONY::Set_Colony_Font();
            video::Set_Page_Off();
            MOX2::Execute_Auto_Function(owner, saved_autofunction);
            COLONY::full_draw = 1;
            animate::Draw(0x93, 6, anims[0]);
            Draw_Ship_D_List(world);
            video::Copy_Off_To_Back();
            COLONY::full_draw = 0;
        }

        if (scanned_ship_d_index != -1) {
            Show_Ship_Design(&world.players.at(MOX::local_player.id).ship_designs[scanned_ship_d_index]);
        }

        if (lscanned_field == fields[11]) {
            COLONY::Set_Colony_Font_To_Reg_Blue(4, 1);
            char* str = ESTRINGS::E_Strings(0x322);
            BILL::Squeeze_Formatted_Paragraph_Centered(0xA8, 0xF8, 0x131, 0xA9, str, 2);
        }
    }

    void __cdecl Draw_Refit_Popup(game::s_game& owner) {
        COLONY::full_draw = 1;
        if (COLONY::full_draw == 0) {
            Draw_Bar_Indicator();
            if (scanned_ship_index != -1) {
                Scan_Ship_Info(owner.world, Choice_At(scanned_ship_index));
            }
        } else {
            COLONY::Set_Colony_Font();
            video::Set_Page_Off();
            MOX2::Execute_Auto_Function(owner, saved_autofunction);
            COLONY::full_draw = 1;
            animate::Draw(0x93, 6, anims[0]);
            Draw_Bar_Indicator();
            Draw_Ship_List(owner.world);
            video::Copy_Off_To_Back();
            COLONY::full_draw = 0;

            if (scanned_ship_index != -1) {
                Scan_Ship_Info(owner.world, Choice_At(scanned_ship_index));
            }
        }
    }

    void __cdecl Load_Refit_Ship_Anims() {
        anims[0] = (s_animation_header*)farload::Far_Reload_Next("refitpup.LBX", 0, MOX::screen_seg);
        anims[2] = (s_animation_header*)farload::Far_Reload_Next("refitpup.LBX", 1, MOX::screen_seg);
        anims[1] = (s_animation_header*)farload::Far_Reload_Next("refitpup.LBX", 2, MOX::screen_seg);
        anims[3] = (s_animation_header*)farload::Far_Reload_Next("refitpup.LBX", 3, MOX::screen_seg);
    }

    void __cdecl Load_Refit2_Ship_Anims() {
        anims[0] = (s_animation_header*)farload::Far_Reload_Next("refitpup.LBX", 4, MOX::screen_seg);
        anims[2] = (s_animation_header*)farload::Far_Reload_Next("refitpup.LBX", 1, MOX::screen_seg);
        anims[1] = (s_animation_header*)farload::Far_Reload_Next("refitpup.LBX", 2, MOX::screen_seg);
        anims[3] = (s_animation_header*)farload::Far_Reload_Next("refitpup.LBX", 3, MOX::screen_seg);
    }

    void __cdecl Show_Ship_Design(s_ship_design* design) {
        char buffer[10000];
        STRBUILD::s_builder builder = STRBUILD::Init(buffer, sizeof(buffer));

        COLONY::Set_Colony_Font_To(1);
        COLBLDG::Build_Ship_Design_Info_Formatted_Paragraph(design, &builder);
        BILL::Squeeze_Print_Formatted_Paragraph(168, 248, 305, 169, buffer, 0);
    }

    void Do_Add2_Fields(game::s_game_state& world) {
        ::fields::Clear_Fields();
        Add2_Fields(world);
    }

    void __cdecl Add_Fields() {
        ::fields::Clear_Fields();
        Add_Ship_List_Fields();

        fields[1] = ::fields::Add_Button_Field(
            0x1D5, 0x197, ESTRINGS::E_Strings(0xC), anims[1], ESTRINGS::E_Strings(0x89), '(');

        fields[2] = ::fields::Add_Button_Field(
            0x1D4, 0x2E, ESTRINGS::E_Strings(0xC), anims[2], ESTRINGS::E_Strings(0xB), '(');

        fields[3] = ::fields::Add_Button_Field(
            0x112, 0x1B8, ESTRINGS::E_Strings(0xC), anims[3], ESTRINGS::E_Strings(0xC), '(');

        int16_t list_pages = (n_ships_in_list + 5) / 5;

        fields[4] = ::fields::Add_Scroll_Field(
            0x1D4, 0x45, 0, list_pages * 5, 0, (list_pages - 3) * 5, 0xB, 0x150, &slider_bar_position, ESTRINGS::E_Strings(0xC), 0);

        fields[0] = ::fields::Add_Hidden_Field(
            0, 0, 0x27F, 0x1DF, ESTRINGS::E_Strings(0xC), 0);
    }

    void __cdecl Add_Ship_List_Fields() {
        for (int16_t slot_idx = 0; slot_idx < 15; ++slot_idx) {
            if (Choice_At(slot_idx) == game::NO_SHIP) {
                g_ship_field_list_ptr[slot_idx] = -1000;
            } else {
                int32_t y_offset = (slot_idx / 5) * 61;
                int32_t x_offset = (slot_idx % 5) * 60;
                char* hotkey = ESTRINGS::E_Strings(12);

                g_ship_field_list_ptr[slot_idx] = ::fields::Add_Hidden_Field(
                    x_offset + 161,
                    y_offset + 49,
                    x_offset + 216,
                    y_offset + 105,
                    hotkey,
                    0);
            }
        }
    }

    void __cdecl Draw_Bar_Indicator() {
        Update_First_Ship(&first_ship, &slider_bar_position);

        if (n_ships_in_list >= 15) {
            int32_t y1 = (first_ship * 335) / n_ships_in_list + 69;
            int32_t y2 = ((first_ship + 15) * 335) / (((n_ships_in_list + 5) / 5) * 5) + 69;

            graphics::Fill(0x1d4, y1, 0x1de, y2, 0xe5);

            line::Line(0x1d4, y1, 0x1de, y1, 0xe6);
            line::Line(0x1d4, y1, 0x1d4, y2, 0xe6);
            line::Line(0x1de, y1, 0x1de, y2, 0xe4);
            line::Line(0x1d4, y2, 0x1de, y2, 0xe4);

            graphics::Dot(0x1d4, 0x45, 0x50);
            graphics::Dot(0x1de, 0x45, 0x50);
            graphics::Dot(0x1d4, 0x194, 0x50);
            graphics::Dot(0x1de, 0x194, 0x50);
        }
    }

    void Draw_Ship2(game::s_game_state& world, game::id_ship key, int16_t slot_idx) {
        const auto* ship = Find_Refit_Ship(world, key);
        if (!ship) return;
        int16_t y_offset = (slot_idx / 5) * 61;
        int16_t x_offset = (slot_idx % 5) * 60;

        COLONY::Remap_Draw_Ship_Centered(world, x_offset + 188, y_offset + 77, *ship);

        const auto colony = world.colonies.find(COLONY::screen_colony_id);
        if (colony == world.colonies.end() || !COLCALC::Colony_Can_Build_Product(world, &colony->second, game::Queued_Ship_Product(key))) {
            COLONY::Set_Colony_Font_To_Red(1, 1);
            char* text = ESTRINGS::E_Strings(0x18B);
            BILL::Squeeze_Paragraph_Centered(x_offset + 161, y_offset + 49, 55, 56, text, 2);
            return;
        }

        if (ship->d.previous_owner.code != legacy_world::Encode_Player_Slot(MOX::local_player)) {
            COLONY::Set_Colony_Font_To_Red(1, 1);
            char* text = ESTRINGS::E_Strings(0xD8);
            BILL::Squeeze_Paragraph_Centered(x_offset + 161, y_offset + 49, 55, 56, text, 2);
            return;
        }

        if (ship->d.picture_num == 44) {
            COLONY::Set_Colony_Font_To_Red(1, 1);
            char* text = ESTRINGS::E_Strings(0x16A);
            BILL::Squeeze_Paragraph_Centered(x_offset + 161, y_offset + 49, 55, 56, text, 2);
        }
    }

    void Scan_Ship_Info(game::s_game_state& world, game::id_ship key) {
        auto* ship = Find_Refit_Ship(world, key);
        if (!ship) return;
        char buffer[10000];
        STRBUILD::s_builder builder = STRBUILD::Init(buffer, sizeof(buffer));

        COLONY::Set_Colony_Font_To(1);
        COLBLDG::Build_Ship_Info_Formatted_Paragraph(world, ship, &builder);
        BILL::Squeeze_Print_Formatted_Paragraph(168, 248, 283, 169, buffer, 0);
    }

    void Draw_Ship_List(game::s_game_state& world) {
        COLONY::Set_Colony_Font_To(1);

        for (int16_t i = 0; i < 15; ++i) {
            if (COLONY::full_draw != 0) {
                Draw_Ship2(world, Choice_At(first_ship + i), i);
            }
        }
    }

    void Draw_Ship_D_List(game::s_game_state& world) {
        const auto* ship = Find_Refit_Ship(world, refit_target);
        if (!ship) return;
        char buffer[476];
        int16_t player_num = legacy_world::Encode_Player_Slot(MOX::local_player);

        for (int16_t design_idx = 0; design_idx < SHIP_SIZE_COUNT; ++design_idx) {
            int32_t font_color = 0;

            if (world.players[player_num].ship_designs[design_idx].size == ship->d.size) {
                if (fields[5 + design_idx] == lscanned_field) {
                    font_color = 1;
                }
                font_color++;
            }

            COLONY::Set_Colony_Font_To_Reg_Blue(4, font_color);

            char* empty_str = ESTRINGS::E_Strings(12);
            const auto product = COLBLDG::Colony_Production_From_Ship_Design_Index(design_idx);
            const char* selection_name = COLBLDG::Selection_Name(world, COLONY::colony_handle, product);

            if (strcmp(selection_name, empty_str) != 0) {
                int32_t y = ((179 * (design_idx + 1)) / 8) + 49;

                const char* name_to_print = COLBLDG::Selection_Name(world, COLONY::colony_handle, product);
                fonts::Print(183, (int16_t)y, name_to_print);

                char* hull_name = TECHDATA::hull_data[world.players[player_num].ship_designs[design_idx].size].name;
                fonts::Print_Right(457, (int16_t)y, hull_name);

                fonts::Print_Centered(320, (int16_t)y, ":");
            }
        }

        int32_t bottom_font_color = 1;
        if (lscanned_field == fields[11]) {
            bottom_font_color = 2;
        }

        COLONY::Set_Colony_Font_To_Reg_Blue(4, bottom_font_color);

        char* refit_str = ESTRINGS::E_Strings(800);
        int32_t bottom_y = ((179 * 7) / 8) + 49;
        fonts::Print_Centered(320, (int16_t)bottom_y, refit_str);

        char* ship_format = ESTRINGS::E_Strings(801);
        snprintf(buffer, sizeof(buffer), ship_format, ship->d.name);

        COLONY::Set_Colony_Font_To_Reg_Blue(4, 1);
        fonts::Print_Centered(320, 20, buffer);
    }

    int16_t Evaluate2_Input(game::s_game& owner, game::id_ship key, int16_t* selected_field_id, int16_t* hovered_field_id) {
        auto& world = owner.world;
        char buffer[500];

        scanned_ship_d_index = -1;
        lscanned_field = -1000;

        for (int16_t design_idx = 0; design_idx < SHIP_SIZE_COUNT; design_idx++) {
            const auto* ship = Find_Refit_Ship(world, key);
            if (!ship) {
                esc = 1;
                return -1;
            }
            if (fields[design_idx + 5] == *hovered_field_id) {
                lscanned_field = *hovered_field_id;
                scanned_ship_d_index = design_idx;
            }
            if (*selected_field_id == fields[design_idx + 5]) {
                if (world.players.at(MOX::local_player.id).ship_designs[design_idx].size == ship->d.size) {
                    COLBLDG::Set_Pending_Refit_Design(
                        key,
                        &world.players.at(MOX::local_player.id).ship_designs[design_idx]);
                    MOX::temp_star_handle = SHIP_SIZE_DOOM_STAR;
                    esc = 1;
                    return -3;
                }
                GENDRAW::Message_Box(owner, ESTRINGS::E_Strings(0x323));
                esc = 0;
            }
            if (*selected_field_id + fields[design_idx + 5] == 0) {
                snprintf(
                    buffer,
                    sizeof(buffer),
                    ESTRINGS::E_Strings(0x324),
                    ship,
                    &world.players.at(MOX::local_player.id).ship_designs[design_idx]);
                TEXTBOX::Text_Box(owner, ESTRINGS::E_Strings(0x325), buffer);
            }
        }

        if (fields[11] == *hovered_field_id) {
            lscanned_field = *hovered_field_id;
        }
        if (*selected_field_id == fields[11]) {
            esc = 1;
            return -2;
        }
        if (*selected_field_id + fields[11] == 0) {
            TEXTBOX::Text_Box(owner, ESTRINGS::E_Strings(0x326), ESTRINGS::E_Strings(0x327));
        }
        if (*selected_field_id == fields[3]) {
            esc = 1;
        }
        if (*selected_field_id + fields[0] == 0) {
            TEXTBOX::Text_Box(owner, ESTRINGS::E_Strings(0x328), ESTRINGS::E_Strings(0x329));
        }
        if (*selected_field_id + fields[3] == 0) {
            TEXTBOX::Text_Box(owner, ESTRINGS::E_Strings(0x32a), ESTRINGS::E_Strings(0x32b));
        }
        if (MOX::FULL_DRAW_SCREEN_FLAG != 0) {
            COLONY::full_draw = 1;
            MOX::FULL_DRAW_SCREEN_FLAG = 0;
        }

        return -1;
    }

    void Add2_Fields(game::s_game_state& world) {
        fields[3] = ::fields::Add_Button_Field(
            0x112, 0x1B8, ESTRINGS::E_Strings(0xC), anims[3], ESTRINGS::E_Strings(0xC), 0x28);

        for (int16_t design_idx = 0; design_idx < SHIP_SIZE_COUNT; ++design_idx) {
            const auto product = COLBLDG::Colony_Production_From_Ship_Design_Index(design_idx);
            if (strcmp(ESTRINGS::E_Strings(0xC), COLBLDG::Selection_Name(world, COLONY::colony_handle, product)) == 0) {
                fields[5 + design_idx] = -1000;
            } else {
                fields[5 + design_idx] = ::fields::Add_Hidden_Field(
                    0xA1,
                    ((design_idx + 1) * 179) / 8 + 49,
                    0x1DE,
                    ((design_idx + 2) * 179) / 8 + 48,
                    ESTRINGS::E_Strings(0xC),
                    0x29);
            }
        }

        fields[11] = ::fields::Add_Hidden_Field(
            0xA1,
            ((6 + 1) * 179) / 8 + 49,
            0x1DE,
            ((6 + 2) * 179) / 8 + 48,
            ESTRINGS::E_Strings(0xC),
            0x29);

        fields[0] = ::fields::Add_Hidden_Field(
            0, 0, 0x27F, 0x1DF, ESTRINGS::E_Strings(0xC), 0);
    }

} // namespace COLREFIT
