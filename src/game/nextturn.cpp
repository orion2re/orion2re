#include "pch.h"

#include <ctime>
#include "game_runtime.h"
#include "legacy_ids.h"
#include "ship_ids.h"
#include "ship_slots.h"

#include "lua/lua_game.h"

namespace NEXTTURN {

    bool Validate_Turn_Inputs(game::s_game& owner) {
        if (const char* reason = AIDATA::Validate_Inputs(owner.world)) {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot calculate next turn: %s", reason);
            game::Reset_AI_State(owner);
            return false;
        }
        return true;
    }


    bool Next_Turn_Calc(game::s_game& owner) {
        auto& world = owner.world;
        const auto& rules = world.rules;
        if (!Validate_Turn_Inputs(owner)) return false;
        auto& ai = game::Ensure_Game_Runtime(owner).ai;
        if (MOX::game_type >= 0 && MOX::game_type <= 1) {
            EVENTS::Clear_Deferred_Monster_Event_Target(world);
            fields::Assign_Auto_Function(SCORE::nullsub, 1);
        }

        MSG_::Allocate_Msg_Slots(world);

        if (rules.xenons_exist != 0 && world.antarans.invasion_check_suppressed == 0) {
            antarans::Antaran_Invasion_Check(world, SHIPS::Live_Nonplayer_Placement());
        }

        RUSS::Mox_Update(owner);
        if (!AIDATA::Compute_AI_Data(ai, world, rules.game_difficulty, rules.strategic_combat_flag, world.stardate)) return false;
        diplomac::Prepare_Turn_Diplomacy(world, ai);
        npcdiplo::NPC_Diplomacy(owner);
        diplomac::Diplomacy_Growth(world, ai);
        aileader::Do_AI_Leaders(ai.colonies, ai.stars, owner, MOX::Tech_Grant_Context(), true);
        aidudes::Run_Colony_AI(owner, ai, MOX::cur_combat_x, ship_slots::Peer_For_Game_Type(MOX::game_type, MOX::local_player));
        AIMOVE::Move_All_AI(ai, world, rules.game_difficulty, rules.strategic_combat_flag,
            ship_slots::Peer_For_Game_Type(MOX::game_type, MOX::local_player));
        COLONIZE::All_AI_Colonize(owner);
        aitech::All_AI_Tech_Select(owner, newtech::Installed_Research_Context());
        RUSS::Mox_Update(owner);
        maintain::Make_Scrap_Ships_Dead(world);
        REPORT::Initialize_Reports(world);
        TRADE::Process_Trade_And_Research_Agreements(world);
        SHIPMOVE::Move_All_Ships_Toward_Stars(world, MOX::game_type >= 2 && MOX::game_type <= 3);
        MAINSCR::Update_Ship_Icons_In_Between_Turns(world);
        spy::Resolve_Spies(owner, ai.players.data(), MOX::Tech_Grant_Context());
        {
            orion2re::lua::game::s_authoritative_population_growth_scope
                population_growth_scope(
                    MOX::game_type != 2 && MOX::game_type != 3 ||
                    NETMOX::net.local_net_id != -1 &&
                        NETMOX::net.local_net_id ==
                            NETMOX::net.net_host_id);
            COLCALC::Refresh_Colony_Economy(owner);
        }
        COLCALC::Apply_All_Player_Changes(owner);
        COLCALC::Apply_All_Colony_Changes(owner, ai, ship_slots::Peer_For_Game_Type(MOX::game_type, MOX::local_player));
        COLCALC::Do_Surrenders(owner, MOX::Tech_Grant_Context(), true);
        AIDATA::Complete_Turn(ai);
        COMBFIND::Search_For_Battles(owner);
        aitech::Apply_Evolutionary_Upgrades(world);
        EVENTS::Determine_Event(world, EVENTS::force_event_type);
        SHIPMOVE::Unmark_Just_Built_AI_Ships(world);
        ERICNET::Do_All_Ships_XP_Check(world);
        EVENTS::Event_Twiddle(owner, MOX::Tech_Grant_Context(), SHIPS::Live_Nonplayer_Placement());
        Reconcile_After_Events(owner, MOX::local_player, MOX::game_type);
        if (MOX::game_type == 0 && RUSS::all_ai_game == 0) council::Check_For_Council_Meeting(owner);

        Finalize_Turn(world);

        if (MAINSCR::in_auto_next_turn_mode == 0) {
            mouse::Set_Mouse_List(&MOX::mouse_list_arrow, 1);
        }
        return true;
    }

    void Reconcile_After_Events(game::s_game& owner, game::id_player local_player, int game_type) {
        auto& world = owner.world;
        lostship::Lose_Out_Of_Range_Ships(owner);
        COLCALC::Compute_Blockades(world);
        SETTLER::Move_Settlers(world);
        COLCALC::Refresh_Colony_Economy(owner);
        ship_slots::Allocate_Reservations(world, local_player, game_type, world.stardate);
        OFFICER::Check_For_Officer_Level(owner);
        OFFICER::Decrement_Officer_ETA(owner);
        invasion::Check_All_Rebellions(owner, &game::current_combat.satellite_capture);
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

        bool april_fools = false;
        if (world.stardate == 35023) {
            const auto now = std::time(nullptr);
            const auto* local = std::localtime(&now);
            april_fools = local && local->tm_mon == 3 && local->tm_mday == 1;
        }
        MSG_::Add_Ongoing_Event_Msgs(world, april_fools);
        // Queue routine transit updates last so other reports get space first.
        SETTLER::Add_Enroute_Msgs(world);

        if (capture::Check_Release_Version() == 0) {
            OFFICER::Assert_Marooned_Leaders(world);
        }

        BILL::Record_History(world);
        ++world.stardate;
    }

} // namespace NEXTTURN
