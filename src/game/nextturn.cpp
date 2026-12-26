#include "pch.h"

#include "legacy_ids.h"
#include "ship_ids.h"
#include "ship_slots.h"

#include "lua/lua_game.h"

namespace NEXTTURN {

    static bool Validate_Turn_Inputs(const game::s_game_state& world, AIDATA::s_state& ai) {
        if (const char* reason = AIDATA::Validate_Inputs(world)) {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot calculate next turn: %s", reason);
            AIDATA::Reset(&ai);
            return false;
        }
        return true;
    }


    bool Validate_Turn_Inputs(const game::s_game_state& world) {
        return Validate_Turn_Inputs(world, AIDATA::state);
    }

    static bool Run_Turn(game::s_game_state& world, AIDATA::s_state& ai, const s_detached_turn_context* detached,
        bool precombat_only = false, t_phase_observer observer = nullptr, void* observer_context = nullptr) {
        const auto completed = [&](const char* phase) { if (observer) observer(observer_context, phase); };
        const auto& rules = world.rules;
        if (!Validate_Turn_Inputs(world, ai)) return false;
        const auto tech_grant = [&]() -> game::s_tech_grant_context {
            if (!detached) return MOX::Tech_Grant_Context();
            return {rules.game_difficulty, rules.strategic_combat_flag, world.stardate, detached->combat_x, rules.xenons_exist != 0};
        };
        if (!detached && MOX::game_type >= 0 && MOX::game_type <= 1) {
            EVENTS::Clear_Deferred_Monster_Event_Target();
            fields::Assign_Auto_Function(SCORE::nullsub, 1);
        }

        MSG_::Allocate_Msg_Slots(world);

        if (rules.xenons_exist != 0 && world.antarans.invasion_check_suppressed == 0) {
            if (detached) antarans::Antaran_Invasion_Check(world, detached->placement);
            else antarans::Antaran_Invasion_Check();
        }

        if (!detached) RUSS::Mox_Update();
        completed("prepare");
        if (!AIDATA::Compute_AI_Data(&ai, world, rules.game_difficulty, rules.strategic_combat_flag, world.stardate)) return false;
        completed("ai_data");
        diplomac::Prepare_Turn_Diplomacy(world, ai);
        npcdiplo::NPC_Diplomacy(world, tech_grant());
        diplomac::Diplomacy_Growth(world, ai);
        completed("diplomacy");
        aileader::Do_AI_Leaders(&ai, world, tech_grant());
        completed("leaders");
        aidudes::Run_Colony_AI(world, ai, detached ? detached->combat_x : MOX::cur_combat_x);
        completed("colony_ai");
        AIMOVE::Move_All_AI(&ai, world, rules.game_difficulty, rules.strategic_combat_flag);
        completed("movement_ai");
        COLONIZE::All_AI_Colonize(world);
        if (detached) {
            auto research = detached->research;
            research.difficulty = rules.game_difficulty;
            research.strategic_combat = rules.strategic_combat_flag != 0;
            research.stardate = world.stardate;
            research.xenons_exist = rules.xenons_exist != 0;
            aitech::All_AI_Tech_Select(&ai, world, research);
        } else {
            aitech::All_AI_Tech_Select(&ai, world, newtech::Live_Research_Context(world));
            RUSS::Mox_Update();
        }
        completed("colonization_research");
        maintain::Make_Scrap_Ships_Dead(world);
        REPORT::Initialize_Reports(world);
        TRADE::Process_Trade_And_Research_Agreements(world);
        SHIPMOVE::Move_All_Ships_Toward_Stars(world, !detached && MOX::game_type >= 2 && MOX::game_type <= 3);
        if (!detached) MAINSCR::Update_Ship_Icons_In_Between_Turns();
        completed("production_movement");
        spy::Resolve_Spies(world, ai.players.data(), tech_grant());
        if (detached) {
            COLCALC::Refresh_Colony_Economy(world);
        } else {
            orion2re::lua::game::s_authoritative_population_growth_scope
                population_growth_scope(
                    MOX::game_type != 2 && MOX::game_type != 3 ||
                    NETMOX::net.local_net_id != -1 &&
                        NETMOX::net.local_net_id ==
                            NETMOX::net.net_host_id);
            COLCALC::Refresh_Colony_Economy(world);
        }
        completed("spy_colony_calculation");
        COLCALC::Apply_All_Player_Changes(world, tech_grant());
        COLCALC::Apply_All_Colony_Changes(world, ai);
        COLCALC::Do_Surrenders(world, tech_grant());
        AIDATA::Complete_Turn(&ai);
        completed("apply_changes");
        if (precombat_only) return true;
        if (detached) COMBFIND::Resolve_Automated_Battles(world, ai, tech_grant(), detached->resolve_encounter);
        else COMBFIND::Search_For_Battles();
        completed("encounters");
        aitech::Apply_Evolutionary_Upgrades(world);
        EVENTS::Determine_Event(world, detached ? detached->forced_event : EVENTS::force_event_type);
        SHIPMOVE::Unmark_Just_Built_AI_Ships(world);
        ERICNET::Do_All_Ships_XP_Check(world);
        if (detached) {
            EVENTS::Event_Twiddle(world, tech_grant(), detached->placement);
            Reconcile_After_Events(world, detached->viewer, 0);
            if (detached->council_policy) council::Run_Meeting(world, detached->viewer, *detached->council_policy, tech_grant());
            if (detached->council_checkpoint) detached->council_checkpoint(world);
        } else {
            EVENTS::Event_Twiddle();
            Reconcile_After_Events(world, MOX::local_player, MOX::game_type);
            if (MOX::game_type == 0 && RUSS::all_ai_game == 0) council::Check_For_Council_Meeting();
        }

        Finalize_Turn(world);

        if (!detached && MAINSCR::in_auto_next_turn_mode == 0) {
            mouse::Set_Mouse_List(&MOX::mouse_list_arrow, 1);
        }
        completed("events_council_finalize");
        return true;
    }

    bool Next_Turn_Calc() {
        return Run_Turn(game::current_state, AIDATA::state, nullptr);
    }

    bool Profile_Live_Turn(bool precombat_only, t_phase_observer observer, void* context) {
        return Run_Turn(game::current_state, AIDATA::state, nullptr, precombat_only, observer, context);
    }

    bool Run_Detached_Turn(game::s_game_state& world, AIDATA::s_state& ai, const s_detached_turn_context& context) {
        if (&world == &game::current_state || &ai == &AIDATA::state ||
            (!context.resolve_encounter && world.rules.strategic_combat_flag != 1)) return false;
        return Run_Turn(world, ai, &context);
    }

    void Reconcile_After_Events(game::s_game_state& world, game::id_player local_player, int game_type) {
        lostship::Lose_Out_Of_Range_Ships(world);
        COLCALC::Compute_Blockades(world);
        SETTLER::Move_Settlers(world);
        COLCALC::Refresh_Colony_Economy(world);
        ship_slots::Allocate_Reservations(world, local_player, game_type, world.stardate);
        OFFICER::Check_For_Officer_Level(world);
        OFFICER::Decrement_Officer_ETA(world);
        invasion::Check_All_Rebellions(world);
        INITSHIP::Repair_Ships_At_Colonies(world);
        COLONIZE::Allocate_New_Colony_Slots(world);
        CONTACT::Compute_Contacts(world);
        diplomac::Determine_First_Contacts(world);
        SHIPMOVE::Reset_Needless_Ignore_Combat_Ships_Flags(world);
        diplomac::Determine_Diplomacy_Messages(world);
        diplomac::End_Of_Turn_Diplomacy_Adjustments(world, local_player);
    }

    void Finalize_Turn(game::s_game_state& world) {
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

        const bool live = &world == &game::current_state;
        if (live) MSG_::Add_Ongoing_Event_Msgs(); // Includes the local calendar notice.
        else MSG_::Add_Ongoing_Event_Msgs(world);
        // Queue routine transit updates last so other reports get space first.
        SETTLER::Add_Enroute_Msgs(world);

        if (live && capture::Check_Release_Version() == 0) {
            OFFICER::Assert_Marooned_Leaders();
        }

        BILL::Record_History(world);
        ++world.stardate;
    }

} // namespace NEXTTURN
