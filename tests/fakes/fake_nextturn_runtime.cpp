#include "pch.h"

#include "game/legacy_ids.h"
#include "game/ship_ids.h"

namespace legacy_world {
}

#include "lua/lua_game.h"

namespace {
    auto& players = game::current_state.players;
    int colony_calculation_count;
    bool population_growth_scope_active;
}

namespace TEST_NEXTTURN {
    bool invalid_inputs;
    int32_t turn_side_effects;
    std::vector<std::string> ai_service_order;
    std::vector<std::string> bookkeeping_order;
    int32_t observed_event_bc;
    int32_t observed_event_research;
    bool colony_changes_saw_current_economy;
    bool pirate_raid_was_eligible;
    bool computer_virus_was_eligible;
    int16_t officer_check_order[MAX_PLAYERS];
    int16_t officer_check_count;
    int16_t officer_offer_player;
    bool colony_calculation_population_growth_scope[2];

    void Reset_() {
        invalid_inputs = false;
        turn_side_effects = 0;
        ai_service_order.clear();
        bookkeeping_order.clear();
        players = ::player_roster::Make_Roster();
        MOX::settings = {};
        game::current_state.antarans = {};
        MOX::game_type = 2;
        game::current_state.player_count = 1;
        game::current_state.stardate = 35000;
        game::current_state.players[0].bc = 90;
        game::current_state.players[0].research_accumulated = 5;
        RUSS::all_ai_game = 1;
        MAINSCR::in_auto_next_turn_mode = 1;
        colony_calculation_count = 0;
        observed_event_bc = -1;
        observed_event_research = -1;
        colony_changes_saw_current_economy = false;
        pirate_raid_was_eligible = false;
        computer_virus_was_eligible = false;
        memset(officer_check_order, 0xFF, sizeof(officer_check_order));
        officer_check_count = 0;
        officer_offer_player = -1;
        population_growth_scope_active = false;
        memset(colony_calculation_population_growth_scope,
            0,
            sizeof(colony_calculation_population_growth_scope));
    }
}

namespace MOX {

    int16_t cur_combat_x;
    s_settings settings;
    s_mouse_list mouse_list_arrow;

}

namespace NETMOX {
}

namespace orion2re::lua::game {
    s_authoritative_population_growth_scope::
        s_authoritative_population_growth_scope(bool active_value)
        : active(active_value) {
        population_growth_scope_active = active_value;
    }

    s_authoritative_population_growth_scope::
        ~s_authoritative_population_growth_scope() {
        population_growth_scope_active = false;
    }
} // namespace orion2re::lua::game

namespace RUSS {
    int8_t all_ai_game;
    void __cdecl Shuffle_Sint(int16_t*, int16_t) {}
    void __cdecl Mox_Update() {
        ++TEST_NEXTTURN::turn_side_effects;
        TEST_NEXTTURN::ai_service_order.emplace_back("service");
    }
}

namespace MAINSCR {
    uint8_t in_auto_next_turn_mode;
    void __cdecl Update_Ship_Icons_In_Between_Turns() {}
}

namespace COLCALC {
    void Refresh_Colony_Economy(game::s_game_state& state) {
        TEST_NEXTTURN::colony_calculation_population_growth_scope[colony_calculation_count] = population_growth_scope_active;
        if (colony_calculation_count++ == 0) {
            state.players[0].surplus_bc = 20;
            state.players[0].research_produced = 7;
        }
    }

    void Apply_All_Player_Changes(game::s_game_state& state, const game::s_tech_grant_context&) {
        s_player& player = state.players[0];
        player.bc += player.surplus_bc;
        player.research_accumulated += player.research_produced;
    }

    void Apply_All_Colony_Changes(game::s_game_state& state, AIDATA::s_state&) {
        TEST_NEXTTURN::colony_changes_saw_current_economy =
            state.players[0].bc == 110 &&
            state.players[0].research_accumulated == 12;
    }

    void Do_Surrenders(game::s_game_state&, const game::s_tech_grant_context&) {}
    void Compute_Blockades(game::s_game_state&) { TEST_NEXTTURN::bookkeeping_order.emplace_back("blockades"); }
}

namespace EVENTS {
    uint8_t force_event_type = 0;
    void __cdecl Clear_Deferred_Monster_Event_Target() { ++TEST_NEXTTURN::turn_side_effects; }

    void Determine_Event(game::s_game_state& state, uint8_t) {
        TEST_NEXTTURN::observed_event_bc = state.players[0].bc;
        TEST_NEXTTURN::observed_event_research = state.players[0].research_accumulated;
        TEST_NEXTTURN::pirate_raid_was_eligible = state.players[0].bc >= 100;
        TEST_NEXTTURN::computer_virus_was_eligible = state.players[0].research_accumulated >= 10;
    }

    void __cdecl Event_Twiddle() { TEST_NEXTTURN::bookkeeping_order.emplace_back("events"); }
    void Event_Twiddle(game::s_game_state&, const game::s_tech_grant_context&, const SHIPS::s_nonplayer_placement&) {}
}

namespace fields {
    void __cdecl Assign_Auto_Function(MOX2::action_func_t, int16_t) { ++TEST_NEXTTURN::turn_side_effects; }
}

namespace SCORE {
    void __cdecl nullsub() {}
}

namespace MSG_ {
    void Allocate_Msg_Slots(game::s_game_state&) {
        ++TEST_NEXTTURN::turn_side_effects;
        TEST_NEXTTURN::bookkeeping_order.emplace_back("messages");
    }
    void __cdecl Add_Ongoing_Event_Msgs() { TEST_NEXTTURN::bookkeeping_order.emplace_back("ongoing notices"); }
    void Add_Ongoing_Event_Msgs(game::s_game_state&) { TEST_NEXTTURN::bookkeeping_order.emplace_back("ongoing notices"); }
}

namespace antarans {
    void Antaran_Invasion_Check(game::s_game_state&, const SHIPS::s_nonplayer_placement&) {}
}

namespace SHIPS {
    s_nonplayer_placement Live_Nonplayer_Placement() { return {}; }
}

namespace AIDATA {
    s_state state;
    const char* Validate_Inputs(const game::s_game_state&) { return TEST_NEXTTURN::invalid_inputs ? "test invalid input" : nullptr; }
    void Reset(s_state* ai) { *ai = {}; }
    bool Compute_AI_Data(s_state*, game::s_game_state&, int16_t, int16_t, int32_t) {
        TEST_NEXTTURN::ai_service_order.emplace_back("ai_data");
        return true;
    }
    void Complete_Turn(s_state*) {}
}

namespace DIP_SCRN {
}

namespace diplomac {
    void Prepare_Turn_Diplomacy(game::s_game_state&, AIDATA::s_state&) {}
    void Diplomacy_Growth(game::s_game_state&, AIDATA::s_state&) {}
    void Determine_First_Contacts(game::s_game_state&) {}
    void Determine_Diplomacy_Messages(game::s_game_state&) {}
    void End_Of_Turn_Diplomacy_Adjustments(game::s_game_state&, game::id_player) {
        TEST_NEXTTURN::bookkeeping_order.emplace_back("diplomacy");
    }
}

namespace npcdiplo {
    void NPC_Diplomacy(game::s_game_state&, const game::s_tech_grant_context&) {}
}

namespace aileader {
    void Do_AI_Leaders(AIDATA::s_state*, game::s_game_state&, const game::s_tech_grant_context&) {}
}

namespace AIBUILD {
}

namespace aidudes {
    void Run_Colony_AI(game::s_game_state&, AIDATA::s_state&, int16_t) {}
}

namespace AIMOVE {
    void __cdecl Move_All_AI(AIDATA::s_state*, game::s_game_state&, int16_t, int16_t) {}
}

namespace COLONIZE {
    void All_AI_Colonize(game::s_game_state&) {}
    void Allocate_New_Colony_Slots(game::s_game_state&) {}
}

namespace aitech {
    void All_AI_Tech_Select(AIDATA::s_state*, game::s_game_state&, const newtech::s_research_context&) {
        TEST_NEXTTURN::ai_service_order.emplace_back("ai_tech");
    }
    void __cdecl Apply_Evolutionary_Upgrades(game::s_game_state&) {}
}

namespace newtech {
    s_research_context Installed_Research_Context() { return {}; }
}

namespace maintain {
    void Make_Scrap_Ships_Dead(game::s_game_state&) {}
}

namespace REPORT {
    void Initialize_Reports(game::s_game_state&) { TEST_NEXTTURN::bookkeeping_order.emplace_back("reports"); }
}

namespace TRADE {
    void Process_Trade_And_Research_Agreements(game::s_game_state&) {}
}

namespace SHIPMOVE {
    void Move_All_Ships_Toward_Stars(game::s_game_state&, bool) {}
    void Unmark_Just_Built_AI_Ships(game::s_game_state&) {}
    void Reset_Needless_Ignore_Combat_Ships_Flags(game::s_game_state&) {}
}

namespace ship_slots {
    void Allocate_Reservations(game::s_game_state&, game::id_player, int, uint32_t, size_t) {
        TEST_NEXTTURN::bookkeeping_order.emplace_back("reservations");
    }
}

namespace spy {
    void Resolve_Spies(game::s_game_state&, const AIDATA::s_player_assessment*, const game::s_tech_grant_context&) {}
}

namespace COMBFIND {
    void __cdecl Search_For_Battles() {}
    void Resolve_Automated_Battles(game::s_game_state&, AIDATA::s_state&, const game::s_tech_grant_context&) {}
}

namespace ERICNET {
    void Do_All_Ships_XP_Check(game::s_game_state&) {}
}

namespace lostship {
    void Lose_Out_Of_Range_Ships(game::s_game_state&) {}
}

namespace SETTLER {
    void Move_Settlers(game::s_game_state&) { TEST_NEXTTURN::bookkeeping_order.emplace_back("settlers"); }
    void Add_Enroute_Msgs(game::s_game_state&) { TEST_NEXTTURN::bookkeeping_order.emplace_back("transit notices"); }
}

namespace OFFICER {
    void Check_For_Officer_Level(game::s_game_state&) {}
    void Decrement_Officer_ETA(game::s_game_state&) {}
    void Random_Officer_Check(game::s_game_state& state, game::id_player player_key) {
        TEST_NEXTTURN::bookkeeping_order.emplace_back("recruitment");
        int player_idx = legacy_world::Encode_Player_Slot(player_key);
        TEST_NEXTTURN::officer_check_order[
            TEST_NEXTTURN::officer_check_count++] = player_idx;

        if ((int32_t)game_random::Random(state, 100) - 1 < 10) {
            TEST_NEXTTURN::officer_offer_player = player_idx;
        }
    }
    void __cdecl Assert_Marooned_Leaders() {}
}

namespace invasion {
    void Check_All_Rebellions(game::s_game_state&) {}
}

namespace INITSHIP {
    void Repair_Ships_At_Colonies(game::s_game_state&) {}
}

namespace CONTACT {
    void Compute_Contacts(game::s_game_state&) {}
}

namespace council {
    void Check_For_Council_Meeting() { TEST_NEXTTURN::bookkeeping_order.emplace_back("council"); }
    bool Run_Meeting(game::s_game_state&, game::id_player, const s_meeting_policy&, const game::s_tech_grant_context&) { return false; }
}

namespace capture {
    uint16_t __cdecl Check_Release_Version() {
        return 1;
    }
}

namespace BILL {
    void Record_History(game::s_game_state&) { TEST_NEXTTURN::bookkeeping_order.emplace_back("history"); }
}

namespace mouse {
    void __cdecl Set_Mouse_List(s_mouse_list*, int16_t) {}
}
