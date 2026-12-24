#include "pch.h"

#include "legacy_ids.h"
#include "ship_ids.h"

#include "lua/lua_game.h"

namespace NEXTTURN {

    bool Validate_Turn_Inputs(const game::s_game_state& world) {
        if (const char* reason = AIDATA::Validate_Inputs(world)) {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot calculate next turn: %s", reason);
            AIDATA::Reset(&AIDATA::state);
            return false;
        }
        return true;
    }


    bool Next_Turn_Calc() {
        auto& world = game::current_state;
        const auto& rules = world.rules;
        if (!Validate_Turn_Inputs(world)) return false;
        if (MOX::game_type >= 0 && MOX::game_type <= 1) {
            EVENTS::Clear_Deferred_Monster_Event_Target();
            fields::Assign_Auto_Function(SCORE::nullsub, 1);
        }

        MSG_::Allocate_Msg_Slots();

        if (rules.xenons_exist != 0 && world.antarans.invasion_check_suppressed == 0) {
            antarans::Antaran_Invasion_Check();
        }

        AIDATA::s_state* ai = &AIDATA::state;
        RUSS::Mox_Update();
        if (!AIDATA::Compute_AI_Data(ai, world, rules.game_difficulty, rules.strategic_combat_flag, world.stardate)) return false;
        DIP_SCRN::Resolve_Delayed_Diplomacy_Orders();
        DIP_SCRN::Set_Opportunity_Attacks();
        diplomac::Clear_Diplomacy_Messages(world);
        npcdiplo::NPC_Diplomacy(world, MOX::Tech_Grant_Context());
        diplomac::Diplomacy_Growth(world, *ai);
        aileader::Do_AI_Leaders(ai, world, MOX::Tech_Grant_Context());
        AIBUILD::Compute_Empire_Building_Needs(ai, world, rules.game_difficulty);
        aidudes::All_Colony_AI(ai, world, rules.game_difficulty, rules.strategic_combat_flag, world.stardate, MOX::cur_combat_x);
        AIMOVE::Move_All_AI(ai, world, rules.game_difficulty, rules.strategic_combat_flag);
        COLONIZE::All_AI_Colonize(world);
        aitech::All_AI_Tech_Select(ai, world, newtech::Live_Research_Context(world));
        RUSS::Mox_Update();
        maintain::Make_Scrap_Ships_Dead(world);
        REPORT::Initialize_Reports();
        TRADE::Process_Trade_And_Research_Agreements(world);
        SHIPMOVE::Move_All_Ships_Toward_Stars(world, MOX::game_type >= 2 && MOX::game_type <= 3);
        MAINSCR::Update_Ship_Icons_In_Between_Turns();
        spy::Resolve_Spies(world, ai->players.data(), MOX::Tech_Grant_Context());
        {
            orion2re::lua::game::s_authoritative_population_growth_scope
                population_growth_scope(
                    MOX::game_type != 2 && MOX::game_type != 3 ||
                    NETMOX::net.local_net_id != -1 &&
                        NETMOX::net.local_net_id ==
                            NETMOX::net.net_host_id);
            COLCALC::Refresh_Colony_Economy(world);
        }
        COLCALC::Apply_All_Player_Changes(world, MOX::Tech_Grant_Context());
        COLCALC::Apply_All_Colony_Changes(world, *ai);
        COLCALC::Do_Surrenders(world, MOX::Tech_Grant_Context());
        AIDATA::Complete_Turn(ai);
        COMBFIND::Search_For_Battles();
        aitech::Apply_Evolutionary_Upgrades(world);
        EVENTS::Determine_Event(world, EVENTS::force_event_type);
        SHIPMOVE::Unmark_Just_Built_AI_Ships(world);
        ERICNET::Do_All_Ships_XP_Check(world);
        EVENTS::Event_Twiddle();
        lostship::Lose_Out_Of_Range_Ships(world);
        COLCALC::Compute_Blockades();
        SETTLER::Move_Settlers(world);
        COLCALC::Refresh_Colony_Economy(world);
        SHIPMOVE::Allocate_New_Ship_Slots();
        OFFICER::Check_For_Officer_Level(world);
        OFFICER::Decrement_Officer_ETA(world);
        invasion::Check_All_Rebellions(world);
        INITSHIP::Repair_Ships_At_Colonies(world);
        COLONIZE::Allocate_New_Colony_Slots(world);
        CONTACT::Compute_Contacts(world);
        diplomac::Determine_First_Contacts(world);
        SHIPMOVE::Reset_Needless_Ignore_Combat_Ships_Flags(world);
        diplomac::Determine_Diplomacy_Messages(world);
        diplomac::End_Of_Turn_Diplomacy_Adjustments(world, MOX::local_player);

        if (MOX::game_type == 0 && RUSS::all_ai_game == 0) {
            council::Check_For_Council_Meeting();
        }

        uint8_t checked_players[MAX_PLAYERS] = {};
        for (int16_t checked_count = 0;
             checked_count < world.player_count;
             ++checked_count) {
            int16_t unchecked_rank = (int16_t)game_random::Random(world,
                (uint32_t)(world.player_count - checked_count));

            for (int16_t player_idx = 0;
                 player_idx < world.player_count;
                 ++player_idx) {
                if (checked_players[player_idx] != 0) {
                    continue;
                }

                --unchecked_rank;
                if (unchecked_rank != 0) {
                    continue;
                }

                OFFICER::Random_Officer_Check(world, world.players[player_idx].id);
                checked_players[player_idx] = 1;
                break;
            }
        }

        MSG_::Add_Ongoing_Event_Msgs();
        // Queue routine transit updates last so other reports get space first.
        SETTLER::Add_Enroute_Msgs(world);

        if (capture::Check_Release_Version() == 0) {
            OFFICER::Assert_Marooned_Leaders();
        }

        BILL::Record_History(game::current_state);
        ++world.stardate;

        if (MAINSCR::in_auto_next_turn_mode == 0) {
            mouse::Set_Mouse_List(&MOX::mouse_list_arrow, 1);
        }
        return true;
    }

} // namespace NEXTTURN
