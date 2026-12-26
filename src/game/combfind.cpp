#include "pch.h"
#include "ship_location_queries.h"
#include "ship_ids.h"
#include "battle_results_serialization.h"
#include "combat_fleets.h"
#include "fleet_movement.h"
#include "msg_queue.h"

using game::current_state;
#include "legacy_ids.h"

namespace COMBFIND {

    namespace {
        bool combat_in_progress;

        s_net_player_info Local_Combat_Info() {
            const auto& net = NETMOX::net;
            return {static_cast<int8_t>(net.sync_state), net.combat_destination,
                net.combat_defender_id, net.combat_planet_id, net.combat_target_player_id, net.combat_type,
                net.combat_attacker_id, net.combat_result, net.diplomacy_target_id};
        }

        void Send_Strategic_Results(int16_t peer, uint8_t kind, const s_battle_results& results) {
            uint8_t bytes[SERIAL::BATTLE_RESULTS_BYTES];
            SERIAL::Writer_ writer(bytes, sizeof(bytes), "battle results overflow");
            SERIAL::Write_Battle_Results(writer, results);
            NETMOX::Mox_Send_Message(peer, kind, bytes, writer.Length());
        }

        bool __cdecl Planet_Has_Ancient_Artifacts(s_planet_data* planet) {
            return planet->planet_special == SYSTEM_SPECIAL_ANCIENT_ARTIFACTS;
        }
    } // namespace

    uint8_t messed_up_fleet_palette;
    uint8_t in_net_update;
    namespace {
        struct s_battle_search {
            s_star_presence stars[MAX_STARS + 1];
            game::owner_bitmap pending[MAX_STARS + 1]{};
            int16_t battle_stars[MAX_STARS + 2];
            int16_t count = 0;
        };

        s_battle_search* active_search;

        struct s_search_binding {
            s_battle_search* prior;
            explicit s_search_binding(s_battle_search& search) : prior(std::exchange(active_search, &search)) {}
            ~s_search_binding() { active_search = prior; }
        };

        s_combat_selection& Selection() { return *s_scoped_combat_selection::Get(); }
    }
    char* research_treaty_msg;
    char* s_attacks_you_at_s_msg;
    char* outpost_destroyed_msg;
    char* combat_is_reported_between_s_and_s_msg;
    char* you_have_following_treaties_msg;
    char* receiving_tribute_msg;
    char* noncombat_ships_destroyed_msg;
    char* colony_seized_by_mind_control_msg;
    char* really_risk_war_msg;
    char* trade_treaty_msg;

    static void Resolve_System_Discoveries(game::s_game_state& state, s_battle_search& search,
        const game::s_tech_grant_context& tech_grant);
    static s_automated_target Choose_Automated_Target(game::s_game_state& world, AIDATA::s_state& ai,
        game::s_star_destination destination, game::owner_slot attacker,
        const s_battle_search& search, const s_combfind_target& candidates);
    static bool Pick_Encounter(game::s_game_state& world, s_battle_search& search, s_combfind_target& candidates,
        int16_t& row, game::owner_slot& attacker, void (*service)() = nullptr, bool (*busy)(int16_t) = nullptr);
    static void Update_Pending_Attackers(s_battle_search& search, int16_t row, game::owner_slot first, game::owner_slot second);
    static e_search_progress Resolve_Strategic_Encounter(game::s_game_state& world, const s_scheduled_encounter& encounter,
        s_star_presence& presence, const game::s_tech_grant_context& tech_grant);

    static void Scan_System_Presence(const game::s_game_state& state, s_battle_search& search) {
        for (const auto& [roster_id, roster_colony] : game::Colonies_In_Slot_Order(state)) {
            int8_t owner = legacy_world::Encode_Player_Slot(roster_colony.owner);
            if (owner != -1) {
                const auto planet_idx = roster_colony.planet_id;
                int16_t star_idx = game::Star_Row(state, state.planets.at(planet_idx).star_id);
                search.stars[star_idx].players[owner].colony_count++;
            }
        }

        search.stars[game::ANTARES_POSITION].nonplayer |= 1;

        for (int16_t i = 0; i < static_cast<int16_t>(state.ship_slots.size()); ++i) {
            if (state.ship_slots[i] == ::game::NO_SHIP) continue;
            const auto* ship = &ship_slots::At(state, i);
            const int16_t loc = game::Ship_Orbit_Row(state, ship->position);
            if (Is_Star_Or_Antares_Location(loc, std::ssize(state.stars))) {
                if (ship->status == 0) {
                    int8_t owner = factions::Legacy_Code(ship->owner);
                    if (owner < MAX_PLAYERS) {
                        uint8_t ship_type = ship->d.ship_type;
                        auto& presence = search.stars[loc].players[owner];
                        presence.has_player = 1;
                        presence.ship_sizes[ship_type] = 1;
                        if (ship_type == SHIP_TYPE_TRANSPORT) {
                            presence.has_transport = 1;
                        } else if (ship_type == SHIP_TYPE_COMBAT) {
                            search.pending[loc].set(owner);
                        }
                    } else {
                        search.stars[loc].nonplayer |= (1 << ((owner - MAX_PLAYERS) & 0x1F));
                        search.pending[loc].set(owner);
                    }
                }
            } else if (ship->d.ship_type == SHIP_TYPE_TRANSPORT && ship->status == 1) {
                const int16_t star_idx = game::Ship_Target_Row(state, ship->position);
                if (ship->position.kind != game::e_ship_location::in_flight || !Is_Star_Or_Antares_Location(star_idx, std::ssize(state.stars))) continue;
                if (ship->turns_left == 1) {
                    search.stars[star_idx].players[factions::Legacy_Code(ship->owner)].transport_count++;
                } else {
                    search.stars[star_idx].players[factions::Legacy_Code(ship->owner)].transport_unk = 1;
                }
            }
        }
    }

    static void Order_Battle_Stars(game::s_game_state& state, s_battle_search& search) {
        for (int16_t position = 0; position <= std::ssize(state.stars); ++position) {
            const auto i = position == std::ssize(state.stars) ? game::ANTARES_POSITION : position;
            if (search.pending[i].any()) {
                if (EVENTS::Event_Check_Space_Anomaly_At_Star(state, i) == 0) {
                    search.battle_stars[search.count++] = i;
                }
            }
        }

        RUSS::Shuffle_Sint(state, search.battle_stars, search.count);
    }

    static s_scheduled_encounter Prepare_Encounter(game::s_game_state& world, game::s_star_destination destination,
        game::owner_slot attacker, const s_automated_target& target) {
        auto defender = target.defender;
        if (target.colony != game::NO_COLONY) {
            const auto owner = world.colonies.at(target.colony).owner;
            world.players.at(owner.id).last_attacker = attacker;
            defender = factions::From_Player(owner);
        }
        return {destination, attacker, defender, target.colony, target.sneak_attack};
    }

    void Resolve_Automated_Battles(game::s_game_state& world, AIDATA::s_state& ai,
        const game::s_tech_grant_context& tech_grant, t_resolve_encounter resolve) {
        if (&world == &current_state || (!resolve && world.rules.strategic_combat_flag != 1)) return;

        s_battle_search search;
        Scan_System_Presence(world, search);
        Order_Battle_Stars(world, search);
        s_combfind_target candidates{};
        int16_t row;
        auto attacker = game::NO_OWNER;
        while (Pick_Encounter(world, search, candidates, row, attacker)) {
            const auto player = factions::Player(attacker);
            if (player != game::NO_PLAYER && world.players[player.id].objectives == PLAYER_OBJECTIVE_HUMAN) continue;
            const auto destination = game::Destination_At_Row(world, row);
            const auto target = Choose_Automated_Target(world, ai, destination, attacker, search, candidates);
            const auto encounter = Prepare_Encounter(world, destination, attacker, target);
            if (encounter.defender == game::NO_OWNER) continue;
            game::Destination_Record_At_Row(world, row).ignore_combat_ships.reset();
            const auto defender = factions::Player(encounter.defender);
            if (player != game::NO_PLAYER && defender != game::NO_PLAYER) {
                world.players[player.id].time_since_last_attack[defender.id] = 0;
            }
            auto& presence = search.stars[row];
            const auto progress = resolve ? resolve(world, encounter, presence)
                : Resolve_Strategic_Encounter(world, encounter, presence, tech_grant);
            if (progress == e_search_progress::stop_search) break;
            Update_Pending_Attackers(search, row, attacker, encounter.defender);
        }

        Process_Retreating_Ships(world);
        Resolve_System_Discoveries(world, search, tech_grant);
        COLCALC::Check_For_Eliminated_Players(world);
    }

    static void Run_Battle_Search() {
        auto& world = current_state;
        MOX2::action_func_t saved_auto_fn;
        MOX2::Get_Auto_Function(&saved_auto_fn);

        if (MOX::game_type < 2) {
            fields::Assign_Auto_Function(MAINSCR::Draw_Mini_Main_Screen, 1);
        }

        MAINSCR::Update_Ship_Icons_In_Between_Turns();

        s_battle_search search;
        const s_search_binding binding(search);
        s_combat_selection selection;
        const s_scoped_combat_selection selection_binding(selection);

        NETMOX::Net_Debug_Log(
            "Search_For_Battles: scratch ready player=%d stardate=%u",
            (int)MOX::Legacy_Local_Player_Slot(),
            (unsigned int)world.stardate);

        Scan_System_Presence(world, search);
        Order_Battle_Stars(world, search);

        if (MOX::game_type < 2) { /* Case 0 (Single), Case 1 (Host) */
            int8_t attack_confirmed_buf[MAX_PLAYERS][MAX_PLAYERS]{};
            selection.attack_confirmed = &attack_confirmed_buf;

            while (search.count > 0) {
                int16_t star_idx;
                auto attacker = game::NO_OWNER;
                Pick_Star_And_Attacker(&star_idx, &attacker);
                const auto attacker_idx = attacker.code;
                if (star_idx != -1) {
                    const auto destination = game::Destination_At_Row(world, star_idx);
                    const auto date = world.stardate;
                    const auto still_current = [&] {
                        return world.stardate == date && game::Destination_Row(world, destination) == star_idx;
                    };
                    int16_t defender_idx = -1;
                    game::id_colony colony_idx = game::NO_COLONY;
                    int8_t unk_flag = 0;

                    if (attacker_idx < MAX_PLAYERS && world.players[attacker_idx].objectives == PLAYER_OBJECTIVE_HUMAN) {
                        auto& location = game::Destination_Record_At_Row(world, star_idx);
                        if (!location.ignore_combat_ships.test_slot(attacker_idx & 0x1F)) {
                            auto defender = game::NO_OWNER;
                            Get_Local_Human_Target(destination, world.players[attacker_idx].id, &defender, &colony_idx);
                            if (!still_current()) break;
                            defender_idx = defender.code;
                            if (colony_idx == game::NO_COLONY && defender_idx == -1) {
                                game::Destination_Record_At_Row(world, star_idx).ignore_combat_ships.set_slot(attacker_idx & 0x1F);
                            }
                        }
                    } else {
                        const auto target = Choose_Automated_Target(world, AIDATA::state,
                            destination, attacker, search, selection.target);
                        defender_idx = target.defender.code;
                        colony_idx = target.colony;
                        unk_flag = target.sneak_attack;
                    }

                    if (!still_current()) break;
                    if (colony_idx != game::NO_COLONY && !world.colonies.contains(colony_idx)) continue;
                    const auto encounter = Prepare_Encounter(world, destination, attacker,
                        {factions::From_Legacy(defender_idx), colony_idx, unk_flag});
                    int16_t final_defender_idx = encounter.defender.code;

                    if (attacker_idx == 12 /* Antarans */ && colony_idx != game::NO_COLONY) {
                        const auto origin = encounter.destination;
                        auto selected = game::NO_STAR;
                        if (game::current_state.players[final_defender_idx].objectives == PLAYER_OBJECTIVE_HUMAN) {
                            selected = MAINPUPS::Dragon_New_Star_Popup(current_state.players[final_defender_idx].id, origin.star_id.get());
                        }
                        if (!still_current()) break;
                        if (current_state.stars.contains(selected)) {
                            Do_Dragon_Bribe(current_state.players[final_defender_idx].id, origin, {game::e_star_destination::star, selected});
                            final_defender_idx = -1;
                        }
                    }

                    if (final_defender_idx != -1) {
                        const auto planet_idx = COMBFIND::Target_Colony_To_Planet(colony_idx);
                        game::Destination_Record_At_Row(current_state, star_idx).ignore_combat_ships.reset();
                        Do_1_Combat(encounter.destination, attacker, factions::From_Legacy(defender_idx), planet_idx, nullptr, unk_flag);
                        selection.current_star = nullptr;
                        Update_Player_Needs_To_Attack(star_idx, attacker, factions::From_Legacy(final_defender_idx));
                    }
                } else {
                    break;
                }
            }
            selection.attack_confirmed = nullptr;
        } else if (MOX::game_type < 4) {
            NETMOX::net.sync_state = NET_SYNC_STATE_COMBAT_READY;
            Client_Combat_Loop();
            NETMOX::Net_Debug_Log(
                "Search_For_Battles: combat loop exited sync=%u pending_stars=%d",
                (unsigned int)NETMOX::net.sync_state,
                (int)search.count);
            NETMOX::Mox_Send_Message((int16_t)netadapter::NETADAPTER_BROADCAST_EXCLUDING_SELF, NET_PACKET_COMBAT_PHASE_COMPLETE, nullptr, 0);
        }

        Process_Retreating_Ships();

        if (messed_up_fleet_palette) {
            MAINSCR::Set_Reload_Fleet_Box_Palette_Flag();
            messed_up_fleet_palette = 0;
        }

        Resolve_System_Discoveries(world, search, MOX::Tech_Grant_Context());

        MOX2::Put_Auto_Function(&saved_auto_fn);
        NETMOX::Net_Debug_Log(
            "Search_For_Battles: releasing scratch pending_stars=%d sync=%u",
            (int)search.count,
            (unsigned int)NETMOX::net.sync_state);
    }

    void __cdecl Search_For_Battles() {
        Run_Battle_Search();
        COLCALC::Check_For_Eliminated_Players();
    }

    void __cdecl Process_Retreating_Ships() {
        Process_Retreating_Ships(current_state);
    }

    void Process_Retreating_Ships(game::s_game_state& world) {
        const bool live = &world == &current_state;
        constexpr int16_t retreat_location_count = MAX_STARS + 1;
        s_retreat_report report[MAX_PLAYERS * retreat_location_count]{};
        // Unset means not yet searched; NO_STAR means no return portal was found.
        std::array<std::optional<game::id_star>, MAX_PLAYERS> player_retreat_target{};
        std::vector<game::id_ship> retreating;
        s_ship_move_info move_info;

        for (int16_t i = static_cast<int16_t>(world.ship_slots.size()) - 1; i >= 0; --i) {
            if (world.ship_slots[i] == game::NO_SHIP) continue;
            s_ship_data* ship = &ship_slots::At(world, i);

            if (game::Ship_Orbit_Row(world, ship->position) == game::ANTARES_POSITION) {
                int8_t owner = factions::Legacy_Code(ship->owner);
                if (owner < 0 || owner >= MAX_PLAYERS) continue;
                auto& retreat_target = player_retreat_target[owner];
                if (!retreat_target) {
                    retreat_target = game::NO_STAR;
                    uint32_t valid_star_count = 0;
                    for (const auto target_id : world.star_order) {
                        if (world.stars.at(target_id).has_dimensional_portal.test_slot(owner)) {
                            valid_star_count++;
                            if (game_random::Random(world, valid_star_count) == 1) {
                                retreat_target = target_id;
                            }
                        }
                    }
                }

                if (*retreat_target == game::NO_STAR) {
                    const auto leader_idx = ship->officer_id;
                    if (leader_idx != game::NO_LEADER) {
                        auto& leader = world.leaders.at(leader_idx.id);
                        if (leader.eta < 1) {
                            leader.Clear_Location();
                            ship->officer_id = game::NO_LEADER;
                            OFFICER::Kill_Officer(world, leader_idx);
                            report[owner * retreat_location_count + game::ANTARES_POSITION].killed_officers++;
                        } else {
                            OFFICER::Move_Officer_To_Pool(world, leader_idx);
                        }
                    }
                    report[owner * retreat_location_count + game::ANTARES_POSITION].count++;
                    report[owner * retreat_location_count + game::ANTARES_POSITION].reason = 0;
                    SHIPS::Kill_Ship(world, *ship);
                } else {
                    const auto& star = world.stars.at(*retreat_target);
                    ship->position.Set({game::e_ship_location::at_star, *retreat_target});
                    ship->x = star.x;
                    ship->y = star.y;
                    ship->status = 0;
                }
            } else if (ship->status == 9) {
                int16_t loc = game::Ship_Orbit_Row(world, ship->position);
                int8_t owner = factions::Legacy_Code(ship->owner);
                if (owner < 0 || owner >= MAX_PLAYERS || loc < 0 || loc >= MAX_STARS) continue;
                retreating.clear();
                retreating.push_back(world.ship_slots[i]);
                ship->mission = 0;

                for (int16_t j = i - 1; j >= 0; --j) {
                    if (world.ship_slots[j] == game::NO_SHIP) continue;
                    s_ship_data* other = &ship_slots::At(world, j);
                    if (other->status == 9 && other->position == ship->position && factions::Legacy_Code(other->owner) == owner) {
                        retreating.push_back(world.ship_slots[j]);
                        other->mission = 0;
                    }
                }

                const auto retreat_star = Closest_Other_Colony_Star(world, factions::Player(ship->owner), game::Star_Key_At_Slot(world, loc));
                const game::s_star_destination destination{game::e_star_destination::star, retreat_star};
                bool retreat_failed = false;
                int8_t fail_reason = -1;

                if (retreat_star == game::NO_STAR) {
                    retreat_failed = true;
                    fail_reason = 2;
                } else {
                    SHIPMOVE::Evaluate_Fleet_Move(world, retreating, destination, &move_info);
                    if (move_info.moving == 0) {
                        retreat_failed = true;
                        fail_reason = (move_info.hyperspace_flux == 0) ? 2 : 1;
                    }
                }

                if (retreat_failed) {
                    for (const auto key : retreating) {
                        const auto record_entry = world.ships.find(key);
                        auto* record = record_entry == world.ships.end() ? nullptr : &record_entry->second;
                        if (!record) continue;
                        auto& casualty = *record;
                        const auto leader_idx = casualty.officer_id;
                        if (leader_idx != game::NO_LEADER) {
                            if (world.leaders.at(leader_idx.id).eta < 1) {
                                OFFICER::Kill_Officer(world, leader_idx);
                                report[owner * retreat_location_count + loc].killed_officers++;
                            } else {
                                OFFICER::Move_Officer_To_Pool(world, leader_idx);
                            }
                        }
                        s_retreat_report& retreat = report[owner * retreat_location_count + loc];
                        retreat.count++;
                        retreat.reason = fail_reason;
                        SHIPS::Kill_Ship(world, casualty);
                    }
                } else if (SHIPMOVE::Order_Fleet_Move(world, retreating, destination, &move_info)) {
                    for (const auto key : retreating) {
                        const auto moved_entry = world.ships.find(key);
                        auto* moved = moved_entry == world.ships.end() ? nullptr : &moved_entry->second;
                        if (!moved) continue;
                        if (moved->position.kind == game::e_ship_location::in_wormhole)
                            moved->position.kind = game::e_ship_location::in_flight;
                        moved->status = 1;
                    }
                }
            } else if (factions::Legacy_Code(ship->owner) >= MAX_PLAYERS) {
                if (factions::Legacy_Code(ship->owner) == 8 && ship->status == 0) {
                    antarans::Restock_Antaran_Ship(world, (int16_t)ship->d.size);
                    SHIPS::Kill_Ship(world, *ship);
                } else if (factions::Legacy_Code(ship->owner) >= MAX_PLAYERS && ship->status == 0 && ship->d.speed != 0) {
                    if (Wandering_Monster_Retires(world, factions::Legacy_Code(ship->owner))) {
                        SHIPS::Kill_Ship(world, *ship);
                        if (live) {
                            NETMOX::Russ_Event_Monster_Update(ship->owner, game::NO_PLANET);
                        } else {
                            EVENTS::Event_Monster_Update(world, ship->owner, game::NO_PLANET);
                        }
                    }
                }
            }
        }

        for (int p = 0; p < world.player_count; ++p) {
            for (int16_t position = 0; position <= std::ssize(world.stars); ++position) {
                const auto s = position == std::ssize(world.stars) ? game::ANTARES_POSITION : position;
                s_retreat_report& retreat = report[p * retreat_location_count + s];
                if (retreat.count != 0) {
                    s_MSG msg = {};
                    msg.msg_type = MSG_TYPE_FAILED_RETREAT;
                    msg.u.retreat.destination = game::Destination_At_Row(world, s);
                    msg.u.retreat.reason = retreat.reason;
                    msg.u.retreat.ships_lost = retreat.count;
                    msg.u.retreat.leader_count = retreat.killed_officers;
                    MSG_QUEUE::Add(world, world.players[p].id, msg);
                }
            }
        }

        if (live) MAINSCR::Update_Ship_Icons_In_Between_Turns();
    }

    void __cdecl Client_Combat_Loop() {
        int8_t local_attack_confirmed[MAX_PLAYERS][MAX_PLAYERS]{};
        s_battle_results local_battle_results_1;
        s_battle_results local_battle_results_2;
        s_battle_results local_battle_results_main{};
        game::id_colony target_colony;
        int16_t result;

        NETMOX::net.combat_results_data = &local_battle_results_main;
        auto& selection = Selection();
        const auto prior_confirmed = std::exchange(selection.attack_confirmed, &local_attack_confirmed);

        while (NETMOX::net.sync_state >= NET_SYNC_STATE_COMBAT_READY && NETMOX::net.sync_state < NET_SYNC_STATE_COMBAT_COMPLETE) {
            RUSS::Mox_Update();
            MULTPLAY::Chat_Box_Input_Loop();
            RUSS::Mox_Update();

            switch (NETMOX::net.sync_state) {
                case NET_SYNC_STATE_PICKING_COMBAT_TARGET: {
                    fields::Assign_Auto_Function(SCORE::nullsub, 1);
                    video::Set_Page_Off();
                    MOX::dont_draw_main_screen_to_back = 1;
                    MAINSCR::Draw_Mini_Main_Screen();
                    video::Copy_Off_To_Back();
                    video::Set_Refresh_Stencil();
                    ERICNET::Mox_Play_Sound(51 /* 0x33 */);
                    auto defender = game::NO_OWNER;
                    COMBFIND::Get_Local_Human_Target(NETMOX::net.combat_destination, MOX::local_player, &defender, &target_colony);
                    NETMOX::net.combat_defender_id = defender;
                    NETMOX::net.combat_planet_id = COMBFIND::Target_Colony_To_Planet(target_colony);
                    MULTPLAY::Load_Net_Next_Turn_Screen(0);
                    NETMOX::net.sync_state = NET_SYNC_STATE_COMBAT_TARGET_SENT;
                    if (target_colony == game::NO_COLONY) {
                        if (factions::Legacy_Code(NETMOX::net.combat_defender_id.get()) == -1) {
                            NETMOX::net.combat_target_player_id = factions::From_Legacy(-1);
                            NETMOX::net.sync_state = NET_SYNC_STATE_COMBAT_READY;
                        } else {
                            NETMOX::net.combat_target_player_id = NETMOX::net.combat_defender_id;
                        }
                    } else {
                        NETMOX::net.combat_target_player_id = factions::From_Player(game::current_state.colonies.at(target_colony).owner);
                    }
                    uint8_t target[8];
                    SERIAL::Writer_ writer(target, sizeof(target), "combat target overflow");
                    writer.Write_Int16(factions::Legacy_Code(NETMOX::net.combat_defender_id.get()));
                    writer.Write_Uint32(NETMOX::net.combat_planet_id.get().id);
                    writer.Write_Int16(factions::Legacy_Code(NETMOX::net.combat_target_player_id.get()));
                    NETMOX::Mox_Send_Message(NETMOX::net.local_net_id, NET_PACKET_COMBAT_TARGET_CHOSEN, target, writer.Length());
                    break;
                }

                case NET_SYNC_STATE_COMBAT_RESOLUTION_DISPATCH:
                    if (factions::Legacy_Code(NETMOX::net.combat_attacker_id.get()) < MAX_PLAYERS && game::current_state.players[(int)factions::Legacy_Code(NETMOX::net.combat_attacker_id.get())].objectives == PLAYER_OBJECTIVE_HUMAN) {
                        NETMOX::net.sync_state = NET_SYNC_STATE_COMBAT_TACTICAL_DEFENDER;
                    } else {
                        NETMOX::net.sync_state = NET_SYNC_STATE_COMBAT_TACTICAL_DEFENDER_VS_NONHUMAN;
                    }
                    ERICNET::Mox_Play_Sound(51 /* 0x33 */);
                    break;

                case NET_SYNC_STATE_COMBAT_TACTICAL_ATTACKER:
                    local_battle_results_1 = {};
                    local_battle_results_1.player_info = Local_Combat_Info();
                    local_battle_results_1.planet_id = NETMOX::net.combat_planet_id;
                    result = COMBFIND::Do_1_Combat(NETMOX::net.combat_destination, factions::From_Player(MOX::local_player), NETMOX::net.combat_defender_id.get(), NETMOX::net.combat_planet_id.get(), &local_battle_results_1, 0);
                    local_battle_results_1.player_info.combat_result = (int8_t)result;
                    Send_Strategic_Results(game::current_state.players[factions::Legacy_Code(NETMOX::net.combat_target_player_id.get())].network_player_id, NET_PACKET_STRATEGIC_RESULTS_READY, local_battle_results_1);
                    while (NETMOX::net.sync_state != NET_SYNC_STATE_COMBAT_READY) {
                        RUSS::Mox_Update();
                    }
                    NETMOX::Send_Battle_Results(NETMOX::net.combat_destination, factions::From_Player(MOX::local_player), NETMOX::net.combat_target_player_id.get(), NETMOX::net.combat_defender_id.get(), NETMOX::net.combat_planet_id.get(), (int16_t)local_battle_results_1.player_info.combat_result);
                    break;

                case NET_SYNC_STATE_COMBAT_TACTICAL_DEFENDER:
                    result = COMBFIND::Do_1_Combat(NETMOX::net.combat_destination, NETMOX::net.combat_attacker_id.get(), NETMOX::net.combat_defender_id.get(), NETMOX::net.combat_planet_id.get(), nullptr, 0);
                    if (NETMOX::net.sync_state != NET_SYNC_STATE_STRATEGIC_RESULTS_RECEIVED) {
                        NETMOX::net.sync_state = NET_SYNC_STATE_COMBAT_READY;
                        while (NETMOX::net.sync_state != NET_SYNC_STATE_STRATEGIC_RESULTS_RECEIVED) {
                            RUSS::Mox_Update();
                        }
                    }
                    COMBFIND::Bomb_Results_Popups(NETMOX::net.combat_results_data);
                    NETMOX::Mox_Send_Message(game::current_state.players[(int)factions::Legacy_Code(NETMOX::net.combat_attacker_id.get())].network_player_id, NET_PACKET_STRATEGIC_RESULTS_ACK, nullptr, 0);
                    NETMOX::net.sync_state = NET_SYNC_STATE_COMBAT_READY;
                    NETMOX::Send_Battle_Results(NETMOX::net.combat_destination, NETMOX::net.combat_attacker_id.get(), factions::From_Player(MOX::local_player), NETMOX::net.combat_defender_id.get(), NETMOX::net.combat_planet_id.get(), result);
                    break;

                case NET_SYNC_STATE_COMBAT_TACTICAL_ATTACKER_VS_NONHUMAN:
                    result = COMBFIND::Do_1_Combat(NETMOX::net.combat_destination, factions::From_Player(MOX::local_player), NETMOX::net.combat_defender_id.get(), NETMOX::net.combat_planet_id.get(), nullptr, 0);
                    NETMOX::net.sync_state = NET_SYNC_STATE_COMBAT_READY;
                    NETMOX::Send_Battle_Results(NETMOX::net.combat_destination, factions::From_Player(MOX::local_player), NETMOX::net.combat_target_player_id.get(), NETMOX::net.combat_defender_id.get(), NETMOX::net.combat_planet_id.get(), result);
                    break;

                case NET_SYNC_STATE_COMBAT_TACTICAL_DEFENDER_VS_NONHUMAN:
                    result = COMBFIND::Do_1_Combat(NETMOX::net.combat_destination, NETMOX::net.combat_attacker_id.get(), NETMOX::net.combat_defender_id.get(), NETMOX::net.combat_planet_id.get(), nullptr, 0);
                    NETMOX::net.sync_state = NET_SYNC_STATE_COMBAT_READY;
                    MULTPLAY::Load_Net_Next_Turn_Screen(1);
                    NETMOX::Send_Battle_Results(NETMOX::net.combat_destination, NETMOX::net.combat_attacker_id.get(), factions::From_Player(MOX::local_player), NETMOX::net.combat_defender_id.get(), NETMOX::net.combat_planet_id.get(), result);
                    break;

                case NET_SYNC_STATE_COMBAT_STRATEGIC_ATTACKER:
                    local_battle_results_2 = {};
                    local_battle_results_2.player_info = Local_Combat_Info();
                    local_battle_results_2.planet_id = NETMOX::net.combat_planet_id;
                    result = COMBFIND::Do_1_Combat(NETMOX::net.combat_destination, factions::From_Player(MOX::local_player), NETMOX::net.combat_defender_id.get(), NETMOX::net.combat_planet_id.get(), &local_battle_results_2, 0);
                    local_battle_results_2.player_info.combat_result = (int8_t)result;
                    MULTPLAY::Load_Net_Next_Turn_Screen(1);
                    if (factions::Legacy_Code(NETMOX::net.combat_target_player_id.get()) < MAX_PLAYERS && game::current_state.players[factions::Legacy_Code(NETMOX::net.combat_target_player_id.get())].objectives == PLAYER_OBJECTIVE_HUMAN) {
                        Send_Strategic_Results(game::current_state.players[factions::Legacy_Code(NETMOX::net.combat_target_player_id.get())].network_player_id, NET_PACKET_STRATEGIC_BATTLE_RESULTS, local_battle_results_2);
                    }
                    NETMOX::net.sync_state = NET_SYNC_STATE_COMBAT_READY;
                    NETMOX::Send_Battle_Results(NETMOX::net.combat_destination, factions::From_Player(MOX::local_player), NETMOX::net.combat_target_player_id.get(), NETMOX::net.combat_defender_id.get(), NETMOX::net.combat_planet_id.get(), (int16_t)local_battle_results_2.player_info.combat_result);
                    break;

                case NET_SYNC_STATE_COMBAT_RESULTS_DISPLAY:
                    COMBFIND::Strategic_Results_Popup(NETMOX::net.combat_results_data);
                    COMBFIND::Bomb_Results_Popups(NETMOX::net.combat_results_data);
                    MULTPLAY::Load_Net_Next_Turn_Screen(0);
                    NETMOX::net.sync_state = NET_SYNC_STATE_COMBAT_READY;
                    NETMOX::Mox_Send_Message(NETMOX::net.local_net_id, NET_PACKET_COMBAT_RESULTS_ACK, nullptr, 0);
                    break;

                case NET_SYNC_STATE_DRAGON_BRIBE_PROMPT: {
                    const auto selected = MAINPUPS::Dragon_New_Star_Popup(MOX::local_player, NETMOX::net.combat_destination.star_id.get());
                    MULTPLAY::Load_Net_Next_Turn_Screen(0);
                    if (!current_state.stars.contains(selected)) {
                        NETMOX::net.sync_state = NET_SYNC_STATE_DRAGON_BRIBE_DECLINED;
                        NETMOX::Mox_Send_Message(NETMOX::net.local_net_id, NET_PACKET_DRAGON_NO_BRIBE, nullptr, 0);
                    } else {
                        NETMOX::net.sync_state = NET_SYNC_STATE_COMBAT_READY;
                        uint8_t payload[sizeof(uint32_t)];
                        SERIAL::Writer_ writer(payload, sizeof(payload), "invalid Dragon bribe destination");
                        writer.Write_Uint32(selected.id);
                        NETMOX::Mox_Send_Message(NETMOX::net.local_net_id, NET_PACKET_DRAGON_BRIBE_DESTINATION, payload, writer.Length());
                    }
                    break;
                }

                default:
                    break;
            }
        }

        NETMOX::net.combat_results_data = nullptr;
        selection.attack_confirmed = prior_confirmed;
        game::received_combat_order.reset();
        RUSS::Mox_Update();
    }

    void __cdecl Do_Dragon_Bribe(game::id_player player, game::s_star_destination origin, game::s_star_destination destination) {
        if (Apply_Dragon_Bribe(current_state, player, origin, destination) && active_search) {
            active_search->stars[game::Destination_Row(current_state, origin)].nonplayer &= 0xEF;
        }
    }

    bool Apply_Dragon_Bribe(game::s_game_state& world, game::id_player player, game::s_star_destination origin, game::s_star_destination destination) {
        if (player.id >= MAX_PLAYERS || game::Destination_Row(world, origin) < 0 ||
            game::Destination_Row(world, destination) < 0 || origin == destination) return false;
        auto& record = world.players.at(player.id);
        if (record.bc < 0 || static_cast<uint32_t>(record.bc) < dragon_bribe_bc) return false;
        auto key = game::NO_SHIP;

        for (int16_t i = 0; i < static_cast<int16_t>(world.ship_slots.size()); ++i) {
            if (world.ship_slots[i] == ::game::NO_SHIP) continue;
            // Owner 12 is the Dragon/Guardian
            const auto& ship = ship_slots::At(world, i);
            if (factions::Legacy_Code(ship.owner) == NONPLAYER_SHIP_TYPE_DRAGON && ship.status == 0 && ship.position.kind == game::e_ship_location::at_star &&
                ships::Destination(ship.position) == origin) {
                key = ship.id;
            }
        }

        if (key == game::NO_SHIP) return false;
        const game::id_ship ships[] = {key};
        s_ship_move_info move_info{};
        if (SHIPMOVE::Evaluate_Fleet_Move(world, ships, destination, &move_info) != SHIPMOVE::e_fleet_evaluation::can_move ||
            !SHIPMOVE::Order_Fleet_Move(world, ships, destination, &move_info)) return false;

        record.bc -= static_cast<int32_t>(dragon_bribe_bc);

        return true;
    }

    game::id_star Closest_Other_Colony_Star(const game::s_game_state& state, game::id_player player, game::id_star source) {
        uint32_t min_dist_sq = 0xFFFFFFFF;
        auto closest = game::NO_STAR;

        const auto entry = state.stars.find(source);
        if (entry == state.stars.end() || player.id >= MAX_PLAYERS) return game::NO_STAR;
        const auto* src_star = &entry->second;
        int32_t src_x = src_star->x;
        int32_t src_y = src_star->y;

        for (auto& [roster_id, roster_colony] : game::Colonies_In_Slot_Order(state)) {
            const s_colony* colony = &roster_colony;

            if (colony->owner == player) {
                const auto target_id = state.planets.at(colony->planet_id).star_id;
                const auto target_slot = game::Star_Slot(state, target_id);

                if (target_slot >= 0 && target_id != source && target_id != closest) {
                    if (!struct_::Read_Bit_Field(src_star->black_hole_blocks, target_slot)) {
                        const s_star_data* target_star = &state.stars.at(target_id);

                        int32_t dx = (int32_t)target_star->x - src_x;
                        int32_t dy = (int32_t)target_star->y - src_y;
                        uint32_t dist_sq = (uint32_t)dx * (uint32_t)dx + (uint32_t)dy * (uint32_t)dy;

                        if (dist_sq < min_dist_sq) {
                            min_dist_sq = dist_sq;
                            closest = target_id;
                        }
                    }
                }
            }
        }

        return closest;
    }

    /**
 * Builds the current ship and colony target lists for one attacker at a star.
 *
 * @param star_idx Star containing potential combat targets.
 * @param player_idx Attacker whose legal targets are being collected.
 */
    static int8_t Player_May_Attack_Player(game::s_game_state& world, game::owner_slot attacking_owner, game::id_player target);

    static void Collect_Targets_For_Combat(game::s_game_state& world, int16_t star_idx, game::owner_slot attacker,
        const s_star_presence& presence, s_combfind_target& target) {
        const auto player_idx = attacker.code;
        target.num_colony_targets = 0;

        if (star_idx < std::ssize(world.stars)) {
            for (int i = 0; i < 5; ++i) {
                const auto planet_idx = world.stars.at(game::Star_Key_At_Row(world, star_idx)).orbit_planet_ids[i];
                if (planet_idx != game::NO_PLANET) {
                    game::id_colony colony_idx = world.planets.at(planet_idx).colony_id;
                    if (colony_idx != game::NO_COLONY) {
                        if (Player_May_Attack_Player(world, attacker, world.colonies.at(colony_idx).owner)) {
                            target.colony_targets[target.num_colony_targets] = colony_idx;
                            target.num_colony_targets++;
                        }
                    }
                }
            }
        }

        target.num_player_targets = 0;
        for (int16_t i = 0; i < world.player_count; ++i) {
            if (player_idx != i) {
                const auto* status = &presence.players[i];
                if (status->has_player && status->colony_count == 0) {
                    if (Player_May_Attack_Player(world, attacker, world.players[i].id)) {
                        target.faction_targets[target.num_player_targets] = factions::From_Player(world.players.at(i).id);
                        target.num_player_targets++;
                    }
                }
            }
        }

        uint8_t mask = presence.nonplayer;
        if (mask != 0) {
            for (int i = 0; i < 7; ++i) {
                // Indices 8-14 represent non-player factions/monsters
                if (player_idx != (i + MAX_PLAYERS)) {
                    if ((mask >> i) & 1) {
                        target.faction_targets[target.num_player_targets] = game::owner_slot{i + MAX_PLAYERS};
                        target.num_player_targets++;
                    }
                }
            }
        }
    }

    game::owner_slot Pick_Attacker_At_Star(game::s_star_destination destination,
        std::span<const game::owner_bitmap, MAX_STARS + 1> pending) {
        return Pick_Attacker_At_Star(current_state, destination, pending);
    }

    game::owner_slot Pick_Attacker_At_Star(game::s_game_state& world, game::s_star_destination destination,
        std::span<const game::owner_bitmap, MAX_STARS + 1> pending) {
        const auto star_idx = game::Destination_Row(world, destination);
        if (star_idx < 0) return game::NO_OWNER;
        const auto needs_attack = pending[star_idx];
        auto attacker = game::NO_OWNER;
        int32_t count = 0;

        if (needs_attack.none()) {
            return game::NO_OWNER;
        }

        // Check for special entities (bits 8-14)
        if ((needs_attack >> MAX_PLAYERS).any()) {
            for (int32_t i = MAX_PLAYERS; i < 15; ++i) {
                if (needs_attack.test(i)) {
                    count++;
                    // Reservoir sampling for equal probability distribution
                    if (game_random::Random(world, count) == 1) {
                        attacker = game::owner_slot{i};
                    }
                }
            }
            return attacker;
        } else {
            // Check for players (bits 0-7)
            for (int32_t i = 0; i < (int32_t)world.player_count; ++i) {
                if (needs_attack.test(i)) {
                    count++;
                    if (game_random::Random(world, count) == 1) {
                        attacker = factions::From_Player(world.players[i].id);
                    }
                }
            }
            return attacker;
        }
    }

    void __cdecl Pick_Star_And_Attacker(int16_t* star_idx_ptr, game::owner_slot* attacker) {
        Pick_Encounter(current_state, *active_search, Selection().target, *star_idx_ptr, *attacker,
            RUSS::Mox_Update, [](int16_t row) {
                return (MOX::game_type == 2 || MOX::game_type == 3) && Some_Star_Player_Is_Busy(row) != 0;
            });
    }

    static bool Pick_Encounter(game::s_game_state& world, s_battle_search& search, s_combfind_target& candidates,
        int16_t& row, game::owner_slot& attacker, void (*service)(), bool (*busy)(int16_t)) {
        int16_t star_list_idx = search.count - 1;
        row = -1;
        attacker = game::NO_OWNER;

        while (star_list_idx >= 0) {
            if (service) service();

            row = search.battle_stars[star_list_idx];

            if (busy && busy(row)) {
                // Skip star if player logic is currently busy (e.g. multiplayer/hotseat)
                star_list_idx--;
                row = -1;
            } else {
                do {
                    attacker = Pick_Attacker_At_Star(world, game::Destination_At_Row(world, row), search.pending);

                    if (attacker == game::NO_OWNER) {
                        // No valid attacker found at this star, remove the star from the list by swapping with last
                        row = -1;
                        search.battle_stars[star_list_idx--] = search.battle_stars[--search.count];
                    } else {
                        // Mark this player as processed for this star in the current pick
                        search.pending[row].reset(attacker.code);

                        Collect_Targets_For_Combat(world, row, attacker, search.stars[row], candidates);

                        // If no valid targets (player or colony) were found, try to find another attacker at the same star
                        if (candidates.num_player_targets == 0 && candidates.num_colony_targets == 0) {
                            attacker = game::NO_OWNER;
                        }
                    }
                } while (attacker == game::NO_OWNER && row != -1);
            }

            if (row != -1) return true;
        }
        return false;
    }

    static game::id_planet Find_Planet_At_Star_Satisfying(game::s_game_state& state, const s_star_data& star,
        bool(__cdecl* predicate)(s_planet_data*)) {
        for (const auto& link : star.orbit_planet_ids) {
            const auto id = link;
            if (id != game::NO_PLANET && predicate(&state.planets.at(id))) return id;
        }
        return game::NO_PLANET;
    }

    bool __cdecl Planet_Has_Splinter_Colony(s_planet_data* planet) {
        return planet->planet_special == SYSTEM_SPECIAL_SPLINTER_COLONY;
    }

    /**
 * Returns the colony index occupying a planet, or -1 when none exists.
 *
 * @param planet_idx Planet index in the global planet array.
 * @return Colony index for that planet, or -1.
 */
    static game::id_colony Target_Planet_To_Colony(const game::s_game_state& world, game::id_planet planet_idx) {
        if (planet_idx == game::NO_PLANET) {
            return game::NO_COLONY;
        }

        return world.planets.at(planet_idx).colony_id;
    }

    game::id_colony __cdecl Target_Planet_To_Colony(game::id_planet planet_idx) {
        return Target_Planet_To_Colony(current_state, planet_idx);
    }

    static void Do_System_Discoveries_At_Star(game::s_game_state& state, game::id_star star_id,
        s_star_presence& presence, const game::s_tech_grant_context& tech_grant) {
        auto* star = &state.stars.at(star_id);
        int eligible_player_count;
        uint8_t player_present[MAX_PLAYERS];
        int16_t player_idx;
        int16_t limit;
        int n_techs;
        int total_valid_techs;
        s_MSG msg = {};

        Reset_One_Shot_System_Special(state, *star);

        if (star->system_special != SYSTEM_SPECIAL_NO_SPECIAL && presence.nonplayer == 0) {
            eligible_player_count = 0;
            memset(player_present, 0, sizeof(player_present));

            for (int i = 0; i < state.player_count; ++i) {
                if (presence.players[i].has_player != 0) {
                    player_present[i] = 1;
                    eligible_player_count++;
                }
            }

            if (eligible_player_count > 0) {
                player_idx = RUSS::Get_Weighted_Choice_Char(state, player_present, state.player_count);
                auto& player = state.players[player_idx];

                switch (star->system_special) {
                    case SYSTEM_SPECIAL_SPACE_DEBRIS:
                        player.bc += system_discovery_bc.space_debris;
                        star->system_special = player_idx + 50;
                        break;

                    case SYSTEM_SPECIAL_PIRATE_CACHE:
                        player.bc += system_discovery_bc.pirate_cache;
                        star->system_special = player_idx + 60;
                        break;

                    case SYSTEM_SPECIAL_SPLINTER_COLONY: {
                        const auto id = Find_Planet_At_Star_Satisfying(state, *star, Planet_Has_Splinter_Colony);
                        if (id == game::NO_PLANET) break;
                        const auto colony_id = INITGAME::Init_Colony(state, game::NO_COLONY, id, player.id);
                        if (colony_id == game::NO_COLONY) break;
                        star->system_special = player_idx + 70;
                        presence.players[player_idx].colony_count = 1;
                        auto* colony = &state.colonies.at(colony_id);

                        limit = COLCALC::Colony_Race_Pop_Limit(state, colony, player_idx);
                        colony->n_pops = (uint8_t)limit;
                        if (colony->n_pops > 3) {
                            colony->n_pops = 3;
                        }

                        memset(colony->buildings, 0, sizeof(colony->buildings));
                        std::ranges::fill(colony->pop, s_colony_pop{});

                        for (int i = 0; i < colony->n_pops; ++i) {
                            auto pop_val = colony->pop[i];

                            pop_val.group = static_cast<uint8_t>(colony->owner.id);
                            pop_val.original_owner = colony->owner;

                            if (state.planets.at(id).food_per_farmer == 0 || player.traits[TRAIT_EATS_MINERALS] != 0) {
                                pop_val.profession = game_random::Random(state, 2) == 1 ? POP::PROF_WORKER : POP::PROF_SCIENTIST;
                            } else if (player.traits[TRAIT_CYBERNETIC] == 0) {
                                pop_val.profession = POP::PROF_FARMER;
                            } else if (i == 0) {
                                pop_val.profession = POP::PROF_WORKER;
                            } else {
                                pop_val.profession = POP::PROF_FARMER;
                            }

                            pop_val.assigned = true;
                            colony->pop[i] = pop_val;
                        }

                        COLCALC::Compute_Star_Colony_Stuff(state, *star);
                        COLCALC::Recalculate_Colony_And_Player(state, colony_id);
                        colony->just_produced = COLONY_PRODUCTION_JUST_COLONIZED;
                        break;
                    }

                    case SYSTEM_SPECIAL_MAROONED_HERO:
                        star->system_special = player_idx + 80;
                        break;

                    case SYSTEM_SPECIAL_ANCIENT_ARTIFACTS:
                        if (star->artifacts_gave_app == 0) {
                            uint8_t* picked_tech_ids;
                            int r;

                            star->system_special = player_idx + 90;
                            star->artifacts_gave_app = 1;
                            const auto id = Find_Planet_At_Star_Satisfying(
                                state, *star, Planet_Has_Ancient_Artifacts);

                            if (!MAPGEN::special_generation_config.artifacts_grant_technology) {
                                break;
                            }

                            msg.msg_type = MSG_TYPE_ARTIFACTS;
                            msg.u.artifacts.destination = game::s_star_destination{game::e_star_destination::star, star_id};
                            picked_tech_ids = msg.u.artifacts.discovered_tech_apps;
                            picked_tech_ids[0] = 0;
                            picked_tech_ids[1] = 0;

                            r = game_random::Random(state, 4);
                            n_techs = ((r + ((r >> 31) & 3)) >> 2) + 1;

                            for (int remaining = n_techs; remaining != 0; --remaining) {
                                total_valid_techs = 0;
                                for (int tech_id = 1; tech_id < 204; ++tech_id) {
                                    if (Player_Tech_Field_Status_(&player, TECHDATA::technology_applications[tech_id].tech_field_id) == 2 &&
                                        COLCALC::Player_May_Get_Tech_App(&player, tech_id, state.rules.strategic_combat_flag != 0, state.rules.xenons_exist != 0)) {
                                        total_valid_techs++;
                                        if (game_random::Random(state, total_valid_techs) == 1) {
                                            picked_tech_ids[remaining - 1] = (uint8_t)tech_id;
                                        }
                                    }
                                }
                                if (total_valid_techs != 0) {
                                    const int16_t tech_app_id = picked_tech_ids[remaining - 1];
                                    COLCALC::Player_Gets_Tech_App(state, &player, tech_app_id,
                                        &state == &current_state ? MOX::Tech_Grant_Context() : tech_grant);

                                    REPORT::Add_Report(state, Make_Report(player.id,
                                        s_report_artifacts{id, tech_app_id}));
                                }
                            }

                            if (picked_tech_ids[0] != 0) {
                                MSG_QUEUE::Add(state, player.id, msg);
                            }
                        }
                        break;

                    default:
                        break;
                }
            }
        }
    }

    static void Resolve_System_Discoveries(game::s_game_state& state, s_battle_search& search,
        const game::s_tech_grant_context& tech_grant) {
        // Live combat updates this census; do not rescan after retreat processing.
        for (size_t row = 0; row < state.star_order.size(); ++row) {
            Do_System_Discoveries_At_Star(state, state.star_order[row], search.stars[row], tech_grant);
        }
    }

    void Resolve_System_Discoveries(game::s_game_state& state, const game::s_tech_grant_context& tech_grant) {
        s_battle_search search;
        Scan_System_Presence(state, search);
        Resolve_System_Discoveries(state, search, tech_grant);
    }

    /**
 * Prompts a local human player to choose a combat target at a star.
 *
 * @param star_idx Star containing the pending combat.
 * @param player_idx Human attacker.
 * @param target_player_idx_out Receives the chosen ship-only defender, or -1.
 * @param target_colony_idx_out Receives the chosen colony target, or -1.
 */
    void Get_Local_Human_Target(game::s_star_destination destination, game::id_player player, game::owner_slot* target_owner, game::id_colony* target_colony_idx_out) {
        SYS::Clear_System_Display_Loaded_Flag();

        *target_colony_idx_out = game::NO_COLONY;
        *target_owner = game::NO_OWNER;

        if (destination.kind == game::e_star_destination::antares) {
            *target_owner = game::owner_slot{8};
            return;
        }
        const auto star = destination.star_id.get();
        if (!current_state.stars.contains(star)) return;

        const auto& target = Selection().target;
        if (target.num_colony_targets > 0 || target.num_player_targets > 0) {
            video::Set_Page_Off();
            MAINSCR::Draw_Mini_Main_Screen();
            video::Copy_Off_To_Back();
            RUSS::Mox_Sync_Update();
            MAINSCR::Draw_Mini_Main_Screen();

            game::current_state.report_progress.something_interesting_happened[player.id] = 1;
            if (auto system = current_state.stars.find(star); system != current_state.stars.end()) system->second.visited.set(player);
            else return;
            MOX::local_player = player;
            MAINSCR::Update_Ship_Icons_In_Between_Turns();

            const auto colony_owner = [&](game::id_colony colony_id) {
                const auto colony = current_state.colonies.find(colony_id);
                if (colony == current_state.colonies.end() || colony->second.owner == player) return game::NO_OWNER;
                const auto planet = current_state.planets.find(colony->second.planet_id);
                if (planet == current_state.planets.end() || planet->second.colony_id != colony_id || planet->second.star_id != star) return game::NO_OWNER;
                return factions::From_Player(colony->second.owner);
            };
            while (true) {
                auto target_id = game::NO_OWNER;
                *target_colony_idx_out = game::NO_COLONY;
                *target_owner = game::NO_OWNER;

                const auto slot = game::Star_Row(current_state, star);
                if (slot < 0) return;
                const auto selection = MAINPUPS::Defense_Colony_Selection_Popup(slot, MOX::local_player);
                if (std::holds_alternative<std::monostate>(selection)) return;
                COMBFIND::messed_up_fleet_palette = 1;

                const auto* colony = std::get_if<game::id_colony>(&selection);
                if (colony) {
                    target_id = colony_owner(*colony);
                    if (target_id == game::NO_OWNER) continue;
                } else {
                    target_id = std::get<game::owner_slot>(selection);
                }

                if (target_id == game::NO_OWNER) {
                    return;
                }

                if (!COMBFIND::Human_Confirms_Attack(player, target_id)) continue;
                if (colony) {
                    if (colony_owner(*colony) != target_id) continue;
                    *target_colony_idx_out = *colony;
                } else {
                    *target_owner = target_id;
                }
                break;
            }
        }
    }

    static void Get_Ship_Strength_Info(game::s_game_state& world, const s_battle_search& search,
        uint32_t* enemy_strength, uint32_t* player_strength, uint32_t* shield_strength, int16_t star_idx, game::id_player player);
    static void Get_Best_Colony_Target(game::s_game_state& world, AIDATA::s_state& ai,
        const s_star_presence& presence, const s_combfind_target& target,
        const uint32_t* enemy_fleet_space_str_arr, const uint32_t* our_space_str_arr, const uint32_t* our_ground_str_arr,
        game::id_player player, uint32_t* best_score, game::id_colony* best_colony_idx, game::id_player preferred_owner);

    static s_automated_target Get_AI_Target(game::s_game_state& world, AIDATA::s_state& ai,
        game::s_star_destination destination, game::id_player attacker, const s_battle_search& search,
        const s_combfind_target& target) {
        const auto player_idx = attacker.id;
        s_automated_target result;

        if (destination.kind == game::e_star_destination::antares) {
            return {.defender = game::owner_slot{8}};
        }
        const auto star_idx = game::Destination_Row(world, destination);
        if (star_idx < 0) return result;

        if (target.num_colony_targets > 0 || target.num_player_targets > 0) {
            auto* player = &world.players[player_idx];
            const auto& star = world.stars.at(destination.star_id.get());
            auto sneak_attack_target = game::NO_PLAYER;

            const auto attack_planet = player->sneak_attack_planet;
            if (attack_planet != game::NO_PLANET && star_idx < std::ssize(world.stars)) {
                for (int orbit = 0; orbit < 5; ++orbit) {
                    if (star.orbit_planet_ids[orbit] != attack_planet) continue;
                    sneak_attack_target = player->sneak_attack_player;
                    player->sneak_attack_planet = game::NO_PLANET;
                    player->sneak_attack_player = game::NO_PLAYER;
                    player->war_buildup_duration = 0;
                    break;
                }
            }

            uint32_t bonus_info[4];
            uint32_t our_strength[15];
            uint32_t enemy_strength[15];

            Get_Ship_Strength_Info(world, search, enemy_strength, our_strength, bonus_info, star_idx, attacker);

            uint32_t best_colony_score = 0;
            game::id_colony best_colony_idx = game::NO_COLONY;

            Get_Best_Colony_Target(world, ai, search.stars[star_idx], target, enemy_strength, our_strength,
                bonus_info, attacker, &best_colony_score, &best_colony_idx, sneak_attack_target);

            uint32_t best_player_score = 0;
            auto best_owner = game::NO_OWNER;

            // Only consider player targets if there is no sneak attack target at this star or no valid colony target found
            if (sneak_attack_target == game::NO_PLAYER || best_colony_idx == game::NO_COLONY) {
                for (int16_t i = 0; i < target.num_player_targets; ++i) {
                    const auto enemy = target.faction_targets[i].get();
                    const auto enemy_idx = enemy.code;
                    const bool is_sneak_target = sneak_attack_target != game::NO_PLAYER && factions::From_Player(sneak_attack_target) == enemy;
                    uint32_t enemy_str = enemy_strength[enemy_idx];
                    uint32_t our_str = our_strength[enemy_idx];

                    if (enemy_str <= our_str) {
                        bool is_valid = false;
                        if (enemy_str < our_str) {
                            is_valid = true;
                        } else {
                            uint8_t player_bit = (uint8_t)player_idx;
                            uint8_t enemy_bit = (uint8_t)enemy_idx;
                            // Check if player has a colony here and if it is currently blockaded by the enemy
                            if (star.has_colony.test_slot(player_bit & 0x1F) &&
                                star.blockaded_by[player_bit].test_slot(enemy_bit & 0x1F)) {
                                is_valid = true;
                            } else if (is_sneak_target) {
                                is_valid = true;
                            } else {
                                switch (player->personality) {
                                    case PLAYER_PERSONALITY_XENOPHOBIC:
                                    case PLAYER_PERSONALITY_RUTHLESS:
                                        is_valid = true;
                                        break;
                                    case PLAYER_PERSONALITY_AGGRESSIVE:
                                    case PLAYER_PERSONALITY_ERRATIC:
                                        is_valid = (game_random::Random(world, 2) - 1) != 0;
                                        break;
                                }
                            }
                        }

                        if (is_valid) {
                            // Normalize strengths for scoring if the ratio is overwhelming
                            if (our_str > enemy_str * 3) {
                                our_str = 3;
                                enemy_str = 1;
                            } else if (our_str == 0) {
                                enemy_str = 1;
                            }

                            uint32_t score;
                            if (is_sneak_target) {
                                score = 0xFFFFFFFF;
                            } else {
                                score = (our_str << 4) / enemy_str;
                            }

                            if (best_player_score < score) {
                                best_player_score = score;
                                best_owner = enemy;
                            }
                        }
                    }
                }
            }

            if (best_colony_score < best_player_score) {
                result.defender = best_owner;
                if (sneak_attack_target != game::NO_PLAYER && best_owner == factions::From_Player(sneak_attack_target)) {
                    result.sneak_attack = 1;
                }
            } else if (best_colony_score != 0) {
                result.colony = best_colony_idx;
                if (sneak_attack_target != game::NO_PLAYER && world.colonies.at(best_colony_idx).owner == sneak_attack_target) {
                    result.sneak_attack = 1;
                }
            }
        }
        return result;
    }

    void __cdecl Update_Player_Needs_To_Attack(int16_t star_idx, game::owner_slot first, game::owner_slot second) {
        Update_Pending_Attackers(*active_search, star_idx, first, second);
    }

    static void Update_Pending_Attackers(s_battle_search& search, int16_t star_idx, game::owner_slot first, game::owner_slot second) {
        const auto& presence = search.stars[star_idx];
        for (const auto owner : {first, second}) {
            const auto slot = owner.code;
            if (slot < 0 || slot >= 15) continue;
            const bool present = slot < MAX_PLAYERS
                ? presence.players[slot].has_player != 0
                : ((presence.nonplayer >> slot) & 1) != 0;
            if (!present) search.pending[star_idx].reset(slot);
        }
    }

    static s_automated_target Get_NPC_Target(game::s_game_state& world, game::s_star_destination destination,
        game::owner_slot attacker, const s_combfind_target& target) {
        int lucky_count;
        int non_lucky_count;
        game::id_colony lucky_target;
        game::id_colony non_lucky_target;
        int i;

        if (attacker == game::owner_slot{13}) {
            return {};
        }

        if (destination.kind == game::e_star_destination::antares) {
            return {.defender = game::owner_slot{8}};
        }
        if (!world.stars.contains(destination.star_id.get())) return {};

        if (target.num_colony_targets > 0) {
            lucky_count = 0;
            non_lucky_count = 0;
            lucky_target = game::NO_COLONY;
            non_lucky_target = game::NO_COLONY;

            for (i = 0; i < (int)target.num_colony_targets; ++i) {
                game::id_colony colony_idx = target.colony_targets[i].get();
                const auto owner = world.colonies.at(colony_idx).owner;

                if (world.players.at(owner.id).traits[TRAIT_LUCKY] != 0) {
                    lucky_count++;
                    if (game_random::Random(world, lucky_count) == 1) {
                        lucky_target = colony_idx;
                    }
                } else {
                    non_lucky_count++;
                    if (game_random::Random(world, non_lucky_count) == 1) {
                        non_lucky_target = colony_idx;
                    }
                }
            }

            return {.colony = non_lucky_target != game::NO_COLONY ? non_lucky_target : lucky_target};
        }

        if (target.num_player_targets > 0) {
            lucky_count = 0;
            non_lucky_count = 0;
            auto lucky_player = game::NO_OWNER;
            auto non_lucky_player = game::NO_OWNER;

            for (i = 0; i < (int)target.num_player_targets; ++i) {
                const auto faction = target.faction_targets[i].get();
                const auto player = factions::Player(faction);

                // If player is valid index and not lucky, prioritize them
                if (player != game::NO_PLAYER && world.players.at(player.id).traits[TRAIT_LUCKY] == 0) {
                    non_lucky_count++;
                    if (game_random::Random(world, non_lucky_count) == 1) {
                        non_lucky_player = faction;
                    }
                } else {
                    lucky_count++;
                    if (game_random::Random(world, lucky_count) == 1) {
                        lucky_player = faction;
                    }
                }
            }

            return {.defender = non_lucky_player != game::NO_OWNER ? non_lucky_player : lucky_player};
        }
        return {};
    }

    static s_automated_target Choose_Automated_Target(game::s_game_state& world, AIDATA::s_state& ai,
        game::s_star_destination destination, game::owner_slot attacker,
        const s_battle_search& search, const s_combfind_target& candidates) {
        const auto player = factions::Player(attacker);
        if (player != game::NO_PLAYER) return Get_AI_Target(world, ai, destination, player, search, candidates);
        return Get_NPC_Target(world, destination, attacker, candidates);
    }

    s_automated_target Choose_Automated_Target(game::s_game_state& world, AIDATA::s_state& ai,
        game::s_star_destination destination, game::owner_slot attacker) {
        const auto row = game::Destination_Row(world, destination);
        if (row < 0 || attacker.code < 0 || attacker.code >= 15) return {};
        const auto player = factions::Player(attacker);
        if (player != game::NO_PLAYER && (player.id >= world.player_count ||
                world.players[player.id].objectives == PLAYER_OBJECTIVE_HUMAN)) return {};

        s_battle_search search;
        Scan_System_Presence(world, search);
        if (!search.pending[row].test(attacker.code) || EVENTS::Event_Check_Space_Anomaly_At_Star(world, row) != 0) return {};
        search.pending[row].reset(attacker.code);
        s_combfind_target candidates{};
        Collect_Targets_For_Combat(world, row, attacker, search.stars[row], candidates);
        if (candidates.num_colony_targets == 0 && candidates.num_player_targets == 0) return {};
        return Choose_Automated_Target(world, ai, destination, attacker, search, candidates);
    }

    /**
 * Assigns COMBFIND string pointers from a packed strings block.
 *
 * @param strings_block Start of the packed strings block.
 * @return Pointer to the first byte after the strings consumed by this unit.
 */
    char* __cdecl Load_Combfind_Strings(char* strings_block) {
        char* current = strings_block;

        noncombat_ships_destroyed_msg = current;
        current += strlen(current) + 1;

        you_have_following_treaties_msg = current;
        current += strlen(current) + 1;

        trade_treaty_msg = current;
        current += strlen(current) + 1;

        research_treaty_msg = current;
        current += strlen(current) + 1;

        receiving_tribute_msg = current;
        current += strlen(current) + 1;

        really_risk_war_msg = current;
        current += strlen(current) + 1;

        outpost_destroyed_msg = current;
        current += strlen(current) + 1;

        colony_seized_by_mind_control_msg = current;
        current += strlen(current) + 1;

        s_attacks_you_at_s_msg = current;
        current += strlen(current) + 1;

        combat_is_reported_between_s_and_s_msg = current;
        current += strlen(current) + 1;

        return current;
    }

    /**
 * Asks a human player to confirm an attack that may break diplomatic agreements.
 *
 * @param player_idx Attacking player.
 * @param target_idx Proposed target player.
 * @return Nonzero when the attack is confirmed.
 */
    int8_t __cdecl Human_Confirms_Attack(game::id_player player, game::owner_slot target) {
        const auto attack_confirmed = Selection().attack_confirmed;
        const auto opponent = factions::Player(target);
        const auto player_idx = player.id;
        const auto target_idx = opponent.id;
        char message_buffer[400];
        int8_t confirmed = 1;

        if (player_idx < MAX_PLAYERS && opponent != game::NO_PLAYER && (*attack_confirmed)[player_idx][target_idx] == 0) {
            int treaty_count = 0;
            strlcpy(message_buffer, you_have_following_treaties_msg, sizeof(message_buffer));
            strlcat(message_buffer, "\n", sizeof(message_buffer));

            // Check standard treaties (e.g., Non-Aggression, Alliance)
            int8_t treaty_type = game::current_state.players[player_idx].treaty[target_idx];
            if (treaty_type > 0 && treaty_type < 4) {
                treaty_count = 1;
                strlcat(message_buffer, MOX::treaty_labels[treaty_type], sizeof(message_buffer));
                strlcat(message_buffer, "\n", sizeof(message_buffer));
            }

            // Check trade treaty
            if (game::current_state.players[player_idx].trade_treaty[target_idx] != 0) {
                treaty_count++;
                strlcat(message_buffer, trade_treaty_msg, sizeof(message_buffer));
                strlcat(message_buffer, "\n", sizeof(message_buffer));
            }

            // Check research treaty
            if (game::current_state.players[player_idx].research_treaty[target_idx] != 0) {
                treaty_count++;
                strlcat(message_buffer, research_treaty_msg, sizeof(message_buffer));
                strlcat(message_buffer, "\n", sizeof(message_buffer));
            }

            // Check if player is receiving tribute from the target
            if (game::current_state.players[target_idx].tribute_treaty[player_idx] != 0) {
                treaty_count++;
                strlcat(message_buffer, receiving_tribute_msg, sizeof(message_buffer));
                strlcat(message_buffer, "\n", sizeof(message_buffer));
            }

            if (treaty_count != 0) {
                strlcat(message_buffer, really_risk_war_msg, sizeof(message_buffer));
                confirmed = (int8_t)GENDRAW::Confirmation_Box(message_buffer);

                if (confirmed != 0) {
                    (*attack_confirmed)[player_idx][target_idx] = 1;
                }
            }
        }

        return confirmed;
    }

    /**
 * Copies the current target-selection state from another target record.
 *
 * @param src Source target-selection state.
 */
    void __cdecl Copy_Target_Info(s_combfind_target* src) {
        if (auto* selection = s_scoped_combat_selection::Get()) selection->target = *src;
    }

    static int8_t Player_May_Attack_Player(game::s_game_state& world, game::owner_slot attacking_owner, game::id_player target) {
        const auto attacker_idx = attacking_owner.code;
        const auto target_idx = target.id;
        if (attacker_idx < 0 || target_idx >= MAX_PLAYERS || attacking_owner == factions::From_Player(target)) {
            return 0;
        }

        // Indices >= 8 usually represent Antarans, Guardians, or space monsters
        if (attacker_idx >= MAX_PLAYERS) {
            return 1;
        }

        const auto* attacker = &world.players[attacker_idx];

        // 0x64 ('d') represents human player
        if (attacker->objectives == PLAYER_OBJECTIVE_HUMAN) {
            return 1;
        }

        int8_t treaty_status = attacker->treaty[target_idx];
        if (treaty_status != 0) {
            // Specific treaty values allow combat (e.g., War or specific hostilities)
            if (treaty_status >= 4 && treaty_status <= 6) {
                return 1;
            }
            return 0;
        }

        // If no formal treaty exists, check for non-aggression or active trade/research ties
        if (attacker->stop_blockading_duration[target_idx] == 0 &&
            attacker->trade_treaty[target_idx] == 0 &&
            attacker->research_treaty[target_idx] == 0) {
            // Personality 0 is likely Ruthless/Aggressive
            if (attacker->personality == PLAYER_PERSONALITY_XENOPHOBIC) {
                return 1;
            }

            // Personality 3 is likely erratic or opportunistic, having a small chance to attack
            if (attacker->personality == PLAYER_PERSONALITY_ERRATIC) {
                if (game_random::Random(world, 10) == 1) {
                    return 1;
                }
            }
        }

        return 0;
    }

    game::id_planet __cdecl Target_Colony_To_Planet(game::id_colony colony_idx) {
        if (colony_idx == game::NO_COLONY) {
            return game::NO_PLANET;
        }

        return game::current_state.colonies.at(colony_idx).planet_id;
    }

    int8_t __cdecl Some_Star_Player_Is_Busy(int16_t star_idx) {
        for (int16_t i = 0; i < game::current_state.player_count; ++i) {
            if (game::current_state.players[i].objectives == PLAYER_OBJECTIVE_HUMAN) {
                const auto& star_info = active_search->stars[star_idx].players[i];

                if (star_info.colony_count != 0 || star_info.has_player != 0) {
                    if (NETMOX::net.player_net_info[i].combat_attacker_id.get().code != -1) {
                        return 1;
                    }

                    if (MOX::Legacy_Local_Player_Slot() == i) {
                        if (NETMOX::net.network_data_ptr != nullptr) {
                            return 1;
                        }
                    }
                }
            }
        }

        return 0;
    }

    void __cdecl Decode_Star_Player_Presence(NETPROTO::Packet_Reader_* reader, int16_t star_idx) {
        const auto* selection = s_scoped_combat_selection::Get();
        auto* presence = star_idx == -1 ? (selection ? selection->current_star : nullptr)
            : active_search && star_idx >= 0 && star_idx <= MAX_STARS ? &active_search->stars[star_idx] : nullptr;
        if (!presence) {
            reader->Skip(sizeof(s_star_presence::players) + sizeof(uint8_t));
            return;
        }
        reader->Read_Bytes(presence->players, sizeof(presence->players));
        presence->nonplayer = reader->Read_Uint8();
    }

    static int16_t Russ_Combat(game::owner_slot attacker, game::owner_slot defender, game::s_combat_fleets& fleets,
        game::s_star_destination destination, game::id_colony colony_idx, int8_t is_sneak_attack, s_battle_results* results);
    static void Kill_Noncombat_Ships(game::s_game_state& world, s_star_presence& presence,
        std::span<const game::id_ship> keys, int16_t star_idx, game::id_player player);
    static void Determine_Retreat_Ships(game::s_game_state& world, s_star_presence& presence,
        int16_t star_idx, game::id_player player, game::id_colony colony);
    static void Reset_Combat_Presence(s_combfind_star_has_player& presence);
    static void Do_Attacker_Beat_Colony_Stuff(std::span<const game::id_ship> keys, game::owner_slot attacker, game::id_colony colony_id, s_battle_results* results);

    static game::s_combat_fleets Encounter_Fleets(const game::s_game_state& world, int row,
        game::owner_slot attacker, game::owner_slot defender) {
        return game::Select_Combat_Fleets(world, row, attacker, defender, game::Received_Combat_Order(world, row));
    }

    static bool Can_Fight(const game::s_combat_fleets& fleets, int row, game::id_colony colony) {
        return !fleets.attacker.empty() && (!fleets.defender.empty() || colony != game::NO_COLONY || row == game::ANTARES_POSITION);
    }

    static void Mark_Encounter_Reports(game::s_game_state& world, game::owner_slot attacker, game::owner_slot defender) {
        for (const auto owner : {attacker, defender}) {
            if (const auto player = factions::Player(owner); player != game::NO_PLAYER) {
                world.report_progress.something_interesting_happened[player.id] = 1;
            }
        }
    }

    static e_search_progress Settle_Encounter(game::s_game_state& world, int16_t row, s_star_presence& presence,
        game::owner_slot attacker, game::owner_slot defender, game::id_colony colony,
        const game::s_combat_fleets& before, s_battle_results& results, const game::s_tech_grant_context& tech_grant) {
        const bool live = &world == &current_state;
        const auto attacking_player = factions::Player(attacker);
        const auto defending_player = factions::Player(defender);
        const auto combat_result = results.player_info.combat_result;
        const auto clear_nonplayer = [&](game::owner_slot owner) {
            presence.nonplayer &= ~(1 << (owner.code - MAX_PLAYERS));
        };
        const auto clear_combat_presence = [&](game::owner_slot owner) {
            if (const auto player = factions::Player(owner); player != game::NO_PLAYER) {
                Reset_Combat_Presence(presence.players[player.id]);
            } else {
                clear_nonplayer(owner);
            }
        };
        const auto award_orion = [&](game::id_player winner) {
            if (winner == game::NO_PLAYER) return;
            auto& player = world.players[winner.id];
            player.captured_orion = 1;
            OFFICER::Give_Player_Loknar_Special(world, winner, row, results.info.orion_techs, &results.info.rescued_hero_id,
                live ? MOX::Tech_Grant_Context() : tech_grant);
            if (live && player.objectives == PLAYER_OBJECTIVE_HUMAN &&
                (MOX::game_type == 0 || MOX::game_type == 1 || world.rules.strategic_combat_flag == 0)) {
                ERIC::Play_Take_Orion_Flic();
                OFFICER::Rescued_Loknar_Popup(results.info.orion_techs, results.info.rescued_hero_id);
            }
        };

        if (combat_result >= 0) {
            if (defending_player == game::NO_PLAYER) {
                clear_nonplayer(defender);
            } else if (presence.players[defending_player.id].ship_sizes[SHIP_TYPE_COMBAT] == 0 && colony == game::NO_COLONY) {
                Kill_Noncombat_Ships(world, presence, before.defender, row, defending_player);
            } else {
                Determine_Retreat_Ships(world, presence, row, defending_player, colony);
            }
        }

        if (combat_result <= 0) {
            if (attacking_player == game::NO_PLAYER) clear_nonplayer(attacker);
            else Determine_Retreat_Ships(world, presence, row, attacking_player, game::NO_COLONY);
            if (attacker.code == NONPLAYER_SHIP_TYPE_GUARDIAN) award_orion(defending_player);
            if (combat_result < 0 && Encounter_Fleets(world, row, attacker, defender).defender.empty()) clear_combat_presence(defender);
        } else {
            if (defender.code == NONPLAYER_SHIP_TYPE_GUARDIAN) award_orion(attacking_player);
            if (row == game::ANTARES_POSITION && attacking_player != game::NO_PLAYER) {
                world.players[attacking_player.id].captured_antares = 1;
                return e_search_progress::stop_search;
            }
            auto survivors = Encounter_Fleets(world, row, attacker, defender);
            if (survivors.attacker.empty()) clear_combat_presence(attacker);
            if (colony != game::NO_COLONY && world.colonies.at(colony).owner != game::NO_PLAYER) {
                if (live) {
                    Do_Attacker_Beat_Colony_Stuff(survivors.attacker, attacker, colony, &results);
                } else {
                    const s_colony_victory_effects effects{.bombard = COMBAT::Strategic_Bombardment};
                    Resolve_Automated_Colony_Victory(world, survivors.attacker, attacker, colony, presence, results, tech_grant, effects);
                }
            }
        }
        return e_search_progress::continue_search;
    }

    static e_search_progress Resolve_Strategic_Encounter(game::s_game_state& world, const s_scheduled_encounter& encounter,
        s_star_presence& presence, const game::s_tech_grant_context& tech_grant) {
        const int row = game::Destination_Row(world, encounter.destination);
        const auto planet = encounter.colony == game::NO_COLONY ? game::NO_PLANET : world.colonies.at(encounter.colony).planet_id;
        const auto fleets = Encounter_Fleets(world, row, encounter.attacker, encounter.defender);
        s_battle_results results{};
        if (Can_Fight(fleets, row, encounter.colony)) {
            Mark_Encounter_Reports(world, encounter.attacker, encounter.defender);
            const auto outcome = COMBAT::Strategic_Combat(world, fleets.attacker, fleets.defender, encounter.destination, encounter.colony);
            results.player_info.combat_result = (outcome > 0) - (outcome < 0);
        }
        return Settle_Encounter(world, row, presence, encounter.attacker, encounter.defender,
            Target_Planet_To_Colony(world, planet), fleets, results, tech_grant);
    }

    int16_t __cdecl Do_1_Combat(game::s_star_destination destination, game::owner_slot attacking_owner, game::owner_slot defending_owner, game::id_planet planet_idx, s_battle_results* result, int8_t is_sneak_attack) {
        // The battle scratch tables and tactical setup still use destination slots.
        const auto star_idx = game::Destination_Row(current_state, destination);
        if (star_idx < 0) return 0;
        const auto plr2_idx = attacking_owner.code;
        if (combat_in_progress) {
            exitm::Exit_With_Message("nested combat detected");
        }
        combat_in_progress = true;

        COMBINIT::Reset_Satellite_Capture();

        game::id_colony colony_idx;
        char msg_buf[200];
        s_battle_results local_results;

        colony_idx = Target_Planet_To_Colony(planet_idx);

        if (defending_owner == game::NO_OWNER) {
            defending_owner = factions::From_Player(current_state.colonies.at(colony_idx).owner);
        }
        const auto plr1_idx = defending_owner.code;

        if (plr2_idx < MAX_PLAYERS && plr1_idx < MAX_PLAYERS) {
            game::current_state.players[plr2_idx].time_since_last_attack[plr1_idx] = 0;
        }

        if (result == nullptr) {
            result = &local_results;
            memset(result, 0, sizeof(*result));
        }

        auto& selection = Selection();
        if (MOX::game_type < 2 || MOX::game_type > 3) {
            selection.current_star = &active_search->stars[star_idx];
        } else {
            if (NETMOX::net.local_net_id == NETMOX::net.net_host_id) {
                selection.current_star = &active_search->stars[star_idx];
            }
            if (MOX::Legacy_Local_Player_Slot() == plr1_idx && current_state.rules.strategic_combat_flag == 0) {
                char* star_or_planet_name;
                if (planet_idx == game::NO_PLANET) {
                    star_or_planet_name = RUSS::Star_Name(star_idx);
                } else {
                    star_or_planet_name = HACCESS::Get_Planet_Name(current_state, planet_idx);
                }
                const char* attacker_name = COLCALC::Combatant_Name(attacking_owner);
                snprintf(msg_buf, sizeof(msg_buf), s_attacks_you_at_s_msg, attacker_name, star_or_planet_name);
                TEXTBOX::Timed_Text_Box(
                    nullptr,
                    msg_buf,
                    confirm_battle_message_timeout);
            }
        }

        auto& world = current_state;
        auto fleets = Encounter_Fleets(world, star_idx, attacking_owner, defending_owner);

        short combat_status = Russ_Combat(attacking_owner, defending_owner, fleets, destination, colony_idx, is_sneak_attack, result);
        result->player_info.combat_result = (int8_t)combat_status;

        colony_idx = Target_Planet_To_Colony(planet_idx);

        if (MOX::game_type > 1 && MOX::game_type < 4) {
            if (MOX::Legacy_Local_Player_Slot() == plr2_idx || MOX::Legacy_Local_Player_Slot() == plr1_idx) {
                MULTPLAY::Load_Net_Next_Turn_Screen(1);
                MOX::FULL_DRAW_SCREEN_FLAG = 1;
                MULTPLAY::Chat_Box_Input_Loop();
            }
        }

        if (Settle_Encounter(world, star_idx, *selection.current_star, attacking_owner, defending_owner,
                colony_idx, fleets, *result, MOX::Tech_Grant_Context()) == e_search_progress::stop_search) {
            for (auto& waiting : active_search->pending) waiting.reset();
        }

        const int16_t combat_result = (int16_t)result->player_info.combat_result;
        COMBINIT::Reset_Satellite_Capture();
        combat_in_progress = false;
        return combat_result;
    }

    static int16_t Russ_Combat(game::owner_slot attacking_owner, game::owner_slot defending_owner, game::s_combat_fleets& fleets,
        game::s_star_destination destination, game::id_colony colony_idx, int8_t is_sneak_attack, s_battle_results* results) {
        const auto star_idx = game::Destination_Row(current_state, destination);
        if (star_idx < 0) return 0;
        const auto attacker_idx = attacking_owner.code;
        const auto defender_idx = defending_owner.code;
        bool not_multiplayer;
        bool plr1_is_human;
        bool plr2_is_human;
        uint8_t strategic_combat_flag;
        int16_t combat_result_code;

        if (MOX::game_type == 2 || MOX::game_type == 3) {
            not_multiplayer = false;
        } else {
            not_multiplayer = true;
        }

        strategic_combat_flag = current_state.rules.strategic_combat_flag;

        if (attacker_idx < MAX_PLAYERS && game::current_state.players[attacker_idx].objectives == PLAYER_OBJECTIVE_HUMAN) {
            plr1_is_human = true;
        } else {
            plr1_is_human = false;
        }

        if (defender_idx < MAX_PLAYERS && game::current_state.players[defender_idx].objectives == PLAYER_OBJECTIVE_HUMAN) {
            plr2_is_human = true;
        } else {
            plr2_is_human = false;
        }

        // Early return if no actual combat possible and not at special star location
        if (!Can_Fight(fleets, star_idx, colony_idx)) {
            return 0;
        }

        Mark_Encounter_Reports(current_state, attacking_owner, defending_owner);

        // Display attacker alerts in single player mode
        if (not_multiplayer && plr2_is_human) {
            if (is_sneak_attack != 0) {
                DIP_SCRN::Show_Sneak_Attack_Message(game::current_state.players[attacker_idx].id);
            }
            MAINPUPS::Player_Attacked_Popup(attacking_owner, defending_owner, star_idx, colony_idx);
            COMBFIND::messed_up_fleet_palette = 1;
        }

        // Force strategic combat if no human players are involved
        if (strategic_combat_flag == 0) {
            if (!plr1_is_human && !plr2_is_human) {
                strategic_combat_flag = 1;
            }
        }

        auto& world = current_state;
        const auto refresh_fleets = [&] {
            const auto slot = game::Destination_Row(world, destination);
            if (slot < 0) return false;
            fleets.attacker = game::Active_Combat_Keys(world, fleets.attacker, slot, attacking_owner);
            fleets.defender = game::Active_Combat_Keys(world, fleets.defender, slot, defending_owner);
            return Can_Fight(fleets, slot, colony_idx) &&
                (colony_idx == game::NO_COLONY || current_state.colonies.contains(colony_idx));
        };
        const auto run_tactical = [&](int16_t retreat_flag) -> int16_t {
            return refresh_fleets() ? COMBINIT::Tactical_Combat(fleets.attacker, fleets.defender, destination, colony_idx, retreat_flag) : 0;
        };

        if (strategic_combat_flag != 0) {
            if (!refresh_fleets()) return 0;
            combat_result_code = COMBAT::Strategic_Combat(fleets.attacker, fleets.defender, destination, colony_idx,
                results->info.summary, sizeof(results->info.summary), results->info.details, sizeof(results->info.details));

            // Show result dialog if human is involved or it is a local single player game
            if (not_multiplayer || MOX::Legacy_Local_Player_Slot() == attacker_idx) {
                if (plr2_is_human || plr1_is_human) {
                    MAINSCR::Update_Ship_Icons_In_Between_Turns();
                    COMBAT::Message_Box_Titled(results->info.summary, results->info.details);
                    MAINSCR::Update_Ship_Icons_In_Between_Turns();
                    COMBFIND::messed_up_fleet_palette = 1;
                }
            }
        } else {
            int8_t retreat_flag = 1;

            if (attacker_idx < MAX_PLAYERS && defender_idx < MAX_PLAYERS) {
                if (plr1_is_human) {
                    if (!plr2_is_human) {
                        retreat_flag = AI_Can_Retreat(current_state.players[defender_idx].id, colony_idx);
                    }
                } else {
                    retreat_flag = AI_Can_Retreat(current_state.players[attacker_idx].id, game::NO_COLONY);
                }
            } else {
                retreat_flag = 0;
            }

            // Multiplayer synchronization for tactical combat
            if (plr1_is_human && plr2_is_human && (MOX::game_type == 2 || MOX::game_type == 3)) {
                int16_t remote_plr_idx = (MOX::Legacy_Local_Player_Slot() == attacker_idx) ? defender_idx : attacker_idx;
                int16_t net_id = game::current_state.players[remote_plr_idx].network_player_id;

                NETMOX::Mox_Send_Message(net_id, NET_PACKET_TACTICAL_COMBAT_START, nullptr, 0);

                while (NETMOX::net.tactical_combat_sync_state == NET_TACTICAL_COMBAT_SYNC_WAITING_FOR_START) {
                    RUSS::Mox_Update();
                }

                combat_result_code = run_tactical(retreat_flag);

                NETMOX::Mox_Send_Message(net_id, NET_PACKET_TACTICAL_COMBAT_END, nullptr, 0);

                while (NETMOX::net.tactical_combat_sync_state == NET_TACTICAL_COMBAT_SYNC_STARTED) {
                    RUSS::Mox_Update();
                }

                NETMOX::net.tactical_combat_sync_state = NET_TACTICAL_COMBAT_SYNC_WAITING_FOR_START;
            } else {
                combat_result_code = run_tactical(retreat_flag);
            }
        }

        MAINSCR::Update_Ship_Icons_In_Between_Turns();

        if (combat_result_code < 0) {
            return -1;
        }

        return (combat_result_code > 0);
    }

    static void Kill_Noncombat_Ships(game::s_game_state& world, s_star_presence& presence,
        std::span<const game::id_ship> keys, int16_t star_idx, game::id_player player) {
        if (keys.empty()) return;
        const auto owner_idx = player.id;
        const auto owner = factions::From_Player(player);

        const bool live = &world == &current_state;
        if (live && world.players[owner_idx].objectives == PLAYER_OBJECTIVE_HUMAN &&
            MOX::game_type >= 0 && MOX::game_type <= 1) {
            GENDRAW::Message_Box(noncombat_ships_destroyed_msg);
        }

        for (const auto key : keys) {
            const auto ship_entry = world.ships.find(key);
            auto* ship = ship_entry == world.ships.end() ? nullptr : &ship_entry->second;
            if (ship && ship->owner == owner && ship->status == 0 &&
                game::Ship_Orbit_Row(world, ship->position) == star_idx) SHIPS::Kill_Ship(world, *ship);
        }

        presence.players[owner_idx].has_player = 0;
        if (live) MAINSCR::Update_Ship_Icons_In_Between_Turns();
    }

    void __cdecl Determine_Retreat_Ships(int16_t star_idx, game::id_player player, game::id_colony colony_idx) {
        Determine_Retreat_Ships(current_state, *Selection().current_star, star_idx, player, colony_idx);
    }

    static void Determine_Retreat_Ships(game::s_game_state& world, s_star_presence& star,
        int16_t star_idx, game::id_player player, game::id_colony colony_idx) {
        auto& presence = star.players;
        if (player.id >= MAX_PLAYERS) return;
        const auto p_idx = player.id;
        const auto owner = factions::From_Player(player);
        bool should_retreat_or_die = false;
        const auto ships = game::Ships_In_Battle_Orbit(world, star_idx, game::Received_Combat_Order(world, star_idx));

        if (colony_idx != game::NO_COLONY || presence[p_idx].colony_count == 0) {
            if (presence[p_idx].colony_count < 2) {
                should_retreat_or_die = true;
            }
        }

        if (should_retreat_or_die) {
            bool destroy_ships_in_flux = false;
            if (world.players[p_idx].traits[TRAIT_TRANS_DIMENSIONAL] == 0) {
                if (EVENTS::Event_Check_Hyperspace_Flux(world) != 0) {
                    destroy_ships_in_flux = true;
                }
            }

            if (destroy_ships_in_flux) {
                // Under Hyperspace Flux, non-trans-dimensional player fleets at this star are destroyed instead of retreating.
                for (const auto key : ships) {
                    const auto ship_entry = world.ships.find(key);
                    auto* ship = ship_entry == world.ships.end() ? nullptr : &ship_entry->second;
                    if (ship && ship->owner == owner && ship->status == 0) {
                        if (ship->officer_id != game::NO_LEADER) {
                            if (world.leaders.at(ship->officer_id.id).eta <= 0) {
                                OFFICER::Kill_Officer(world, ship->officer_id);
                            } else {
                                OFFICER::Move_Officer_To_Pool(world, ship->officer_id);
                            }
                        }
                        SHIPS::Kill_Ship(world, *ship);
                    }
                }
                presence[p_idx].has_player = 0;
                return;
            } else {
                // Otherwise the fleet enters retreat status.
                for (const auto key : ships) {
                    const auto ship_entry = world.ships.find(key);
                    auto* ship = ship_entry == world.ships.end() ? nullptr : &ship_entry->second;
                    if (ship && ship->owner == owner && ship->status == 0) {
                        ship->status = 9; // Status 9: retreating/travelling
                    }
                }
                presence[p_idx].has_player = 0;
                if (&world == &current_state) MAINSCR::Update_Ship_Icons_In_Between_Turns();
                return;
            }
        }

        // Default case: verify if any active ships remain at the star
        bool ships_remaining = false;
        for (const auto key : ships) {
            const auto ship_entry = world.ships.find(key);
            const auto* ship = ship_entry == world.ships.end() ? nullptr : &ship_entry->second;
            if (ship && ship->owner == owner && ship->status == 0) {
                ships_remaining = true;
                break;
            }
        }

        if (!ships_remaining) {
            presence[p_idx].has_player = 0;
        }
    }

    void __cdecl Reset_Combat_Ships_At_Current_Star_Has_Player(game::id_player player) {
        if (player.id >= MAX_PLAYERS) return;
        Reset_Combat_Presence(Selection().current_star->players[player.id]);
    }

    static void Reset_Combat_Presence(s_combfind_star_has_player& presence) {
        presence.ship_sizes[SHIP_TYPE_COMBAT] = 0;
        presence.has_player = 0;

        for (int i = 0; i < SHIP_TYPE_COUNT; ++i) {
            if (presence.ship_sizes[i] != 0) {
                presence.has_player = 1;
            }
        }
    }

    /**
 * Checks if the specified player owns any colony other than the one at excluded_colony_idx.
 * This is typically used to determine if an AI player can retreat (needs at least one other colony to retreat to).
 */
    int8_t __cdecl AI_Can_Retreat(game::id_player player, game::id_colony excluded_colony_idx) {
        if (player.id >= MAX_PLAYERS) return 0;
        for (auto& [roster_id, roster_colony] : game::Colonies_In_Slot_Order(current_state)) {
            if (roster_colony.owner == player && roster_id != excluded_colony_idx) {
                return 1;
            }
        }
        return 0;
    }

    static void Get_Ship_Strength_Info(game::s_game_state& world, const s_battle_search& search,
        uint32_t* enemy_strength, uint32_t* player_strength, uint32_t* shield_strength, int16_t star_idx, game::id_player player) {
        const auto& presence = search.stars[star_idx];
        const auto player_owner = factions::From_Player(player);
        uint32_t ship_size_sum = 0;

        memset(enemy_strength, 0, 15 * sizeof(uint32_t));
        memset(player_strength, 0, 15 * sizeof(uint32_t));
        memset(shield_strength, 0, 4 * sizeof(uint32_t));

        for (const auto key : game::Ships_In_Battle_Orbit(world, star_idx, game::Received_Combat_Order(world, star_idx))) {
            const auto ship_entry = std::as_const(world).ships.find(key);
            const auto* ship = ship_entry == std::as_const(world).ships.end() ? nullptr : &ship_entry->second;
            if (ship && ship->status == 0) {
                int16_t owner = factions::Legacy_Code(ship->owner);

                if (ship->owner == player_owner) {
                    ship_size_sum += 1U << (ship->d.size & 0x1F);

                    for (int16_t p = 0; p < world.player_count; ++p) {
                        if (player != world.players[p].id) {
                            if (presence.players[p].has_player != 0 ||
                                presence.players[p].colony_count != 0) {
                                player_strength[p] += AIPOWER::Ship_Strength_Vs_Ships(&world, world.rules.strategic_combat_flag, key, factions::From_Player(world.players[p].id));
                            }
                        }
                    }

                    for (int16_t np = MAX_PLAYERS; np < 15; ++np) {
                        if (((presence.nonplayer >> (np - MAX_PLAYERS)) & 1) != 0 &&
                            !search.pending[star_idx].test(np)) {
                            player_strength[np] += AIPOWER::Ship_Strength_Vs_Ships(&world, world.rules.strategic_combat_flag, key, factions::From_Legacy(np));
                        }
                    }

                    uint16_t shield[4];
                    AIPOWER::Ship_Strength_Vs_Planetary_Shield(&world, world.rules.strategic_combat_flag, key, shield);

                    for (int j = 0; j < 4; ++j) {
                        shield_strength[j] += shield[j];
                    }
                } else if (owner >= 0 && owner < 15) {
                    enemy_strength[owner] += AIPOWER::Ship_Strength_Vs_Ships(&world, world.rules.strategic_combat_flag, key, player_owner);
                }
            }
        }

        if (ship_size_sum > 150) {
            for (int i = 0; i < 15; ++i) {
                uint32_t val = player_strength[i];
                uint32_t new_val = (val / 150) * ship_size_sum;
                player_strength[i] = new_val;
                if (val > new_val) {
                    player_strength[i] = val;
                }
            }
        }
    }

    static void Get_Best_Colony_Target(game::s_game_state& world, AIDATA::s_state& ai,
        const s_star_presence& presence, const s_combfind_target& target,
        const uint32_t* enemy_fleet_space_str_arr,
        const uint32_t* our_space_str_arr,
        const uint32_t* our_ground_str_arr,
        game::id_player player,
        uint32_t* best_score,
        game::id_colony* best_colony_idx,
        game::id_player preferred_owner) {
        *best_score = 0;
        *best_colony_idx = game::NO_COLONY;

        const auto player_idx = player.id;
        uint32_t best_pref_score = 0;
        game::id_colony best_pref_colony = game::NO_COLONY;

        if (target.num_colony_targets > 0) {
            for (int16_t i = 0; i < target.num_colony_targets; ++i) {
                game::id_colony colony_idx = target.colony_targets[i].get();
                auto* colony = &world.colonies.at(colony_idx);

                int16_t shield_val = COLCALC::Colony_Planetary_Shield(colony);
                const auto owner = colony->owner.id;

                uint32_t our_space_str = our_space_str_arr[owner];
                uint32_t our_ground_str = our_ground_str_arr[shield_val];

                uint32_t enemy_space_str_vs = AIPOWER::Colony_Space_Strength_Vs_Player(&world, world.rules.strategic_combat_flag, colony_idx, player) & 0xFFFF;
                uint32_t enemy_space_str = enemy_fleet_space_str_arr[owner] + enemy_space_str_vs;

                uint32_t enemy_ground_str_vs = AIPOWER::Colony_Ground_Strength_Vs_Player(&world, world.rules.strategic_combat_flag, colony_idx, player) & 0xFFFF;
                uint32_t enemy_ground_str = enemy_ground_str_vs;

                bool player_is_omni = false;
                if (world.players[player_idx].traits[TRAIT_TELEPATHIC] != 0 && world.players[owner].traits[TRAIT_TELEPATHIC] == 0) {
                    player_is_omni = true;
                }

                bool is_valid = false;
                if (our_space_str != 0 || our_ground_str != 0 ||
                    presence.players[player_idx].has_transport != 0 ||
                    player_is_omni ||
                    colony->outpost_flag != 0) {
                    if (our_space_str > enemy_space_str && our_ground_str > enemy_ground_str) {
                        bool condition2 = (presence.players[owner].colony_count < 2 ||
                            our_ground_str != 0 ||
                            presence.players[player_idx].has_transport != 0 ||
                            player_is_omni);

                        if (condition2 || enemy_space_str_vs != 0) {
                            if (colony->n_pops != 1 ||
                                POP::Group_Player(colony->pop[0]) != player ||
                                presence.players[player_idx].ship_sizes[SHIP_TYPE_TRANSPORT] != 0 ||
                                world.players[player_idx].personality == PLAYER_PERSONALITY_RUTHLESS) {
                                is_valid = true;
                            }
                        }
                    }
                }

                if (is_valid) {
                    uint32_t worth = (uint32_t)AIMOVE::Enemy_Colony_Worth_To_Player(&ai, &world, colony_idx, player);

                    if (enemy_space_str * 3 < our_space_str) {
                        our_space_str = 3;
                        enemy_space_str = 1;
                    } else if (our_space_str == 0) {
                        our_space_str = 1;
                        enemy_space_str = 1;
                    }

                    if (enemy_ground_str * 3 < our_ground_str) {
                        our_ground_str = 3;
                        enemy_ground_str = 1;
                    } else if (our_ground_str == 0) {
                        our_ground_str = 1;
                        enemy_ground_str = 1;
                    }

                    uint32_t enemy_space_str_scaled = enemy_space_str;
                    if (enemy_space_str_scaled > 0xFFFF) {
                        enemy_space_str_scaled >>= 8;
                        our_space_str >>= 8;
                    }

                    uint32_t enemy_ground_str_scaled = enemy_ground_str;
                    if (enemy_ground_str_scaled > 0xFFFF) {
                        enemy_ground_str_scaled >>= 8;
                        our_ground_str >>= 8;
                    }

                    uint32_t score = ((worth * our_space_str) / enemy_space_str_scaled * our_ground_str) / enemy_ground_str_scaled;

                    if (score > *best_score) {
                        *best_score = score;
                        *best_colony_idx = colony_idx;
                    }

                    if (colony->owner == preferred_owner && score > best_pref_score) {
                        best_pref_score = score;
                        best_pref_colony = colony_idx;
                    }
                }
            }
        }

        if (preferred_owner != game::NO_PLAYER && best_pref_colony != game::NO_COLONY) {
            *best_score = best_pref_score;
            *best_colony_idx = best_pref_colony;
        }
    }

    static s_ship_data* Find_Victorious_Ship(game::s_game_state& world, game::id_ship key,
        game::owner_slot owner, game::s_star_destination orbit) {
        const auto entry = world.ships.find(key);
        if (entry == world.ships.end()) return nullptr;
        auto& ship = entry->second;
        if (ship.owner != owner || ship.status != 0 || ship.position.kind != game::e_ship_location::at_star) return nullptr;
        if (orbit.kind == game::e_star_destination::antares) {
            return ship.position.target == game::e_ship_target::antares ? &ship : nullptr;
        }
        return ship.position.target == game::e_ship_target::star && ship.position.star_id == orbit.star_id ? &ship : nullptr;
    }

    static bool Player_Owns_Transports(const game::s_game_state& world, game::id_player player, int16_t star_idx);

    bool Resolve_Automated_Colony_Victory(game::s_game_state& world, std::span<const game::id_ship> keys,
        game::owner_slot owner, game::id_colony colony_id, s_star_presence& presence, s_battle_results& results,
        const game::s_tech_grant_context& tech_grant, const s_colony_victory_effects& effects) {
        const auto colony_entry = world.colonies.find(colony_id);
        if (keys.empty() || colony_entry == world.colonies.end() || owner == game::NO_OWNER) return false;
        auto& colony = colony_entry->second;
        const auto planet_id = colony.planet_id;
        auto& planet = world.planets.at(planet_id);
        const auto star = planet.star_id;
        const auto row = game::Star_Row(world, star);
        const auto orbit = game::Destination_At_Row(world, row);
        const auto attacker = factions::Player(owner);
        const auto defender = colony.owner;
        const bool live = &world == &current_state;
        const auto find_ship = [&](game::id_ship key) { return Find_Victorious_Ship(world, key, owner, orbit); };
        const auto active_fleet = [&] {
            std::vector<game::id_ship> active;
            for (const auto key : keys) if (find_ship(key)) active.push_back(key);
            return active;
        };
        const auto init_bombardment = [&] {
            memset(&results.bomb, 0, sizeof(results.bomb));
            results.bomb.attacker = owner;
            results.bomb.colony_id = colony_id;
        };
        const auto change_relations = [&](int16_t change, game::id_player target, int16_t reason, int16_t losses) {
            if (live) NETMOX::Russ_Change_Relations(change, attacker, target, reason, row, losses);
            else diplomac::Change_Relations(world, change, attacker, target, reason, row, losses);
        };
        const auto update_monster = [&](game::id_planet target) {
            if (live) NETMOX::Russ_Event_Monster_Update(owner, target);
            else EVENTS::Event_Monster_Update(world, owner, target);
        };
        const auto record_capture = [&] {
            ++presence.players[attacker.id].colony_count;
            --presence.players[defender.id].colony_count;
        };

        if (colony.outpost_flag != 0) {
            results.outpost_destroyed_flag = 1;
            BOMB::Destroy_Colony(world, colony_id, 1);
            --presence.players[defender.id].colony_count;
        } else if (attacker != game::NO_PLAYER) {
            const auto& player = world.players[attacker.id];
            const auto& victim = world.players[defender.id];
            if (player.objectives == PLAYER_OBJECTIVE_HUMAN) return false;
            if (ERIC::Player_Can_Mind_Control_Colony(world, attacker, colony_id)) {
                results.info.is_mind_controlled = 1;
                invasion::Change_Colony_Ownership(world, colony_id, &colony, attacker, &results.info, tech_grant);
                record_capture();
                return true;
            }

            const auto fleet = active_fleet();
            if (fleet.empty() || !effects.bombard) return false;
            const bool has_stellar = std::ranges::any_of(fleet, [&](auto key) {
                return INITSHIP::Ship_Has_Weapon(world.ships.at(key), WEAPON_STELLAR_CONVERTER);
            });
            const bool knows_attacker = std::ranges::any_of(std::span(colony.pop, colony.n_pops),
                [&](const auto& pop) { return POP::Group_Player(pop) == attacker; });
            init_bombardment();
            effects.bombard(world, results.bomb);
            int bombs = results.bomb.bomb_hits_remaining;
            int bio = results.bomb.bio_hits_remaining;
            bool surrendered = false;
            bool destroyed = false;
            if (bombs != 0 || bio != 0 || has_stellar) {
                surrendered = victim.objectives != PLAYER_OBJECTIVE_HUMAN && world.rules.game_difficulty > GAME_DIFFICULTY_AVERAGE &&
                    COLCALC::May_Surrender_Star(world, star, defender, attacker) && colony.n_pops * 2 <= bombs;
                if (surrendered) {
                    world.stars.at(star).surrender_to[defender.id] = game::star_surrender_order::Proposal(attacker);
                    diplomac::Declare_Peace(world, defender, attacker);
                } else {
                    bool preserve_for_capture = knows_attacker;
                    if (!preserve_for_capture) {
                        int systems = 0, in_range = 0;
                        for (const auto& [key, system] : world.stars) {
                            if (!system.has_colony.test(defender)) continue;
                            ++systems;
                            if (SHIPMOVE::Star_In_Normal_Range_Of_Player(world, system, attacker)) ++in_range;
                        }
                        preserve_for_capture = in_range < 2 && systems != 1;
                    }
                    if (preserve_for_capture) {
                        do {
                            if (aibomb::AI_Invasion_Will_Succeed(world, attacker, fleet, colony_id,
                                    presence.players[attacker.id].transport_count)) break;
                            if (colony.n_pops == 1 && (!knows_attacker ||
                                    (POP::Group_Player(colony.pop[0]) == attacker && player.personality != PLAYER_PERSONALITY_RUTHLESS &&
                                        (Player_Owns_Transports(world, attacker, row) ||
                                            (player.traits[TRAIT_TELEPATHIC] != 0 && victim.traits[TRAIT_TELEPATHIC] == 0))))) break;
                            if (bio != 0) {
                                BOMB::Resolve_Biological_Hit(world, &colony, &results.bomb);
                                --bio;
                            } else {
                                const int used = BOMB::Resolve_Bomb_Hit(world, &colony, &results.bomb, bombs);
                                bombs = used == 0 ? 0 : bombs - used;
                            }
                        } while (bio + bombs != 0);
                    } else if (has_stellar) {
                        results.info.planet_destroyed_flag = 1;
                        destroyed = true;
                        BOMB::Destroy_Colony(world, colony_id, 2);
                    } else {
                        BOMB::Apply_Bomb_Hits(world, results.bomb);
                    }
                }

                if (results.bomb.bio_pop_killed != 0) {
                    for (int16_t i = 0; i < world.player_count; ++i) {
                        const auto& other = world.players[i];
                        if (other.id != attacker && other.objectives != PLAYER_OBJECTIVE_HUMAN) {
                            const auto penalty = -static_cast<int16_t>(game_random::Random(world, 10));
                            change_relations(penalty, other.id, 6, results.bomb.bio_pop_killed);
                        }
                    }
                }
                if (results.bomb.damage_occurred && effects.show_damage) effects.show_damage(defender, results.bomb);
                change_relations(-10000, defender, 10, results.bomb.population_killed);
                if (results.bomb.colony_wiped_out) {
                    destroyed = true;
                    BOMB::Destroy_Colony(world, colony_id, 1);
                }
            }

            const auto remaining = active_fleet();
            const auto target = world.colonies.find(colony_id);
            if (!destroyed && !surrendered && target != world.colonies.end() && target->second.planet_id == planet_id &&
                target->second.owner == defender && invasion::Invade(world, attacker, remaining, colony_id, results.info, tech_grant)) {
                if (effects.show_invasion) effects.show_invasion(defender, colony_id, results.info);
                change_relations(-10000, defender, 10, 0);
                if (const auto captured = world.colonies.find(colony_id); captured != world.colonies.end() &&
                    captured->second.planet_id == planet_id && captured->second.owner == attacker) record_capture();
                if (live && (player.objectives == PLAYER_OBJECTIVE_HUMAN || victim.objectives == PLAYER_OBJECTIVE_HUMAN)) {
                    messed_up_fleet_palette = 1;
                }
            }
        } else {
            if (!effects.bombard) return false;
            if (owner.code > 9 && owner.code < 15) update_monster(planet_id);
            init_bombardment();
            const bool amoeba = owner.code == NONPLAYER_SHIP_TYPE_AMOEBA;
            if (amoeba) results.bomb.bomb_hits_remaining = 20;
            effects.bombard(world, results.bomb);
            BOMB::Apply_Bomb_Hits(world, results.bomb);
            if (amoeba) {
                planet.climate = PLANET_CLIMATE_TOXIC;
                planet.food_per_farmer = 0;
                if (!results.bomb.colony_wiped_out) {
                    COLCALC::Colony_Environmental_Stuff(world, colony);
                    invasion::Enforce_Population_Limits_At_Colony(world, colony);
                    COLCALC::Recalculate_Colony_And_Player(world, colony_id);
                }
            }
            if (results.bomb.damage_occurred && effects.show_damage) effects.show_damage(defender, results.bomb);
            if (amoeba && Wandering_Monster_Retires(world, owner.code, true)) {
                for (const auto key : keys) if (auto* ship = find_ship(key)) SHIPS::Kill_Ship(world, *ship);
                update_monster(game::NO_PLANET);
            }
            if (results.bomb.colony_wiped_out) BOMB::Destroy_Colony(world, colony_id, 1);
        }

        if (owner.code == NONPLAYER_SHIP_TYPE_ANTARAN) {
            for (const auto key : keys) {
                if (auto* ship = find_ship(key)) {
                    antarans::Restock_Antaran_Ship(world, ship->d.size);
                    SHIPS::Kill_Ship(world, *ship);
                }
            }
            if (!live) presence.nonplayer &= 0xFE;
        }
        return true;
    }

    bool Apply_Chosen_Colony_Outcome(game::s_game_state& world, s_colony_target target,
        game::id_player attacker, std::span<const game::id_ship> keys, e_colony_choice choice,
        s_star_presence& presence, s_battle_results& results, const game::s_tech_grant_context& tech_grant,
        const s_chosen_colony_effects& effects) {
        const auto [colony_id, planet_id, star, defender] = target;
        const auto row = game::Star_Row(world, star);
        const auto planet = world.planets.find(planet_id);
        const auto colony = world.colonies.find(colony_id);
        if (attacker.id >= MAX_PLAYERS || defender.id >= MAX_PLAYERS || attacker == defender || row < 0 ||
            planet == world.planets.end() || planet->second.star_id != star || planet->second.colony_id != colony_id ||
            colony == world.colonies.end() || colony->second.owner != defender || colony->second.planet_id != planet_id) return false;

        const auto owner = factions::From_Player(attacker);
        const game::s_star_destination orbit{game::e_star_destination::star, star};
        std::vector<game::id_ship> fleet;
        bool has_converter = false;
        for (const auto key : keys) {
            if (const auto* ship = Find_Victorious_Ship(world, key, owner, orbit)) {
                fleet.push_back(key);
                has_converter |= INITSHIP::Ship_Has_Weapon(*ship, WEAPON_STELLAR_CONVERTER) != 0;
            }
        }
        if (fleet.empty()) return false;
        const auto relation = [&](int16_t losses) {
            if (&world == &current_state) NETMOX::Russ_Change_Relations(-10000, attacker, defender, 10, row, losses);
            else diplomac::Change_Relations(world, -10000, attacker, defender, 10, row, losses);
        };
        const auto capture = [&] {
            ++presence.players[attacker.id].colony_count;
            --presence.players[defender.id].colony_count;
        };
        switch (choice) {
            case e_colony_choice::stellar: {
                if (!has_converter) return false;
                const auto old_population = colony->second.n_pops;
                results.info.planet_destroyed_flag = 1;
                BOMB::Destroy_Colony(world, colony_id, 2);
                if (effects.destruction) effects.destruction();
                --presence.players[defender.id].colony_count;
                if (auto live = world.planets.find(planet_id); live != world.planets.end() && live->second.star_id == star) {
                    live->second.planet_type = PLANET_TYPE_ASTEROID;
                    if (live->second.planet_special != SYSTEM_SPECIAL_NO_SPECIAL) {
                        live->second.planet_special = SYSTEM_SPECIAL_NO_SPECIAL;
                        world.stars.at(star).system_special = SYSTEM_SPECIAL_NO_SPECIAL;
                    }
                }
                relation(old_population);
                return true;
            }
            case e_colony_choice::bombing_result:
                if (results.bomb.attacker.get() != owner || results.bomb.colony_id.get() != colony_id) return false;
                relation(results.bomb.population_killed);
                if (results.bomb.colony_wiped_out != 0) {
                    const auto live = world.colonies.find(colony_id);
                    if (live != world.colonies.end() && live->second.owner == defender && live->second.planet_id == planet_id) {
                        BOMB::Destroy_Colony(world, colony_id, 1);
                        --presence.players[defender.id].colony_count;
                    }
                }
                return true;
            case e_colony_choice::invasion: {
                if (!invasion::Invade(world, attacker, fleet, colony_id, results.info, tech_grant)) return false;
                if (effects.invasion) effects.invasion(colony_id, results.info);
                if (effects.captured_tech && results.info.captured_tech_id) effects.captured_tech(results.info.captured_tech_planet_id.get(), results.info);
                relation(0);
                const auto live = world.colonies.find(colony_id);
                if (live != world.colonies.end() && live->second.owner == attacker && live->second.planet_id == planet_id) capture();
                return true;
            }
            case e_colony_choice::mind_control: {
                if (!ERIC::Player_Can_Mind_Control_Colony(world, attacker, colony_id)) return false;
                invasion::Change_Colony_Ownership(world, colony_id, &colony->second, attacker, &results.info, tech_grant);
                results.info.is_mind_controlled = 1;
                const auto remaining_pop = world.colonies.at(colony_id).n_pops;
                if (effects.captured_tech && results.info.captured_tech_id) effects.captured_tech(planet_id, results.info);
                relation(remaining_pop);
                capture();
                return true;
            }
        }
        return false;
    }

    static void Do_Attacker_Beat_Colony_Stuff(std::span<const game::id_ship> keys, game::owner_slot attacking_owner, game::id_colony colony_idx, s_battle_results* results) {
        if (keys.empty()) return;
        auto& presence = *Selection().current_star;
        const auto attacker_id = attacking_owner.code;
        const auto attacker = factions::Player(attacking_owner);
        auto* colony = &current_state.colonies.at(colony_idx);
        const auto planet_idx = colony->planet_id;
        const auto star = current_state.planets.at(planet_idx).star_id;
        int16_t star_idx = game::Star_Row(current_state, star);
        const auto defender = colony->owner;
        const auto colony_owner = legacy_world::Encode_Player_Slot(defender);
        const auto colony_id = colony_idx;
        auto& world = current_state;
        const auto orbit = game::Destination_At_Row(current_state, star_idx);
        const auto find_attacker = [&](game::id_ship key) {
            return Find_Victorious_Ship(world, key, attacking_owner, orbit);
        };
        const auto active_keys = [&] {
            std::vector<game::id_ship> active;
            for (const auto key : keys) if (find_attacker(key)) active.push_back(key);
            return active;
        };
        const auto has_stellar_converter = [&](std::span<const game::id_ship> fleet) {
            return std::ranges::any_of(fleet, [&](auto key) {
                const auto* ship = find_attacker(key);
                return ship && INITSHIP::Ship_Has_Weapon(*ship, WEAPON_STELLAR_CONVERTER);
            });
        };
        const auto find_target = [&]() -> s_colony* {
            const auto it = current_state.colonies.find(colony_id);
            if (it == current_state.colonies.end() || it->second.planet_id != planet_idx) return nullptr;
            return &it->second;
        };

        if (colony->outpost_flag || attacker == game::NO_PLAYER || world.players[attacker.id].objectives != PLAYER_OBJECTIVE_HUMAN) {
            const s_colony_victory_effects live_effects{
                .bombard = [](game::s_game_state&, s_combat_bomb_result& bomb) { COMBAT::Bombardment(&bomb); },
                .show_damage = [](game::id_player defender, s_combat_bomb_result& bomb) {
                    const auto& victim = current_state.players[defender.id];
                    if (victim.objectives != PLAYER_OBJECTIVE_HUMAN ||
                        (current_state.rules.strategic_combat_flag != 0 && (MOX::game_type == 2 || MOX::game_type == 3) &&
                            victim.network_player_id != NETMOX::net.local_net_id)) return;
                    if (bomb.attacker.get().code == NONPLAYER_SHIP_TYPE_AMOEBA) {
                        ERIC::Play_Amoeba_Flic();
                        COMBFIND::messed_up_fleet_palette = 1;
                    }
                    COLBOMB::Colony_Bombing_Screen(&bomb);
                },
                .show_invasion = [](game::id_player defender, game::id_colony colony, s_battle_results_info& info) {
                    const auto& victim = current_state.players[defender.id];
                    if (victim.objectives != PLAYER_OBJECTIVE_HUMAN) return;
                    if (current_state.rules.strategic_combat_flag == 0 || (MOX::game_type != 2 && MOX::game_type != 3) ||
                        victim.network_player_id == NETMOX::net.local_net_id) {
                        const auto seed = game_random::Get_Random_Seed();
                        ERIC::Force_Fade_To_Colony_Palette(1);
                        COLGCBT::Colony_Combat_Screen(&info.attacker_invasion, &info.defender_invasion, info.ground_defense_strength, colony);
                        ERIC::Force_Fade_To_Colony_Palette(0);
                        game_random::Set_Random_Seed(seed);
                    }
                },
            };
            if (!Resolve_Automated_Colony_Victory(world, keys, attacking_owner, colony_id, presence,
                    *results, MOX::Tech_Grant_Context(), live_effects)) return;
            if (attacker_id == NONPLAYER_SHIP_TYPE_ANTARAN) {
                auto& nonplayer = active_search ? active_search->stars[star_idx].nonplayer : presence.nonplayer;
                nonplayer &= 0xFE;
            }
        } else {
                bool is_active_player = false;
                if ((MOX::game_type != 2 && MOX::game_type != 3) || (MOX::Legacy_Local_Player_Slot() == attacker_id)) {
                    is_active_player = true;
                }

                if (is_active_player) {
                    auto attackers = active_keys();
                    if (attackers.empty()) return;
                    int32_t bombardment_res = Do_Bombardment(attacking_owner, colony_idx);
                    bool has_stellar = has_stellar_converter(attackers);

                    invasion::Get_Invasion_Info(current_state, attacker, attackers, colony_id, &results->info.attacker_invasion, &results->info.defender_invasion);
                    int seed = game_random::Get_Random_Seed();
                    int16_t selection = MAINPUPS::Colony_Selection_Popup(&results->info.attacker_invasion, &results->info.defender_invasion, seed, colony_idx, bombardment_res, has_stellar);

                    const s_colony_target approved_target{colony_id, planet_idx, star, defender};
                    const s_chosen_colony_effects effects{
                        .destruction = [] { ERIC::Play_Planetary_Destruction_Flic(); },
                        .invasion = [](game::id_colony id, s_battle_results_info& info) {
                            const auto combat_seed = game_random::Get_Random_Seed();
                            ERIC::Force_Fade_To_Colony_Palette(1);
                            COLGCBT::Colony_Combat_Screen(&info.attacker_invasion, &info.defender_invasion, info.ground_defense_strength, id);
                            ERIC::Force_Fade_To_Colony_Palette(0);
                            game_random::Set_Random_Seed(combat_seed);
                        },
                        .captured_tech = [](game::id_planet site, s_battle_results_info& info) {
                            SCIENCE::Show_Off_Captured_Tech_At_Planet(info.captured_techs_data, info.captured_tech_id, site);
                        },
                    };
                    const auto apply = [&](e_colony_choice choice) {
                        return Apply_Chosen_Colony_Outcome(world, approved_target, attacker, attackers, choice,
                            presence, *results, MOX::Tech_Grant_Context(), effects);
                    };

                    bool loop_done = false;
                    do {
                        if (selection < 1 || selection > 4) break;
                        colony = find_target();
                        attackers = active_keys();
                        if (!colony || legacy_world::Encode_Player_Slot(colony->owner) != colony_owner || attackers.empty()) break;
                        has_stellar = has_stellar_converter(attackers);
                        switch (selection) {
                            case 1: { // Stellar Converter
                                apply(e_colony_choice::stellar);
                                loop_done = true;
                                break;
                            }
                            case 2: { // Bombing
                                int bomb_seed = game_random::Get_Random_Seed();
                                memset(&results->bomb, 0, sizeof(s_combat_bomb_result));
                                results->bomb.attacker = factions::From_Legacy(attacker_id);
                                results->bomb.colony_id = colony_id;
                                COMBAT::Bombardment(&results->bomb);

                                invasion::Get_Invasion_Info(current_state, attacker, attackers, colony_id, &results->info.attacker_invasion, &results->info.defender_invasion);
                                selection = MAINPUPS::Colony_Bombing_Popup(&results->bomb, &results->info.attacker_invasion, &results->info.defender_invasion, bomb_seed, colony_idx, bombardment_res, has_stellar);
                                if (!apply(e_colony_choice::bombing_result) || results->bomb.colony_wiped_out != 0) {
                                    loop_done = true;
                                } else {
                                    if (results->info.attacker_invasion.unit_counts[1] == 0 && !has_stellar && !ERIC::Player_Can_Mind_Control_Colony(attacker, colony_idx)) {
                                        loop_done = true;
                                    }
                                }
                                bombardment_res = -1;
                                break;
                            }
                            case 3: { // Invasion
                                if (apply(e_colony_choice::invasion)) COMBFIND::messed_up_fleet_palette = 1;
                                loop_done = true;
                                break;
                            }
                            case 4: { // Surrender/Mind Control
                                apply(e_colony_choice::mind_control);
                                loop_done = true;
                                break;
                            }
                            case -1:
                            default: {
                                loop_done = true;
                                break;
                            }
                        }
                    } while (!loop_done);

                    if (results->bomb.bio_pop_killed != 0) {
                        COMBINIT::Apply_Bio_Weapon_Penalty(attacker, star_idx, results->bomb.bio_pop_killed);
                    }

                    if ((MOX::game_type > 1 && MOX::game_type < 4) && (MOX::Legacy_Local_Player_Slot() == attacker_id || MOX::Legacy_Local_Player_Slot() == colony_owner)) {
                        MULTPLAY::Load_Net_Next_Turn_Screen(0);
                        MOX::FULL_DRAW_SCREEN_FLAG = 1;
                        MULTPLAY::Chat_Box_Input_Loop();
                    }
                }
        }

        MAINSCR::Update_Ship_Icons_In_Between_Turns();
    }

    void __cdecl Strategic_Results_Popup(s_battle_results* battle_results) {
        ERICNET::Mox_Play_Sound(0x33);
        MAINSCR::Update_Ship_Icons_In_Between_Turns();

        COMBAT::Message_Box_Titled(battle_results->info.summary, battle_results->info.details);

        if (battle_results->info.rescued_hero_id != 0) {
            ERIC::Play_Take_Orion_Flic();
            OFFICER::Rescued_Loknar_Popup(
                battle_results->info.orion_techs,
                battle_results->info.rescued_hero_id);
        }

        MULTPLAY::Load_Net_Next_Turn_Screen(0);
    }

    int32_t __cdecl Do_Bombardment(game::owner_slot attacker, game::id_colony colony_idx) {
        s_combat_bomb_result result;

        memset(&result, 0, sizeof(s_combat_bomb_result));

        result.attacker = attacker;
        result.colony_id = colony_idx;

        COMBAT::Bombardment(&result);

        return result.bomb_hits_remaining + result.bio_hits_remaining;
    }

    static bool Player_Owns_Transports(const game::s_game_state& world, game::id_player player, int16_t star_idx) {
        if (player.id >= MAX_PLAYERS) return false;
        const auto owner = factions::From_Player(player);
        const auto is_owned_transport = [&](const s_ship_data& ship) {
            return ship.owner == owner && ship.d.ship_type == SHIP_TYPE_TRANSPORT && ship.status < 5;
        };
        if (const auto* order = game::Received_Combat_Order(world, star_idx)) {
            return std::ranges::any_of(order->keys, [&](game::id_ship key) {
                const auto ship_entry = world.ships.find(key);
                const auto* ship = ship_entry == world.ships.end() ? nullptr : &ship_entry->second;
                return ship && is_owned_transport(*ship);
            });
        }
        return game::Any_Ship(world, is_owned_transport);
    }

    void __cdecl Do_Net_Combat_Update(bool unused) {
        if (combat_in_progress) {
            return;
        }

        if (!active_search) return;
        auto& search = *active_search;

        (void)unused;
        RUSS::Mox_Update();

        if (in_net_update != 0) {
            RUSS::Mox_Update();
            return;
        }

        in_net_update = 1;

        if (game::current_state.player_count > 0) {
            for (int16_t i = 0; i < game::current_state.player_count; ++i) {
                RUSS::Mox_Update();
                uint8_t state = NETMOX::net.player_net_info[i].player_state;

                switch (state) {
                    case NET_PLAYER_STATE_COMBAT_TARGET_CHOSEN: {
                        int16_t target_player_id = NETMOX::net.player_net_info[i].combat_target_player_id.get().code;
                        if (target_player_id == -1) {
                            NETMOX::net.player_net_info[i].player_state = NET_PLAYER_STATE_COMBAT_READY;
                            for (int16_t j = 0; j < game::current_state.player_count; ++j) {
                                if ((uint8_t)NETMOX::net.player_net_info[j].combat_attacker_id.get().code == i) {
                                    RUSS::Mox_Update();
                                    NETMOX::net.player_net_info[j].combat_attacker_id = game::NO_OWNER;
                                }
                            }
                            NETMOX::net.sync_phase_active_flag = 0;
                            if (auto star = current_state.stars.find(NETMOX::net.player_net_info[i].combat_destination.star_id.get()); star != current_state.stars.end())
                                star->second.ignore_combat_ships.set_slot(i);
                        } else {
                            if (auto star = current_state.stars.find(NETMOX::net.player_net_info[i].combat_destination.star_id.get()); star != current_state.stars.end())
                                star->second.ignore_combat_ships.reset();

                            NETMOX::net.player_net_info[target_player_id].combat_defender_id = NETMOX::net.player_net_info[i].combat_defender_id;
                            NETMOX::net.player_net_info[target_player_id].combat_planet_id = NETMOX::net.player_net_info[i].combat_planet_id;
                            NETMOX::net.player_net_info[target_player_id].combat_target_player_id = NETMOX::net.player_net_info[i].combat_target_player_id;

                            for (int16_t j = 0; j < game::current_state.player_count; ++j) {
                                if (j != i && j != target_player_id && (uint8_t)NETMOX::net.player_net_info[j].combat_attacker_id.get().code == i) {
                                    RUSS::Mox_Update();
                                    NETMOX::net.player_net_info[j].combat_attacker_id = game::NO_OWNER;
                                }
                            }

                            GNN_Reports_Combat(factions::From_Player(current_state.players[i].id), factions::From_Legacy(target_player_id));

                            uint8_t msg_type = 0;
                            if (current_state.rules.strategic_combat_flag == 0) {
                                if (target_player_id < MAX_PLAYERS && game::current_state.players[target_player_id].objectives == PLAYER_OBJECTIVE_HUMAN) {
                                    NETMOX::net.player_net_info[i].player_state = NET_PLAYER_STATE_COMBAT_TACTICAL_ATTACKER;
                                    NETMOX::net.player_net_info[target_player_id].player_state = NET_PLAYER_STATE_COMBAT_TACTICAL_DEFENDER;
                                    const auto colony_id = Target_Planet_To_Colony(NETMOX::net.player_net_info[i].combat_planet_id.get());
                                    NETMOX::Send_You_Are_Target_Info(
                                        current_state.players[target_player_id].id, factions::From_Player(current_state.players[i].id), NETMOX::net.player_net_info[i].combat_defender_id.get(), colony_id, NETMOX::net.player_net_info[i].combat_destination);
                                    msg_type = NET_PACKET_COMBAT_RESOLUTION_BEGIN;
                                } else {
                                    NETMOX::net.player_net_info[i].player_state = NET_PLAYER_STATE_COMBAT_STRATEGIC_DEFENDER;
                                    msg_type = NET_PACKET_COMBAT_RESOLUTION_BEGIN;
                                }
                            } else {
                                NETMOX::net.player_net_info[i].player_state = NET_PLAYER_STATE_COMBAT_STRATEGIC_ATTACKER;
                                NETMOX::net.player_net_info[target_player_id].player_state = NET_PLAYER_STATE_COMBAT_RESULTS_POPUP;
                                msg_type = NET_PACKET_COMBAT_RESOLUTION_BEGIN;
                            }
                            NETMOX::Mox_Send_Message((int16_t)game::current_state.players[i].network_player_id, msg_type, nullptr, 0);
                        }
                        break;
                    }
                    case NET_PLAYER_STATE_HUMAN_DIPLOMACY_ACTIVE: {
                        const auto attacker = NETMOX::net.player_net_info[i].combat_attacker_id.get();
                        const auto owner = factions::From_Player(current_state.players[i].id);
                        if (attacker == owner) {
                            Update_Player_Needs_To_Attack(
                                game::Destination_Row(current_state, NETMOX::net.player_net_info[i].combat_destination),
                                owner,
                                NETMOX::net.player_net_info[i].combat_target_player_id.get());
                        } else {
                            Update_Player_Needs_To_Attack(
                                game::Destination_Row(current_state, NETMOX::net.player_net_info[i].combat_destination),
                                attacker,
                                owner);
                        }
                        NETMOX::net.player_net_info[i].player_state = NET_PLAYER_STATE_COMBAT_READY;
                        NETMOX::net.player_net_info[i].combat_attacker_id = game::NO_OWNER;
                        NETMOX::net.sync_phase_active_flag = 0;
                        break;
                    }
                    case NET_PLAYER_STATE_HUMAN_DIPLOMACY_IGNORED: {
                        Do_Nonhuman_Attack_Against_Human(current_state.players[i].id);
                        if (const auto position = game::Destination_Row(current_state, NETMOX::net.player_net_info[i].combat_destination); position >= 0)
                            search.stars[position].nonplayer &= 0xef;
                        NETMOX::net.player_net_info[i].player_state = NET_PLAYER_STATE_COMBAT_RESULTS_POPUP;
                        NETMOX::net.sync_phase_active_flag = 0;
                        NETMOX::net.player_net_info[12].combat_attacker_id = game::NO_OWNER;
                        break;
                    }
                    case NET_PLAYER_STATE_DRAGON_BRIBE_DESTINATION: {
                        Do_Dragon_Bribe(
                            current_state.players[i].id,
                            NETMOX::net.player_net_info[i].combat_destination,
                            {game::e_star_destination::star, NETMOX::net.dragon_bribe_destination_star_id.get()});
                        NETMOX::net.player_net_info[i].combat_attacker_id = game::NO_OWNER;
                        NETMOX::net.player_net_info[i].player_state = NET_PLAYER_STATE_COMBAT_READY;
                        NETMOX::net.sync_phase_active_flag = 0;
                        NETMOX::net.player_net_info[12].combat_attacker_id = game::NO_OWNER;
                        break;
                    }
                }
            }
        }

        if (search.count == 0) {
            bool waiting_for_combat_ready_player = false;
            for (int16_t i = 0; i < game::current_state.player_count; ++i) {
                if (game::current_state.players[i].objectives == PLAYER_OBJECTIVE_HUMAN && NETMOX::net.player_net_info[i].player_state != NET_PLAYER_STATE_COMBAT_READY) {
                    RUSS::Mox_Update();
                    waiting_for_combat_ready_player = true;
                }
            }
            if (!waiting_for_combat_ready_player) {
                NETMOX::net.sync_state = NET_SYNC_STATE_COMBAT_COMPLETE;
            }
            in_net_update = 0;
            RUSS::Mox_Update();
            return;
        }

        uint8_t state = NETMOX::net.player_net_info[MOX::Legacy_Local_Player_Slot()].player_state;
        if (state == NET_PLAYER_STATE_PICK_TARGET_INFO || NETMOX::net.sync_phase_active_flag != 0) {
            in_net_update = 0;
            RUSS::Mox_Update();
            return;
        }

        int16_t star_id;
        auto attacker = game::NO_OWNER;
        Pick_Star_And_Attacker(&star_id, &attacker);
        const auto attacker_id = attacker.code;

        if (star_id == -1) {
            NETMOX::net.sync_phase_active_flag = 1;
            in_net_update = 0;
            RUSS::Mox_Update();
            return;
        }

        int8_t is_sneak_attack = 0;
        auto target_defender = game::NO_OWNER;
        game::id_colony target_colony_idx = game::NO_COLONY;

        auto& target = Selection().target;
        for (int16_t j = 0; j < target.num_player_targets; ++j) {
            const auto target_player = target.faction_targets[j].get().code;
            NETMOX::net.player_net_info[target_player].combat_destination = game::Destination_At_Row(current_state, star_id);
            NETMOX::net.player_net_info[target_player].combat_attacker_id = factions::From_Legacy(attacker_id);
        }

        for (int16_t j = 0; j < target.num_colony_targets; ++j) {
            game::id_colony target_colony = target.colony_targets[j].get();
            int8_t owner = legacy_world::Encode_Player_Slot(game::current_state.colonies.at(target_colony).owner);
            NETMOX::net.player_net_info[owner].combat_destination = game::Destination_At_Row(current_state, star_id);
            NETMOX::net.player_net_info[owner].combat_attacker_id = factions::From_Legacy(attacker_id);
        }

        NETMOX::net.player_net_info[attacker_id].combat_destination = game::Destination_At_Row(current_state, star_id);
        NETMOX::net.player_net_info[attacker_id].combat_attacker_id = factions::From_Legacy(attacker_id);

        if (attacker_id < MAX_PLAYERS) {
            if (game::current_state.players[attacker_id].objectives == PLAYER_OBJECTIVE_HUMAN) {
                if ((game::Destination_Record_At_Row(current_state, star_id).ignore_combat_ships.test_slot(attacker_id)) == 0) {
                    NETMOX::net.player_net_info[attacker_id].player_state = NET_PLAYER_STATE_PICK_TARGET_INFO;
                    NETMOX::Send_Pick_Target_Info(current_state.players[attacker_id].id, game::Destination_At_Row(current_state, star_id), &target);
                    in_net_update = 0;
                    RUSS::Mox_Update();
                    return;
                }
            }
        }

        int16_t target_sync_owner_id;
        if (attacker_id < MAX_PLAYERS && game::current_state.players[attacker_id].objectives == PLAYER_OBJECTIVE_HUMAN) {
            target_sync_owner_id = -1;
        } else {
            const auto choice = Choose_Automated_Target(current_state, AIDATA::state,
                game::Destination_At_Row(current_state, star_id), attacker, *active_search, target);
            target_defender = choice.defender;
            target_colony_idx = choice.colony;
            is_sneak_attack = choice.sneak_attack;
            if (target_colony_idx != game::NO_COLONY) {
                target_sync_owner_id = legacy_world::Encode_Player_Slot(game::current_state.colonies.at(target_colony_idx).owner);
                game::current_state.players.at(target_sync_owner_id).last_attacker = game::owner_slot{attacker_id};
            } else {
                target_sync_owner_id = target_defender.code;
            }
        }

        NETMOX::net.player_net_info[attacker_id].combat_defender_id = target_defender;
        const auto target_planet_id = Target_Colony_To_Planet(target_colony_idx);
        NETMOX::net.player_net_info[attacker_id].combat_planet_id = target_planet_id;
        NETMOX::net.player_net_info[attacker_id].combat_target_player_id = factions::From_Legacy(target_sync_owner_id);

        if (target_sync_owner_id == -1) {
            NETMOX::net.sync_phase_active_flag = 0;
            for (int16_t j = 0; j < game::current_state.player_count; ++j) {
                if ((uint8_t)NETMOX::net.player_net_info[j].combat_attacker_id.get().code == attacker_id &&
                    NETMOX::net.player_net_info[j].combat_destination == game::Destination_At_Row(current_state, star_id)) {
                    RUSS::Mox_Update();
                    NETMOX::net.player_net_info[j].combat_attacker_id = game::NO_OWNER;
                }
            }
        } else {
            game::Destination_Record_At_Row(current_state, star_id).ignore_combat_ships.reset();
            NETMOX::net.player_net_info[target_sync_owner_id].combat_defender_id = NETMOX::net.player_net_info[attacker_id].combat_defender_id;
            NETMOX::net.player_net_info[target_sync_owner_id].combat_planet_id = NETMOX::net.player_net_info[attacker_id].combat_planet_id;
            NETMOX::net.player_net_info[target_sync_owner_id].combat_target_player_id = NETMOX::net.player_net_info[attacker_id].combat_target_player_id;

            for (int16_t j = 0; j < game::current_state.player_count; ++j) {
                if (j != attacker_id &&
                    j != target_sync_owner_id &&
                    (uint8_t)NETMOX::net.player_net_info[j].combat_attacker_id.get().code == attacker_id &&
                    NETMOX::net.player_net_info[j].combat_destination == game::Destination_At_Row(current_state, star_id)) {
                    RUSS::Mox_Update();
                    NETMOX::net.player_net_info[j].combat_attacker_id = game::NO_OWNER;
                }
            }

            if (target_sync_owner_id < MAX_PLAYERS && game::current_state.players[target_sync_owner_id].objectives == PLAYER_OBJECTIVE_HUMAN) {
                if (attacker_id == 12 && target_colony_idx != game::NO_COLONY) {
                    NETMOX::net.player_net_info[target_sync_owner_id].player_state = NET_PLAYER_STATE_HUMAN_DIPLOMACY_READY_DATA;
                    NETMOX::Send_Dragon_Info(target_colony_idx);
                } else {
                    Do_Nonhuman_Attack_Against_Human(current_state.players[target_sync_owner_id].id);
                }
            } else {
                const auto target_planet_id = Target_Colony_To_Planet(target_colony_idx);
                Do_1_Combat(game::Destination_At_Row(current_state, star_id), attacker, target_defender, target_planet_id, nullptr, 0);
                Update_Player_Needs_To_Attack(star_id, attacker, factions::From_Legacy(target_sync_owner_id));
                NETMOX::net.sync_phase_active_flag = 0;
                NETMOX::net.player_net_info[attacker_id].combat_attacker_id = game::NO_OWNER;
                NETMOX::net.player_net_info[target_sync_owner_id].combat_attacker_id = game::NO_OWNER;
            }
        }

        in_net_update = 0;
        RUSS::Mox_Update();
    }

    void __cdecl Do_Nonhuman_Attack_Against_Human(game::id_player player) {
        const auto player_idx = player.id;
        s_battle_results battle_results;

        int8_t attacker_id = (int8_t)NETMOX::net.player_net_info[player_idx].combat_attacker_id.get().code;
        int16_t combat_star_id = game::Destination_Row(current_state, NETMOX::net.player_net_info[player_idx].combat_destination);

        const auto attacker = NETMOX::net.player_net_info[player_idx].combat_attacker_id.get();
        const auto defender = factions::From_Player(player);
        GNN_Reports_Combat(attacker, defender);

        if (current_state.rules.strategic_combat_flag == 0) {
            const auto colony_id = Target_Planet_To_Colony(NETMOX::net.player_net_info[player_idx].combat_planet_id.get());

            NETMOX::Send_You_Are_Target_Info(
                player,
                NETMOX::net.player_net_info[player_idx].combat_attacker_id.get(),
                NETMOX::net.player_net_info[player_idx].combat_defender_id.get(),
                colony_id,
                NETMOX::net.player_net_info[player_idx].combat_destination);

            NETMOX::net.player_net_info[player_idx].player_state = NET_PLAYER_STATE_BATTLE_RESULTS_ACK;
            return;
        }

        battle_results = {};
        battle_results.player_info = NETMOX::net.player_net_info[player_idx];

        battle_results.planet_id = battle_results.player_info.combat_planet_id;

        battle_results.player_info.combat_result = (int8_t)Do_1_Combat(
            battle_results.player_info.combat_destination,
            factions::From_Legacy(attacker_id),
            NETMOX::net.player_net_info[player_idx].combat_defender_id.get(),
            NETMOX::net.player_net_info[player_idx].combat_planet_id.get(),
            &battle_results,
            0);

        Update_Player_Needs_To_Attack(combat_star_id, attacker, defender);

        NETMOX::net.sync_phase_active_flag = 0;
        NETMOX::net.player_net_info[attacker_id].combat_attacker_id = game::NO_OWNER;
        NETMOX::net.player_net_info[player_idx].player_state = NET_PLAYER_STATE_COMBAT_RESULTS_POPUP;

        Send_Strategic_Results(
            game::current_state.players[player_idx].network_player_id,
            NET_PACKET_STRATEGIC_BATTLE_RESULTS,
            battle_results);
    }

    void __cdecl Send_Star_Player_Presence(NETPROTO::Packet_Writer_* writer, int16_t star_idx) {
        const auto& presence = star_idx == -1 ? *Selection().current_star : active_search->stars[star_idx];
        writer->Write_Bytes(presence.players, sizeof(presence.players));
        writer->Write_Uint8(presence.nonplayer);
    }

    void __cdecl GNN_Reports_Combat(game::owner_slot first, game::owner_slot second) {
        char buf[200];
        if (game_random::Random(2) != 1) std::swap(first, second);

        const char* name2 = COLCALC::Combatant_Name(second);
        const char* name1 = COLCALC::Combatant_Name(first);

        snprintf(buf, sizeof(buf), combat_is_reported_between_s_and_s_msg, name1, name2);

        CHAT::Send_GNN_Chat_Msg(buf);
    }

} // namespace COMBFIND
