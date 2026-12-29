#include "pch.h"

#include "council_queries.h"
#include "legacy_ids.h"
#include "ship_ids.h"

namespace NEXTTURN {
    game::id_player Get_Winner(const game::s_game_state& state) {
        if (const auto winner = council::Accepted_Winner(state); winner != game::NO_PLAYER) {
            return winner;
        }

        auto winner = game::NO_PLAYER;
        int16_t num_players = state.player_count;

        for (int16_t i = 0; i < num_players; ++i) {
            if (state.players[i].captured_antares != 0 || state.players[i].eliminated == 0) {
                winner = state.players[i].id;
            }
        }

        return winner;
    }

    void Do_Autosave() {
        int32_t autosave_interval = 1;

        if (MOX::game_type == 2 || MOX::game_type == 3) {
            autosave_interval = 1;
        }

        if (MOX::settings.auto_saves != 0) {
            if ((game::current_state.stardate % autosave_interval) == 0) {
                strlcpy(MOX::save_game_description[9].description, "(Auto Save)", sizeof(MOX::save_game_description[9].description));
                FILEDEF::Save_Game(9);
            }
        }
    }

    void Next_Turn() {
        if (!Validate_Turn_Inputs(game::current_state, AIDATA::state)) return;
        if (MOX::game_type == 0 || MOX::game_type == 1) {
            Do_Autosave();
        }

        HAROLD::Confirm_Planet_And_Star_Index_Link(HAROLD::s_in_next_turn);
        if (!Next_Turn_Calc()) return;

        MOX::current_screen = MOX::return_screen;

        if (MOX::game_type != 2 && MOX::game_type != 3 && RUSS::all_ai_game == 0) {
            if (COLCALC::N_Living_Human_Players() < 1) {
                ERIC::Fast_Fade_Out();
                video::Set_Page_Off();
                graphics::Fill(0, 0, 0x27f, 0x1df, 0);
                RUSS::Mox_Sync_Update();
                video::Copy_Off_To_Back();
                video::Set_Refresh_Stencil();
                ERIC::Play_Loose_Flic();
                SCORE::End_Of_Game_Hi_Score(MOX::local_player);
                MOX::current_screen = SCREEN_MAIN_MENU;
            } else {
                if (COLCALC::N_Living_Players() < 2) {
                    const auto winner = Get_Winner(game::current_state);
                    ERIC::Fast_Fade_Out();
                    ERIC::Play_Normal_Win_Flic();
                    if (winner != game::NO_PLAYER) SCORE::End_Of_Game_Hi_Score(winner);
                    MOX::current_screen = SCREEN_MAIN_MENU;
                } else if (const auto winner = council::Accepted_Winner(game::current_state); winner != game::NO_PLAYER) {
                    if (MOX::local_player != winner) {
                        ERIC::Play_Loose_Flic();
                    }
                    SCORE::End_Of_Game_Hi_Score(MOX::local_player);
                    MOX::current_screen = SCREEN_MAIN_MENU;
                } else {
                    for (int i = 0; i < game::current_state.player_count; ++i) {
                        if (game::current_state.players[i].captured_antares != 0) {
                            fields::Deactivate_Auto_Function();
                            ERIC::Play_All_Flics();
                            SCORE::End_Of_Game_Hi_Score(game::current_state.players[i].id);
                            MOX::current_screen = SCREEN_MAIN_MENU;
                        }
                    }
                }
            }
        }

        for (int i = 0; i < game::current_state.player_count; ++i) {
            game::current_state.players[i].player_done_flags = 0;
        }

    }
} // namespace NEXTTURN
