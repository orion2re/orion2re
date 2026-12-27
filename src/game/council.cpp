#include "pch.h"
#include "string_overrides.h"

namespace council {
    const char lbx_00559a68[12] = "council.lbx";
    const char LBX_00559a74[12] = "council.LBX";

    s_mouse_list council_blank_mouse = {0, 0, 0, 0, 639, 479};
    s_colors council_normal_colors = {{150, 154, 155, 151, 152, 153, 154, 155}};
    s_colors council_highlight_colors = {{150, 155, 155, 152, 153, 155, 155, 155}};
    game::id_player council_nominee_[2]{};
    int16_t council_total_votes;
    int16_t council_nominee_vote_total[2];
    game::id_player council_members[MAX_PLAYERS]{};
    static std::array<bool, MAX_PLAYERS> member_response_shown{};
    uint8_t council_state;
    char* council_vote_message;
    s_animation_header* council_dark_race_seg[MAX_PLAYERS];
    game::id_player council_voter{};
    char* council_no_votes_message;
    int16_t council_vote_cast;
    int16_t council_member_votes[MAX_PLAYERS];
    s_animation_header* council_light_race_seg[MAX_PLAYERS];
    char* council_message;
    uint8_t player_voted_winner_message_id[20];
    char* council_votes_message;
    int16_t council_nominee_votes[2];
    void* council_mouse_bitmap;
    game::id_player winning_player{};
    s_animation_header* council_nominees_seg[2];
    uint8_t council_total_members;
    char* council_votes_total_message;
    uint8_t council_vote_for;

    bool Meeting_Is_Due(const game::s_game_state& state, const s_meeting_schedule& schedule) {
        const auto& progression = state.council;
        int16_t active_players = 0;
        for (int16_t i = 0; i < state.player_count; ++i) {
            if (state.players[i].eliminated == 0) {
                active_players++;
            }
        }

        int16_t owned_stars = 0;
        for (const auto& [key, star] : state.stars) {
            if (factions::Legacy_Code(star.owner) != -1) {
                owned_stars++;
            }
        }

        const int32_t current_turn_offset = state.stardate - 35000;
        if (current_turn_offset < schedule.first_meeting_delay) {
            return false;
        }

        if (progression.next_meeting_turn > current_turn_offset &&
            progression.phase != game::e_council_phase::not_convened) {
            return false;
        }

        if (active_players <= 2) {
            return false;
        }

        return owned_stars >= std::ssize(state.stars) / 2;
    }

    void Check_For_Council_Meeting() {
        auto& state = game::current_state;
        if (!Meeting_Is_Due(state, meeting_schedule)) return;
        const int32_t current_turn_offset = state.stardate - 35000;
        council::Main_Council_Screen();
        state.council.next_meeting_turn = (int16_t)(current_turn_offset + meeting_schedule.meeting_interval);
    }

    void __cdecl Control_Main_Council_Screen() {
        int16_t field_id;
        int16_t input_id;
        int16_t done = 0;

        fields::Assign_Auto_Function(Draw_Main_Council_Screen, 2);

        while (done == 0) {
            timer::Mark_Time();
            fields::Clear_Fields();

            field_id = fields::Add_Hidden_Field(0, 0, 639, 479, "", 0);
            input_id = fields::Get_Input();

            if (field_id == input_id) {
                done = 1;
            }

            if (done == 0) {
                Draw_Main_Council_Screen();
                RUSS::Mox_Sync_Update();
                timer::Release_Time(2);
            }
        }

        fields::Clear_Fields();
        fields::Deactivate_Auto_Function();
    }

    void __cdecl Main_Council_Screen() {
        fields::Deactivate_Help_List();
        fields::Enable_Draw_All_Fields();
        graphics::Reset_Window();
        video::Clip_Off();
        mouse::Set_Mouse_List(&council::council_blank_mouse, 1);
        JIM::Play_Streaming_Music(0x77 /* MUSIC_COUNCIL */, -1, 1);
        ERIC::Set_Fade_Percent(0);
        ERIC::Fast_Fade_Out();
        fields::Set_Input_Delay(1);
        fields::Clear_Fields();
        video::Set_Refresh_Stencil();
        MOX2::Get_Auto_Function(&EVENTS::jim_saved_autofunction);
        fields::Deactivate_Auto_Function();
        fields::Clear_Fields();
        council::Reload_Main_Council_Screen();
        council::council_state = 0;
        game::current_state.council.phase = game::e_council_phase::convened;
        council::council_nominee_vote_total[0] = 0;
        council::council_nominee_vote_total[1] = 0;
        fields::Assign_Auto_Function(council::Draw_Main_Council_Screen, 2);

        while (council::council_state != 0x63 /* 'c' */) {
            council::Get_Council_Message();
            council::Control_Main_Council_Screen();
            council::Next_Council_State();
            if (council::council_state == 2) {
                council::Council_Votes();
                council::Council_Finished_Voting();
                council::Council_Accept_Ruling();
            }
        }

        fields::Deactivate_Auto_Function();
        fields::Clear_Fields();
        game::current_state.report_progress.something_interesting_happened[MOX::Legacy_Local_Player_Slot()] = 1;
        file_ani::Reset_File_Animation_Buffer();
        JIM::Play_Background_Music();
        ERIC::Set_Fade_Percent(0);
        ERIC::Fast_Fade_Out();
        RUSS::Release_All_Blocks(MOX::screen_seg);
        MOX2::Put_Auto_Function(&EVENTS::jim_saved_autofunction);
        MISC::Fade_Into_Screen(MAINSCR::Draw_Main_Screen, &MOX::draw_main_screen_to_back, 0);
    }

    void __cdecl Draw_Main_Council_Screen() {
        int16_t x_coords[6] = {44, 520, 143, 444, 215, 377};
        int16_t y_coords[6] = {96, 100, 148, 149, 169, 168};
        char buffer[40];

        video::Set_Page_Off();
        fonts::Set_Outline_Color(0, 0);

        if (MOX::settings.animations_on == 1) {
            file_ani::Draw_Multi_File_Animation(0);
            if (file_ani::Get_Multi_File_Animation_Frame(0) == 0) {
                file_ani::Set_Multi_File_Animation_Frame(0, 1);
            }
        }

        fonts::Set_Outline_Color(0, 0);
        fonts::Set_Font_Style_Outline(2, &council::council_normal_colors);

        int16_t print_x = 30;
        for (int i = 0; i < 2; ++i) {
            if (council::council_nominee_vote_total[i] < 1) {
                strlcpy(buffer, council::council_no_votes_message, sizeof(buffer));
                JIM::Decode_Text_Race(buffer, council::council_nominee_[i], sizeof(buffer));
            } else {
                char* msg = (council::council_nominee_vote_total[i] < 2) ? council::council_vote_message : council::council_votes_message;
                strlcpy(buffer, msg, sizeof(buffer));
                JIM::Decode_Text_Name_And_Stat(buffer, council::council_nominee_[i], council::council_nominee_vote_total[i], sizeof(buffer));
            }
            fonts::Print(print_x, 30, buffer);
            print_x += 421;
        }

        snprintf(buffer, sizeof(buffer), "%d %s", (int)council::council_total_votes, council::council_votes_total_message);
        fonts::Print_Centered(320, 30, buffer);

        for (int i = 0; i < council::council_total_members; ++i) {
            s_animation_header* anim;
            if ((council::council_state == 2 || council::council_state == 3) && council::council_members[i] == council::council_voter) {
                anim = council::council_light_race_seg[i];
            } else {
                anim = council::council_dark_race_seg[i];
            }
            animate::Draw(x_coords[i], y_coords[i], anim);
        }

        int16_t nominee_x = 115;
        for (int i = 0; i < 2; ++i) {
            int16_t frame = animate::Get_Current_Frame(council::council_nominees_seg[i]);
            animate::Draw(nominee_x, 225, council::council_nominees_seg[i]);
            if (council::council_nominee_[i] != council::council_voter) {
                animate::Set_Animation_Frame(council::council_nominees_seg[i], frame);
            }
            nominee_x += 205;
        }

        fonts::Set_Outline_Color(0, 0);
        fonts::Set_Font_Style_Outline(4, &council::council_normal_colors);

        int16_t msg_h = BILL::_Get_Paragraph_Max_Height(550, council::council_message);
        BILL::_Print_Paragraph(55, 470 - msg_h, 550, council::council_message, 2);

        JIM::Play_Streaming_Music(119 /* 0x77 */, -1, 1);
        RUSS::Mox_Update();
    }

    void Council_Player_Vote() {
        char list_items[4][25];
        char title_msg[48];
        int16_t vote_choice = 0;

        int8_t list_metadata;
        uint8_t active_mask[4];

        fields::Assign_Auto_Function(council::Draw_Main_Council_Screen, 2);

        council::council_vote_cast = council::Get_Num_Votes(game::current_state, MOX::local_player);
        council::council_voter = MOX::local_player;

        for (int i = 0; i < 4; ++i) {
            list_items[i][0] = '\0';
        }

        JIM::Get_Text_Message("jimtext.lbx", 23 /* COUNCIL_VOTE_CAST_INFO */, title_msg, sizeof(title_msg));
        JIM::Decode_Text_Stat(title_msg, council::council_vote_cast, sizeof(title_msg));

        if (MOX::local_player == council::council_nominee_[0]) {
            JIM::Get_Text_Message("jimtext.lbx", 24 /* ME */, list_items[0], sizeof(list_items[0]));
        } else {
            snprintf(list_items[0], sizeof(list_items[0]), "  %s", game::current_state.players.at(council::council_nominee_[0].id).name);
        }

        if (MOX::local_player == council::council_nominee_[1]) {
            JIM::Get_Text_Message("jimtext.lbx", 24 /* ME */, list_items[1], sizeof(list_items[1]));
        } else {
            snprintf(list_items[1], sizeof(list_items[1]), "  %s", game::current_state.players.at(council::council_nominee_[1].id).name);
        }

        JIM::Get_Text_Message("jimtext.lbx", 25 /* ABSTAIN */, list_items[2], sizeof(list_items[2]));

        active_mask[0] = 1;
        active_mask[1] = 1;
        active_mask[2] = 1;
        active_mask[3] = 1;
        fonts::Set_Outline_Color(0, 0);
        fonts::Set_Font_Style(4, &council::council_normal_colors);
        fonts::Set_Font_Highlight_Colors(&council::council_highlight_colors);
        fonts::Set_Font_LF(4);

        council::council_message[0] = '\0';
        list_metadata = 0;

        int16_t selection = fields::Get_List_Field(
            214, 388, 180, title_msg, (char*)list_items, 25, &list_metadata, active_mask, 17, nullptr, 0, nullptr, 0, 0);

        if (selection == 0) {
            council::winning_player = council::council_nominee_[0];
            vote_choice = 1;
            game::current_state.players.at(council::council_voter.id).council_voted_for = council::council_nominee_[0];
        } else if (selection == 1) {
            council::winning_player = council::council_nominee_[1];
            vote_choice = 2;
            game::current_state.players.at(council::council_voter.id).council_voted_for = council::council_nominee_[1];
        } else if (selection == 2) {
            vote_choice = 0;
            game::current_state.players.at(council::council_voter.id).council_voted_for = game::NO_PLAYER;
        } else {
            vote_choice = 0;
        }

        council::Council_Vote_Result((int8_t)vote_choice, MOX::local_player);
        fields::Clear_Fields();
        fields::Deactivate_Auto_Function();
        council::council_voter = game::NO_PLAYER;
    }

    void Record_Ballot(game::s_game_state& state, game::id_player player, int8_t choice, int16_t weight,
        std::span<const game::id_player, 2> nominees, std::span<int16_t, 2> totals) {
        auto& voter = state.players.at(player.id);
        if (choice == 0) {
            diplomac::Change_Relations(state, -6, player, nominees[1], 0, 0, 0);
            diplomac::Change_Relations(state, -6, player, nominees[0], 0, 0, 0);
            voter.council_voted_for = game::NO_PLAYER;
        } else if (choice == 1 || choice == 2) {
            const auto index = choice - 1;
            totals[index] += weight;
            diplomac::Change_Relations(state, 24, player, nominees[index], 16, 0, 0);
            diplomac::Change_Relations(state, -12, player, nominees[1 - index], 9, 0, 0);
            voter.council_voted_for = nominees[index];
        }
    }

    void Council_Vote_Result(int8_t vote_choice, game::id_player player) {
        if (vote_choice == 0) {
            council::council_state = 3;
        } else if (vote_choice == 1 || vote_choice == 2) {
            council::council_state = 2;
            council::council_vote_for = vote_choice - 1;
        }

        Record_Ballot(game::current_state, player, vote_choice, council_vote_cast, council_nominee_, council_nominee_vote_total);
        council::Get_Council_Message();
        council::Control_Main_Council_Screen();
    }

    int16_t Get_Num_Votes(const game::s_game_state& state, game::id_player player) {
        int16_t total_pop = state.players.at(player.id).total_pop;

        if ((total_pop % 10) == 0) {
            return total_pop / 10;
        }

        return (total_pop / 10) + 1;
    }

    game::id_player Select_Nominee(const game::s_game_state& state, game::id_player excluded, game::id_player fallback) {
        int16_t max_votes = 0;
        auto nominee = fallback;
        for (int16_t slot = 0; slot < state.player_count; ++slot) {
            const auto& player = state.players[slot];
            if (player.eliminated != 0 || player.id == excluded) continue;
            const auto votes = Get_Num_Votes(state, player.id);
            if (max_votes < votes) {
                max_votes = votes;
                nominee = player.id;
            }
        }
        return nominee;
    }

    int8_t Choose_NPC_Ballot(game::s_game_state& state, game::id_player voter, std::span<const game::id_player, 2> nominees) {
        const bool first = Vote_Check(state, nominees[0], voter, nominees[1]);
        const bool second = Vote_Check(state, nominees[1], voter, nominees[0]);
        if (first == second) return 0;
        return first ? 1 : 2;
    }

    void __cdecl Next_Council_State() {
        switch (council::council_state) {
            case 0:
                council::council_state = 1;
                break;
            case 1:
                council::council_state = 2;
                break;
            case 2:
            case 3:
                /* No operation for these states. */
                break;
            case 4:
            case 5:
            case 6:
                council::council_state = 99 /* 0x63 */;
                break;
            default:
                break;
        }
    }

    static uint8_t Collect_Members(const game::s_game_state& state, std::span<const game::id_player, 2> nominees,
        std::span<game::id_player, MAX_PLAYERS> members) {
        uint8_t count = 0;
        for (int16_t i = 0; i < state.player_count; ++i) {
            const auto& candidate = state.players[i];
            if (!candidate.eliminated && candidate.id != nominees[0] && candidate.id != nominees[1]) {
                members[count++] = candidate.id;
            }
        }
        return count;
    }

    static int16_t Weigh_Slate(const game::s_game_state& state, std::span<const game::id_player, 2> nominees,
        std::span<game::id_player> members, std::span<int16_t> weights, std::span<int16_t, 2> nominee_weights) {
        int16_t total = 0;
        for (size_t i = 0; i < members.size(); ++i) {
            weights[i] = Get_Num_Votes(state, members[i]);
            total += weights[i];
            // Stable descending order: ties keep their original roster order.
            for (size_t j = i; j > 0 && weights[j - 1] < weights[j]; --j) {
                std::swap(weights[j - 1], weights[j]);
                std::swap(members[j - 1], members[j]);
            }
        }
        for (size_t i = 0; i < nominees.size(); ++i) {
            nominee_weights[i] = Get_Num_Votes(state, nominees[i]);
            total += nominee_weights[i];
        }
        return total;
    }

    template<class Emit>
    static void Cast_Automatic_Ballots(game::s_game_state& state, game::id_player local,
        std::span<const game::id_player, 2> nominees, std::span<const game::id_player> members,
        std::span<const int16_t> weights, std::span<const int16_t, 2> nominee_weights, Emit emit) {
        for (size_t i = 0; i < members.size(); ++i) {
            const auto voter = members[i];
            if (voter != local && voter != nominees[0] && voter != nominees[1]) {
                emit(voter, Choose_NPC_Ballot(state, voter, nominees), weights[i]);
            }
        }
        for (int8_t i = 0; i < 2; ++i) {
            if (nominees[i] != local) emit(nominees[i], nominee_weights[i] >= 1 ? i + 1 : 0, nominee_weights[i]);
        }
    }

    void __cdecl Council_Votes() {
        Cast_Automatic_Ballots(game::current_state, MOX::local_player, council_nominee_,
            {council_members, council_total_members}, {council_member_votes, council_total_members}, council_nominee_votes,
            [](game::id_player voter, int8_t choice, int16_t weight) {
                council_vote_cast = weight;
                council_voter = voter;
                Council_Vote_Result(choice, voter);
            });
        Council_Player_Vote();
    }

    void __cdecl Reload_Main_Council_Screen() {
        s_animation_header* mouse_h;
        const auto& state = game::current_state;

        council_mouse_bitmap = allocate::Allocate_First_Block(MOX::screen_seg, 917 /* 0x395 */);
        mouse_h = (s_animation_header*)farload::Far_Reload_Next(council::LBX_00559a74, 0, MOX::screen_seg);
        bitmap::Clear_Mouse_Image(0);
        bitmap::Create_Blank_Bitmap(30, 30, council_mouse_bitmap);
        bitmap::Draw_Picture_To_Bitmap((s_animation_header*)council_mouse_bitmap, mouse_h);
        video::Set_Page_Off();
        animate::Draw_Palette(mouse_h);
        palette::Set_Palette_Changes(0, 255);
        graphics::Fill(0, 0, 639, 479, 0);
        bitmap::Draw_Bitmap_To_Mouse(0, 0, (s_animation_header*)council_mouse_bitmap, 0);

        council_nominee_[0] = Select_Nominee(state, game::NO_PLAYER, council_nominee_[0]);
        council_nominee_[1] = Select_Nominee(state, council_nominee_[0], council_nominee_[1]);

        council_total_members = Collect_Members(state, council_nominee_, council_members);

        RUSS::Mox_Update();
        council_total_votes = Weigh_Slate(state, council_nominee_, {council_members, council_total_members},
            {council_member_votes, council_total_members}, council_nominee_votes);

        for (int16_t i = 0; i < (int16_t)council_total_members; ++i) {
            uint8_t race = game::current_state.players.at(council_members[i].id).race;
            int16_t resource_idx = (int16_t)race * 6 + i + 2;
            if (i == 0) {
                council_light_race_seg[i] = (s_animation_header*)farload::Far_Reload(council::lbx_00559a68, resource_idx, MOX::screen_seg);
            } else {
                council_light_race_seg[i] = (s_animation_header*)farload::Far_Reload_Next(council::lbx_00559a68, resource_idx, MOX::screen_seg);
            }
            council_dark_race_seg[i] = (s_animation_header*)farload::Far_Reload_Next(council::lbx_00559a68, (int16_t)race * 6 + i + 80 /* 0x50 */, MOX::screen_seg);
        }

        RUSS::Mox_Update();
        uint8_t nominee0_race = game::current_state.players.at(council_nominee_[0].id).race;
        council_nominees_seg[0] = (s_animation_header*)farload::Far_Reload_Next(council::lbx_00559a68, (int16_t)nominee0_race * 2 + 158 /* 0x9E */, MOX::screen_seg);
        uint8_t nominee1_race = game::current_state.players.at(council_nominee_[1].id).race;
        council_nominees_seg[1] = (s_animation_header*)farload::Far_Reload_Next(council::lbx_00559a68, (int16_t)nominee1_race * 2 + 159 /* 0x9F */, MOX::screen_seg);

        council_no_votes_message = (char*)allocate::Allocate_Next_Block(MOX::screen_seg, 30 /* 0x1E */);
        council_vote_message = (char*)allocate::Allocate_Next_Block(MOX::screen_seg, 30 /* 0x1E */);
        council_votes_message = (char*)allocate::Allocate_Next_Block(MOX::screen_seg, 30 /* 0x1E */);
        council_votes_total_message = (char*)allocate::Allocate_Next_Block(MOX::screen_seg, 30 /* 0x1E */);
        council_message = (char*)allocate::Allocate_Next_Block(MOX::screen_seg, 210 /* 0xD2 */);

        int32_t ani_buffer_size = allocate::Get_Remaining_Block_Space(MOX::screen_seg) - 100;
        void* ani_buffer = allocate::Allocate_Next_Block(MOX::screen_seg, ani_buffer_size);
        file_ani::Set_File_Animation_Buffer(ani_buffer);
        video::Set_Refresh_Stencil();
        file_ani::Open_Multi_File_Animation(council::LBX_00559a74, 1, 0);
        video::Set_Page_Off();
        file_ani::Draw_Multi_File_Animation(0);
        video::Copy_Off_To_Back();
        RUSS::Mox_Update();
        mouse::Set_Mouse_List(&MOX::mouse_list_arrow, 1);
        Load_Council_Text_Messages();
        RUSS::Mox_Update();
        council_voter = game::NO_PLAYER;
    }

    void __cdecl Get_Council_Message() {
        char temp_buffer[80];

        switch (council_state) {
            case 0:
                JIM::Get_Text_Message("jimtext.lbx", 15, council_message, 200);
                break;

            case 1:
                JIM::Get_Text_Message("jimtext.lbx", 16, council_message, 200);
                JIM::Decode_Text_Name_And_Name(council_message, council_nominee_[0], council_nominee_[1], 200);
                break;

            case 2:
                JIM::Get_Text_Message("jimtext.lbx", 17, council_message, 200);
                JIM::Decode_Text_Name_And_Stat(council_message, council_nominee_[council_vote_for], council_vote_cast, 200);
                break;

            case 3:
                JIM::Get_Text_Message("jimtext.lbx", 18, council_message, 200);
                JIM::Decode_Text_Name_And_Stat(council_message, council_voter, council_vote_cast, 200);
                break;

            case 4:
                JIM::Get_Text_Message("jimtext.lbx", 19, council_message, 200);
                JIM::Decode_Text_Race(council_message, council_nominee_[council_vote_for], 200);
                break;

            case 5:
                JIM::Get_Text_Message("jimtext.lbx", 20, council_message, 200);
                break;

            case 6:
                JIM::Get_Text_Message("jimtext.lbx", 21, council_message, 200);
                if (game::current_state.council.phase == game::e_council_phase::local_nominee_won) {
                    JIM::Get_Text_Message("jimtext.lbx", 22, temp_buffer, sizeof(temp_buffer));
                    JIM::Decode_Text_Race(temp_buffer, winning_player, sizeof(temp_buffer));
                    strlcat(council_message, temp_buffer, 210);
                }
                break;

            default:
                break;
        }
    }

    int8_t Resolve_Ballots(game::s_game_state& state, game::id_player local_player, int16_t eligible_votes,
        std::span<const game::id_player, 2> nominees, std::span<const int16_t, 2> totals) {
        const int32_t threshold = (eligible_votes * 2 + 2) / 3;
        for (int8_t index = 0; index < 2; ++index) {
            if (totals[index] < threshold) continue;
            state.council.phase = nominees[index] == local_player
                ? game::e_council_phase::local_nominee_won : game::e_council_phase::other_nominee_won;
            return index;
        }
        return -1;
    }

    void __cdecl Council_Finished_Voting() {
        const auto winner = Resolve_Ballots(game::current_state, MOX::local_player, council_total_votes,
            council_nominee_, council_nominee_vote_total);
        if (winner >= 0) {
            council::council_vote_for = winner;
            council::council_state = 4;
        } else {
            council::council_state = 5;
        }

        council::Get_Council_Message();
        council::Control_Main_Council_Screen();
        council::Next_Council_State();
    }

    void Record_Accepted_Winner(game::s_game_state& state, game::id_player winner) {
        state.players.at(winner.id).won_council_vote = 1;
    }

    static game::id_player Rejection_Leader(game::id_player local, std::span<const game::id_player, 2> nominees, int winner) {
        // If the local nominee rejects their own win, the other nominee leads the opposition.
        return nominees[winner] == local ? nominees[1 - winner] : nominees[winner];
    }

    static void Settle_Rejected_Ruling(game::s_game_state& state, game::id_player local, game::id_player opposition,
        const game::s_tech_grant_context& tech_grant) {
        for (int16_t i = 0; i < state.player_count; ++i) {
            const auto& member = state.players[i];
            if (!member.eliminated && member.id != local && member.id != opposition &&
                COLCALC::May_Surrender_Empire(state, member.id, opposition)) {
                COLCALC::Surrender_Empire(state, member.id, opposition);
            }
        }
        COLCALC::Do_Surrenders(state, tech_grant);
        diplomac::Break_Trade(state, opposition, local);
        diplomac::Break_Research(state, opposition, local);
        diplomac::Break_Tribute(state, opposition, local);
        diplomac::Break_Treaties(state, opposition, local);
        diplomac::Declare_War(state, opposition, local);
    }

    bool Run_Meeting(game::s_game_state& state, game::id_player local, const s_meeting_policy& policy,
        const game::s_tech_grant_context& tech_grant) {
        if (!policy.ballot || !policy.accept_ruling || state.player_count <= 0 || state.player_count > MAX_PLAYERS ||
            local.id >= static_cast<unsigned>(state.player_count) || state.players[local.id].eliminated ||
            !Meeting_Is_Due(state, policy.schedule)) return false;
        const auto turn_offset = state.stardate - 35000;
        const auto nominate = [&](game::id_player excluded) {
            auto fallback = game::NO_PLAYER;
            for (int16_t i = 0; i < state.player_count; ++i) {
                if (!state.players[i].eliminated && state.players[i].id != excluded) {
                    fallback = state.players[i].id;
                    break;
                }
            }
            return Select_Nominee(state, excluded, fallback);
        };
        const auto first = nominate(game::NO_PLAYER);
        const game::id_player nominees[]{first, nominate(first)};
        game::id_player members[MAX_PLAYERS]{};
        int16_t weights[MAX_PLAYERS]{}, nominee_weights[2]{}, totals[2]{};
        const auto count = Collect_Members(state, nominees, members);
        const auto eligible_votes = Weigh_Slate(state, nominees, {members, count}, {weights, count}, nominee_weights);
        state.council.phase = game::e_council_phase::convened;
        Cast_Automatic_Ballots(state, local, nominees, {members, count}, {weights, count}, nominee_weights,
            [&](game::id_player voter, int8_t choice, int16_t weight) { Record_Ballot(state, voter, choice, weight, nominees, totals); });
        const auto weight = Get_Num_Votes(state, local);
        const auto choice = policy.ballot(state, local, std::span<const game::id_player, 2>{nominees});
        Record_Ballot(state, local, choice >= 0 && choice <= 2 ? choice : 0, weight, nominees, totals);
        const auto winner = Resolve_Ballots(state, local, eligible_votes, nominees, totals);
        if (winner >= 0) {
            if (policy.accept_ruling(state, local, nominees[winner])) Record_Accepted_Winner(state, nominees[winner]);
            else Settle_Rejected_Ruling(state, local, Rejection_Leader(local, nominees, winner), tech_grant);
        }
        state.report_progress.something_interesting_happened[local.id] = 1;
        state.council.next_meeting_turn = static_cast<int16_t>(turn_offset + policy.schedule.meeting_interval);
        return true;
    }

    void Council_Accept_Ruling() {
        char choice_labels[3][25];
        char prompt_text[40];
        int8_t list_metadata[2];
        uint8_t active_mask[4];

        fields::Assign_Auto_Function(Draw_Main_Council_Screen, 2);

        const auto phase = game::current_state.council.phase;
        if (phase == game::e_council_phase::local_nominee_won || phase == game::e_council_phase::other_nominee_won) {
            *council::council_message = '\0';
            fonts::Set_Outline_Color(0, 0);
            fonts::Set_Font_Style(4, &council::council_normal_colors);
            fonts::Set_Font_Highlight_Colors(&council::council_highlight_colors);
            fonts::Set_Font_LF(4);

            JIM::Get_Text_Message("jimtext.lbx", 0x1A, choice_labels[0], sizeof(choice_labels[0]));
            JIM::Get_Text_Message("jimtext.lbx", 0x1B, choice_labels[1], sizeof(choice_labels[1]));
            JIM::Get_Text_Message("jimtext.lbx", 0x1C, prompt_text, sizeof(prompt_text));

            choice_labels[2][0] = '\0';
            list_metadata[0] = 0;
            list_metadata[1] = 0;
            active_mask[0] = 1;
            active_mask[1] = 1;
            active_mask[2] = 1;
            active_mask[3] = 1;

            int16_t selection = fields::Get_List_Field(
                0xD6, 0x184, 0xB4, prompt_text, choice_labels[0], 0x19, list_metadata, active_mask, 0x11, nullptr, 0, nullptr, 0, 0);

            if (selection == 0) {
                council::council_state = 0x63 /* 99 */;
                const auto winner = council::council_nominee_[council::council_vote_for];

                if (MOX::local_player == winner) {
                    Council_Player_Voted_Winner();
                    ERIC::Play_Diplomatic_Win_Flic();
                }

                Record_Accepted_Winner(game::current_state, winner);
            } else if (selection == 1) {
                council::council_state = 6;
                council::winning_player = Rejection_Leader(MOX::local_player, council_nominee_, council_vote_for);

                council::Get_Council_Message();
                council::Control_Main_Council_Screen();
                council::Next_Council_State();

                Settle_Rejected_Ruling(game::current_state, MOX::local_player, council::winning_player, MOX::Tech_Grant_Context());
            }
        }

        fields::Deactivate_Auto_Function();
        fields::Clear_Fields();
    }

    void Council_Player_Voted_Winner() {
        memset(player_voted_winner_message_id, 0xff, sizeof(player_voted_winner_message_id));

        fields::Assign_Auto_Function(Draw_Council_Player_Voted_Winner, 2);

        /* Select the nominee index opposite to the player's vote. */
        member_response_shown.fill(false);
        const auto other_nominee = council_nominee_[council_vote_for == 0 ? 1 : 0];
        Drive_Council_Player_Voted_Winner(other_nominee, 0);

        if (council_total_members != 0) {
            for (int i = 0; i < (int)council_total_members; ++i) {
                member_response_shown[i] = true;
                Drive_Council_Player_Voted_Winner(council_members[i], 0);
            }
        }
    }

    void __cdecl Load_Council_Text_Messages() {
        JIM::Get_Text_Message(DIP_SCRN::s_jimtext_lbx_00552360, 11, council_no_votes_message, 30);
        JIM::Get_Text_Message(DIP_SCRN::s_jimtext_lbx_00552360, 12, council_vote_message, 30);
        JIM::Get_Text_Message(DIP_SCRN::s_jimtext_lbx_00552360, 13, council_votes_message, 30);
        JIM::Get_Text_Message(DIP_SCRN::s_jimtext_lbx_00552360, 14, council_votes_total_message, 30);
    }

    bool Vote_Check(game::s_game_state& state, game::id_player candidate, game::id_player voter, game::id_player opponent) {
        const auto candidate_idx = candidate.id;
        const auto opponent_idx = opponent.id;
        const auto& voter_record = state.players[voter.id];
        const auto& candidate_record = state.players[candidate_idx];
        int16_t vote_score;
        int8_t treaty_type = voter_record.treaty[candidate_idx];

        if (treaty_type >= 4 /* TREATY_ALLIANCE */) {
            vote_score = -1;
        } else if (treaty_type == 2 /* TREATY_PEACE */) {
            vote_score = 200;
        } else {
            /* Base score calculated from diplomatic standing and trust. */
            vote_score = voter_record.broken_treaties_modifier[candidate_idx] +
                ((voter_record.trust_worthiness[candidate_idx] -
                     voter_record.diplomacy_proposal_rejection[candidate_idx] * 10) *
                    2) +
                voter_record.relations[candidate_idx];

            /* If the voter is allied with the opposing candidate, increase the score requirement. */
            if (voter_record.treaty[opponent_idx] >= 4 /* TREATY_ALLIANCE */) {
                vote_score += 100;
            }

            /* Favor the current Orion owner. */
            if (candidate != game::NO_PLAYER && HACCESS::Orion_Owner(state) == candidate) {
                vote_score += 40;
            }

            /* Apply diplomatic trait modifiers. */
            if (candidate_record.traits[TRAIT_CHARISMATIC] == 1) {
                vote_score += 40;
            }
            if (candidate_record.traits[TRAIT_REPULSIVE] == 1) {
                vote_score -= 100;
            }

            /* Apply the relevant diplomacy tech modifier. */
            if (candidate_record.tech_applications[TECH_APP_XENO_PSYCHOLOGY] == TECH_RESEARCH_STATUS_RESEARCHED) {
                vote_score += 30;
            }

            /* Favor the same candidate as in the previous council vote. */
            if (voter_record.council_voted_for == candidate) {
                vote_score += 50;
            }

            /* Apply active treaty bonuses. */
            if (treaty_type == 1 /* TREATY_NON_AGGRESSION */) {
                vote_score += 50;
            }
            if (voter_record.trade_treaty[candidate_idx] != 0) {
                vote_score += 25;
            }
            if (voter_record.research_treaty[candidate_idx] != 0) {
                vote_score += 25;
            }

            if (candidate_record.objectives == PLAYER_OBJECTIVE_HUMAN) {
                const auto difficulty = state.rules.game_difficulty;
                if (difficulty > GAME_DIFFICULTY_AVERAGE) {
                    vote_score = (int16_t)((vote_score * 6) / (difficulty + 6));
                }
            }
        }

        /* Determine whether the vote is cast based on the final score. */
        return (int32_t)game_random::Random(state, 200) <= (int32_t)vote_score;
    }

    void __cdecl Get_Player_Voted_Winner_Message(int16_t unused_callback_arg) {
        (void)unused_callback_arg;
        int16_t message_idx;
        do {
            /* BUG: message_idx can be -1 if Random_(14) returns 0. */
            message_idx = (int16_t)game_random::Random(14) - 1;
        } while (player_voted_winner_message_id[message_idx] != 0xFF);

        player_voted_winner_message_id[message_idx] = (uint8_t)message_idx;

        /* Calculate the entry index for the current language block. */
        int32_t message_entry_idx = (int16_t)((int16_t)MOX::settings.language * 14 + message_idx);

        string_overrides::Load_Message("councmsg.lbx", message_entry_idx, 0, 200,
            message_idx + 1, council_message, 200);
    }

    void Drive_Council_Player_Voted_Winner(game::id_player player, int16_t unused_callback_arg) {
        Get_Player_Voted_Winner_Message(unused_callback_arg);

        int16_t race_anim_id = game::current_state.players.at(player.id).race + 0xB8;
        file_ani::Open_Multi_File_Animation("council.LBX", race_anim_id, 1);

        bool exit_loop = false;
        while (!exit_loop) {
            timer::Mark_Time();
            fields::Clear_Fields();

            int16_t hidden_field_id = fields::Add_Hidden_Field(0, 0, 639, 479, "", 0);
            int16_t input_id = fields::Get_Input();

            if (hidden_field_id == input_id) {
                exit_loop = true;
            }

            if (!exit_loop) {
                Draw_Council_Player_Voted_Winner();
                RUSS::Mox_Sync_Update();
                timer::Release_Time(2);
            }
        }
    }

    void __cdecl Draw_Council_Player_Voted_Winner() {
        int16_t x_coords[6] = {44, 520, 143, 444, 215, 377};
        int16_t y_coords[6] = {96, 100, 148, 149, 169, 168};

        video::Set_Page_Off();
        fonts::Set_Outline_Color(0, 0);

        if (MOX::settings.animations_on == 1) {
            file_ani::Draw_Multi_File_Animation(0);
            if (file_ani::Get_Multi_File_Animation_Frame(0) == 0) {
                file_ani::Set_Multi_File_Animation_Frame(0, 1);
            }
            file_ani::Draw_Multi_File_Animation(1);
        }

        for (int i = 0; i < (int)council_total_members; ++i) {
            if (!member_response_shown[i]) {
                animate::Draw(x_coords[i], y_coords[i], council_dark_race_seg[i]);
            }
        }

        fonts::Set_Outline_Color(0, 0);
        fonts::Set_Font_Style_Outline(4, &council_normal_colors);

        int16_t msg_height = BILL::_Get_Paragraph_Max_Height(550, council_message);
        BILL::_Print_Paragraph(55, 470 - msg_height, 550, council_message, 2);

        JIM::Play_Streaming_Music(119 /* 0x77 */, -1, 1);
        RUSS::Mox_Update();
    }
} // namespace council
