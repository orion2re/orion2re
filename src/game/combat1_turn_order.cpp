#include "pch.h"
#include "combat_fleets.h"

#include "combat1_turn_order.h"
#include "player_roster.h"

namespace COMBAT1 {
    int16_t side_wait_button;
    static auto& strict_ship_waited = game::current_combat.strict_ship_waited;
    static auto& strict_initial_order = game::current_combat.strict_initial_order;
    static auto& side_waiting = game::current_combat.side_waiting;

    static bool Is_Human_Combat_Owner(const game::s_game_state& world, game::owner_slot owner) {
        const auto* player = player_roster::Find(world, factions::Player(owner));
        return player && player->objectives == PLAYER_OBJECTIVE_HUMAN;
    }

    int Compare_Combat_Ships(const game::s_game_state& state, const game::s_combat_context& combat,
        int16_t ship1_idx, int16_t ship2_idx, const game::s_combat_ship_order* order) {
        if (ship1_idx < 0 || ship2_idx < 0) {
            return ship1_idx - ship2_idx;
        }

        const s_combat_data* ship1 = &combat.combat_data[ship1_idx];
        const s_combat_data* ship2 = &combat.combat_data[ship2_idx];
        const int initiative1 = ship1->tac_val_attack + ship1->current_speed * 10;
        const int initiative2 = ship2->tac_val_attack + ship2->current_speed * 10;
        if (initiative1 != initiative2) {
            return initiative2 - initiative1;
        }

        const bool monster1 = factions::Legacy_Code(ship1->owner) > MAX_PLAYERS;
        const bool monster2 = factions::Legacy_Code(ship2->owner) > MAX_PLAYERS;
        if (monster1 != monster2) {
            return monster1 ? -1 : 1;
        }
        if (ship1->crew_quality != ship2->crew_quality) {
            return ship2->crew_quality - ship1->crew_quality;
        }

        const auto key1 = ship1->ship_id;
        const auto key2 = ship2->ship_id;
        const auto backing1_entry = state.ships.find(key1);
        const auto* backing1 = backing1_entry == state.ships.end() ? nullptr : &backing1_entry->second;
        const auto backing2_entry = state.ships.find(key2);
        const auto* backing2 = backing2_entry == state.ships.end() ? nullptr : &backing2_entry->second;
        const bool combat_only1 = !backing1;
        const bool combat_only2 = !backing2;
        if (combat_only1 && combat_only2) {
            return ship2_idx - ship1_idx;
        }
        if (combat_only1 != combat_only2) {
            return combat_only1 ? -1 : 1;
        }

        const int experience1 = backing1->crew_experience;
        const int experience2 = backing2->crew_experience;
        if (experience1 != experience2) {
            return experience2 - experience1;
        }
        return game::Initiative_Roster_Rank(state, key1, order) - game::Initiative_Roster_Rank(state, key2, order);
    }

    int16_t Ship_Controlled_By_Computer(const game::s_game_state& world, int16_t ship_idx) {
        int16_t is_computer = 0;
        int8_t owner = factions::Legacy_Code(MOX::combat_data[ship_idx].owner);

        if (((owner >= MAX_PLAYERS) || (world.players[owner].objectives != PLAYER_OBJECTIVE_HUMAN) || (MOX::auto_combat == 1)) &&
            (MOX::take_control_flag == 0)) {
            is_computer = 1;
        }

        return is_computer;
    }

    static int Compare_Live_Initiative(const game::s_game_state& world, int16_t first, int16_t second) {
        const auto* order = game::received_combat_order ? &*game::received_combat_order : nullptr;
        return Compare_Combat_Ships(world, game::current_combat, first, second, order);
    }

#if defined(__APPLE__) || defined(_WIN32)
    static int __cdecl qsort_ship_initiative(void* context, const void* first, const void* second) {
#else
    static int qsort_ship_initiative(const void* first, const void* second, void* context) {
#endif
        const auto& world = **static_cast<const game::s_game_state**>(context);
        return Compare_Live_Initiative(world, *static_cast<const int16_t*>(first), *static_cast<const int16_t*>(second));
    }

    void Sort_Combat_Initiative(const game::s_game_state& world, int16_t count) {
        const auto* context = &world;
        constexpr auto width = sizeof(MOX::ship_turn_order[0]);
#if defined(__APPLE__)
        qsort_r(MOX::ship_turn_order, count, width, &context, qsort_ship_initiative);
#elif defined(_WIN32)
        qsort_s(MOX::ship_turn_order, count, width, qsort_ship_initiative, &context);
#else
        qsort_r(MOX::ship_turn_order, count, width, qsort_ship_initiative, &context);
#endif
    }

    int16_t Collect_Combat_Turn_Order(game::s_combat_context& combat, game::owner_slot active_owner,
        bool initiative, bool time_warp_only) {
        int16_t count = 0;
        for (int16_t i = 0; i < combat.combat_total_ship_count; ++i) {
            const auto& ship = combat.combat_data[i];
            if ((!initiative && ship.owner != active_owner) ||
                !Combat_Ship_Participates_In_Turn_Order(ship, initiative, time_warp_only)) continue;
            combat.ship_turn_order[count++] = i;
        }
        return count;
    }

    static bool Should_End_Combat(const game::s_game_state& world) {
        int16_t side_counts[2] = {};

        for (int16_t i = 0; i < MOX::combat_total_ship_count; ++i) {
            const s_combat_data* unit = &MOX::combat_data[i];
            if (unit->unit_status != 5 && unit->is_captured == 0) {
                side_counts[factions::Legacy_Code(unit->owner) == MOX::attacking_faction.code]++;
            }
        }

        const bool attacker_is_human =
            MOX::attacking_faction.code >= 0 &&
            MOX::attacking_faction.code < MAX_PLAYERS &&
            MOX::attacking_faction.code < world.player_count &&
            world.players[MOX::attacking_faction.code].objectives == PLAYER_OBJECTIVE_HUMAN;

        if (MOX::cmbt_colony_id != game::NO_COLONY &&
            CMBTFIRE::Combat_Planet_Defenses(world, game::current_combat) == 0 &&
            (!attacker_is_human || MOX::auto_combat_flag[0] == 1) &&
            side_counts[0] > 0) {
            side_counts[0]--;
        }

        if (side_counts[0] > 0 && side_counts[1] > 0) {
            return false;
        }

        const int16_t surviving_player =
            side_counts[0] == 0
            ? MOX::attacking_faction.code
            : MOX::defending_faction.code;

        if (surviving_player < 0 ||
            surviving_player >= MAX_PLAYERS ||
            surviving_player >= world.player_count ||
            world.players[surviving_player].objectives != PLAYER_OBJECTIVE_HUMAN) {
            return true;
        }

        for (int16_t i = 0; i < MAX_COMBAT_FLYERS; ++i) {
            const s_missile* missile = &MOX::missile[i];
            if (missile->type > 0 &&
                missile->quantity != 0 &&
                missile->owner.get().code != surviving_player) {
                return false;
            }
        }

        return true;
    }

    s_combat_outcome Evaluate_Combat_Outcome(const game::s_combat_context& combat,
        bool planet_has_defenses, int16_t round_limit) {
        s_combat_outcome result{};
        if (combat.combat_data[0].unit_status != 5 && planet_has_defenses) ++result.defenders;
        for (int16_t i = 1; i < combat.combat_total_ship_count; ++i) {
            const auto& unit = combat.combat_data[i];
            if (unit.unit_status == 5 || unit.is_captured != 0) continue;
            if (unit.owner == combat.attacking_faction) ++result.attackers;
            else ++result.defenders;
        }
        if (result.defenders == 0) result.winner = result.attackers == 0 ? 666 : 1;
        else if (result.attackers == 0 || combat.combat_turn > round_limit) result.winner = -1;
        return result;
    }

    int16_t Check_For_Winner(const game::s_game_state& world) {
        const auto& combat = game::current_combat;
        const bool defended = combat.combat_data[0].unit_status != 5 && CMBTFIRE::Combat_Planet_Defenses(world, combat) != 0;
        const auto [attacker_count, defender_count, winner] = Evaluate_Combat_Outcome(combat, defended, max_combat_turns);

        if (winner != 0 && MOX::net_flag != 0) {
            NETMOX::Net_Debug_Log(
                "tactical winner local_player=%d winner=%d attackers=%d defenders=%d turn=%d cur_ship=%d cur_ptr=%d choice=%d barrier_counter=%u",
                (int)MOX::Legacy_Local_Player_Slot(),
                (int)winner,
                (int)attacker_count,
                (int)defender_count,
                (int)MOX::combat_turn,
                MOX::cur_ship,
                (int)MOX::cur_ptr,
                (int)MOX::tactical_net_choice,
                (unsigned int)MOX::combat_done_waiting);
        }

        return winner;
    }

    void Reset_Strict_Combat_Sequence(game::s_combat_context& combat) {
        combat.strict_wait_stage = false;
        std::ranges::fill(combat.strict_ship_waited, false);
        std::ranges::copy(combat.ship_turn_order, combat.strict_initial_order);
    }

    void Reset_Combat_Side_Waits() {
        memset(side_waiting, 0, sizeof(side_waiting));
    }

    bool Combat_Side_Wait_Is_Available() {
        if (MOX::combat_init == 0 || MOX::cur_ship < 0 ||
            MOX::cur_ship >= MOX::combat_total_ship_count ||
            (ship_initiative == 2 && strict_wait_stage)) {
            return false;
        }
        const int8_t owner = factions::Legacy_Code(MOX::combat_data[MOX::cur_ship].owner);
        return owner == MOX::Legacy_Local_Player_Slot() || MOX::game_type == 1 ||
            MOX::take_control_flag != 0;
    }

    int16_t Add_Combat_Side_Wait_Field() {
        side_wait_button = Combat_Side_Wait_Is_Available()
            ? fields::Add_Hot_Key("h")
            : -100;
        return side_wait_button;
    }

    bool Consume_Combat_Side_Wait_Input(int16_t* input_value) {
        if (input_value == nullptr || side_wait_button == -100 ||
            *input_value != side_wait_button) {
            return false;
        }
        *input_value = 0;
        return true;
    }

    int16_t Select_After_Combat_Side_Wait(const game::s_game_state& world) {
        if (MOX::combat_init == 0) {
            return 0;
        }
        if (ship_initiative == 2) {
            return Select_Next_Strict_Ship(world, COMBAT_SHIP_ACTION_SIDE_WAIT);
        }
        return Select_Next_Classic_Ship(world, COMBAT_SHIP_ACTION_SIDE_WAIT);
    }
    static bool Record_Strict_Wait(int16_t ship_idx) {
        if (ship_idx < 0 || ship_idx >= MOX::combat_total_ship_count) {
            return false;
        }

        s_combat_data* ship = &MOX::combat_data[ship_idx];
        int32_t cost = wait_movement_cost;
        if (cost > ship->movement_left) {
            cost = ship->movement_left;
        }
        if (cost > 0) {
            ship->movement_left -= (int16_t)cost;
        }
        strict_ship_waited[ship_idx] = true;
        return true;
    }

    static void Apply_Strict_Wait(int16_t ship_idx) {
        if (!Record_Strict_Wait(ship_idx)) {
            return;
        }
        s_combat_data* ship = &MOX::combat_data[ship_idx];
        struct_::Clear_Bit_Field(&ship->combat_status_flags, 2);
    }

    static void Apply_Strict_Side_Wait(game::owner_slot owner) {
        if (strict_wait_stage || owner.code < 0 || owner.code >= std::ssize(side_waiting)) {
            return;
        }
        side_waiting[owner.code] = true;
        for (int16_t i = 0; i < MAX_COMBAT_SHIPS; ++i) {
            const int16_t ship_idx = MOX::ship_turn_order[i];
            if (ship_idx == -10) {
                break;
            }
            if (ship_idx < 0 || ship_idx >= MOX::combat_total_ship_count ||
                MOX::combat_data[ship_idx].owner != owner) {
                continue;
            }
            if (!strict_ship_waited[ship_idx]) {
                Record_Strict_Wait(ship_idx);
            }
            MOX::ship_turn_order[i] = -1;
        }
    }

    static void Add_Strict_Initial_Ship(int16_t ship_idx) {
        int16_t empty_idx = -1;
        for (int16_t i = 0; i < MAX_COMBAT_SHIPS; ++i) {
            if (strict_initial_order[i] == ship_idx) {
                return;
            }
            if (strict_initial_order[i] == -1) {
                empty_idx = i;
            } else if (strict_initial_order[i] == -10) {
                if (empty_idx >= 0) {
                    strict_initial_order[empty_idx] = ship_idx;
                } else if (i + 1 < MAX_COMBAT_SHIPS) {
                    strict_initial_order[i] = ship_idx;
                    strict_initial_order[i + 1] = -10;
                }
                return;
            }
        }
    }

    static void Synchronize_Strict_Captured_Ships() {
        for (int16_t i = 0; i < MAX_COMBAT_SHIPS; ++i) {
            const int16_t ship_idx = MOX::ship_turn_order[i];
            if (ship_idx == -10) {
                return;
            }
            if (ship_idx >= 0) {
                Add_Strict_Initial_Ship(ship_idx);
            }
        }
    }

    static int16_t Select_Strict_Stage_Ship(const game::s_game_state& world) {
        int16_t best_idx = -1;
        for (int16_t i = 0; i < MAX_COMBAT_SHIPS; ++i) {
            const int16_t ship_idx = MOX::ship_turn_order[i];
            if (ship_idx == -10) {
                break;
            }
            if (ship_idx < 0 || ship_idx >= MOX::combat_total_ship_count) {
                continue;
            }
            if (ship_idx == 0 &&
                CMBTFIRE::Combat_Planet_Defenses(world, game::current_combat) == 0) {
                continue;
            }

            const int8_t owner = factions::Legacy_Code(MOX::combat_data[ship_idx].owner);
            if (owner < 0 || owner >= 15) {
                continue;
            }
            if (MOX::side_end_of_turn[owner] != 0) {
                MOX::ship_turn_order[i] = -1;
                CMBTFIR2::Set_Combat_Ship_Done(ship_idx);
                continue;
            }
            if (Combat_Ship_Is_Functional(ship_idx) == 0) {
                continue;
            }

            if (best_idx < 0) {
                best_idx = i;
                continue;
            }

            const int comparison = Compare_Live_Initiative(world, ship_idx, MOX::ship_turn_order[best_idx]);
            if ((!strict_wait_stage && comparison < 0) ||
                (strict_wait_stage && comparison >= 0)) {
                best_idx = i;
            }
        }

        if (best_idx < 0) {
            return 1;
        }
        MOX::cur_ptr = best_idx;
        MOX::cur_ship = MOX::ship_turn_order[best_idx];
        return 0;
    }

    static void Begin_Strict_Wait_Stage(const game::s_game_state& world) {
        Synchronize_Strict_Captured_Ships();
        strict_wait_stage = true;
        memcpy(MOX::ship_turn_order, strict_initial_order, sizeof(strict_initial_order));

        for (int16_t i = 0; i < MAX_COMBAT_SHIPS; ++i) {
            const int16_t ship_idx = MOX::ship_turn_order[i];
            if (ship_idx == -10) {
                break;
            }
            if (ship_idx < 0 || ship_idx >= MOX::combat_total_ship_count) {
                continue;
            }
            if (ship_idx == 0 &&
                CMBTFIRE::Combat_Planet_Defenses(world, game::current_combat) == 0) {
                MOX::ship_turn_order[i] = -1;
                continue;
            }

            s_combat_data* ship = &MOX::combat_data[ship_idx];
            if (!Is_Human_Combat_Owner(world, ship->owner) &&
                ship->unit_status != 5 &&
                !strict_ship_waited[ship_idx]) {
                Apply_Strict_Wait(ship_idx);
            }

            if ((!strict_ship_waited[ship_idx] &&
                    CMBTMOV1::Ship_Is_In_Stasis(ship_idx) == 0) ||
                ship->unit_status != 0 ||
                ship->is_retreating != 0 ||
                CMBTFIR2::Combat_Ship_Done(ship_idx) != 0) {
                MOX::ship_turn_order[i] = -1;
            }
        }
    }

    int16_t Select_Next_Strict_Ship(const game::s_game_state& world, COMBAT_SHIP_ACTION action) {
        MOX::missile_warning = 0;

        if (Should_End_Combat(world)) {
            MOX::cur_ship = -1;
            MOX::cur_ptr = -1;
            return 1;
        }

        if (action == COMBAT_SHIP_ACTION_SIDE_WAIT && MOX::cur_ship >= 0) {
            Apply_Strict_Side_Wait(MOX::combat_data[MOX::cur_ship].owner);
        }

        const bool should_wait =
            !strict_wait_stage &&
            action == COMBAT_SHIP_ACTION_WAIT;
        if (MOX::cur_ptr >= 0 && MOX::cur_ptr < MAX_COMBAT_SHIPS) {
            if (should_wait) {
                Apply_Strict_Wait(MOX::cur_ship);
            }
            if (action != COMBAT_SHIP_ACTION_NONE &&
                action != COMBAT_SHIP_ACTION_SIDE_WAIT) {
                MOX::ship_turn_order[MOX::cur_ptr] = -1;
            }
        }

        if (Select_Strict_Stage_Ship(world) == 0) {
            return 0;
        }
        if (strict_wait_stage) {
            MOX::ship_turn_order[0] = -10;
            MOX::cur_ship = -1;
            MOX::cur_ptr = -1;
            return 1;
        }

        Begin_Strict_Wait_Stage(world);
        if (Select_Strict_Stage_Ship(world) == 0) {
            return 0;
        }

        MOX::ship_turn_order[0] = -10;
        MOX::cur_ship = -1;
        MOX::cur_ptr = -1;
        return 1;
    }

    static bool Classic_Ship_Is_Selectable(const game::s_game_state& world, int16_t ship_idx) {
        if (ship_idx < 0 || ship_idx >= MOX::combat_total_ship_count) {
            return false;
        }
        if (ship_idx == 0 && CMBTFIRE::Combat_Planet_Defenses(world, game::current_combat) == 0) {
            return false;
        }
        const int8_t owner = factions::Legacy_Code(MOX::combat_data[ship_idx].owner);
        return owner >= 0 && owner < 15 && MOX::side_end_of_turn[owner] == 0 &&
            Combat_Ship_Is_Functional(ship_idx) != 0 &&
            MOX::combat_data[ship_idx].is_retreating == 0 &&
            CMBTFIR2::Combat_Ship_Done(ship_idx) == 0;
    }

    static bool Side_Has_Selectable_Classic_Ship(const game::s_game_state& world, game::owner_slot owner) {
        for (int16_t i = 0; i < MAX_COMBAT_SHIPS; ++i) {
            const int16_t ship_idx = MOX::ship_turn_order[i];
            if (ship_idx == -10) {
                break;
            }
            if (Classic_Ship_Is_Selectable(world, ship_idx) &&
                MOX::combat_data[ship_idx].owner == owner) {
                return true;
            }
        }
        return false;
    }

    int16_t Select_Next_Classic_Ship(const game::s_game_state& world, COMBAT_SHIP_ACTION action) {
        MOX::missile_warning = 0;

        int16_t saved_cur_ship = MOX::cur_ship;
        int16_t saved_cur_ptr = MOX::cur_ptr;

        if (Should_End_Combat(world)) {
            return 1;
        }

        if (action == COMBAT_SHIP_ACTION_SIDE_WAIT) {
            if (MOX::combat_init == 0 || MOX::cur_ship < 0) {
                return 0;
            }
            const int8_t owner = factions::Legacy_Code(MOX::combat_data[MOX::cur_ship].owner);
            if (owner >= 0 && owner < 15) {
                side_waiting[owner] = true;
            }
        }

        if (action == COMBAT_SHIP_ACTION_DONE && saved_cur_ptr >= 0 &&
            saved_cur_ptr < MAX_COMBAT_SHIPS &&
            MOX::ship_turn_order[saved_cur_ptr] >= 0) {
            MOX::ship_turn_order[saved_cur_ptr] = -1;
        }

        int16_t order_count = 0;
        while (order_count < MAX_COMBAT_SHIPS &&
            MOX::ship_turn_order[order_count] != -10) {
            order_count++;
        }
        if (order_count == 0) {
            return 1;
        }

        const bool attacker_present =
            Side_Has_Selectable_Classic_Ship(world, MOX::attacking_faction);
        const bool defender_present =
            Side_Has_Selectable_Classic_Ship(world, MOX::defending_faction);
        bool attacker_waiting = MOX::attacking_faction.code >= 0 &&
            MOX::attacking_faction.code < 15 &&
            side_waiting[MOX::attacking_faction.code];
        bool defender_waiting = MOX::defending_faction.code >= 0 &&
            MOX::defending_faction.code < 15 &&
            side_waiting[MOX::defending_faction.code];
        if (attacker_waiting && defender_waiting && attacker_present &&
            defender_present) {
            attacker_waiting = false;
        } else {
            if (!attacker_present) {
                defender_waiting = false;
            }
            if (!defender_present) {
                attacker_waiting = false;
            }
        }

        int16_t start_ptr = saved_cur_ptr;
        if (action != COMBAT_SHIP_ACTION_SIDE_WAIT) {
            start_ptr++;
        }
        if (start_ptr < 0 || start_ptr >= order_count) {
            start_ptr = 0;
        }

        for (int16_t step = 0; step < order_count; ++step) {
            const int16_t current_ptr =
                (int16_t)((start_ptr + step) % order_count);
            const int16_t ship_idx = MOX::ship_turn_order[current_ptr];
            if (!Classic_Ship_Is_Selectable(world, ship_idx)) {
                continue;
            }

            const int8_t owner = factions::Legacy_Code(MOX::combat_data[ship_idx].owner);
            const bool owner_waiting = owner == MOX::attacking_faction.code
                ? attacker_waiting
                : defender_waiting;
            if (owner_waiting) {
                continue;
            }
            MOX::cur_ptr = current_ptr;
            MOX::cur_ship = ship_idx;
            return 0;
        }

        MOX::cur_ship = -1;
        MOX::cur_ptr = -1;
        return 1;
    }

    bool Validate_Retreating_Ship(const game::s_game_state& world, int16_t ship_idx) {
        s_combat_data* ship = &MOX::combat_data[ship_idx];
        int16_t is_dead = CMBTFIRE::Is_Combat_Ship_Dead(ship_idx);
        int16_t speed = 0;
        if (is_dead == 0) {
            speed = Calc_Current_Speed(world, game::current_combat, ship_idx);
        }

        if (is_dead != 0 || speed <= 0 || ship->is_retreating != 1) {
            if (is_dead != 0 || speed <= 0) {
                ship->movement_left = 0;
            }
            ship->is_retreating = 0;
            return false;
        }
        return true;
    }
} // namespace COMBAT1
