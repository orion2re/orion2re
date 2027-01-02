#include "pch.h"
#include "string_overrides.h"
#include "fields.h"
#include "raceopt.h"

namespace RACESEL {

    static constexpr char LAST_RACE_FILENAME[] = "ORION2RE.RAC";

    static bool Is_Valid_Last_Race_Base_Race(uint8_t race_idx) {
        return race_idx < STOCK_RACE_COUNT;
    }

    s_animation_header* race_button[14];
    s_animation_header* last_race_seg;
    uint8_t color_flag[MAX_PLAYERS];
    char* temp_ruler_name;

    void __cdecl Convert_Custom_Race_Flags(uint8_t* custom_race_flags) {
        for (int16_t bonus_idx = 0; bonus_idx < 9; ++bonus_idx) {
            const uint8_t bonus_value = custom_race_flags[bonus_idx + 1];

            if (raceopt::pick_rules.primary[bonus_idx][raceopt::PRIMARY_CHOICE_PENALTY].value ==
                (int8_t)bonus_value) {
                custom_race_flags[bonus_idx + 1] = 1;
            } else if (raceopt::pick_rules.primary[bonus_idx][raceopt::PRIMARY_CHOICE_BONUS].value ==
                (int8_t)bonus_value) {
                custom_race_flags[bonus_idx + 1] = 2;
            } else if (raceopt::pick_rules.primary[bonus_idx]
                                             [raceopt::PRIMARY_CHOICE_MAJOR_BONUS]
                                                 .value ==
                (int8_t)bonus_value) {
                custom_race_flags[bonus_idx + 1] = 3;
            } else {
                custom_race_flags[bonus_idx + 1] = 0;
            }
        }
    }

    void __cdecl Set_Race_Select_Help() {
        MOX::help_entry_list[0].help_id = 630;
        MOX::help_entry_list[0].x1 = 351;
        MOX::help_entry_list[0].y1 = 90;
        MOX::help_entry_list[0].x2 = 473;
        MOX::help_entry_list[0].y2 = 134;

        MOX::help_entry_list[1].help_id = 631;
        MOX::help_entry_list[1].x1 = 351;
        MOX::help_entry_list[1].y1 = 138;
        MOX::help_entry_list[1].x2 = 473;
        MOX::help_entry_list[1].y2 = 182;

        MOX::help_entry_list[2].help_id = 632;
        MOX::help_entry_list[2].x1 = 351;
        MOX::help_entry_list[2].y1 = 186;
        MOX::help_entry_list[2].x2 = 473;
        MOX::help_entry_list[2].y2 = 230;

        MOX::help_entry_list[3].help_id = 633;
        MOX::help_entry_list[3].x1 = 351;
        MOX::help_entry_list[3].y1 = 234;
        MOX::help_entry_list[3].x2 = 473;
        MOX::help_entry_list[3].y2 = 278;

        MOX::help_entry_list[4].help_id = 634;
        MOX::help_entry_list[4].x1 = 351;
        MOX::help_entry_list[4].y1 = 282;
        MOX::help_entry_list[4].x2 = 473;
        MOX::help_entry_list[4].y2 = 326;

        MOX::help_entry_list[5].help_id = 635;
        MOX::help_entry_list[5].x1 = 351;
        MOX::help_entry_list[5].y1 = 330;
        MOX::help_entry_list[5].x2 = 473;
        MOX::help_entry_list[5].y2 = 374;

        MOX::help_entry_list[6].help_id = 636;
        MOX::help_entry_list[6].x1 = 351;
        MOX::help_entry_list[6].y1 = 378;
        MOX::help_entry_list[6].x2 = 473;
        MOX::help_entry_list[6].y2 = 422;

        MOX::help_entry_list[7].help_id = 637;
        MOX::help_entry_list[7].x1 = 477;
        MOX::help_entry_list[7].y1 = 90;
        MOX::help_entry_list[7].x2 = 599;
        MOX::help_entry_list[7].y2 = 134;

        MOX::help_entry_list[8].help_id = 638;
        MOX::help_entry_list[8].x1 = 477;
        MOX::help_entry_list[8].y1 = 138;
        MOX::help_entry_list[8].x2 = 599;
        MOX::help_entry_list[8].y2 = 182;

        MOX::help_entry_list[9].help_id = 639;
        MOX::help_entry_list[9].x1 = 477;
        MOX::help_entry_list[9].y1 = 186;
        MOX::help_entry_list[9].x2 = 599;
        MOX::help_entry_list[9].y2 = 230;

        MOX::help_entry_list[10].help_id = 640;
        MOX::help_entry_list[10].x1 = 477;
        MOX::help_entry_list[10].y1 = 234;
        MOX::help_entry_list[10].x2 = 599;
        MOX::help_entry_list[10].y2 = 278;

        MOX::help_entry_list[11].help_id = 641;
        MOX::help_entry_list[11].x1 = 477;
        MOX::help_entry_list[11].y1 = 282;
        MOX::help_entry_list[11].x2 = 599;
        MOX::help_entry_list[11].y2 = 326;

        MOX::help_entry_list[12].help_id = 642;
        MOX::help_entry_list[12].x1 = 477;
        MOX::help_entry_list[12].y1 = 330;
        MOX::help_entry_list[12].x2 = 599;
        MOX::help_entry_list[12].y2 = 374;

        MOX::help_entry_list[13].help_id = 643;
        MOX::help_entry_list[13].x1 = 477;
        MOX::help_entry_list[13].y1 = 378;
        MOX::help_entry_list[13].x2 = 599;
        MOX::help_entry_list[13].y2 = 422;

        MOX::help_entry_list[14].help_id = 644;
        MOX::help_entry_list[14].x1 = 0;
        MOX::help_entry_list[14].y1 = 0;
        MOX::help_entry_list[14].x2 = 639;
        MOX::help_entry_list[14].y2 = 479;

        fields::Set_Help_List(MOX::help_entry_list, 15);
    }

    void Reload_Race_Selection_Screen(game::s_game& owner) {
        allocate::Push_Block(MOX::screen_seg);

        FILE* file = fopen_case(LAST_RACE_FILENAME, "rb");
        if (file != nullptr) {
            // Load template for custom race (LBX entry 12) into the 14th slot
            race_specials[13] = (uint8_t*)farload::Far_Reload_Next_Data("RACESTUF.LBX", 7, MOX::screen_seg, STOCK_RACE_TRILARIAN, 1, TRAIT_COUNT);

            // Overwrite template with saved race data
            uint8_t saved_traits[TRAIT_COUNT];
            uint8_t saved_race_index = 0;
            char saved_race_name[sizeof(last_race_name)];
            if (fread(saved_traits, sizeof(saved_traits), 1, file) == 1 &&
                fread(&saved_race_index, sizeof(saved_race_index), 1, file) == 1 &&
                fread(saved_race_name, sizeof(saved_race_name), 1, file) == 1) {
                memcpy(race_specials[13], saved_traits, sizeof(saved_traits));
                Convert_Custom_Race_Flags(race_specials[13]);
                memcpy(last_race_name, saved_race_name, sizeof(last_race_name));
                last_race_name[sizeof(last_race_name) - 1] = '\0';
            }

            RUSS::Mox_Update(owner);
            fclose(file);
        }

        for (int i = 0; i < 14; ++i) {
            race_button[i] = (s_animation_header*)farload::Far_Reload_Next("RACESEL.LBX", i + 1, MOX::screen_seg);
            RUSS::Mox_Update(owner);
        }

        last_race_seg = (s_animation_header*)farload::Far_Reload_Next("patch13.lbx", 1, MOX::screen_seg);
    }

    int16_t Race_Selection_Screen(game::s_game& owner, s_player* plr) {
        auto& world = owner.world;
        int16_t field_ids[14];
        int16_t hotkey_field;
        char msg_buffer[100];
        int16_t done_flag = 0;

        fields::Disable_Cancel();
        fields::Deactivate_Help_List();
        fields::Clear_Fields();
        ERIC::Fast_Fade_Out(owner);
        fonts::Load_Palette(9, 0, 0xFF);

        custom_flag = 0;
        displayed_race = STOCK_RACE_ELERIAN;
        for (int i = 0; i < 14; ++i) {
            race_button_status[i] = 0;
        }
        race_button_status[STOCK_RACE_ELERIAN] = 1;

        Reload_Race_Selection_Screen(owner);
        RACESEL::Set_Race_Select_Help();
        video::Set_Page_Back();
        auto raceopt_anim = (s_animation_header*)buffer::Buffer_Reload("RACEOPT.LBX", 0, MOX::global_cache_seg);
        RUSS::Mox_Update(owner);
        animate::Draw(0, 0, raceopt_anim);
        video::Copy_Back_To_Off();

        if (MOX::game_type == 0 || MOX::game_type == 1) {
            hotkey_field = fields::Add_Hot_Key("\x1B");
        } else {
            hotkey_field = -1000;
        }

        RUSS::Mox_Update(owner);
        for (int i = 0; i < 14; ++i) {
            field_ids[i] = fields::Add_Radio_Button_Field(
                (i / 7) * 126 + 351, (i % 7) * 48 + 90, "", race_button[i], &race_button_status[i], "", 40);
        }

        fields::Assign_Auto_Function(Draw_Race_Selection_Screen, 2);
        old_race = 0;
        video::Set_Page_Off();
        Draw_Race_Selection_Screen(owner);
        palstore::Darken_Palette(100);
        palette::Clear_Palette_Changes(0, 0xFF);
        RUSS::Mox_Sync_Update(owner);
        ERIC::Fast_Fade_In(owner);

        while (true) {
            int16_t input_field = fields::Get_Input(owner);
            int16_t scan_idx = fields::Scan_Input();
            displayed_race = scan_idx - field_ids[0];
            if (displayed_race < 0 || displayed_race > 13) {
                displayed_race = old_race;
            }

            for (int i = STOCK_RACE_ALKARI; i < STOCK_RACE_COUNT; ++i) {
                if (input_field == field_ids[i] && race_flag[i] == 0) {
                    uint8_t can_request =
                        (MOX::game_type == 0 || MOX::game_type == 1) ? 1 : NETSTART::Request_Race(owner, (uint8_t)i);

                    if (!can_request) {
                        KEN::Ken_Get_Text_Message(owner, 72, msg_buffer, sizeof(msg_buffer));
                        GENDRAW::Message_Box(owner, msg_buffer);
                        video::Set_Page_Back();
                        auto anim = (s_animation_header*)buffer::Buffer_Reload("RACEOPT.LBX", 0, MOX::global_cache_seg);
                        animate::Draw(0, 0, anim);
                        video::Copy_Back_To_Off();
                    } else {
                        if (custom_flag == 0) {
                            timer::Mark_Time();
                            timer::Release_Time(5);
                            fields::Clear_Fields();
                            struct_::Copy_Structure(plr->traits, race_specials[i], sizeof(plr->traits));
                            plr->race = (uint8_t)i;
                            strlcpy(plr->race_name, MOX::race_names[i], sizeof(plr->race_name));
                            fields::Deactivate_Help_List();

                            int screen_state;
                            do {
                                screen_state = Naming_Popup(owner, plr->name, sizeof(plr->name), i);
                                video::Set_Page_Back();
                                auto anim = (s_animation_header*)buffer::Buffer_Reload("RACEOPT.LBX", 0, MOX::global_cache_seg);
                                animate::Draw(0, 0, anim);
                                video::Copy_Back_To_Off();
                                RUSS::Mox_Sync_Update(owner);
                                old_race = i;

                                if (screen_state == 1) {
                                    screen_state += Flag_Screen(owner, &plr->color);
                                    if (screen_state != 2) {
                                        Reload_Race_Selection_Screen(owner);
                                    }
                                }
                            } while (screen_state == 1);

                            if (screen_state == 2) {
                                for (int trait_idx = TRAIT_POP_GROWTH_BONUS; trait_idx < TRAIT_LOW_G_WORLD; ++trait_idx) {
                                    if (plr->traits[trait_idx] != 0) {
                                        plr->traits[trait_idx] = raceopt::pick_rules
                                                                     .primary[trait_idx - 1][plr->traits[trait_idx] - 1]
                                                                     .value;
                                    }
                                }
                                done_flag = 1;
                                race_flag[i] = 1;
                            } else {
                                if (MOX::game_type != 0 && MOX::game_type != 1) {
                                    Unrequest_Race(owner, i);
                                } else {
                                    race_flag[i] = 0;
                                }
                                RACESEL::Set_Race_Select_Help();
                                video::Set_Page_Back();
                                auto anim = (s_animation_header*)buffer::Buffer_Reload("RACEOPT.LBX", 0, MOX::global_cache_seg);
                                animate::Draw(0, 0, anim);
                                video::Copy_Back_To_Off();
                                old_race = 0;
                                for (int j = 0; j < 14; ++j) race_button_status[j] = 0;
                                race_button_status[displayed_race] = 1;
                                if (MOX::game_type == 0 || MOX::game_type == 1) hotkey_field = fields::Add_Hot_Key("\x1B");
                                for (int j = 0; j < 14; ++j) {
                                    field_ids[j] = fields::Add_Radio_Button_Field((j / 7) * 126 + 351, (j % 7) * 48 + 90, "", race_button[j], &race_button_status[j], "", 40);
                                }
                                video::Set_Page_Off();
                                Draw_Race_Selection_Screen(owner);
                                RUSS::Mox_Sync_Update(owner);
                                fields::Assign_Auto_Function(Draw_Race_Selection_Screen, 2);
                            }
                        } else {
                            struct_::Copy_Structure(plr->traits, race_specials[i], sizeof(plr->traits));
                            plr->race = (uint8_t)i;
                            strlcpy(plr->race_name, MOX::race_names[i], sizeof(plr->race_name));
                            fields::Deactivate_Auto_Function();
                            fields::Clear_Fields();
                            if (Racial_Option_Screen(owner, plr) == 1) {
                                done_flag = 1;
                                race_flag[i] = 1;
                            } else {
                                if (MOX::game_type != 0 && MOX::game_type != 1) {
                                    Unrequest_Race(owner, i);
                                } else {
                                    race_flag[i] = 0;
                                }
                                allocate::Pop_Block(MOX::screen_seg);
                                Reload_Race_Selection_Screen(owner);
                                video::Set_Page_Back();
                                auto anim = (s_animation_header*)buffer::Buffer_Reload("RACEOPT.LBX", 0, MOX::global_cache_seg);
                                animate::Draw(0, 0, anim);
                                video::Copy_Back_To_Off();
                                if (MOX::game_type == 0 || MOX::game_type == 1) hotkey_field = fields::Add_Hot_Key("\x1B");
                                for (int j = 0; j < STOCK_RACE_COUNT; ++j) {
                                    field_ids[j] = fields::Add_Radio_Button_Field((j / 7) * 126 + 351, (j % 7) * 48 + 90, "", race_button[j], &race_button_status[j], "", 40);
                                }
                                field_ids[13] = fields::Add_Radio_Button_Field(477, 378, "", race_button[13], &race_button_status[13], "", 40);
                                fields::Assign_Auto_Function(Draw_Race_Selection_Screen, 2);
                                RACESEL::Set_Race_Select_Help();
                                custom_flag = 0;
                            }
                        }
                    }
                }
            }

            if (input_field == hotkey_field) {
                if (custom_flag != 1) {
                    fields::Clear_Fields();
                    fields::Deactivate_Auto_Function();
                    allocate::Pop_Block(MOX::screen_seg);
                    return 0;
                }
                custom_flag = 0;
                fields::Clear_Fields_Above(field_ids[STOCK_RACE_TRILARIAN]);
                field_ids[13] = fields::Add_Radio_Button_Field(477, 378, "", race_button[13], &race_button_status[13], "", 40);
            }

            if (input_field == field_ids[13]) {
                FILE* race_file = fopen_case(LAST_RACE_FILENAME, "rb");
                if (custom_flag == 0) {
                    custom_flag = 1;
                    fields::Clear_Fields_Above(field_ids[STOCK_RACE_TRILARIAN]);
                    if (!race_file) {
                        field_ids[13] = -1000;
                    } else {
                        field_ids[13] = fields::Add_Radio_Button_Field(477, 378, "", (s_animation_header*)last_race_seg, &race_button_status[13], "", 40);
                        fclose(race_file);
                    }
                } else if (race_file) {
                    uint8_t loaded_race;
                    uint8_t discarded_traits[TRAIT_COUNT];
                    char loaded_race_name[sizeof(plr->race_name)];
                    const bool loaded =
                        fread(discarded_traits, sizeof(discarded_traits), 1, race_file) == 1 &&
                        fread(&loaded_race, sizeof(loaded_race), 1, race_file) == 1 &&
                        fread(loaded_race_name, sizeof(loaded_race_name), 1, race_file) == 1;

                    if (!loaded || !Is_Valid_Last_Race_Base_Race(loaded_race)) {
                        fclose(race_file);
                        field_ids[13] = -1000;
                        continue;
                    }

                    struct_::Copy_Structure(plr->traits, race_specials[13], sizeof(plr->traits));
                    plr->race = loaded_race;
                    uint8_t can_request =
                        (MOX::game_type == 0 || MOX::game_type == 1) ? 1 : NETSTART::Request_Race(owner, loaded_race);

                    if (!can_request) {
                        fclose(race_file);
                        KEN::Ken_Get_Text_Message(owner, 72, msg_buffer, sizeof(msg_buffer));
                        GENDRAW::Message_Box(owner, msg_buffer);
                        video::Set_Page_Back();
                        auto anim = (s_animation_header*)buffer::Buffer_Reload("RACEOPT.LBX", 0, MOX::global_cache_seg);
                        animate::Draw(0, 0, anim);
                        video::Copy_Back_To_Off();
                    } else {
                        memcpy(plr->race_name, loaded_race_name, sizeof(plr->race_name));
                        plr->race_name[sizeof(plr->race_name) - 1] = '\0';
                        fields::Deactivate_Auto_Function();
                        fields::Clear_Fields();
                        old_race = loaded_race;
                        fclose(race_file);
                        if (Racial_Option_Screen(owner, plr) == 1) {
                            done_flag = 1;
                            race_flag[loaded_race] = 1;
                        } else {
                            if (MOX::game_type != 0 && MOX::game_type != 1) {
                                Unrequest_Race(owner, loaded_race);
                            } else {
                                race_flag[loaded_race] = 0;
                            }
                            allocate::Pop_Block(MOX::screen_seg);
                            Reload_Race_Selection_Screen(owner);
                            video::Set_Page_Back();
                            auto anim = (s_animation_header*)buffer::Buffer_Reload("RACEOPT.LBX", 0, MOX::global_cache_seg);
                            animate::Draw(0, 0, anim);
                            video::Copy_Back_To_Off();
                            if (MOX::game_type == 0 || MOX::game_type == 1) hotkey_field = fields::Add_Hot_Key("\x1B");
                            for (int j = 0; j < STOCK_RACE_COUNT; ++j) {
                                field_ids[j] = fields::Add_Radio_Button_Field((j / 7) * 126 + 351, (j % 7) * 48 + 90, "", race_button[j], &race_button_status[j], "", 40);
                            }
                            field_ids[13] = fields::Add_Radio_Button_Field(477, 378, "", race_button[13], &race_button_status[13], "", 40);
                            fields::Assign_Auto_Function(Draw_Race_Selection_Screen, 2);
                            RACESEL::Set_Race_Select_Help();
                            custom_flag = 0;
                        }
                    }
                }
            }

            if (done_flag) break;

            if (MOX::FULL_DRAW_SCREEN_FLAG != 0) {
                video::Set_Page_Back();
                graphics::Fill(0, 0, 639, 479, 0);
                auto anim = (s_animation_header*)buffer::Buffer_Reload("RACEOPT.LBX", 0, MOX::global_cache_seg);
                animate::Draw(0, 0, anim);
                video::Copy_Back_To_Off();
                MOX::FULL_DRAW_SCREEN_FLAG = 0;
            }

            video::Set_Page_Off();
            Draw_Race_Selection_Screen(owner);
            RUSS::Mox_Sync_Update(owner);
        }

        fields::Clear_Fields();
        fields::Deactivate_Auto_Function();
        allocate::Pop_Block(MOX::screen_seg);
        ERIC::Fast_Fade_Out(owner);
        return 1;
    }

    int16_t Racial_Option_Screen(game::s_game& owner, s_player* player) {
        const auto& world = owner.world;
        int16_t finished;
        int16_t input_id;
        int16_t saved_button_variables[10];
        char warning_text[80];
        char* player_race_name = player->race_name;

        raceopt::name_button = 0;
        raceopt::Set_Race_Option_Help_List();
        fields::Clear_Fields();
        raceopt::Convert_Player_To_Flags(player);
        raceopt::Reload_Racial_Option_Screen(owner);
        memcpy(raceopt::cur_race_name, player_race_name, strlen(player_race_name) + 1);
        raceopt::Calculate_Picks();

        fields::Assign_Auto_Function(raceopt::Draw_Racial_Option_Screen, 1);

        raceopt::color_opt.colors[0] = 0x8E;
        raceopt::color_opt.colors[1] = 0x9D;
        raceopt::color_opt.colors[2] = 0x9C;
        raceopt::color_opt.colors[3] = 0x9D;
        raceopt::color_opt.colors[4] = 0x9D;
        raceopt::color_opt.colors[5] = 0x9D;
        raceopt::color_opt.colors[6] = 0x9D;
        raceopt::color_opt.colors[7] = 0x9D;

        RUSS::Mox_Update(owner);
        fonts::Set_Font_Style(4, &raceopt::color_opt);
        raceopt::Add_Race_Options_Fields();
        memcpy(saved_button_variables, raceopt::button_variable, sizeof(saved_button_variables));
        RUSS::Mox_Update(owner);
        raceopt::Add_Race_Options_Fields();
        RUSS::Mox_Update(owner);

        video::Set_Page_Back();
        raceopt::Draw_Race_Option_Background();
        video::Copy_Back_To_Off();
        video::Set_Page_Off();
        raceopt::Draw_Racial_Option_Screen();
        RUSS::Mox_Sync_Update(owner);

        while (true) {
            finished = 0;
            MOX::FULL_DRAW_SCREEN_FLAG = 0;
            input_id = fields::Get_Input(owner);

            if (input_id != 0) {
                for (int32_t group_button_index = 0; group_button_index < 0x24; ++group_button_index) {
                    if (raceopt::group_button[group_button_index] == input_id) {
                        int16_t selected_group = static_cast<int16_t>(group_button_index / 4);

                        if (selected_group == 1 && raceopt::option_toggle[9] == 1) {
                            KEN::Ken_Get_Text_Message(owner, 0x49, warning_text, sizeof(warning_text));
                            GENDRAW::Warning_Box(owner, warning_text);
                            video::Set_Page_Back();
                            raceopt::Draw_Race_Option_Background();
                            video::Copy_Back_To_Off();
                            video::Set_Page_Off();
                            raceopt::Draw_Racial_Option_Screen();
                            RUSS::Mox_Sync_Update(owner);
                            raceopt::button_variable[selected_group] = 0;
                        } else {
                            int16_t selected_value = static_cast<int16_t>(group_button_index % 4);

                            if (saved_button_variables[selected_group] == selected_value) {
                                raceopt::button_variable[selected_group] = 0;
                                raceopt::Calculate_Picks();
                            } else {
                                int32_t pick_total =
                                    (int32_t)raceopt::pick_rules.primary[selected_group]
                                                                   [selected_value - 1]
                                                                       .cost +
                                    static_cast<int32_t>(raceopt::negative_picks);

                                if (pick_total < raceopt::pick_rules.negative_limit) {
                                    KEN::Ken_Get_Text_Message(owner, 0x4A, warning_text, sizeof(warning_text));
                                    GENDRAW::Warning_Box(owner, warning_text);
                                    video::Set_Page_Back();
                                    raceopt::Draw_Race_Option_Background();
                                    video::Copy_Back_To_Off();
                                    video::Set_Page_Off();
                                    raceopt::Draw_Racial_Option_Screen();
                                    RUSS::Mox_Sync_Update(owner);
                                    raceopt::button_variable[selected_group] = saved_button_variables[selected_group];
                                    raceopt::Calculate_Picks();
                                } else {
                                    raceopt::button_variable[selected_group] = selected_value;
                                }
                            }
                        }
                    }
                }

                for (int32_t group_button_index = 0x25; group_button_index < 0x29; ++group_button_index) {
                    if (raceopt::group_button[group_button_index] == input_id) {
                        raceopt::Calculate_Picks();

                        if (group_button_index - raceopt::button_variable[9] == 0x25) {
                            raceopt::button_variable[9] = static_cast<int16_t>(group_button_index - 0x25);
                        } else {
                            int32_t pick_total =
                                (int32_t)raceopt::pick_rules.government[group_button_index - 0x25] +
                                static_cast<int32_t>(raceopt::negative_picks);

                            if (pick_total < raceopt::pick_rules.negative_limit) {
                                KEN::Ken_Get_Text_Message(owner, 0x4A, warning_text, sizeof(warning_text));
                                GENDRAW::Warning_Box(owner, warning_text);
                                video::Set_Page_Back();
                                raceopt::Draw_Race_Option_Background();
                                video::Copy_Back_To_Off();
                                video::Set_Page_Off();
                                raceopt::Draw_Racial_Option_Screen();
                                RUSS::Mox_Sync_Update(owner);
                                raceopt::button_variable[9] = saved_button_variables[9];
                                raceopt::Calculate_Picks();
                            } else {
                                raceopt::button_variable[9] = static_cast<int16_t>(group_button_index - 0x25);
                            }
                        }
                    }
                }

                for (int32_t option_index = 0; option_index < 0x16; ++option_index) {
                    if (raceopt::option_button[option_index] == input_id) {
                        raceopt::option_toggle[option_index] =
                            static_cast<int16_t>(1 - raceopt::option_toggle[option_index]);

                        if (raceopt::option_toggle[option_index] == 0) {
                            raceopt::Calculate_Picks();
                        } else {
                            raceopt::Calculate_Picks();

                            if (raceopt::negative_picks < raceopt::pick_rules.negative_limit) {
                                KEN::Ken_Get_Text_Message(owner, 0x4A, warning_text, sizeof(warning_text));
                                GENDRAW::Warning_Box(owner, warning_text);
                                video::Set_Page_Back();
                                raceopt::Draw_Race_Option_Background();
                                video::Copy_Back_To_Off();
                                video::Set_Page_Off();
                                raceopt::Draw_Racial_Option_Screen();
                                RUSS::Mox_Sync_Update(owner);
                                raceopt::option_toggle[option_index] = 0;
                            }

                            if (option_index == raceopt::SPECIAL_PICK_RICH_HOME_WORLD) {
                                raceopt::option_toggle[raceopt::SPECIAL_PICK_POOR_HOME_WORLD] = 0;
                            } else if (option_index == raceopt::SPECIAL_PICK_POOR_HOME_WORLD) {
                                raceopt::option_toggle[raceopt::SPECIAL_PICK_RICH_HOME_WORLD] = 0;
                            } else if (option_index == raceopt::SPECIAL_PICK_LOW_GRAVITY) {
                                raceopt::option_toggle[raceopt::SPECIAL_PICK_HIGH_GRAVITY] = 0;
                            } else if (option_index == raceopt::SPECIAL_PICK_HIGH_GRAVITY) {
                                raceopt::option_toggle[raceopt::SPECIAL_PICK_LOW_GRAVITY] = 0;
                            } else if (option_index == raceopt::SPECIAL_PICK_LITHOVORE) {
                                raceopt::option_toggle[raceopt::SPECIAL_PICK_CYBERNETIC] = 0;
                                raceopt::button_variable[1] = 0;
                            } else if (option_index == raceopt::SPECIAL_PICK_CYBERNETIC) {
                                raceopt::option_toggle[raceopt::SPECIAL_PICK_LITHOVORE] = 0;
                            } else if (option_index == raceopt::SPECIAL_PICK_REPULSIVE) {
                                raceopt::option_toggle[raceopt::SPECIAL_PICK_CHARISMATIC] = 0;
                            } else if (option_index == raceopt::SPECIAL_PICK_CHARISMATIC) {
                                raceopt::option_toggle[raceopt::SPECIAL_PICK_REPULSIVE] = 0;
                            } else if (option_index == raceopt::SPECIAL_PICK_UNCREATIVE) {
                                raceopt::option_toggle[raceopt::SPECIAL_PICK_CREATIVE] = 0;
                            } else if (option_index == raceopt::SPECIAL_PICK_CREATIVE) {
                                raceopt::option_toggle[raceopt::SPECIAL_PICK_UNCREATIVE] = 0;
                            }
                        }
                    }
                }

                if (input_id == raceopt::defalt) {
                    for (int32_t i = 0; i < 9; ++i) {
                        raceopt::button_variable[i] = 0;
                    }

                    raceopt::button_variable[9] = 1;

                    for (int32_t i = 0; i < 0x16; ++i) {
                        raceopt::option_toggle[i] = 0;
                    }
                }

                if (input_id == raceopt::exit_ken) {
                    fields::Clear_Fields();
                    fields::Deactivate_Auto_Function();
                    allocate::Pop_Block(MOX::screen_seg);
                    return 0;
                }

                if (input_id == raceopt::accept) {
                    if (raceopt::picks < 0) {
                        KEN::Ken_Get_Text_Message(owner, 0x4B, warning_text, sizeof(warning_text));
                        GENDRAW::Warning_Box(owner, warning_text);
                        video::Set_Page_Back();
                        raceopt::Draw_Race_Option_Background();
                        video::Copy_Back_To_Off();
                        video::Set_Page_Off();
                        raceopt::Draw_Racial_Option_Screen();
                        RUSS::Mox_Sync_Update(owner);
                    } else {
                        raceopt::Convert_Flags_To_Player(player);
                        fields::Assign_Auto_Function(SCORE::nullsub, 2);

                        video::Set_Page_Back();
                        animate::Draw(0, 0, (s_animation_header*)buffer::Buffer_Reload("RACEOPT.LBX", 4, MOX::global_cache_seg));
                        animate::Draw(0, 0x1AE, (s_animation_header*)buffer::Buffer_Reload("RACEOPT.LBX", 6, MOX::global_cache_seg));
                        video::Set_Page_Off();

                        int16_t popup_result;
                        while (true) {
                            fields::Deactivate_Help_List();
                            popup_result = RACESEL::Naming_Popup(owner, player->name, sizeof(player->name), static_cast<int16_t>(player->race));

                            video::Set_Page_Back();
                            animate::Draw(0, 0, (s_animation_header*)buffer::Buffer_Reload("RACEOPT.LBX", 4, MOX::global_cache_seg));
                            animate::Draw(0, 0x1AE, (s_animation_header*)buffer::Buffer_Reload("RACEOPT.LBX", 6, MOX::global_cache_seg));
                            video::Copy_Back_To_Off();
                            RUSS::Mox_Sync_Update(owner);

                            if (popup_result != 1) {
                                break;
                            }

                            popup_result = static_cast<int16_t>(
                                popup_result + RACESEL::Flag_Screen(owner, (uint8_t*)&player->color));

                            if (popup_result != 1) {
                                break;
                            }
                        }

                        if (popup_result == 2) {
                            FILE* race_file = fopen_case(LAST_RACE_FILENAME, "wb");
                            if (race_file != nullptr) {
                                fwrite(player->traits, sizeof(player->traits), 1, race_file);
                                fwrite(&player->race, sizeof(player->race), 1, race_file);
                                memcpy(player_race_name, raceopt::cur_race_name, strlen(raceopt::cur_race_name) + 1);
                                fwrite(player_race_name, sizeof(player->race_name), 1, race_file);
                                fclose(race_file);
                            }

                            MOX::current_screen = MOX::return_screen;
                            ERIC::Fast_Fade_Out(owner);
                            finished = 1;
                        } else {
                            raceopt::Set_Race_Option_Help_List();
                            raceopt::name_button = 0;
                            fields::Assign_Auto_Function(raceopt::Draw_Racial_Option_Screen, 2);
                        }
                    }
                }

                memcpy(saved_button_variables, raceopt::button_variable, sizeof(saved_button_variables));
                raceopt::Calculate_Picks();
            }

            if (MOX::FULL_DRAW_SCREEN_FLAG != 0) {
                video::Set_Page_Back();
                raceopt::Draw_Race_Option_Background();
                video::Copy_Back_To_Off();
            }

            if (finished != 0) {
                fields::Deactivate_Help_List();
                fields::Deactivate_Auto_Function();
                allocate::Pop_Block(MOX::screen_seg);
                return 1;
            }

            raceopt::Add_Race_Options_Fields();
            video::Set_Page_Off();
            raceopt::Draw_Racial_Option_Screen();
            RUSS::Mox_Sync_Update(owner);
        }
    }

    /**
 * @brief Cancels a race request for the local player and notifies the host.
 * @param race_idx The index of the race being unrequested.
 */
    void Unrequest_Race(game::s_game& owner, uint8_t race_idx) {
        NETMOX::net.race_selection_changed = 1;
        RACESEL::race_flag[race_idx] = 0;

        // Send network message to the host about updated race selection status
        NETMOX::Mox_Send_Message(owner, NETMOX::net.host_election_id, NET_PACKET_PLAYER_RACE_DESELECT_REQUEST, &race_idx, sizeof(race_idx));
    }

    void __cdecl Draw_Naming_Popup() {
        s_animation_header* anim;

        if (MOX::FULL_DRAW_SCREEN_FLAG != 0) {
            video::Set_Page_Off();
            graphics::Fill(0, 0, 0x27F, 0x1DF, 0);
            anim = (s_animation_header*)buffer::Buffer_Reload("RACEOPT.LBX", 0, MOX::global_cache_seg);
            animate::Draw(0, 0, anim);
        }
    }

    int8_t Naming_Popup(game::s_game& owner, char* output_name, uint32_t output_name_size, int16_t race_idx) {
        char original_name[20];
        char popup_text[80];

        fields::Clear_Fields();
        RUSS::Mox_Sync_Update(owner);
        fields::Assign_Auto_Function(RACESEL::Draw_Naming_Popup, 1);
        allocate::Push_Block(MOX::screen_seg);

                    const int32_t name_index = (int32_t)game_random::Random(owner.world, 8) + (int32_t)race_idx * 8 - 1;
        RACESEL::temp_ruler_name = (char*)farload::Far_Reload_Next_Data(
            "RACENAME.LBX",
            0,
            MOX::screen_seg,
            name_index,
            1,
            sizeof(original_name));

        string_overrides::Apply_String("RACENAME.LBX", name_index + 1, temp_ruler_name, sizeof(original_name));
        strlcpy(original_name, RACESEL::temp_ruler_name, sizeof(original_name));

        KEN::Ken_Get_Text_Message(owner, 0x6A, popup_text, sizeof(popup_text));

        const int16_t center_y = namestar::Star_Name_Popup_Screen_Center_Y();
        const int16_t center_x = namestar::Star_Name_Popup_Screen_Center_X();

        const int8_t popup_result = namestar::Input_Box_Popup_Animated(owner,
            RACESEL::temp_ruler_name,
            sizeof(original_name),
            sizeof(original_name),
            0x66,
            popup_text,
            center_x,
            center_y);

        strlcpy(
            output_name,
            (RACESEL::temp_ruler_name[0] != '\0') ? RACESEL::temp_ruler_name : original_name,
            output_name_size);

        allocate::Pop_Block(MOX::screen_seg);
        fields::Clear_Fields();

        return popup_result;
    }

    void __cdecl Draw_Flag_Screen() {
        s_animation_header* animation =
            (s_animation_header*)buffer::Buffer_Reload("racesel.lbx", 0x20, MOX::global_cache_seg);

        animate::Draw(0x37, 0x43, animation);

        void* cache_seg = MOX::global_cache_seg;

        for (int16_t race_index = 0; race_index < MAX_PLAYERS; ++race_index) {
            if (RACESEL::color_flag[race_index] == 0) {
                int16_t x_adjust = 0;
                if (race_index == 3 || race_index == 7) {
                    x_adjust = -1;
                }

                animation = (s_animation_header*)buffer::Buffer_Reload(
                    "racesel.lbx",
                    static_cast<int32_t>(race_index) + static_cast<int32_t>(RACESEL::old_race) * MAX_PLAYERS + 0x22,
                    cache_seg);

                const int16_t y =
                    static_cast<int16_t>((race_index / 4) * 0x88 + 0x91);
                const int16_t x =
                    static_cast<int16_t>(((race_index & 3) * 0x7c) + x_adjust + 0x60);

                animate::Draw(x, y, animation);
                cache_seg = MOX::global_cache_seg;
            }
        }
    }

    int16_t Flag_Screen(game::s_game& owner, uint8_t* selected_color) {
        int16_t cancel_field_id;
        int16_t selection_made;
        int16_t field_ids[MAX_PLAYERS];
        char message_text[0x50];

        RUSS::Mox_Sync_Update(owner);

        s_animation_header* palette = (s_animation_header*)buffer::Buffer_Reload(
            "racesel.lbx",
            0x20,
            MOX::global_cache_seg);
        animate::Draw_Palette(palette);

        RUSS::Mox_Sync_Update(owner);
        fields::Assign_Auto_Function(RACESEL::Draw_Flag_Screen, 2);
        RACESEL::Set_Flag_Screen_Help();

        selection_made = 0;

        while (true) {
            fields::Clear_Fields();

            for (int16_t flag_index = 0; flag_index < MAX_PLAYERS; ++flag_index) {
                int16_t column_adjust = 0;
                if (flag_index == 3 || flag_index == 7) {
                    column_adjust = -1;
                }

                if (RACESEL::color_flag[flag_index] == 0) {
                    const int16_t row_offset = static_cast<int16_t>((flag_index / 4) * 0x88);
                    const int16_t column_offset = static_cast<int16_t>((flag_index % 4) * 0x7C + column_adjust);
                    const char hotkey[2] = {static_cast<char>('1' + flag_index), '\0'};

                    field_ids[flag_index] = fields::Add_Hidden_Field(
                        static_cast<int16_t>(column_offset + 0x60),
                        static_cast<int16_t>(row_offset + 0x90),
                        static_cast<int16_t>(column_offset + 0xB3),
                        static_cast<int16_t>(row_offset + 0xF2),
                        hotkey,
                        0x29);
                } else {
                    field_ids[flag_index] = -1000;
                }
            }

            cancel_field_id = fields::Add_Hot_Key("\x1B");
            const int16_t input_field_id = fields::Get_Input(owner);

            for (int16_t flag_index = 0; flag_index < MAX_PLAYERS; ++flag_index) {
                if (field_ids[flag_index] == input_field_id) {
                    uint8_t accepted;

                    if (MOX::game_type == 0 || MOX::game_type == 1) {
                        accepted = 1;
                    } else {
                        accepted = NETSTART::Request_Banner_Color(owner, static_cast<uint8_t>(flag_index));
                    }

                    if (accepted != 0) {
                        selection_made = 1;
                        *selected_color = static_cast<uint8_t>(flag_index);
                        RACESEL::color_flag[flag_index] = 1;
                    } else {
                        KEN::Ken_Get_Text_Message(owner, 0x69, message_text, sizeof(message_text));
                        GENDRAW::Message_Box(owner, message_text);
                    }
                }
            }

            if (cancel_field_id == input_field_id) {
                fields::Clear_Fields();
                fields::Deactivate_Auto_Function();
                MOX::hot_seat_flag = 0;
                return 0;
            }

            if (selection_made != 0) {
                fields::Clear_Fields();
                fields::Deactivate_Auto_Function();
                MOX::cmbt_mouse_list_clock.icon = 7;
                mouse::Set_Mouse_List(&MOX::cmbt_mouse_list_clock, 1);
                video::Set_Page_Off();
                RACESEL::Draw_Flag_Screen();
                RUSS::Mox_Sync_Update(owner);
                return 1;
            }

            video::Set_Page_Off();
            RACESEL::Draw_Flag_Screen();
            RUSS::Mox_Sync_Update(owner);
        }
    }

    void __cdecl Set_Flag_Screen_Help() {
        MOX::help_entry_list[0].help_id = 0x02A4;
        MOX::help_entry_list[0].x1 = 0;
        MOX::help_entry_list[0].x2 = 0x027F;
        MOX::help_entry_list[0].y2 = 0x01DF;
        MOX::help_entry_list[0].y1 = 0;
        fields::Set_Help_List(MOX::help_entry_list, 1);
    }

} // namespace RACESEL