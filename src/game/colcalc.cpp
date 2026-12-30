#include "pch.h"
#include "ship_slots.h"
#include "player_roster.h"

using game::current_state;
#include "legacy_ids.h"
#include "ship_ids.h"

#include "build_queue.h"
#include "msg_queue.h"
#include "lua/lua_game.h"

namespace COLCALC {
    static void Ghost_Colony_Stuff(game::s_game_state& state, game::id_colony colony_id);
    static void Do_Surrender_Colony(game::s_game_state& state, game::id_colony colony_id, s_colony& colony,
        game::id_player new_owner, game::id_player queued_owner);
    static void Do_Surrender_Star(game::s_game_state& state, game::id_star star, game::id_player old_owner, game::id_player new_owner);
    static void Do_Surrender_Empire(game::s_game_state& state, game::id_player surrendering, game::id_player recipient,
        const game::s_tech_grant_context& tech_grant);
    static void Eliminate_Player(game::s_game_state& state, s_player* player);

    static uint64_t Integer_Square_Root(uint64_t value) {
        if (value <= UINT32_MAX) {
            return special::isqrt(static_cast<uint32_t>(value));
        }
        uint64_t result = 0;
        uint64_t bit = UINT64_C(1) << 62;
        while (bit > value) {
            bit >>= 2;
        }
        while (bit != 0) {
            if (value >= result + bit) {
                value -= result + bit;
                result = (result >> 1) + bit;
            } else {
                result >>= 1;
            }
            bit >>= 2;
        }
        return result;
    }

    static bool Government_Ignores_Mixed_Race_Penalty(const game::s_game_state& world, const s_colony* colony) {
        uint8_t owner = (uint8_t)legacy_world::Encode_Player_Slot(colony->owner);
        if (owner >= MAX_PLAYERS) {
            return false;
        }

        uint8_t government = world.players[owner].traits[TRAIT_CURRENT_GOVERNMENT];
        return government < GOVERNMENT_COUNT &&
            ignore_mixed_race_penalty[government] != 0;
    }

    static game::colony_product Prepare_Production_Item(game::s_game_state& state, AIDATA::s_state& ai,
        game::id_colony colony_id, s_colony* colony) {
        game::colony_product current_product = colony->producing[0];
        if (BUILD_QUEUE::Is_Legacy_Autobuild(colony->auto_building) &&
            (current_product == COLONY_PRODUCTION_HOUSING ||
                current_product == COLONY_PRODUCTION_TRADE_GOODS ||
                current_product == COLONY_PRODUCTION_NONE)) {
            AIBUILD::Player_Colony_Autobuild(&ai, &state, state.rules.game_difficulty, colony_id, colony);
        }

        colony->just_produced = COLONY_PRODUCTION_NONE;
        return colony->producing[0];
    }

    static bool Is_Multibuild_Nonbuilding_Product(game::colony_product product) {
        return COLBLDG::Colony_Production_Is_Ship(product) ||
            product == COLONY_PRODUCTION_FREIGHTERS ||
            product == COLONY_PRODUCTION_SPY ||
            product == COLONY_PRODUCTION_FARMER ||
            product == COLONY_PRODUCTION_WORKER ||
            product == COLONY_PRODUCTION_SCIENTIST;
    }

    char* government_morale_msg;
    char* mixed_races_msg;
    char* unification_has_no_morale_msg;
    char* research_summary_msg;
    char* no_capital_msg;
    char* no_barracks_msg;
    char* morale_summary_msg;
    char* total_morale_msg;
    char* command_summary_msg;
    char* ship_maintenance_costs_msg;
    char* d_from_1_s_ship_msg;
    char* d_from_d_battlestations_msg;
    char* from_warlord_msg;
    char* d_from_1_star_base_msg;
    char* d_from_1_noncombat_ship_msg;
    char* d_from_d_fortresses_msg;
    char* starting_command_points_msg;
    char* d_from_d_star_bases_msg;
    char* total_command_point_used_msg;
    char* d_from_d_s_ships_msg;
    char* d_from_d_noncombat_ships_msg;
    char* total_command_points_msg;
    char* bc_summary_msg;
    char* total_command_points_used_msg;
    char* from_imperium_msg;
    char* d_from_1_battlestation_msg;
    char* d_from_1_fortress_msg;

    int8_t size_climate_max_pop_lookup[PLANET_CLIMATE_COUNT] = {25, 25, 25, 25, 25, 25, 40, 60, 80, 100};
    char* government_bonus_msg;
    char* produced_by_farmers_msg;
    char* produced_by_workers_msg;
    char* government_penalty_msg;
    char* native_bonus_msg;
    char* conquered_penalty_msg;
    char* produced_by_scientists_msg;
    char* anomaly_msg;
    char* bonus_msg;
    char* food_summary_msg;
    char* blockaded_penalty_msg;
    char* morale_penalty_msg;
    char* total_research_produced_msg;
    char* artifacts_bonus_msg;
    char* total_food_produced_msg;
    char* gravity_penalty_msg;
    char* aquatic_bonus_msg;
    char* leader_bonus_msg;
    char* android_bonus_msg;
    char* intelligence_bonus_msg;
    char* morale_bonus_msg;
    char* special_income_msg;
    char* taxed_from_industry_msg;
    char* used_msg;
    char* pollution_penalty_msg;
    char* replicated_to_d_food_msg;
    char* taxes_collected_msg;
    char* trade_goods_msg;
    char* total_industry_produced_msg;
    char* total_income_msg;
    char* industry_summary_msg;

    char* taxed_msg;
    char* base_msg;

    char tmp_quotient[20];

    int16_t Get_System_Population(const game::s_game_state& world, game::id_player player_key, int16_t star_idx) {
        int player_idx = legacy_world::Encode_Player_Slot(player_key);
        int16_t total_pop = 0;

        for (int i = 0; i < 5; ++i) {
            const auto planet_idx = world.stars.at(game::Star_Key_At_Row(world, star_idx)).orbit_planet_ids[i];

            if (planet_idx != game::NO_PLANET) {
                game::id_colony colony_idx = world.planets.at(planet_idx).colony_id;

                if (colony_idx != game::NO_COLONY) {
                    // Check if colony belongs to the specified player
                    if (legacy_world::Encode_Player_Slot(world.colonies.at(colony_idx).owner) == player_idx) {
                        // n_pops is accumulated as an unsigned byte value
                        total_pop += (uint8_t)world.colonies.at(colony_idx).n_pops;
                    }
                }
            }
        }

        return total_pop;
    }

    void Show_Command_Points(game::s_game& owner, game::id_player player_key) {
        int player_idx = legacy_world::Encode_Player_Slot(player_key);
        char msg_buffer[3000];
        STRBUILD::s_builder builder = STRBUILD::Init(msg_buffer, sizeof(msg_buffer));

        // Assembly calculates offset: player_idx * 3753 (0xEA9)
        Compute_Player_Maintenance(owner.world, &owner.world.players[player_idx], &builder);

        TEXTBOX::Text_Box(owner, command_summary_msg, msg_buffer);
    }

    game::id_leader __cdecl Colony_Officer(const s_colony* colony) {
        return Colony_Officer(current_state, colony);
    }

    game::id_leader Colony_Officer(const game::s_game_state& world, const s_colony* colony) {
        if (colony->owner.id >= MAX_PLAYERS) return game::NO_LEADER;
        const auto officer = world.stars.at(world.planets.at(colony->planet_id).star_id).officer_id[colony->owner.id];
        return officer.id < world.leaders.size() && world.leaders.at(officer.id).eta == 0
            ? officer : game::NO_LEADER;
    }

    static game::id_colony First_Player_Colony(const game::s_game_state& state, game::id_player player);
    static bool Monster_At_Star(const game::s_game_state& state, int16_t star_idx);

    void Twiddle_Initial_Homeworlds(game::s_game& owner) {
        auto& state = owner.world;
        int min_command_points = 30000;

        CONTACT::Compute_Contacts(state);
        RUSS::Mox_Update(owner);

        for (auto& [roster_id, roster_colony] : game::Colonies_In_Slot_Order(state)) {
            Twiddle_Initial_Homeworld(state, roster_id, roster_colony);
        }

        SHIPMOVE::Update_All_Ship_Ranges(state);
        RUSS::Assert_Settings();
        Refresh_Colony_Economy(owner);

        for (int i = 0; i < state.player_count; ++i) {
            const auto& player = state.players[i];
            state.stars.at(state.planets.at(player.home_planet_id).star_id).colonize_player = factions::From_Player(player.id);

            if (player.command_points < (int16_t)min_command_points) {
                min_command_points = player.command_points;
            }
        }

        if (state.rules.starting_civilization_level ==
            STARTING_CIVILIZATION_LEVEL_ADVANCED) {
            int starting_ship_points = (min_command_points - 2) / 2;

            for (int i = 0; i < state.player_count; ++i) {
                auto* player = &state.players[i];
                RUSS::Mox_Update(owner);

                state.stars.at(state.planets.at(player->home_planet_id).star_id).colonize_player = factions::From_Player(player->id);

                player->bc = (player->traits[TRAIT_TAX_BONUS] * 100 + 200);

                for (int16_t s = 0; s < std::ssize(state.star_order); ++s) {
                    const auto star_id = state.star_order[s];
                    auto* star = &state.stars.at(star_id);
                    if (star->system_special < SYSTEM_SPECIAL_SPLINTER_COLONY ||
                        star->system_special > SYSTEM_SPECIAL_MAROONED_HERO) {
                        if (SHIPMOVE::Star_In_Normal_Range_Of_Player(state, *star, player->id)) {
                            star->visited.set_slot(i);

                            if (star->system_special > SYSTEM_SPECIAL_STABLE_WORMHOLE &&
                                star->system_special < SYSTEM_SPECIAL_GOLD_DEPOSITS) {
                                if (!Monster_At_Star(state, s)) {
                                    star->system_special = SYSTEM_SPECIAL_NO_SPECIAL;
                                }
                            }
                        }
                    }
                }

                int freighter_pool = 10;
                if (player->surplus_freighters < 0) freighter_pool -= player->surplus_freighters;
                if (player->surplus_food < 0) freighter_pool -= player->surplus_food;
                player->n_freighters = (int16_t)((freighter_pool + 4) / 5) * 5;

                const auto first_colony = First_Player_Colony(state, player->id);
                int pool_remaining = min_command_points;
                if (pool_remaining < 0) {
                    pool_remaining = 0;
                }

                int max_design_idx;
                if (starting_ship_points < 0) {
                    max_design_idx = 0;
                } else {
                    max_design_idx = starting_ship_points;
                    if (max_design_idx >= 4) {
                        max_design_idx = 4;
                        if (player->tech_applications[TECH_APP_TITAN_CONSTRUCTION] != TECH_RESEARCH_STATUS_RESEARCHED) {
                            max_design_idx = 3;
                        }
                    }
                }

                for (;;) {
                    RUSS::Mox_Update(owner);
                    if (pool_remaining == 0 || first_colony == game::NO_COLONY) {
                        break;
                    }

                    if (pool_remaining - 1 < max_design_idx) {
                        max_design_idx = pool_remaining - 1;
                    }

                    if (state.ship_slots.size() < MAX_SHIPS) {
                        ship_slots::Reserve(state, state.ship_slots.size(), factions::From_Player(player->id));
                    }
                    INITSHIP::Update_Player_Ship_Designs(state, player->id, MOX::Tech_Grant_Context());
                    COLBLDG::Create_Ship(state, player->id, (int16_t)max_design_idx, first_colony,
                        ship_slots::Peer_For_Game_Type(MOX::game_type, MOX::local_player));

                    pool_remaining -= (max_design_idx + 1);
                }
            }
            RUSS::Assert_Settings();
            Refresh_Colony_Economy(owner);
        }
    }

    void __cdecl Compute_All_Star_Colony_Stuff() {
        Compute_All_Star_Colony_Stuff(current_state);
    }

    void Compute_All_Star_Colony_Stuff(game::s_game_state& state) {
        for (auto& [id, star] : state.stars) {
            Compute_Star_Colony_Stuff(state, star);
        }
    }

    void __cdecl Star_Colony_Calculation(int16_t star_idx, game::id_player player_key) {
        Star_Colony_Calculation(current_state, game::Star_Key_At_Row(current_state, star_idx), player_key);
    }

    void Star_Colony_Calculation(game::s_game_state& state, game::id_star star_id, game::id_player player) {
        const auto& star = state.stars.at(star_id);
        for (const auto id : star.orbit_planet_ids) {
            if (id == game::NO_PLANET) continue;
            const auto colony_idx = state.planets.at(id).colony_id;
            if (colony_idx == game::NO_COLONY) continue;
            auto& colony = state.colonies.at(colony_idx);
            if (colony.owner == player && !colony.outpost_flag) {
                Pre_Import_Computing(state, colony_idx, &colony);
                Pass_Out_Imports(state, colony.owner, colony_idx);
            }
        }

        Update_Player_Stats(state, &state.players.at(player.id));
    }

    void __cdecl Compute_Star_Colony_Stuff(s_star_data* star) {
        Compute_Star_Colony_Stuff(current_state, *star);
    }

    void Compute_Star_Colony_Stuff(const game::s_game_state& state, s_star_data& record) {
        auto* star = &record;
        const auto old_interdictor_state = star->has_warp_field_interdictor;

        star->has_colony.reset();
        star->has_warp_field_interdictor.reset();
        star->has_tachyon.reset();
        star->has_subspace.reset();
        star->has_stargate.reset();
        star->has_jumpgate.reset();
        star->has_artemis_net.reset();
        star->has_dimensional_portal.reset();

        for (const auto& link : star->orbit_planet_ids) {
            const auto id = link;
            if (id == game::NO_PLANET) continue;

            const auto colony_id = state.planets.at(id).colony_id;
            if (colony_id == game::NO_COLONY) continue;

            const auto* colony = &state.colonies.at(colony_id);
            const auto owner = colony->owner.id;
            if (owner >= MAX_PLAYERS) continue;
            const auto owner_bit = game::player_bitmap::Only(colony->owner);

            star->has_colony |= owner_bit;

            if (colony->buildings[BUILDING_WARP_INTERDICTOR] != 0) {
                star->has_warp_field_interdictor |= owner_bit;
            }

            if (colony->buildings[BUILDING_STAR_BASE] != 0 ||
                colony->buildings[BUILDING_BATTLESTATION] != 0 ||
                colony->buildings[BUILDING_STAR_FORTRESS] != 0) {
                if (state.players[owner].tech_applications[TECH_APP_TACHYON_COMMUNICATIONS] == TECH_RESEARCH_STATUS_RESEARCHED) {
                    star->has_tachyon |= owner_bit;
                }
                if (state.players[owner].tech_applications[TECH_APP_SUB_SPACE_COMMUNICATIONS] == TECH_RESEARCH_STATUS_RESEARCHED) {
                    star->has_subspace |= owner_bit;
                }
            }

            if (colony->buildings[BUILDING_ARTEMIS_SYSTEM_NET] != 0) {
                star->has_artemis_net |= owner_bit;
            }

            if (colony->buildings[BUILDING_DIMENSIONAL_PORTAL] != 0) {
                star->has_dimensional_portal |= owner_bit;
            }

            if (state.players[owner].tech_applications[TECH_APP_JUMP_GATE] == TECH_RESEARCH_STATUS_RESEARCHED) {
                star->has_jumpgate |= owner_bit;
            }

            if (state.players[owner].tech_applications[TECH_APP_STAR_GATE] == TECH_RESEARCH_STATUS_RESEARCHED) {
                star->has_stargate |= owner_bit;
            }
        }

        if ((star->has_warp_field_interdictor.any()) != old_interdictor_state.any()) {
            No_Op1();
        }
    }

    void Do_Colony_Owner_Change_Star_Colony_Stuff(game::s_game_state& state, const s_colony& colony) {
        const auto& planet = state.planets.at(colony.planet_id);
        auto& star = state.stars.at(planet.star_id);

        COLCALC::Compute_Star_Colony_Stuff(state, star);

        if (colony.buildings[BUILDING_WARP_INTERDICTOR] != 0) {
            SHIPMOVE::Update_Ship_ETAs(state, game::NO_PLAYER);
        }
    }

    void __cdecl Do_Colony_Owner_Change_Star_Colony_Stuff(s_colony* colony) {
        Do_Colony_Owner_Change_Star_Colony_Stuff(current_state, *colony);
    }

    void Surrender_Star(game::s_game_state& state, game::id_star key, game::id_player player, game::id_player recipient) {
        const auto star = state.stars.find(key);
        if (star == state.stars.end() || !player_roster::Contains(state, player) ||
            !player_roster::Contains(state, recipient)) return;

        auto& orders = star->second.surrender_to;
        const auto from = game::star_surrender_order::To(player);
        const auto to = game::star_surrender_order::To(recipient);
        orders[player.id] = to;
        for (int slot = 0; slot < state.player_count; ++slot) {
            if (orders[slot] == from) orders[slot] = to;
        }
        const auto indirect = orders[recipient.id];
        if (!indirect.Is_None()) {
            for (int slot = 0; slot < state.player_count; ++slot) {
                if (orders[slot] == to) orders[slot] = indirect;
            }
        }
    }

    void Surrender_Empire(game::s_game_state& state, game::id_player player, game::id_player target) {
        auto* surrendering = player_roster::Find(state, player);
        const auto* recipient = player_roster::Find(state, target);
        if (!surrendering || !recipient) return;

        surrendering->surrender_to = target;
        for (int slot = 0; slot < state.player_count; ++slot) {
            auto& order = state.players[slot].surrender_to;
            if (order == player) order = target;
        }
        const auto indirect = recipient->surrender_to;
        if (indirect != game::NO_PLAYER) {
            for (int slot = 0; slot < state.player_count; ++slot) {
                auto& order = state.players[slot].surrender_to;
                if (order == target) order = indirect;
            }
        }
    }

    void __cdecl Init_Surrenders() {
        Init_Surrenders(current_state);
    }

    void Init_Surrenders(game::s_game_state& state) {
        for (auto& [star_id, star] : state.stars) {
            for (int j = 0; j < state.player_count; ++j) {
                star.surrender_to[j] = game::star_surrender_order::None();
            }
        }

        for (int i = 0; i < state.player_count; ++i) {
            state.players[i].surrender_to = game::NO_PLAYER;
        }
    }

    bool __cdecl May_Surrender_Empire(game::id_player player_key, game::id_player target_key) {
        return May_Surrender_Empire(current_state, player_key, target_key);
    }

    bool May_Surrender_Empire(const game::s_game_state& state, game::id_player player_key, game::id_player target_key) {
        int player_idx = legacy_world::Encode_Player_Slot(player_key);
        int target_idx = legacy_world::Encode_Player_Slot(target_key);
        if (legacy_world::Encode_Player_Slot(state.players[player_idx].surrender_to) != (int8_t)target_idx && legacy_world::Encode_Player_Slot(state.players[target_idx].surrender_to) == -1) {
            return true;
        }
        return false;
    }

    void __cdecl No_Op1() {
        return;
    }

    int16_t __cdecl Player_N_Turns_Until_Research_Complete(const s_player* plr) {
        uint8_t field_idx = (uint8_t)plr->current_research_field;

        if (plr->tech_fields[field_idx] == 3) {
            return 0;
        }

        int64_t produced = plr->research_produced;
        int64_t cost = Player_Research_Cost(plr, field_idx);
        int64_t accumulated = plr->research_accumulated;

        if (produced == 0 && accumulated <= cost) {
            return -1;
        }

        int16_t turns = 0;

        int32_t total_chance = 0;
        do {
            turns++;
            accumulated += produced;
            int32_t current_turn_chance = Chance_For_Research_Breakthrough_Aux(accumulated, produced, cost);
            total_chance += current_turn_chance;
        } while (total_chance < 100);

        return turns;
    }

    int32_t __cdecl Chance_For_Research_Breakthrough(const s_player* plr) {
        int64_t cost = Player_Research_Cost(plr, (uint16_t)(uint8_t)plr->current_research_field);

        int64_t produced = plr->research_produced;
        int64_t accumulated_total =
            (int64_t)plr->research_accumulated + produced;

        return Chance_For_Research_Breakthrough_Aux(accumulated_total, produced, cost);
    }

    int32_t __cdecl Chance_For_Research_Breakthrough_Aux(int64_t accumulated_total, int64_t produced, int64_t cost) {
        int64_t chance = 0;

        if (cost > 0 && cost < accumulated_total) {
            chance = ((accumulated_total - cost) * 100) / cost;

            if (chance > 100) {
                return 100;
            }

            if (chance == 0) {
                chance = 1;
            }
        }

        return (int32_t)chance;
    }

    static void Environment(const game::s_game_state& world, s_colony* colony);
    static void Industry_Maintenance(const game::s_game_state& world, game::id_colony colony_id, s_colony* colony);
    static void Food_Maintenance(const game::s_game_state& world, game::id_colony colony_id, s_colony* colony);
    static void BC_Maintenance(const game::s_game_state& world, game::id_colony colony_id, s_colony* colony);
    static void Industry_To_Tax(const game::s_game_state& world, s_colony* colony);

    void __cdecl Pre_Import_Computing(game::id_colony colony_id, s_colony* colony) {
        Pre_Import_Computing(current_state, colony_id, colony);
    }

    void Pre_Import_Computing(game::s_game_state& world, game::id_colony colony_id, s_colony* colony) {
        Pre_Import_Computing(world, colony_id, colony, world.rules.game_difficulty);
    }

    void Pre_Import_Computing(game::s_game_state& world, game::id_colony colony_id, s_colony* colony, int16_t difficulty) {
        // Reset maintenance accumulators
        colony->maintenance[ECON_FOOD] = 0;
        colony->maintenance[ECON_INDUSTRY] = 0;
        colony->maintenance[ECON_RESEARCH] = 0;
        colony->maintenance[ECON_BC] = 0;

        colony->food2_per_farmer = (uint8_t)Colony_Food2_Per_Farmer(world, colony, colony->owner, nullptr);
        Environment(world, colony);
        colony->industry_per_worker = (uint8_t)Colony_Industry_Per_Worker(world, colony, colony->owner, nullptr);
        colony->research_per_scientist = (int8_t)Colony_Research_Per_Scientist(world, colony, nullptr);

        Colony_Morale(world, colony, nullptr);
        Industry_Maintenance(world, colony_id, colony);
        Colony_Industry_Production(world, colony_id, colony, nullptr, difficulty);
        Colony_Food_Production(world, colony_id, colony, nullptr, difficulty);
        Food_Maintenance(world, colony_id, colony);
        Colony_Replicators(colony);

        // Calculate industry imports needed to cover maintenance, capped by production capacity
        int16_t maintenance_val = (int16_t)(uint8_t)colony->maintenance[ECON_INDUSTRY];
        colony->imports[ECON_INDUSTRY] = maintenance_val;
        if (colony->production[ECON_INDUSTRY] <= maintenance_val) {
            colony->imports[ECON_INDUSTRY] = colony->production[ECON_INDUSTRY];
        }

        Colony_Research_Production(world, colony_id, colony, nullptr, difficulty);
        Industry_To_Tax(world, colony);
        Colony_BC_Production(world, colony_id, colony, nullptr, difficulty);
        BC_Maintenance(world, colony_id, colony);
    }

    void __cdecl Recalculate_Colony(game::id_colony colony_id, s_colony* colony) {
        Recalculate_Colony(current_state, colony_id, *colony);
    }

    void Recalculate_Colony(game::s_game_state& state, game::id_colony colony_id, s_colony& colony) {
        Pre_Import_Computing(state, colony_id, &colony);
        Pass_Out_Imports(state, colony.owner, colony_id);
    }

    int __cdecl Player_Research_Cost(const s_player* plr, int16_t tech_field) {
        uint32_t total_cost = 0;

        if (tech_field > 0) {
            total_cost = TECHDATA::technology_fields[tech_field].cost;

            if (tech_field >= 75) {
                uint32_t modifier = static_cast<uint32_t>(plr->hyper_advanced_tech[tech_field - 75]);

                total_cost += modifier * hyper_advanced_cost_increment;
            }
        }

        return static_cast<int>(total_cost);
    }

    int16_t __cdecl Colony_Food2_Per_Farmer(const s_colony* colony, game::id_player player, s_colony_job_production* out) {
        return Colony_Food2_Per_Farmer(current_state, colony, player, out);
    }

    int16_t Colony_Food2_Per_Farmer(const game::s_game_state& world, const s_colony* colony, game::id_player player, s_colony_job_production* out) {
        int16_t food_total = (int16_t)world.planets.at(colony->planet_id).food_per_farmer;

        if (out != nullptr) {
            out->base_prod = food_total;
        }

        if (player.id < MAX_PLAYERS && world.players[player.id].tech_applications[TECH_APP_BIOMORPHIC_FUNGI] == TECH_RESEARCH_STATUS_RESEARCHED &&
            Biomorphic_Fungi_Applies(food_total)) {
            food_total += food_farmer_bonus.biomorphic_fungi;
            if (out != nullptr) {
                out->tech_apps[TECH_APP_BIOMORPHIC_FUNGI] = food_farmer_bonus.biomorphic_fungi;
            }
        }

        // Apply building bonuses if current base production is above zero
        if (food_total > 0) {
            if (colony->buildings[BUILDING_WEATHER_CONTROLLER] != 0) {
                food_total += food_farmer_bonus.weather_controller;
                if (out != nullptr) {
                    out->buildings_prod[BUILDING_WEATHER_CONTROLLER] = food_farmer_bonus.weather_controller;
                }
            }
            if (colony->buildings[BUILDING_ASTRO_UNIVERSITY] != 0) {
                food_total += food_farmer_bonus.astro_university;
                if (out != nullptr) {
                    out->buildings_prod[BUILDING_ASTRO_UNIVERSITY] = food_farmer_bonus.astro_university;
                }
            }
        }

        return food_total;
    }

    int16_t __cdecl Colony_Industry_Per_Worker(const s_colony* colony, game::id_player player, s_colony_job_production* out) {
        return Colony_Industry_Per_Worker(current_state, colony, player, out);
    }

    int16_t Colony_Industry_Per_Worker(const game::s_game_state& world, const s_colony* colony, game::id_player player, s_colony_job_production* out) {
        int16_t industry;

        int8_t mineral_class = world.planets.at(colony->planet_id).mineral_class;
        industry = minerals_per_mine[mineral_class];

        if (out != nullptr) {
            out->base_prod = industry;
        }

        if (colony->buildings[BUILDING_ASTRO_UNIVERSITY]) {
            industry += production_worker_bonus.astro_university;
            if (out != nullptr) {
                out->buildings_prod[BUILDING_ASTRO_UNIVERSITY] =
                    production_worker_bonus.astro_university;
            }
        }

        if (colony->buildings[BUILDING_AUTOMATED_FACTORY]) {
            industry += production_worker_bonus.automated_factory;
            if (out != nullptr) {
                out->buildings_prod[BUILDING_AUTOMATED_FACTORY] =
                    production_worker_bonus.automated_factory;
            }
        }

        if (colony->buildings[BUILDING_ROBO_MINER_PLANT]) {
            industry += production_worker_bonus.robo_miner_plant;
            if (out != nullptr) {
                out->buildings_prod[BUILDING_ROBO_MINER_PLANT] =
                    production_worker_bonus.robo_miner_plant;
            }
        }

        if (colony->buildings[BUILDING_DEEP_CORE_MINE]) {
            industry += production_worker_bonus.deep_core_mine;
            if (out != nullptr) {
                out->buildings_prod[BUILDING_DEEP_CORE_MINE] =
                    production_worker_bonus.deep_core_mine;
            }
        }

        if (player.id < MAX_PLAYERS && world.players[player.id].tech_applications[TECH_APP_MICROLITE_CONSTRUCTION] == TECH_RESEARCH_STATUS_RESEARCHED) {
            industry += production_worker_bonus.microlite_construction;
            if (out != nullptr) {
                out->tech_apps[TECH_APP_MICROLITE_CONSTRUCTION] =
                    production_worker_bonus.microlite_construction;
            }
        }

        return (int16_t)industry;
    }

    int16_t __cdecl Colony_Research_Per_Scientist(const s_colony* colony, s_colony_job_production* out) {
        return Colony_Research_Per_Scientist(current_state, colony, out);
    }

    int16_t Colony_Research_Per_Scientist(const game::s_game_state& world, const s_colony* colony, s_colony_job_production* out) {
        int16_t research_per_scientist = research_scientist_bonus.base_scientist;

        if (out != nullptr) {
            out->base_prod = research_scientist_bonus.base_scientist;
        }

        if (colony->buildings[BUILDING_ASTRO_UNIVERSITY] != 0) {
            research_per_scientist += research_scientist_bonus.astro_university;
            if (out != nullptr) {
                out->buildings_prod[BUILDING_ASTRO_UNIVERSITY] =
                    research_scientist_bonus.astro_university;
            }
        }

        if (colony->buildings[BUILDING_SUPERCOMPUTER] != 0) {
            research_per_scientist += research_scientist_bonus.supercomputer;
            if (out != nullptr) {
                out->buildings_prod[BUILDING_SUPERCOMPUTER] =
                    research_scientist_bonus.supercomputer;
            }
        }

        if (colony->buildings[BUILDING_GALACTIC_CYBERNET] != 0) {
            research_per_scientist += research_scientist_bonus.galactic_cybernet;
            if (out != nullptr) {
                out->buildings_prod[BUILDING_GALACTIC_CYBERNET] =
                    research_scientist_bonus.galactic_cybernet;
            }
        }

        if (colony->buildings[BUILDING_RESEARCH_LAB] != 0) {
            research_per_scientist += research_scientist_bonus.research_lab;
            if (out != nullptr) {
                out->buildings_prod[BUILDING_RESEARCH_LAB] =
                    research_scientist_bonus.research_lab;
            }
        }

        int8_t special = world.planets.at(colony->planet_id).planet_special;

        if (special == SYSTEM_SPECIAL_ANCIENT_ARTIFACTS) {
            research_per_scientist += research_scientist_bonus.artifacts_planet;
            if (out != nullptr) {
                out->artifacts_bonus += research_scientist_bonus.artifacts_planet;
            }
        } else if (special == SYSTEM_SPECIAL_ORION_STAR) {
            research_per_scientist += research_scientist_bonus.orion_planet;
            if (out != nullptr) {
                out->artifacts_bonus += research_scientist_bonus.orion_planet;
            }
        }

        return research_per_scientist;
    }

    static void Environment(const game::s_game_state& world, s_colony* colony) {
        int8_t climate = world.planets.at(colony->planet_id).climate;
        colony->climate = climate;

        if (climate == PLANET_CLIMATE_RADIATED) {
            if (colony->buildings[BUILDING_BARRIER_SHIELD] != 0 ||
                colony->buildings[BUILDING_FLUX_SHIELD] != 0 ||
                colony->buildings[BUILDING_RADIATION_SHIELD] != 0) {
                colony->climate = PLANET_CLIMATE_BARREN;
            }
        } else if (climate == PLANET_CLIMATE_TOXIC &&
            terraform_toxic_building != BUILDING_NO_BUILDING &&
            colony->buildings[terraform_toxic_building] != 0) {
            colony->climate = PLANET_CLIMATE_BARREN;
        }

        int16_t food_per_farmer = Colony_Food2_Per_Farmer(world, colony, colony->owner, nullptr);
        if (food_per_farmer != 0) {
            colony->max_farms = -1;
        } else {
            colony->max_farms = 0;
        }
    }

    void __cdecl Colony_Environmental_Stuff(s_colony* colony) {
        Environment(current_state, colony);
    }

    void Colony_Environmental_Stuff(const game::s_game_state& world, s_colony& colony) {
        Environment(world, &colony);
    }

    int32_t __cdecl Mixed_Race_Morale_Penalty(s_colony* colony) {
        return Mixed_Race_Morale_Penalty(current_state, colony);
    }

    int32_t Mixed_Race_Morale_Penalty(const game::s_game_state& world, s_colony* colony) {
        if (Government_Ignores_Mixed_Race_Penalty(world, colony)) {
            return 0;
        }

        uint8_t n_pops = static_cast<uint8_t>(colony->n_pops);

        if (n_pops > 1 && colony->buildings[BUILDING_ALIEN_CONTROL_CENTER] == 0) {
            auto first_player = game::NO_PLAYER;

            for (uint32_t i = 0; i < static_cast<uint32_t>(n_pops); ++i) {
                const auto player = POP::Group_Player(colony->pop[i]);

                if (player != game::NO_PLAYER) {
                    if (first_player == game::NO_PLAYER) {
                        first_player = player;
                    } else if (player != first_player) {
                        return -4;
                    }
                }
            }
        }

        return 0;
    }

    bool __cdecl Colony_Is_Blockaded(s_colony* colony) {
        return Colony_Is_Blockaded(current_state, colony);
    }

    bool Colony_Is_Blockaded(const game::s_game_state& world, const s_colony* colony) {
        const auto planet_idx = colony->planet_id;


        const auto blockaded_mask = world.stars.at(world.planets.at(planet_idx).star_id).blockaded;

        return blockaded_mask.test(colony->owner);
    }

    void __cdecl Colony_Specialty(s_colony* colony) {
        int16_t total_production = 0;
        int16_t max_production = 0;
        int16_t best_index = 0;

        for (int16_t i = 0; i < ECON_BC; ++i) {
            int16_t current_val = colony->production[i];
            total_production += current_val;

            if (current_val > max_production) {
                max_production = current_val;
                best_index = i;
            }
        }

        // Logic equivalent to: max_production > floor(total_production / 2)
        if ((total_production / 2) < max_production) {
            colony->specialty = static_cast<int8_t>(best_index);
        } else {
            colony->specialty = -1;
        }
    }


    static void Pop_Grows(game::s_game& owner, const game::s_game_state& world, game::id_colony colony_id, s_colony* colony, int16_t difficulty) {
        int total_pops = static_cast<uint8_t>(colony->n_pops);
        if (total_pops == 0) {
            for (int i = 0; i < COLONY_POP_RACE_COUNT; ++i) {
                colony->pop_growth[i] = 0;
                colony->pop_roundoff[i] = 0;
            }
            return;
        }

        if (EVENTS::Event_Check_Space_Anomaly(world, colony_id)) {
            for (int i = 0; i < COLONY_POP_RACE_COUNT; ++i) {
                colony->pop_growth[i] = 0;
            }
            return;
        }

        bool pop_boom = EVENTS::Event_Check_Population_Boom(world, colony_id);
        bool plague = EVENTS::Event_Check_Plague(world, colony_id);

        int food_pool = (colony->imports[ECON_FOOD] + colony->production[ECON_FOOD]) * 2;
        int industry_pool = colony->production[ECON_INDUSTRY] * 2;

        int food_needs_empire = (uint8_t)colony->food2_needed_for_our_empire;
        int food_needs_assimilated = (uint8_t)colony->food2_needed_for_assimilated;
        int food_needs_conquered = (uint8_t)colony->food2_needed_for_conquered;
        int food_needs_natives = (uint8_t)colony->food2_needed_for_natives;
        int ind_needs_empire = (uint8_t)colony->industry2_needed_for_our_empire;
        int ind_needs_androids = (uint8_t)colony->industry2_needed_for_androids;
        int ind_needs_assimilated = (uint8_t)colony->industry2_needed_for_assimilated;
        int ind_needs_conquered = (uint8_t)colony->industry2_needed_for_conquered;

        // Prioritize food needs
        while (food_pool > 0 && food_needs_empire > 0) {
            food_pool--;
            food_needs_empire--;
        }
        while (food_pool > 0 && food_needs_assimilated > 0) {
            food_pool--;
            food_needs_assimilated--;
        }
        while (food_pool > 0 && food_needs_conquered > 0) {
            food_pool--;
            food_needs_conquered--;
        }
        while (food_pool > 0 && food_needs_natives > 0) {
            food_pool--;
            food_needs_natives--;
        }

        // Prioritize industry needs
        while (industry_pool > 0 && ind_needs_empire > 0) {
            industry_pool--;
            ind_needs_empire--;
        }
        while (industry_pool > 1 && ind_needs_androids > 1) {
            industry_pool -= 2;
            ind_needs_androids -= 2;
        }
        while (industry_pool > 0 && ind_needs_assimilated > 0) {
            industry_pool--;
            ind_needs_assimilated--;
        }
        while (industry_pool > 0 && ind_needs_conquered > 0) {
            industry_pool--;
            ind_needs_conquered--;
        }

        for (int i = 0; i < COLONY_POP_RACE_COUNT; ++i) colony->pop_growth[i] = 0;

        int owner_penalty_sum = ind_needs_empire + food_needs_empire;
        colony->pop_growth[static_cast<uint8_t>(legacy_world::Encode_Player_Slot(colony->owner))] = (owner_penalty_sum < 1) ? 0 : static_cast<int16_t>(owner_penalty_sum * -25);
        colony->pop_growth[8] = (ind_needs_androids < 1) ? 0 : static_cast<int16_t>(ind_needs_androids * -500);
        colony->pop_growth[9] = (food_needs_natives < 1) ? 0 : static_cast<int16_t>(food_needs_natives * -25);

        int conquered_penalty_sum = food_needs_assimilated + ind_needs_conquered + ind_needs_assimilated + food_needs_conquered;
        int total_lack_denom = static_cast<uint8_t>(colony->industry2_needed_for_conquered) + static_cast<uint8_t>(colony->food2_needed_for_assimilated) + static_cast<uint8_t>(colony->food2_needed_for_conquered) + static_cast<uint8_t>(colony->industry2_needed_for_assimilated);

        if (conquered_penalty_sum > 0 && total_lack_denom > 0) {
            for (int i = 0; i < static_cast<int>(world.player_count); ++i) {
                if (i != static_cast<uint8_t>(legacy_world::Encode_Player_Slot(colony->owner))) {
                    int race_needs = static_cast<uint8_t>(colony->food2_needed_for_empire[i]) + static_cast<uint8_t>(colony->industry2_needed_for_empire[i]);
                    colony->pop_growth[i] += static_cast<int16_t>((race_needs * conquered_penalty_sum * -25) / total_lack_denom);
                }
            }
        }

        uint8_t race_pop_count[COLONY_POP_RACE_COUNT] = {0};
        uint8_t race_conquered_count[COLONY_POP_RACE_COUNT] = {0};
        for (int i = 0; i < total_pops; ++i) {
            const auto r = colony->pop[i].group;
            if (r < COLONY_POP_RACE_COUNT) {
                race_pop_count[r]++;
                if (colony->pop[i].conquered) {
                    race_conquered_count[r]++;
                }
            }
        }

        for (int16_t i = 0; i < static_cast<int>(world.player_count); ++i) {
            if (race_pop_count[i] == 0) continue;

            int limit = static_cast<int>(Colony_Race_Pop_Limit(world, colony, i));
            int64_t native_growth = 0;
            if (total_pops < limit) {
                const auto leader_idx = Colony_Officer(world, colony);
                int growth_modifier = world.players[i].traits[TRAIT_POP_GROWTH_BONUS] +
                    100 + growth_rate_bonus.general_modifier;
                const auto* owner_ptr = &world.players.at(colony->owner.id);

                if (owner_ptr->tech_applications[TECH_APP_UNIVERSAL_ANTIDOTE] == TECH_RESEARCH_STATUS_RESEARCHED) {
                    growth_modifier += growth_rate_bonus.antidote_tech;
                } else if (owner_ptr->tech_applications[TECH_APP_MICROBIOTICS] == TECH_RESEARCH_STATUS_RESEARCHED) {
                    growth_modifier += growth_rate_bonus.microbiotics_tech;
                }
                if (cumulative_growth_tech_bonuses != 0 &&
                    owner_ptr->tech_applications[TECH_APP_UNIVERSAL_ANTIDOTE] == TECH_RESEARCH_STATUS_RESEARCHED &&
                    owner_ptr->tech_applications[TECH_APP_MICROBIOTICS] == TECH_RESEARCH_STATUS_RESEARCHED) {
                    growth_modifier += growth_rate_bonus.microbiotics_tech;
                }

                if (leader_idx != game::NO_LEADER) {
                    uint32_t skills = world.leaders.at(leader_idx.id).special_skills;
                    if (skills & LEADER_COLONY_SKILL_MEDICINE2) {
                        int level = OFFICER::Owned_Officer_Level(world, leader_idx);
                        growth_modifier += (level * 3 + 3) * 5;
                    } else if (skills & LEADER_COLONY_SKILL_MEDICINE) {
                        int level = OFFICER::Owned_Officer_Level(world, leader_idx);
                        growth_modifier += (level * 5 + 5) * 2;
                    }
                }

                int extra_growth = 0;
                if (colony->buildings[BUILDING_CLONING_CENTER] != 0) {
                    extra_growth =
                        (race_pop_count[i] * cloning_center_growth_bonus) /
                        total_pops;
                }
                if (pop_boom) growth_modifier += growth_rate_bonus.boom_event;
                if (plague) growth_modifier += growth_rate_bonus.plague_event;

                if (colony->producing[0] == COLONY_PRODUCTION_HOUSING) {
                    const int housing_population_divisor =
                        housing_no_popagg != 0 ? 1 : total_pops;
                    growth_modifier +=
                        ((colony->production[ECON_INDUSTRY] - colony->maintenance[ECON_INDUSTRY]) *
                            housing_formula_factor) /
                        housing_population_divisor;
                }

                if (i == static_cast<uint8_t>(legacy_world::Encode_Player_Slot(colony->owner)) || race_conquered_count[i] == 0) {
                    if (owner_ptr->objectives != PLAYER_OBJECTIVE_HUMAN) {
                        growth_modifier += static_cast<int>(difficulty);
                    }
                } else if (growth_modifier > 0 && colony->occupation_policy == 0) {
                    growth_modifier = ((race_pop_count[i] - race_conquered_count[i]) * growth_modifier) / race_pop_count[i];
                }

                const uint64_t base_growth_val_sq =
                    (static_cast<uint64_t>(race_pop_count[i]) *
                        static_cast<uint64_t>(limit - total_pops) *
                        growth_formula_factor) /
                    static_cast<uint64_t>(limit);
                native_growth =
                    (static_cast<int64_t>(
                         Integer_Square_Root(base_growth_val_sq)) *
                        static_cast<int64_t>(growth_modifier)) /
                        100 +
                    extra_growth;
            }
            orion2re::lua::game::s_population_growth_context context;
            context.colony_id = colony_id;
            context.planet_id = colony->planet_id;
            context.owner_id = colony->owner;
            context.race_id = i;
            context.race_population = race_pop_count[i];
            context.total_population = total_pops;
            context.population_limit = limit;
            context.climate = static_cast<uint8_t>(colony->climate);
            context.housing =
                colony->producing[0] == COLONY_PRODUCTION_HOUSING;
            context.population_boom = pop_boom;
            context.plague = plague;
            const int64_t growth =
                static_cast<int64_t>(colony->pop_growth[i]) +
                native_growth;
            colony->pop_growth[i] = orion2re::lua::game::Modify_Population_Growth(owner, &context, growth);
        }
    }

    void __cdecl Colony_Pop_Grows(game::id_colony colony_id, s_colony* colony) {
        Pop_Grows(game::current_game, current_state, colony_id, colony, current_state.rules.game_difficulty);
    }

    void Post_Import_Computing(game::s_game& owner, game::s_game_state& world, game::id_colony colony_id, s_colony* colony, int16_t difficulty) {
        Pop_Grows(owner, world, colony_id, colony, difficulty);
        COLCALC::Colony_Specialty(colony);
    }

    static int16_t Size_And_Climate_Limit(const game::s_game_state& world, int8_t size, int climate, int16_t player_idx);

    int16_t __cdecl Planet_Max_Population_For_Player(s_planet_data* planet, game::id_player player_key) {
        return Planet_Max_Population_For_Player(current_state, planet, player_key);
    }

    int16_t Planet_Max_Population_For_Player(const game::s_game_state& world, const s_planet_data* planet, game::id_player player_key) {
        int player_idx = legacy_world::Encode_Player_Slot(player_key);
        if (planet->colony_id != game::NO_COLONY) {
            const s_colony* colony = &world.colonies.at(planet->colony_id);

            if (colony->outpost_flag == 0) {
                if (colony->n_pops == 0) {
                    return Colony_Race_Pop_Limit(world, colony, player_idx);
                }

                uint8_t races_present[COLONY_POP_RACE_COUNT];
                memset(races_present, 0, sizeof(races_present));

                for (int i = 0; i < (int)colony->n_pops; ++i) {
                    const auto group = colony->pop[i].group;
                    if (group < std::size(races_present)) races_present[group] = 1;
                }

                int16_t max_limit = 0;
                for (int race = 0; race < COLONY_POP_RACE_COUNT; ++race) {
                    if (races_present[race]) {
                        int16_t race_limit = Colony_Race_Pop_Limit(world, colony, (int16_t)race);
                        if (max_limit < race_limit) {
                            max_limit = race_limit;
                        }
                    }
                }
                return max_limit;
            }
        }

        int16_t pop_limit = Size_And_Climate_Limit(world, planet->size, (int)planet->climate, player_idx);

        if (world.players[player_idx].tech_applications[TECH_APP_ADVANCED_CITY_PLANNING] == TECH_RESEARCH_STATUS_RESEARCHED) {
            pop_limit += population_bonus.advanced_city_planning;
        }

        if (pop_limit > 42) {
            pop_limit = 42;
        }

        return pop_limit;
    }

    static int16_t Size_And_Climate_Limit(const game::s_game_state& world, int8_t size, int climate, int16_t player_idx) {
        bool is_immune = false;
        const s_player* player = nullptr;

        if (player_idx < MAX_PLAYERS) {
            player = &world.players[player_idx];
            if (player->traits[TRAIT_ENVIRONMENT_IMMUNE] != 0) {
                is_immune = true;
            }
        } else if (player_idx == MAX_PLAYERS) {
            // Player index 8 is considered immune (e.g., Neutral/Orion)
            is_immune = true;
        }

        int adjusted_climate = COLCALC::Calc_Player_Climate(player, climate);
        int max_pop = COLCALC::Size_And_Climate_Max_Population(size, adjusted_climate, is_immune);

        if (player_idx < MAX_PLAYERS && world.players[player_idx].traits[TRAIT_SUBTERRANEAN] != 0) {
            max_pop += pop_bonus_subterranean[size];
        }

        return static_cast<short>(max_pop);
    }

    void All_Colony_Calculations(game::s_game& owner) {
        RUSS::Assert_Settings();
        Refresh_Colony_Economy(owner);
    }

    void Refresh_Colony_Economy(game::s_game& owner) {
        auto& state = owner.world;
        for (auto& [roster_id, roster_colony] : game::Colonies_In_Slot_Order(state)) {
            s_colony* colony = &roster_colony;
            if (legacy_world::Encode_Player_Slot(colony->owner) != -1 && colony->outpost_flag == 0) {
                Pre_Import_Computing(state, roster_id, colony);
            }
        }

        for (int16_t i = 0; i < state.player_count; ++i) {
            Pass_Out_Imports(owner, state, state.players[i].id, game::NO_COLONY, state.rules.game_difficulty);
        }

        for (auto& [roster_id, roster_colony] : game::Colonies_In_Slot_Order(state)) {
            s_colony* colony = &roster_colony;
            if (legacy_world::Encode_Player_Slot(colony->owner) != -1 && colony->outpost_flag == 0) {
                Post_Import_Computing(owner, state, roster_id, colony, state.rules.game_difficulty);
            }
        }

        for (int16_t i = 0; i < state.player_count; ++i) {
            Update_Player_Stats(state, &state.players[i]);
        }

        for (int16_t i = 0; i < state.player_count; ++i) {
            s_player* player = &state.players[i];
            player->total_research = 0;
            for (int32_t j = 0; j < TECH_FIELD_COUNT; ++j) {
                if (player->tech_fields[j] == 3) {
                    player->total_research++;
                }
            }
            player->total_ships = 0;
            player->total_colonies = 0;
        }

        for (auto& [roster_id, roster_colony] : game::Colonies_In_Slot_Order(state)) {
            s_colony* colony = &roster_colony;
            if (legacy_world::Encode_Player_Slot(colony->owner) >= 0 && (uint8_t)colony->n_pops > 4) {
                state.players[colony->owner.id].total_colonies++;
            }
        }

        ship_slots::Visit_Records(state, [&state](const s_ship_data& ship) {
            if (factions::Legacy_Code(ship.owner) >= 0 && factions::Legacy_Code(ship.owner) < MAX_PLAYERS && ship.status < 5 && ship.d.ship_type == SHIP_TYPE_COMBAT) {
                state.players.at(factions::Player(ship.owner).id).total_ships += (1 << (ship.d.size & 0x1F));
            }
        });
    }

    int16_t __cdecl Size_And_Climate_Race_Pop_Limit(int8_t size, int climate, int16_t player) {
        return Size_And_Climate_Limit(current_state, size, climate, player);
    }

    short __cdecl Colony_Race_Pop_Limit(const s_colony* colony, int16_t player_idx) {
        return Colony_Race_Pop_Limit(current_state, colony, player_idx);
    }

    short Colony_Race_Pop_Limit(const game::s_game_state& world, const s_colony* colony, int16_t player_idx) {
        // Calculate base limit from planet size and climate
        int16_t pop_limit = Size_And_Climate_Limit(world,
            world.planets.at(colony->planet_id).size,
            (uint8_t)colony->climate,
            player_idx);

        // Tech bonus: Advanced City Planning
        if (world.players.at(colony->owner.id).tech_applications[TECH_APP_ADVANCED_CITY_PLANNING] == TECH_RESEARCH_STATUS_RESEARCHED) {
            pop_limit += population_bonus.advanced_city_planning;
        }

        // Building bonus: Biospheres
        if (colony->buildings[BUILDING_BIOSPHERES] != 0) {
            pop_limit += pop_bonus_biospheres;
        }

        if (pop_limit > 42) {
            pop_limit = 42;
        }

        return pop_limit;
    }

    game::id_colony __cdecl Get_First_Player_Colony_Idx(game::id_player player_key) {
        return First_Player_Colony(current_state, player_key);
    }

    static game::id_colony First_Player_Colony(const game::s_game_state& state, game::id_player player) {
        for (const auto& [id, colony] : game::Colonies_In_Slot_Order(state)) {
            if (colony.owner == player) return id;
        }
        return game::NO_COLONY;
    }

    void __cdecl Colony_Industry_Maintenance(game::id_colony colony_id, s_colony* colony) {
        Industry_Maintenance(current_state, colony_id, colony);
    }

    static void Industry_Maintenance(const game::s_game_state& world, game::id_colony colony_id, s_colony* colony) {
        if (EVENTS::Event_Check_Space_Anomaly(world, colony_id) != 0) {
            colony->maintenance[ECON_INDUSTRY] = 0;
            return;
        }

        // Initialize industry requirement fields
        colony->industry2_needed_for_our_empire = 0;
        colony->industry2_needed_for_androids = 0;
        colony->industry2_needed_for_assimilated = 0;
        colony->industry2_needed_for_conquered = 0;
        for (int i = 0; i < MAX_PLAYERS; ++i) {
            colony->industry2_needed_for_empire[i] = 0;
        }

        int n_pops = (uint8_t)colony->n_pops;

        if (n_pops != 0) {
            for (int i = 0; i < n_pops; ++i) {
                const auto& pop_data = colony->pop[i];
                const auto player = POP::Group_Player(pop_data);

                if (player != game::NO_PLAYER) {
                    int8_t cost = (world.players[player.id].traits[TRAIT_CYBERNETIC] != 0) ? 1 : 0;

                    if (player == colony->owner) {
                        colony->industry2_needed_for_our_empire += cost;
                    } else if (!pop_data.conquered) {
                        colony->industry2_needed_for_assimilated += cost;
                    } else {
                        colony->industry2_needed_for_conquered += cost;
                    }
                    colony->industry2_needed_for_empire[player.id] += cost;
                } else if (POP::Is_Android(pop_data)) {
                    // Androids (race index 8) always contribute 2 to industry maintenance
                    colony->industry2_needed_for_androids += 2;
                }
            }
        }

        // Final colony maintenance is (total_industry_needed + 1) / 2
        int total_needed = (uint8_t)colony->industry2_needed_for_our_empire +
            (uint8_t)colony->industry2_needed_for_androids +
            (uint8_t)colony->industry2_needed_for_assimilated +
            (uint8_t)colony->industry2_needed_for_conquered;

        colony->maintenance[ECON_INDUSTRY] = (int8_t)((total_needed + 1) / 2);
    }

    void __cdecl Colony_Industry_To_Tax(s_colony* colony) {
        Industry_To_Tax(current_state, colony);
    }

    static void Industry_To_Tax(const game::s_game_state& world, s_colony* colony) {
        int16_t industry_prod = colony->production[ECON_INDUSTRY];
        int32_t taxable_industry = (int32_t)industry_prod - (int32_t)(uint8_t)colony->maintenance[ECON_INDUSTRY];

        if (taxable_industry < 1) {
            colony->n_industry_taxed = 0;
            return;
        }

        uint8_t tax_rate = world.players.at(colony->owner.id).tax_rate;
        int16_t taxed_amount = (int16_t)(((int32_t)tax_rate * taxable_industry) / 100);

        colony->n_industry_taxed = taxed_amount;
        colony->production[ECON_INDUSTRY] = industry_prod - taxed_amount;
    }

    bool __cdecl Monster_At_Star(int16_t star_idx) {
        return Monster_At_Star(current_state, star_idx);
    }

    static bool Monster_At_Star(const game::s_game_state& state, int16_t star_idx) {
        for (const auto id : state.ship_slots) {
            if (id == game::NO_SHIP) continue;
            const auto& ship = state.ships.at(id);

            // In MoO2, owner indices 8 and above typically represent monsters or guardians
            if (factions::Legacy_Code(ship.owner) >= MAX_PLAYERS && game::Ship_Orbit_Row(state, ship.position) == star_idx) {
                return true;
            }
        }

        return false;
    }

    void Show_Industry_Production(game::s_game& owner, game::id_colony colony_idx) {
        auto& world = owner.world;
        char buffer[3000];
        STRBUILD::s_builder builder = STRBUILD::Init(buffer, sizeof(buffer));

        s_colony* colony = &world.colonies.at(colony_idx);

        Colony_Industry_Production(world, colony_idx, colony, &builder);
        TEXTBOX::Text_Box(owner, industry_summary_msg, buffer);
    }

    void Show_Research_Production(game::s_game& owner, game::id_colony colony_idx) {
        auto& world = owner.world;
        char buffer[3000];
        STRBUILD::s_builder builder = STRBUILD::Init(buffer, sizeof(buffer));

        Colony_Research_Production(world, colony_idx, &world.colonies.at(colony_idx), &builder);
        TEXTBOX::Text_Box(owner, research_summary_msg, buffer);
    }

    void __cdecl Colony_Food_Maintenance(game::id_colony colony_id, s_colony* colony) {
        Food_Maintenance(current_state, colony_id, colony);
    }

    static void Food_Maintenance(const game::s_game_state& world, game::id_colony colony_id, s_colony* colony) {
        if (EVENTS::Event_Check_Space_Anomaly(world, colony_id) != 0) {
            colony->maintenance[ECON_FOOD] = 0;
            return;
        }

        // Initialize food requirement trackers
        for (int i = 0; i < MAX_PLAYERS; ++i) {
            colony->food2_needed_for_empire[i] = 0;
        }
        colony->food2_needed_for_our_empire = 0;
        colony->food2_needed_for_assimilated = 0;
        colony->food2_needed_for_conquered = 0;
        colony->food2_needed_for_natives = 0;

        for (int i = 0; i < (int)(uint8_t)colony->n_pops; ++i) {
            const auto& pop = colony->pop[i];
            const auto player = POP::Group_Player(pop);

            if (player != game::NO_PLAYER) {
            const auto* player_ptr = &world.players[player.id];
                uint8_t food_rate_half;

                if (player_ptr->traits[TRAIT_CYBERNETIC] != 0) {
                    food_rate_half = 1;
                } else if (player_ptr->traits[TRAIT_EATS_MINERALS] != 0) {
                    food_rate_half = 0;
                } else {
                    food_rate_half = 2;
                }

                if (player == colony->owner) {
                    colony->food2_needed_for_our_empire += food_rate_half;
                } else if (!pop.conquered) {
                    colony->food2_needed_for_assimilated += food_rate_half;
                } else {
                    colony->food2_needed_for_conquered += food_rate_half;
                }

                colony->food2_needed_for_empire[player.id] += food_rate_half;
            } else if (POP::Is_Native(pop)) {
                // Natives consume fixed amount (2 units half-food = 1.0 food)
                colony->food2_needed_for_natives += 2;
            }
        }

        int32_t sum_food2 = (uint8_t)colony->food2_needed_for_our_empire +
            (uint8_t)colony->food2_needed_for_assimilated +
            (uint8_t)colony->food2_needed_for_conquered +
            (uint8_t)colony->food2_needed_for_natives;

        // Final food maintenance is half the total required half-units, rounded up
        colony->maintenance[ECON_FOOD] = (int8_t)((sum_food2 + 1) / 2);
    }

    uint8_t __cdecl Leader_At_Anomaly(s_leader_data* leader) {
        return Leader_At_Anomaly(current_state, leader);
    }

    uint8_t Leader_At_Anomaly(const game::s_game_state& world, const s_leader_data* leader) {
        uint8_t result = 0;

        if (leader->status == 1 && leader->eta == 0 && leader->type == LEADER_TYPE_COLONY) {
            if (EVENTS::Event_Check_Space_Anomaly_At_Star(world, game::Leader_Assignment_Row(world, *leader)) != 0) {
                result = 1;
            }
        }

        return result;
    }

    int32_t __cdecl Tribute_Received_From(game::id_player receiver, const s_player& payer) {
        if (receiver.id >= MAX_PLAYERS) return 0;
        int32_t tribute_percent = static_cast<int32_t>(payer.tribute_treaty[receiver.id]);

        int32_t net_production = static_cast<int32_t>(payer.bc_produced) - payer.tribute_income;

        int32_t result = (tribute_percent * net_production) / 20;

        if (result < 0) {
            result = 0;
        }

        return result;
    }

    bool __cdecl Player_Owns_Officer(const s_player* plr, const s_leader_data* leader) {
        if (plr->id != game::NO_PLAYER && plr->id == leader->employer) {
            if (leader->status == 0 || leader->status == 1) {
                return true;
            }
        }
        return false;
    }

    void __cdecl Colony_BC_Maintenance(game::id_colony colony_id, s_colony* colony) {
        BC_Maintenance(current_state, colony_id, colony);
    }

    static void BC_Maintenance(const game::s_game_state& world, game::id_colony colony_id, s_colony* colony) {
        if (colony->n_pops == 0) {
            colony->maintenance[ECON_BC] = 0;
        } else {
            if (EVENTS::Event_Check_Space_Anomaly(world, colony_id) != 0) {
                colony->maintenance[ECON_BC] = 0;
            } else {
                int32_t total_building_maintenance = 0;
                for (int32_t i = 0; i < BUILDING_COUNT; ++i) {
                    if (colony->buildings[i] != 0) {
                        total_building_maintenance += TECHDATA::buildings[i].maintenance;
                    }
                }

                int32_t climate_modifier = climate_maintenance_modifiers[(uint8_t)colony->climate] + 100;
                int32_t calculated_bc = (((climate_modifier * total_building_maintenance) * 4 + 200) * 25) / 10000;
                calculated_bc += (uint8_t)colony->n_food_replicated * replicator_food_bc;
                colony->maintenance[ECON_BC] = (uint8_t)calculated_bc;
            }
        }

        colony->imports[ECON_BC] = static_cast<int16_t>(static_cast<uint8_t>(colony->maintenance[ECON_BC])) - colony->production[ECON_BC];
    }

    int __cdecl Size_And_Climate_Max_Population(int8_t size, int climate, uint8_t is_immune) {
        if (population_capacity_table_enabled) {
            return is_immune != 0
                ? population_capacity_table_tolerant[climate][size]
                : population_capacity_table[climate][size];
        }

        // Calculate population factor based on size and climate
        int32_t population_factor =
            (int32_t)is_immune * population_bonus.tolerant +
            population_capacity.climate[climate];

        // Cap the factor at 100%
        if (population_factor > 100) {
            population_factor = 100;
        }

        // Multiply by the configured size capacity and round to nearest integer.
        // Equivalent to: (factor * max_pop + 50) / 100.
        int32_t planet_max_val = population_capacity.size[size];
        int32_t result = (int32_t)(population_factor * planet_max_val + 50) / 100;

        return result;
    }

    void Do_Player_Colony_Calculations(game::s_game_state& world, game::id_player player_key) {
        Do_Player_Colony_Calculations(world, player_key, world.rules.game_difficulty);
    }

    static void Do_Player_Colony_Post_Production(game::s_game& owner, game::s_game_state& world, game::id_player player_key, int16_t difficulty);

    static void Do_Player_Colony_Calculations(game::s_game& owner, game::s_game_state& world, game::id_player player_key, int16_t difficulty) {
        if (player_key.id >= MAX_PLAYERS) return;
        RUSS::Mox_Update(owner);

        for (auto& [roster_id, roster_colony] : game::Colonies_In_Slot_Order(world)) {
            auto* colony = &roster_colony;
            if (colony->owner == player_key && colony->outpost_flag == 0) {
                Pre_Import_Computing(world, roster_id, colony, difficulty);
                RUSS::Mox_Update(owner);
            }
        }

        Do_Player_Colony_Post_Production(owner, world, player_key, difficulty);
        RUSS::Mox_Update(owner);
    }

    void Do_Player_Colony_Calculations(game::s_game_state& world, game::id_player player_key, int16_t difficulty) {
        Do_Player_Colony_Calculations(game::current_game, world, player_key, difficulty);
    }

    void Do_Player_Colony_Calculations(game::s_game& owner, game::id_player player_key) {
        Do_Player_Colony_Calculations(owner, owner.world, player_key, owner.world.rules.game_difficulty);
    }

    void Do_Player_Colony_Post_Production(game::s_game_state& world, game::id_player player_key) {
        Do_Player_Colony_Post_Production(world, player_key, world.rules.game_difficulty);
    }

    void Do_Player_Colony_Post_Production(game::s_game_state& world, game::id_player player_key, int16_t difficulty) {
        Do_Player_Colony_Post_Production(game::current_game, world, player_key, difficulty);
    }

    static void Do_Player_Colony_Post_Production(game::s_game& owner, game::s_game_state& world, game::id_player player_key, int16_t difficulty) {
        if (player_key.id >= MAX_PLAYERS) return;
        Pass_Out_Imports(owner, world, player_key, game::NO_COLONY, difficulty);

        for (auto& [roster_id, roster_colony] : game::Colonies_In_Slot_Order(world)) {
            auto* colony = &roster_colony;
            if (colony->owner == player_key && colony->outpost_flag == 0) {
                Post_Import_Computing(owner, world, roster_id, colony, difficulty);
                RUSS::Mox_Update(owner);
            }
        }

        Update_Player_Stats(world, &world.players[player_key.id], difficulty);
    }

    void Do_Player_Colony_Post_Production(game::s_game& owner, game::id_player player_key) {
        Do_Player_Colony_Post_Production(owner, owner.world, player_key, owner.world.rules.game_difficulty);
    }

    bool __cdecl Player_May_Get_Tech_App(const s_player* plr, int tech_app) {
        return Player_May_Get_Tech_App(plr, tech_app, current_state.rules.strategic_combat_flag != 0, current_state.rules.xenons_exist != 0);
    }

    bool Player_May_Get_Tech_App(const s_player* plr, int tech_app, bool strategic_combat, bool xenons_exist) {
        if (tech_app < 0 || tech_app >= TECH_APP_COUNT) return false;
        return Player_May_Get_Tech_App(plr, tech_app, strategic_combat, xenons_exist, TECHDATA::technology_applications[tech_app]);
    }

    bool Player_May_Get_Tech_App(const s_player* plr, int tech_app, bool strategic_combat, bool xenons_exist,
        const s_tech_app_data& application) {
        if (plr->tech_applications[tech_app] == TECH_RESEARCH_STATUS_RESEARCHED) {
            return false;
        }

        switch (tech_app) {
            case TECH_APP_NO_TECH:
                return false;

            case TECH_APP_CONFEDERATION:
                if (plr->traits[TRAIT_CURRENT_GOVERNMENT] != GOVERNMENT_FEUDAL) {
                    return false;
                }
                break;

            case TECH_APP_DIMENSIONAL_PORTAL:
                return xenons_exist;

            case TECH_APP_FEDERATION:
                if (plr->traits[TRAIT_CURRENT_GOVERNMENT] != GOVERNMENT_DEMOCRACY) {
                    return false;
                }
                break;

            case TECH_APP_GALACTIC_UNIFICATION:
                if (plr->traits[TRAIT_CURRENT_GOVERNMENT] != GOVERNMENT_UNIFICATION) {
                    return false;
                }
                break;

            case TECH_APP_IMPERIUM:
                if (plr->traits[TRAIT_CURRENT_GOVERNMENT] != GOVERNMENT_DICTATORSHIP) {
                    return false;
                }
                break;

            default:
                if (strategic_combat) {
                    if (application.in_strategic == 0) {
                        return false;
                    }
                }

                if (tech_app >= 204) {
                    return false;
                }

                if (application.tech_field_id == TECH_FIELD_INVALID) {
                    return false;
                }
                break;
        }

        return true;
    }

    int16_t Gravity_Player_Production_Factor(const game::s_game_state& world, const s_colony* colony, int16_t player_idx) {
        if (colony->buildings[BUILDING_GRAVITY_GENERATOR] != 0 || player_idx >= MAX_PLAYERS) {
            return 4;
        }

        int8_t gravity_class = world.planets.at(colony->planet_id).gravity_class;

        if (gravity_class == PLANET_GRAVITY_LOW_G) { // Low Gravity
            const s_player& player = world.players[player_idx];
            return (player.traits[TRAIT_LOW_G_WORLD] == 0) ? 3 : 4;
        }

        if (gravity_class == PLANET_GRAVITY_NORMAL_G) { // Normal Gravity
            const s_player& player = world.players[player_idx];
            return (player.traits[TRAIT_LOW_G_WORLD] == 0) ? 4 : 3;
        }

        if (gravity_class == PLANET_GRAVITY_HEAVY_G) { // Heavy Gravity
            const s_player& player = world.players[player_idx];
            return (player.traits[TRAIT_HEAVY_G_WORLD] == 0) ? 2 : 4;
        }

        // The original binary falls through with an undefined register value here.
        // Valid game data should only use the 0..2 gravity classes above.
        return 4;
    }

    static int16_t Base_Production_For_Job(const game::s_game_state& world, const s_colony* colony,
        const s_colony_pop& pop, int16_t job, s_colony_job_production* out) {
        switch (job) {
            case ECON_FOOD: return Colony_Empire_Base_Food2_Produced(world, colony, colony->owner, pop.group, out);
            case ECON_INDUSTRY: return Colony_Empire_Base_Industry_Produced(world, colony, colony->owner, pop.group, out);
            case ECON_RESEARCH: return Colony_Empire_Base_Research_Produced(world, colony, colony->owner, pop.group, out);
            default: return 0;
        }
    }

    int16_t __cdecl Colony_Pop_Prod_Produced(const s_colony* colony, const s_colony_pop* pop_unit, int16_t mode) {
        return Colony_Pop_Prod_Produced(current_state, colony, pop_unit, mode);
    }

    int16_t Colony_Pop_Prod_Produced(const game::s_game_state& world, const s_colony* colony, const s_colony_pop* pop_unit, int16_t mode) {
        auto pop_mask = *pop_unit;
        int16_t base_prod = Base_Production_For_Job(world, colony, pop_mask, mode, nullptr);

        // Apply multipliers if base production is positive
        if (base_prod > 0) {
            if (pop_mask.conquered) {
                base_prod *= 3;
            } else {
                base_prod *= 4;
            }

            // Apply the production factor (e.g., gravity modifier)
            int16_t gravity_factor = Gravity_Player_Production_Factor(world, colony, pop_mask.group);
            base_prod = (int16_t)(gravity_factor * base_prod);
        }

        // If mode is 0, the result is halved
        if (mode == 0) {
            base_prod /= 2;
        }

        return base_prod;
    }

    int16_t Colony_Pop_Base_Prod_Produced(const game::s_game_state& world, const s_colony* colony, const s_colony_pop* pop, int16_t job_type, s_colony_job_production* out) {
        if (job_type < ECON_FOOD || job_type > ECON_RESEARCH) return 0;
        int16_t base_produced = Base_Production_For_Job(world, colony, *pop, job_type, out);
        int16_t min_limit = 0;

        if (base_produced < 1) {
            if (job_type != 0 || colony->food2_per_farmer != 0) {
                min_limit = 1;
            }
        }

        if (base_produced < min_limit) {
            base_produced = min_limit;
        }

        return base_produced;
    }

    int32_t __cdecl Colony_Producing_Product_Cost(s_colony* colony) {
        return Colony_Product_Cost(colony, colony->producing[0]);
    }

    int32_t __cdecl Colony_Cost_To_Buy_Given_Product(s_colony* colony, game::colony_product product, int32_t production_spent) {
        return Colony_Cost_To_Buy_Given_Product(current_state, colony, product, production_spent);
    }

    int32_t Colony_Cost_To_Buy_Given_Product(const game::s_game_state& world, const s_colony* colony, game::colony_product product, int32_t production_spent) {
        switch (production::Code_Or(product, COLONY_PRODUCTION_QUEUED_SHIP_BASE)) {
            case COLONY_PRODUCTION_AI_UNASSIGNED:
            case COLONY_PRODUCTION_AI_TRADE_GOODS:
            case COLONY_PRODUCTION_HOUSING:
            case COLONY_PRODUCTION_TRADE_GOODS:
            case COLONY_PRODUCTION_NONE:
                // Certain special production projects (e.g., Trade, Housing) cannot be bought.
                return 0;

            default:
                return Production_Cost_To_Buy(
                    static_cast<int16_t>(Colony_Product_Cost(world, colony, product)),
                    production_spent);
        }
    }

    int32_t __cdecl Ship_Type_Cost_For_Player(int32_t ship_type, game::id_player player_key) {
        return Ship_Type_Cost_For_Player(current_state, ship_type, player_key);
    }

    int32_t Ship_Type_Cost_For_Player(const game::s_game_state& world, int32_t ship_type, game::id_player player_key) {
        int32_t cost = 0;

        if (ship_type == SHIP_TYPE_COLONY) {
            cost = lander_ship_cost.colony_ship;
        } else if (ship_type == SHIP_TYPE_TRANSPORT) {
            cost = lander_ship_cost.transport_ship;
        } else if (ship_type == SHIP_TYPE_OUTPOST) {
            cost = lander_ship_cost.outpost_ship;
        }

        DESIGN::Apply_Government_Cost_Reduction(world.players.at(player_key.id).traits[TRAIT_CURRENT_GOVERNMENT], &cost);

        return cost;
    }

    bool Colony_Can_Afford_To_Buy_Product(const game::s_game_state& world, game::id_colony colony_idx) {
        const auto* colony = &world.colonies.at(colony_idx);

        int32_t current_bc = world.players.at(colony->owner.id).bc;

        int32_t cost = Colony_Cost_To_Buy_Producing_Product(world, colony);

        return current_bc >= cost;
    }

    int32_t __cdecl Colony_Cost_To_Buy_Producing_Product(s_colony* colony) {
        return Colony_Cost_To_Buy_Producing_Product(current_state, colony);
    }

    int32_t Colony_Cost_To_Buy_Producing_Product(const game::s_game_state& world, const s_colony* colony) {
        return COLCALC::Colony_Cost_To_Buy_Given_Product(
            world, colony,
            colony->producing[0],
            static_cast<int32_t>(colony->production_spent));
    }

    void __cdecl Colony_Buy_Outright(game::id_colony colony_idx) {
        Colony_Buy_Outright(current_state, colony_idx);
    }

    void Colony_Buy_Outright(game::s_game_state& world, game::id_colony colony_idx) {
        s_colony* colony = &world.colonies.at(colony_idx);
        s_player* player = &world.players.at(colony->owner.id);

        int32_t buy_cost = Colony_Cost_To_Buy_Producing_Product(world, colony);
        player->bc -= buy_cost;

        int32_t product_total_cost = Colony_Product_Cost(world, colony, colony->producing[0]);
        colony->bought_outright = (int16_t)product_total_cost - colony->production_spent;
    }

    int16_t __cdecl Get_Govt_Type_Tech_App(int16_t govt_type) {
        switch (govt_type) {
            case GOVERNMENT_CONFEDERATION:
                return TECH_APP_CONFEDERATION;
            case GOVERNMENT_IMPERIUM:
                return TECH_APP_IMPERIUM;
            case GOVERNMENT_FEDERATION:
                return TECH_APP_FEDERATION;
            case GOVERNMENT_GALACTIC_UNIFICATION:
                return TECH_APP_GALACTIC_UNIFICATION;
            default:
                return 0;
        }
    }

    int16_t __cdecl Colony_N_Turns_To_Produce(s_colony* colony) {
        return Colony_N_Turns_To_Produce(current_state, colony);
    }

    int16_t Colony_N_Turns_To_Produce(const game::s_game_state& world, s_colony* colony) {
        int32_t cost = Colony_Product_Cost(world, colony, colony->producing[0]);
        int32_t spent = (int32_t)colony->production_spent;

        if (spent >= cost) {
            return 1;
        }

        int32_t net_production = (int32_t)colony->production[ECON_INDUSTRY] - static_cast<int32_t>(static_cast<uint8_t>(colony->maintenance[ECON_INDUSTRY]));

        if (net_production <= 0) {
            return -1;
        }

        int32_t remaining_cost = cost - spent;

        int32_t turns = (remaining_cost + net_production - 1) / net_production;

        if (turns <= 0) {
            return 1;
        }

        return (int16_t)turns;
    }

    static bool Housing_Is_Useless(const game::s_game_state& state, const s_colony& colony) {
        const auto max_pop = Planet_Max_Population_For_Player(state, &state.planets.at(colony.planet_id), colony.owner);
        return max_pop == (uint8_t)colony.n_pops;
    }

    bool __cdecl Housing_Is_Useless(s_colony* colony) {
        return Housing_Is_Useless(current_state, *colony);
    }

    void __cdecl Colony_Calculation(game::id_colony colony_id) {
        Recalculate_Colony_And_Player(current_state, colony_id);
    }

    void Recalculate_Colony_And_Player(game::s_game_state& world, game::id_colony colony_id) {
        Recalculate_Colony_And_Player(world, colony_id, world.rules.game_difficulty);
    }

    static void Recalculate_Colony_And_Player(game::s_game& owner, game::s_game_state& world, game::id_colony colony_id, int16_t difficulty) {
        s_colony* colony = &world.colonies.at(colony_id);

        if (colony->outpost_flag == 0) {
            Pre_Import_Computing(world, colony_id, colony, difficulty);
            Pass_Out_Imports(owner, world, colony->owner, colony_id, difficulty);
        }

        Update_Player_Stats(world, &world.players.at(colony->owner.id), difficulty);
    }

    void Recalculate_Colony_And_Player(game::s_game_state& world, game::id_colony colony_id, int16_t difficulty) {
        Recalculate_Colony_And_Player(game::current_game, world, colony_id, difficulty);
    }

    void Recalculate_Colony_And_Player(game::s_game& owner, game::id_colony colony_id) {
        Recalculate_Colony_And_Player(owner, owner.world, colony_id, owner.world.rules.game_difficulty);
    }

    int16_t __cdecl N_Colonies_And_Outposts_At_Star(int16_t star_index) {
        int16_t count = 0;
        for (int i = 0; i < 5; ++i) {
            const auto planet_idx = game::current_state.stars.at(game::Star_Key_At_Row(current_state, star_index)).orbit_planet_ids[i];

            // Check if planet exists in this orbit and if it has a colony/outpost
            if (planet_idx != game::NO_PLANET) {
                if (current_state.planets.at(planet_idx).colony_id != game::NO_COLONY) {
                    count++;
                }
            }
        }
        return count;
    }

    void Ensure_Uncreative_Field_OK(s_player* player, int field_idx, const game::s_tech_grant_context& context) {
        Ensure_Uncreative_Field_OK(current_state, player, field_idx, context);
    }

    void Ensure_Uncreative_Field_OK(game::s_game_state& state, s_player* player, int field_idx, const game::s_tech_grant_context& context) {
        if (player == nullptr || field_idx < 0 || field_idx >= TECH_FIELD_COUNT) return;
        int selected_tech_id = -1;
        int candidates_count = 0;
        int owned_count = 0;

        s_tech_field_data* field = &TECHDATA::technology_fields[field_idx];
        int16_t* techs = field->tech;

        for (int i = 0; i < 4; ++i) {
            int tech_id = (int)(int16_t)techs[i];

            if (tech_id > 0) {
                if (player->tech_applications[tech_id] == TECH_RESEARCH_STATUS_AVAILABLE) {
                    // Player already owns a tech in this field
                    owned_count++;
                } else if (player->tech_applications[tech_id] == TECH_RESEARCH_STATUS_UNAVAILABLE) {
                    // Candidate selection logic
                    bool is_valid = true;

                    // Tech 0x34 (52) is restricted if xenons (Antarans) do not exist
                    if (state.rules.xenons_exist == 0 && tech_id == TECH_APP_DIMENSIONAL_PORTAL) {
                        is_valid = false;
                    }

                    // Special field index 6 (Advanced Science) is excluded
                    if (field_idx == 6) {
                        is_valid = false;
                    }

                    // If strategic combat is enabled, restricted to strategic techs
                    if (is_valid && state.rules.strategic_combat_flag != 0) {
                        if (TECHDATA::technology_applications[tech_id].in_strategic == 0) {
                            is_valid = false;
                        }
                    }

                    if (is_valid) {
                        candidates_count++;
                        // Reservoir sampling: pick new candidate with 1/N probability
                        if (game_random::Random(state, candidates_count) == 1) {
                            selected_tech_id = tech_id;
                        }
                    }
                }
            }
        }

        // If no tech is owned in this field and we found valid candidates, unlock the picked one
        if (owned_count == 0 && candidates_count > 0) {
            player->tech_applications[selected_tech_id] = TECH_RESEARCH_STATUS_AVAILABLE;
        }
    }

    void __cdecl Advance_Player_Field(s_player* player, int field_idx, bool skip_first_advance) {
        if (player == nullptr || field_idx < 0 || field_idx >= TECH_FIELD_COUNT) return;
        if (field_idx == TECH_FIELD_STARTING_TECH) {
            return;
        }

        int loop_count = 0;
        int techs_known = 0;

        uint8_t* player_tech_fields = player->tech_fields;
        uint8_t* player_tech_applications = player->tech_applications;

        do {
            if (!skip_first_advance || loop_count != 0) {
                player_tech_fields[field_idx] = 3;
                field_idx = (int)TECHDATA::technology_fields[field_idx].next_field_id;
                player_tech_fields[field_idx] = 2;
            }

            techs_known = 0;
            int16_t* techs_in_field = TECHDATA::technology_fields[field_idx].tech;
            for (int i = 0; i < 4; ++i) {
                int16_t tech_id = techs_in_field[i];
                if (tech_id > 0 && player_tech_applications[tech_id] == TECH_RESEARCH_STATUS_AVAILABLE) {
                    techs_known++;
                }
            }

            loop_count++;
        } while (techs_known == 0 && field_idx < 75);
    }

    void __cdecl Compute_Potential_Colony_Info(const s_player* plr, const s_planet_data* planet, s_potential_colony_info* results) {
        results->pop_growth_bonus = 0;
        results->maintenance = 0;
        results->field2_0x4 = 0;
        results->worker_bonus = 0;
        results->food = 0;
        results->industry = 0;
        results->research = 0;

        results->pop_growth_bonus = static_cast<int16_t>(plr->traits[TRAIT_POP_GROWTH_BONUS]);

        results->maintenance =
            static_cast<int16_t>(climate_maintenance_modifiers[planet->climate]);

        if (planet->gravity_class == PLANET_GRAVITY_LOW_G) {
            if (plr->traits[TRAIT_LOW_G_WORLD] == 0) {
                results->worker_bonus = -25;
            }
        } else if (planet->gravity_class == PLANET_GRAVITY_NORMAL_G) {
            if (plr->traits[TRAIT_LOW_G_WORLD] != 0) {
                results->worker_bonus = -25;
            }
        } else if (planet->gravity_class == PLANET_GRAVITY_HEAVY_G) {
            if (plr->traits[TRAIT_HEAVY_G_WORLD] == 0) {
                results->worker_bonus = -50;
            }
        }

        int16_t food_val = static_cast<int16_t>(planet->food_per_farmer);

        if (plr->tech_applications[TECH_APP_BIOMORPHIC_FUNGI] == TECH_RESEARCH_STATUS_RESEARCHED &&
            Biomorphic_Fungi_Applies(food_val)) {
            food_val += food_farmer_bonus.biomorphic_fungi;
        }

        results->food = food_val;

        if (food_val > 0) {
            results->food += static_cast<int16_t>(plr->traits[TRAIT_FOOD_BONUS]);

            int adjusted_climate = Calc_Player_Climate(plr, planet->climate);
            if (adjusted_climate != planet->climate) {
                results->food +=
                    (static_cast<int16_t>(MOX::food_per_farmer_table[adjusted_climate]) -
                        static_cast<int16_t>(MOX::food_per_farmer_table[planet->climate]));
            }

            if (results->food < 1) {
                results->food = 1;
            }
        }

        results->industry = static_cast<int16_t>(minerals_per_mine[planet->mineral_class]);

        if (plr->tech_applications[TECH_APP_MICROLITE_CONSTRUCTION] == TECH_RESEARCH_STATUS_RESEARCHED) {
            results->industry += production_worker_bonus.microlite_construction;
        }

        results->industry += static_cast<int16_t>(plr->traits[TRAIT_PRODUCTION_BONUS]);

        if (results->industry < 1) {
            results->industry = 1;
        }

        results->research = research_scientist_bonus.base_scientist +
            static_cast<int16_t>(plr->traits[TRAIT_RESEARCH_BONUS]);
        if (plr->tech_applications[TECH_APP_HEIGHTENED_INTELLIGENCE] == TECH_RESEARCH_STATUS_RESEARCHED) {
            results->research += research_scientist_bonus.heightened_intelligence;
        }

        if (planet->planet_special == SYSTEM_SPECIAL_ANCIENT_ARTIFACTS) {
            results->research += research_scientist_bonus.artifacts_planet;
        } else if (planet->planet_special == SYSTEM_SPECIAL_ORION_STAR) {
            results->research += research_scientist_bonus.orion_planet;
        }
    }

    int16_t N_Living_Human_Players(const game::s_game_state& world) {
        int16_t human_count = 0;

        for (int32_t i = 0; i < static_cast<int32_t>(world.player_count); ++i) {
            const auto& player = world.players[i];

            if (player.eliminated == 0 && player.objectives == PLAYER_OBJECTIVE_HUMAN) {
                human_count++;
            }
        }

        return human_count;
    }

    int16_t N_Living_Players(const game::s_game_state& world) {
        int16_t living_count = 0;
        int32_t num_players = (int32_t)world.player_count;

        for (int32_t i = 0; i < num_players; ++i) {
            if (world.players[i].eliminated == 0) {
                living_count++;
            }
        }

        return living_count;
    }

    void Apply_All_Player_Changes(game::s_game& owner, const game::s_tech_grant_context* supplied_grant) {
        auto& state = owner.world;
        for (int16_t i = 0; i < state.player_count; ++i) {
            s_player* plr = &state.players[i];

            if (plr->eliminated == 0) {
                maintain::Player_Maintenance(owner, plr->id);

                // Add surplus BC to player treasury
                plr->bc += static_cast<int>(plr->surplus_bc);

                Update_Player_Stats(state, plr);
                // Live tactical design work may reset the combat coordinate during an earlier grant.
                Check_For_Research_Breakthrough(state, plr,
                    supplied_grant ? *supplied_grant : MOX::Tech_Grant_Context());
                Compute_Player_Total_Known_Tech_Cost(plr);

                // Notify if the player is running out of money
                if (plr->surplus_bc < 0 && plr->bc < 50) {
                    s_MSG msg = {};
                    msg.msg_type = MSG_TYPE_FINANCIAL;
                    msg.u.financial.treasury_bc = (int16_t)plr->bc;
                    msg.u.financial.surplus_bc = plr->surplus_bc;
                    MSG_QUEUE::Add(state, plr->id, msg);
                }

                // Flag interesting events like food or freighter shortages
                if (plr->surplus_food < 0 || plr->surplus_freighters < 0) {
                    state.report_progress.something_interesting_happened[i] = 1;
                }
            }
        }
    }

    void __cdecl Do_Surrenders() {
        Do_Surrenders(current_state, MOX::Tech_Grant_Context());
    }

    void Do_Surrenders(game::s_game_state& state, const game::s_tech_grant_context& tech_grant) {
        for (const auto star : state.star_order) {
            for (int16_t player_idx = 0; player_idx < state.player_count; ++player_idx) {
                const auto target = state.stars.at(star).surrender_to[player_idx].Ordered_Recipient();
                if (target != game::NO_PLAYER) {
                    Do_Surrender_Star(state, star, state.players[player_idx].id, target);
                }
            }
        }

        for (int16_t player_idx = 0; player_idx < (int16_t)state.player_count; ++player_idx) {
            const auto& player = state.players[player_idx];
            if (const auto target = player.surrender_to; target != game::NO_PLAYER) {
                Do_Surrender_Empire(state, player.id, target, tech_grant);
            }
        }
    }

    void Recompute_Blockade_Flags(game::s_game_state& world) {
        for (auto& [star_id, star_record] : world.stars) {
            star_record.blockaded.reset();
            for (auto& by : star_record.blockaded_by) by.reset();
        }

        ship_slots::Visit_Records(world, [&world](const s_ship_data& ship) {
            if (ship.status != 0 || ship.d.ship_type != SHIP_TYPE_COMBAT || factions::Legacy_Code(ship.owner) < 0 ||
                ship.position.kind != game::e_ship_location::at_star || ship.position.target != game::e_ship_target::star) return;
            const auto entry = world.stars.find(ship.position.star_id);
            if (entry == world.stars.end()) return;
            auto& star = entry->second;
            if (factions::Legacy_Code(ship.owner) >= MAX_PLAYERS) {
                star.blockaded |= star.has_colony;
                return;
            }
            for (int p = 0; p < world.player_count; ++p) {
                if (p != factions::Legacy_Code(ship.owner) && game::Has_Player_Colony(star, p)) {
                    const auto treaty = world.players.at(factions::Player(ship.owner).id).treaty[p];
                    if (treaty >= 4 && treaty <= 6) {
                        star.blockaded.set_slot(p);
                        star.blockaded_by[p].set_slot(factions::Legacy_Code(ship.owner));
                    }
                }
            }
        });
    }

    void __cdecl Compute_Blockades() {
        Compute_Blockades(current_state);
    }

    void Compute_Blockades(game::s_game_state& world) {
        Recompute_Blockade_Flags(world);

        // Apply diplomatic penalties for ongoing blockades in star-row order.
        for (int16_t i = 0; i < std::ssize(world.star_order); ++i) {
            const auto& star = world.stars.at(world.star_order[i]);
            if (!star.blockaded.any()) continue;
            for (int target = 0; target < world.player_count; ++target) {
                if (!star.blockaded.test_slot(target)) continue;
                for (int attacker = 0; attacker < world.player_count; ++attacker) {
                    if (!star.blockaded_by[target].test_slot(attacker) || star.has_colony.test_slot(attacker)) continue;
                    const auto penalty = -static_cast<int16_t>(game_random::Random(world, 5));
                    diplomac::Change_Relations(world, penalty, world.players[attacker].id, world.players[target].id,
                        7 /* RELATION_BLOCKADE */, i, 0);
                }
            }
        }
    }

    /** Finds the highest diplomatic or charisma bonus provided by any owned leader. */
    int __cdecl Best_Leader_Diplomat_Bonus(game::id_player player_key) {
        return Best_Leader_Diplomat_Bonus(current_state, player_key);
    }

    int Best_Leader_Diplomat_Bonus(const game::s_game_state& state, game::id_player player_key) {
        int player_idx = legacy_world::Encode_Player_Slot(player_key);
        int max_bonus = 0;
        const auto* plr = &state.players[player_idx];

        for (int i = 0; i < MAX_LEADERS; ++i) {
            const auto* leader = &state.leaders.at(i);

            if (Player_Owns_Officer(plr, leader)) {
                int bonus = 0;

                if (leader->general_skills & LEADER_GENERAL_SKILL_DIPLOMAT2) {
                    int16_t level = OFFICER::Owned_Officer_Level(state, leader_slots::Decode(i));
                    bonus = (level * 3 + 3) * 5;
                } else if (leader->general_skills & LEADER_GENERAL_SKILL_DIPLOMAT) {
                    int16_t level = OFFICER::Owned_Officer_Level(state, leader_slots::Decode(i));
                    bonus = (level * 5 + 5) * 2;
                }

                if (bonus > max_bonus) {
                    max_bonus = bonus;
                }
            }
        }

        return max_bonus;
    }

    int16_t __cdecl Get_Player_Max_Population(game::id_player player_key) {
        return Get_Player_Max_Population(current_state, player_key);
    }

    int16_t Get_Player_Max_Population(const game::s_game_state& state, game::id_player player_key) {
        int player_idx = legacy_world::Encode_Player_Slot(player_key);
        int16_t total_max_pop = 0;
        for (const auto& [roster_id, roster_colony] : game::Colonies_In_Slot_Order(state)) {
            auto* colony = &roster_colony;
            if (legacy_world::Encode_Player_Slot(colony->owner) == player_idx && colony->outpost_flag == 0) {
                total_max_pop += Colony_Race_Pop_Limit(state, colony, player_idx);
            }
        }

        return total_max_pop;
    }

    static void Do_Surrender_Empire(game::s_game_state& state, game::id_player surrender_key, game::id_player receiver_key,
        const game::s_tech_grant_context& tech_grant) {
        int surrender_id = legacy_world::Encode_Player_Slot(surrender_key);
        int receiver_id = legacy_world::Encode_Player_Slot(receiver_key);
        s_player* surrender_plr = &state.players[surrender_id];
        s_player* receiver_plr = &state.players[receiver_id];

        const auto surrender_bit = game::player_bitmap::Only_Slot(surrender_id);
        const auto receiver_bit = game::player_bitmap::Only_Slot(receiver_id);
        for (auto& [star_id, star_record] : state.stars) {
            if ((star_record.visited & surrender_bit).any()) {
                star_record.visited |= receiver_bit;
            }
        }

        for (int16_t i = 0; i < static_cast<int16_t>(state.ship_slots.size()); ++i) {
            if (state.ship_slots[i] == ::game::NO_SHIP) continue;
            s_ship_data* ship = &ship_slots::At(state, i);
            if (factions::Legacy_Code(ship->owner) == (int8_t)surrender_id) {
                ship->owner = factions::From_Legacy((int8_t)receiver_id);
                if (ship->officer_id != game::NO_LEADER) {
                    OFFICER::Deassign_Officer(state, ship->officer_id);
                    ship->officer_id = game::NO_LEADER;
                }
            }
        }

        MAINSCR::Update_Ship_Icons_In_Between_Turns(state);

        for (int i = TECH_APP_ZORTRIUM_ARMOR; i >= 0; --i) {
            if (surrender_plr->tech_applications[i] == TECH_RESEARCH_STATUS_RESEARCHED) {
                if (Player_May_Get_Tech_App(receiver_plr, (int16_t)i,
                        state.rules.strategic_combat_flag != 0, state.rules.xenons_exist != 0)) {
                    Player_Gets_Tech_App(state, receiver_plr, (int16_t)i, tech_grant);
                }
            }
        }

        for (auto& [roster_id, roster_colony] : game::Colonies_In_Slot_Order(state)) {
            s_colony* colony = &roster_colony;
            if (legacy_world::Encode_Player_Slot(colony->owner) == (int8_t)surrender_id) {
                Do_Surrender_Colony(state, roster_id, *colony, receiver_key, receiver_key);
                Compute_Star_Colony_Stuff(state, state.stars.at(state.planets.at(colony->planet_id).star_id));
            }
        }

        int total_spies = BILL::Get_Their_Spy_Number(state, receiver_key, receiver_key);
        for (int i = 0; i < state.player_count; ++i) {
            total_spies += BILL::Get_Their_Spy_Number(state, surrender_key, state.players[i].id);
        }

        if (total_spies > spy::MAX_SPIES_PER_TARGET) {
            total_spies = spy::MAX_SPIES_PER_TARGET;
        }

        BILL::Set_Their_Spy_Number(state, receiver_key, receiver_key, (uint8_t)total_spies);

        receiver_plr->n_freighters += surrender_plr->n_freighters;
        receiver_plr->bc += surrender_plr->bc;
        surrender_plr->surrender_to = legacy_world::Decode_Player_Slot(-1);

        Eliminate_Player(state, surrender_plr);
    }

    static void Produce_Ground_Military(const game::s_game_state& state, s_colony* colony) {
        int16_t infantry_barracks_limit = invasion::Colony_Infantry_Barracks_Limit(state, colony);
        if (infantry_barracks_limit > colony->military[0]) {
            if (colony->buildings[BUILDING_MARINE_BARRACKS] != 0) {
                ++colony->infantry_roundoff;
                if (colony->infantry_roundoff == 5) {
                    colony->infantry_roundoff = 0;
                    ++colony->military[0];
                }
            }
        } else if (infantry_barracks_limit < colony->military[0] &&
            invasion::Colony_Infantry_Limit(state, colony) < colony->military[0]) {
            --colony->military[0];
        }

        int tank_barracks_limit = invasion::Colony_Tank_Barracks_Limit(state, colony);
        if (tank_barracks_limit > colony->military[1]) {
            if (colony->buildings[BUILDING_ARMOR_BARRACKS] != 0) {
                ++colony->tank_roundoff;
                if (colony->tank_roundoff == 5) {
                    colony->tank_roundoff = 0;
                    ++colony->military[1];
                    return;
                }
            }
        } else if (tank_barracks_limit < colony->military[1] &&
            invasion::Colony_Tank_Limit(state, colony) < colony->military[1]) {
            --colony->military[1];
        }
    }

    void __cdecl Produce_Ground_Military(s_colony* colony) {
        Produce_Ground_Military(current_state, colony);
    }

    static void Apply_Colony_Pop_Growth(game::s_game_state& state, game::id_colony colony_id, s_colony* colony);
    static void Apply_Assimilation(game::s_game_state& state, game::id_colony colony_id, s_colony* colony);

    e_colony_population_step Advance_Colony_Population(game::s_game_state& state, game::id_colony colony_id) {
        if (EVENTS::Event_Check_Space_Anomaly(state, colony_id) != 0) return e_colony_population_step::suspended;
        auto* colony = &state.colonies.at(colony_id);
        if (colony->occupation_policy == 4) colony->occupation_policy = 3;
        if (colony->n_turns_existed != -1) ++colony->n_turns_existed;
        if (colony->n_pops == 0) return e_colony_population_step::empty_at_start;

        Apply_Colony_Pop_Growth(state, colony_id, colony);
        Apply_Assimilation(state, colony_id, colony);
        Produce_Ground_Military(state, colony);
        return e_colony_population_step::processed;
    }

    void __cdecl Apply_Colony_Pop_Growth(game::id_colony colony_id, s_colony* colony) {
        Apply_Colony_Pop_Growth(current_state, colony_id, colony);
    }

    static void Apply_Colony_Pop_Growth(game::s_game_state& state, game::id_colony colony_id, s_colony* colony) {
        if (EVENTS::Event_Check_Space_Anomaly(state, colony_id) != 0) {
            return;
        }

        if (colony->n_pops == 0) {
            return;
        }

        if (colony->occupation_policy == 0) {
            int16_t removable_count = 0;
            s_colony_pop* selected_pop = nullptr;
            const uint8_t pop_count = static_cast<uint8_t>(colony->n_pops);

            for (int32_t i = 0; i < pop_count; ++i) {
                s_colony_pop* pop = &colony->pop[i];

                if (COLONY::Colony_Pop_Is_Annihilation_Target(colony, *pop)) {
                    ++removable_count;
                    if (game_random::Random(state, removable_count) == 1) {
                        selected_pop = pop;
                    }
                }
            }

            if (removable_count == 0) {
                colony->occupation_policy = 4;
            } else {
                if (removable_count == 1) {
                    colony->occupation_policy = 4;

                    s_MSG msg = {};
                    msg.msg_type = MSG_TYPE_COLONY;
                    msg.u.colony.planet_id = colony->planet_id;
                    msg.u.colony.subtype = MSG_COLONY_SUBTYPE_GENOCIDE;
                    msg.u.colony.c.assimilation.population_group = selected_pop->group;

                    MSG_QUEUE::Add(state, colony->owner, msg);
                }

                --colony->n_pops;
                *selected_pop = colony->pop[static_cast<uint8_t>(colony->n_pops)];
            }
        }

        if (colony->n_pops == 0) {
            return;
        }

        const int32_t owner_idx = static_cast<int8_t>(legacy_world::Encode_Player_Slot(colony->owner));
        const s_player* const owner_player = &state.players[owner_idx];
        const bool preserve_last_population =
            planet_extinction == 0 || owner_player->objectives != PLAYER_OBJECTIVE_HUMAN;
        int16_t race_counts[COLONY_POP_RACE_COUNT] = {};
        uint8_t protected_race[COLONY_POP_RACE_COUNT] = {};
        bool had_negative_growth = false;

        {
            const uint8_t pop_count = static_cast<uint8_t>(colony->n_pops);
            for (int32_t i = 0; i < pop_count; ++i) {
                const auto group = colony->pop[i].group;
                if (group < std::size(race_counts)) ++race_counts[group];
            }
        }

        if (race_counts[owner_idx] > 0) {
            protected_race[owner_idx] = 1;
        } else {
            int16_t best_race = -1;
            int16_t best_count = 0;

            for (int16_t i = 0; i < state.player_count; ++i) {
                if (best_count < race_counts[i]) {
                    best_race = i;
                    best_count = race_counts[i];
                }
            }

            if (best_race != -1) {
                protected_race[best_race] = 1;
            } else if (race_counts[8] > 0) {
                protected_race[8] = 1;
            } else {
                protected_race[9] = 1;
            }
        }

        for (int32_t race_idx = 0; race_idx < COLONY_POP_RACE_COUNT; ++race_idx) {
            if (race_idx >= state.player_count && race_idx != 8 && race_idx != 9) {
                continue;
            }

            if (colony->pop_growth[race_idx] >= 0) {
                continue;
            }

            had_negative_growth = true;
            colony->pop_roundoff[race_idx] =
                static_cast<int16_t>(colony->pop_roundoff[race_idx] + colony->pop_growth[race_idx]);

            while (colony->pop_roundoff[race_idx] < 0) {
                const int32_t protected_count = static_cast<int32_t>(protected_race[race_idx]);
                if (protected_count > race_counts[race_idx] ||
                    (preserve_last_population && protected_count == race_counts[race_idx])) {
                    colony->pop_roundoff[race_idx] = 0;
                } else {
                    int16_t selected_special = -1;
                    int16_t selected_normal = -1;
                    int16_t special_count = 0;
                    int16_t normal_count = 0;
                    const uint8_t pop_count = static_cast<uint8_t>(colony->n_pops);

                    for (int16_t pop_idx = 0; pop_idx < static_cast<int16_t>(pop_count); ++pop_idx) {
                        const auto pop = colony->pop[pop_idx];
                        if (pop.group != static_cast<uint32_t>(race_idx)) {
                            continue;
                        }

                        if (POP::Is_Farmer(pop)) {
                            ++normal_count;
                            if (game_random::Random(state, normal_count) == 1) {
                                selected_normal = pop_idx;
                            }
                        } else {
                            ++special_count;
                            if (game_random::Random(state, special_count) == 1) {
                                selected_special = pop_idx;
                            }
                        }
                    }

                    const int16_t remove_idx = (special_count > 0) ? selected_special : selected_normal;

                    if (remove_idx == -1) {
                        colony->pop_roundoff[race_idx] = 0;
                        break;
                    }

                    --race_counts[race_idx];
                    --colony->n_pops;
                    colony->pop[remove_idx] = colony->pop[static_cast<uint8_t>(colony->n_pops)];
                    colony->pop_roundoff[race_idx] =
                        static_cast<int16_t>(colony->pop_roundoff[race_idx] + 1000);
                }
            }
        }

        if (had_negative_growth) {
            int16_t food_shortage =
                static_cast<int16_t>(static_cast<uint8_t>(colony->maintenance[0])) -
                colony->production[0];
            food_shortage = static_cast<int16_t>(food_shortage - colony->imports[0]);

            const int16_t industry_shortage =
                static_cast<int16_t>(static_cast<uint8_t>(colony->maintenance[1])) -
                colony->production[1];

            if (food_shortage > 0 || industry_shortage > 0) {
                s_MSG msg = {};
                msg.msg_type = MSG_TYPE_COLONY;
                msg.u.colony.planet_id = colony->planet_id;
                msg.u.colony.subtype = MSG_COLONY_SUBTYPE_STARVATION;

                if (food_shortage > 0) {
                    msg.u.colony.c.starvation.food_shortfall = (int8_t)food_shortage;
                }
                if (industry_shortage > 0) {
                    msg.u.colony.c.starvation.industry_shortfall = (int8_t)industry_shortage;
                }

                MSG_QUEUE::Add(state, colony->owner, msg);
            }
        }

        int16_t player_order[COLONY_POP_RACE_COUNT] = {};

        for (int16_t i = 0; i < state.player_count; ++i) {
            player_order[i] = i;
        }

        {
            const int16_t original_first_player = player_order[0];
            player_order[0] = player_order[owner_idx];
            player_order[owner_idx] = original_first_player;
        }

        RUSS::Shuffle_Sint(state, &player_order[1], static_cast<int16_t>(state.player_count - 1));

        if (state.player_count <= 0) {
            return;
        }

        for (int16_t order_idx = 0; order_idx < state.player_count; ++order_idx) {
            const int16_t race_idx = player_order[order_idx];

            if (colony->pop_growth[race_idx] <= 0) {
                continue;
            }

            colony->pop_roundoff[race_idx] =
                static_cast<int16_t>(colony->pop_roundoff[race_idx] + colony->pop_growth[race_idx]);

            while (colony->pop_roundoff[race_idx] >= 1000) {
                const uint8_t pop_count = static_cast<uint8_t>(colony->n_pops);

                if (COLCALC::Colony_Race_Pop_Limit(state, colony, race_idx) <= static_cast<int16_t>(pop_count)) {
                    colony->pop_roundoff[race_idx] = 999;
                    break;
                }

                int32_t job_class = -1;

                if ((housing_creates_no_farmers == 0 ||
                        colony->producing[0] != COLONY_PRODUCTION_HOUSING) &&
                    colony->food2_per_farmer > new_farmer_food_threshold) {
                    const int32_t food_balance =
                        static_cast<uint8_t>(colony->food2_needed_for_our_empire) -
                        static_cast<int32_t>(colony->production[0]) * 2 +
                        static_cast<uint8_t>(colony->food2_needed_for_assimilated) +
                        static_cast<uint8_t>(colony->food2_needed_for_conquered) +
                        static_cast<uint8_t>(colony->food2_needed_for_natives);

                    if (food_balance > 0) {
                        job_class = 0;
                    } else if (food_balance == 0) {
                        if (state.players[race_idx].traits[TRAIT_EATS_MINERALS] == 0) {
                            job_class = 0;
                        }
                    } else if (food_balance == -1) {
                        if (state.players[race_idx].traits[TRAIT_EATS_MINERALS] == 0 &&
                            state.players[race_idx].traits[TRAIT_CYBERNETIC] == 0) {
                            job_class = 0;
                        }
                    }

                    if (job_class != 0) {
                        if (owner_player->surplus_food < 0) {
                            job_class = 0;
                        } else if (owner_player->surplus_food == 0 && owner_player->traits[TRAIT_EATS_MINERALS] == 0) {
                            bool found_later_owned_colony = false;

                            bool later = false;
                            for (const auto& [id, next] : game::Colonies_In_Slot_Order(state)) {
                                if (id == colony_id) {
                                    later = true;
                                    continue;
                                }
                                if (!later) continue;
                                if (legacy_world::Encode_Player_Slot(next.owner) == legacy_world::Encode_Player_Slot(colony->owner) && next.outpost_flag == 0) {
                                    found_later_owned_colony = true;
                                    break;
                                }
                            }

                            if (found_later_owned_colony) {
                                job_class = 0;
                            }
                        }
                    }
                }

                if (job_class == -1) {
                    const int16_t industry_output = colony->production[1];
                    const int16_t industry_needed = static_cast<uint8_t>(colony->maintenance[1]);

                    if (industry_needed > industry_output) {
                        job_class = 1;
                    } else if (industry_needed == industry_output &&
                        state.players[race_idx].traits[TRAIT_CYBERNETIC] != 0) {
                        const int32_t industry_balance =
                            static_cast<uint8_t>(colony->industry2_needed_for_our_empire) +
                            static_cast<uint8_t>(colony->industry2_needed_for_androids) +
                            static_cast<uint8_t>(colony->industry2_needed_for_assimilated) +
                            static_cast<uint8_t>(colony->industry2_needed_for_conquered);

                        if ((industry_balance & 1) == 0) {
                            job_class = 1;
                        }
                    }
                }

                if (job_class == -1 &&
                    EVENTS::Event_Check_Colony_Researching(state, colony_id) != 0) {
                    job_class = 2;
                }

                if (job_class == -1) {
                    uint32_t job_counts[3] = {};

                    for (int32_t i = 0; i < pop_count; ++i) {
                        const auto profession = colony->pop[i].profession;
                        if (profession < std::size(job_counts)) ++job_counts[profession];
                    }

                    job_class = 1;
                    if (job_counts[1] + job_counts[2] != 0) {
                        job_counts[0] = 0;
                        job_class = RUSS::Get_Weighted_Choice_Int(state, job_counts, 3);
                    }
                }

                colony->pop[pop_count] = {
                    .group = static_cast<uint8_t>(race_idx),
                    .profession = static_cast<POP::e_prof>(job_class),
                    .assigned = true,
                    .original_owner = colony->owner,
                };

                ++colony->n_pops;
                colony->pop_roundoff[race_idx] =
                    static_cast<int16_t>(colony->pop_roundoff[race_idx] - 1000);
            }
        }
    }

    void Apply_All_Colony_Changes(game::s_game_state& state, AIDATA::s_state& ai,
        std::optional<game::id_player> allocation_peer) {
        for (auto& [roster_id, roster_colony] : game::Colonies_In_Slot_Order(state)) {
            auto& colony = roster_colony;
            if (legacy_world::Encode_Player_Slot(colony.owner) != -1 && colony.outpost_flag == 0) {
                switch (Advance_Colony_Population(state, roster_id)) {
                    case e_colony_population_step::suspended: break;
                    case e_colony_population_step::empty_at_start: Ghost_Colony_Stuff(state, roster_id); break;
                    case e_colony_population_step::processed: Apply_Production(state, ai, roster_id, allocation_peer); break;
                }
            }
        }
    }

    bool May_Surrender_Star(const game::s_game_state& state, game::id_star key, game::id_player player, game::id_player recipient) {
        const auto* owner = player_roster::Find(state, player);
        const auto star = state.stars.find(key);
        if (!owner || star == state.stars.end() || !player_roster::Contains(state, recipient)) return false;
        if (player == recipient || !game::Has_Player_Colony(star->second, player.id)) return false;

        const auto home = state.planets.find(owner->home_planet_id);
        if (home != state.planets.end() && home->second.star_id == key) return false;
        const auto& orders = star->second.surrender_to;
        if (orders[recipient.id].Ordered_Recipient() == player || !orders[player.id].Is_None()) return false;
        if (!SHIPMOVE::Star_In_Normal_Range_Of_Player(state, star->second, recipient)) return false;

        return std::ranges::any_of(state.stars, [&](const auto& entry) {
            return entry.first != key && game::Has_Player_Colony(entry.second, player.id);
        });
    }

    static void Do_Surrender_Colony(game::s_game_state& state, game::id_colony colony_id, s_colony& colony,
        game::id_player new_owner_key, game::id_player queued_owner) {
        const auto old_owner = colony.owner;

        // Check for Capitol building and remove it upon surrender
        if (colony.buildings[BUILDING_CAPITOL] != 0) {
            colony.buildings[BUILDING_CAPITOL] = 0;
        }

        colony.owner = new_owner_key;
        colony.auto_building = 0;

        // Update ownership of individual population units.
        for (int i = 0; i < (int)(uint8_t)colony.n_pops; ++i) {
            auto& pop = colony.pop[i];
            if (old_owner != game::NO_PLAYER && pop.original_owner == old_owner) {
                pop.original_owner = colony.owner;
            }
        }

        Do_Colony_Owner_Change_Star_Colony_Stuff(state, colony);
        Colony_Environmental_Stuff(state, colony);
        invasion::Enforce_Population_Limits_At_Colony(state, colony);

        COLBLDG::Clear_Colony_Queue(state, colony_id, queued_owner);
        Recalculate_Colony_And_Player(state, colony_id);

        colony.n_turns_existed = 0;

        // Update the 'visited' bitmask for the star system to reflect the new owner
        state.stars.at(state.planets.at(colony.planet_id).star_id).visited.set(new_owner_key);
    }

    void __cdecl Do_Surrender_Star(int16_t star_idx, game::id_player old_owner_key, game::id_player new_owner_key) {
        Do_Surrender_Star(current_state, game::Star_Key_At_Row(current_state, star_idx), old_owner_key, new_owner_key);
    }

    static void Do_Surrender_Star(game::s_game_state& state, game::id_star star_key, game::id_player old_owner_key, game::id_player new_owner_key) {
        int old_owner = legacy_world::Encode_Player_Slot(old_owner_key);
        int new_owner = legacy_world::Encode_Player_Slot(new_owner_key);
        auto& star = state.stars.at(star_key);

        for (int i = 0; i < 5; ++i) {
            const auto planet_idx = star.orbit_planet_ids[i];
            if (planet_idx != game::NO_PLANET) {
                game::id_colony colony_idx = state.planets.at(planet_idx).colony_id;
                if (colony_idx != game::NO_COLONY) {
                    s_colony& colony = state.colonies.at(colony_idx);
                    if (legacy_world::Encode_Player_Slot(colony.owner) == (int8_t)old_owner) {
                        Do_Surrender_Colony(state, colony_idx, colony, new_owner_key, old_owner_key);
                    }
                }
            }
        }

        // Update ownership bitmasks
        star.has_colony.reset_slot(old_owner);
        star.has_colony.set_slot(new_owner);
        star.visited.set_slot(new_owner);

        Compute_Star_Colony_Stuff(state, star);

        star.colonize_player = factions::From_Legacy(-1);

        if (const auto officer = star.officer_id[old_owner]; officer != game::NO_LEADER) {
            OFFICER::Move_Officer_To_Pool(state, officer);
            star.officer_id[old_owner] = game::NO_LEADER;
        }

        star.surrender_to[old_owner] = game::star_surrender_order::None();
    }

    void __cdecl Give_Player_Field(s_player* player, int field_id, char get_all_flag) {
        Give_Player_Field(current_state, player, field_id, get_all_flag, MOX::Tech_Grant_Context());
    }

    void Give_Player_Field(game::s_game_state& state, s_player* player, int field_id, char get_all_flag, const game::s_tech_grant_context& context) {
        if (player == nullptr || field_id < 0 || field_id >= TECH_FIELD_COUNT) return;
        if (field_id < 75 /* HYPER_ADVANCED_THRESHOLD */) {
            Advance_Player_Field(player, field_id, false);

            bool get_all = (player->traits[TRAIT_CREATIVE] != 0) || (get_all_flag != 0);

            // Certain fields automatically grant all technologies.
            if (field_id >= 22 && field_id <= 57) {
                switch (field_id) {
                    case TECH_FIELD_CHEMISTRY:
                    case TECH_FIELD_NUCLEAR_FISSION:
                    case TECH_FIELD_PHYSICS:
                        get_all = true;
                        break;
                    case 23:
                    case 28:
                    case 29:
                        get_all = true;
                        break;
                    default:
                        break;
                }
            }

            if (get_all) {
                // Creative players or forced breakthrough: get all available technologies in the field
                int16_t* techs = TECHDATA::technology_fields[field_id].tech;
                for (int i = 0; i < 4; ++i) {
                    int16_t tech_id = techs[i];
                    if (tech_id > 0 && player->tech_applications[tech_id] == TECH_RESEARCH_STATUS_AVAILABLE) {
                        Player_Gets_Tech_App(state, player, (int16_t)tech_id, context);
                    }
                }
            } else {
                // Non-Creative: only get the specific technology they were researching
                uint16_t tech_id = static_cast<uint16_t>(static_cast<uint8_t>(player->current_research_application));
                Player_Gets_Tech_App(state, player, (int16_t)tech_id, context);
            }

            if (DESIGN::rebuild_ship_designs_after_field[field_id]) {
                INITSHIP::Init_Ship_Designs(state, player->id);
            }
        } else {
            // Hyper-advanced technology increment
            player->hyper_advanced_tech[field_id - 75]++;
        }
    }

    int32_t __cdecl Colony_Product_Cost(s_colony* colony, game::colony_product product_id) {
        return Colony_Product_Cost(current_state, colony, product_id);
    }

    int32_t Colony_Product_Cost(const game::s_game_state& world, const s_colony* colony, game::colony_product product_id) {
        const auto code = production::Code_Or(product_id);
        if (COLBLDG::Colony_Production_Is_Building(product_id)) {
            int32_t base_cost = TECHDATA::buildings[code].cost;

            switch (code) {
                case BUILDING_BARRIER_SHIELD:
                    if (colony->buildings[BUILDING_FLUX_SHIELD]) {
                        return base_cost - TECHDATA::buildings[BUILDING_FLUX_SHIELD].cost;
                    }
                    if (colony->buildings[BUILDING_RADIATION_SHIELD]) {
                        return base_cost - TECHDATA::buildings[BUILDING_RADIATION_SHIELD].cost;
                    }
                    return base_cost;

                case BUILDING_FLUX_SHIELD:
                    if (colony->buildings[BUILDING_RADIATION_SHIELD]) {
                        return base_cost - TECHDATA::buildings[BUILDING_RADIATION_SHIELD].cost;
                    }
                    return base_cost;

                case BUILDING_STAR_FORTRESS:
                    if (colony->buildings[BUILDING_BATTLESTATION]) {
                        return base_cost - TECHDATA::buildings[BUILDING_BATTLESTATION].cost;
                    }
                    if (colony->buildings[BUILDING_STAR_BASE]) {
                        return base_cost - TECHDATA::buildings[BUILDING_STAR_BASE].cost;
                    }
                    return base_cost;

                case BUILDING_BATTLESTATION:
                    if (colony->buildings[BUILDING_STAR_BASE]) {
                        return base_cost - TECHDATA::buildings[BUILDING_STAR_BASE].cost;
                    }
                    return base_cost;

                case BUILDING_TERRAFORMING: {
                    int32_t n_terraforms = world.planets.at(colony->planet_id).n_terraforms;
                    return base_cost + (n_terraforms * misc_costs.terraforming_step);
                }

                default:
                    return base_cost;
            }
        }

        if (COLBLDG::Colony_Production_Is_Queued_Ship(product_id)) {
            const auto* ship = game::Find_Queued_Ship(world, product_id);
            return ship ? ship->d.cost : 0;
        }

        if (COLBLDG::Colony_Production_Is_Ship_Design(product_id)) {
            int design_index = COLBLDG::Colony_Production_Ship_Design_Index(product_id);
            return world.players.at(colony->owner.id).ship_designs[design_index].cost;
        }

        switch (code) {
            case COLONY_PRODUCTION_OUTPOST_SHIP:
                return Ship_Type_Cost_For_Player(world, SHIP_TYPE_OUTPOST, colony->owner);

            case COLONY_PRODUCTION_COLONY_SHIP:
                return Ship_Type_Cost_For_Player(world, SHIP_TYPE_COLONY, colony->owner);

            case COLONY_PRODUCTION_TRANSPORT_SHIP:
                return Ship_Type_Cost_For_Player(world, SHIP_TYPE_TRANSPORT, colony->owner);

            case COLONY_PRODUCTION_SPY:
                return misc_costs.spy;

            case COLONY_PRODUCTION_FREIGHTERS: {
                int32_t cost = misc_costs.freighters;
                const int8_t government =
                    world.players.at(colony->owner.id).traits[TRAIT_CURRENT_GOVERNMENT];
                if (feudal_affects_freighters != 0 &&
                    (government == GOVERNMENT_FEUDAL ||
                        government == GOVERNMENT_CONFEDERATION)) {
                    DESIGN::Apply_Government_Cost_Reduction(government, &cost);
                }
                return cost;
            }

            case COLONY_PRODUCTION_FARMER:
                return misc_costs.android_farmer;

            case COLONY_PRODUCTION_WORKER:
                return misc_costs.android_worker;

            case COLONY_PRODUCTION_SCIENTIST:
                return misc_costs.android_scientist;

            default:
                return 0;
        }
    }

    void __cdecl Compute_Player_Total_Known_Tech_Cost(s_player* player) {
        player->total_known_tech_cost = 0;

        // Process standard technology fields (0 to 74)
        for (int i = 0; i < 75; ++i) {
            s_tech_field_data& field = TECHDATA::technology_fields[i];

            int divisor = 1;
            int numerator = (player->tech_fields[i] == 3) ? 1 : 0;

            int16_t* techs = field.tech;

            for (int j = 0; j < 4; ++j) {
                int16_t tech_id = techs[j];
                if (tech_id > 0) {
                    divisor++;
                    if (player->tech_applications[tech_id] == TECH_RESEARCH_STATUS_RESEARCHED) {
                        numerator++;
                    }
                }
            }

            player->total_known_tech_cost += (int32_t)((uint32_t)field.cost * (uint32_t)numerator) / divisor;
        }

        // Process hyper-advanced technology fields (75 to 82)
        for (int i = 75; i < TECH_FIELD_COUNT; ++i) {
            uint8_t level = player->hyper_advanced_tech[i - 75];
            if (level > 0) {
                const s_tech_field_data& field = TECHDATA::technology_fields[i];
                player->total_known_tech_cost +=
                    field.cost + (level - 1) * hyper_advanced_cost_increment;
            }
        }
    }

    bool __cdecl Colony_Can_Build_Large_Ships(s_colony* colony) {
        if (colony->buildings[BUILDING_STAR_BASE] != 0 ||
            colony->buildings[BUILDING_BATTLESTATION] != 0 ||
            colony->buildings[BUILDING_STAR_FORTRESS] != 0) {
            return true;
        }
        return false;
    }

    void Check_For_Eliminated_Players(game::s_game_state& state) {
        uint8_t has_colonies[MAX_PLAYERS];
        memset(has_colonies, 0, sizeof(has_colonies));

        // Mark players that currently own at least one colony (excluding outposts)
        for (const auto& [roster_id, roster_colony] : game::Colonies_In_Slot_Order(state)) {
            const auto* colony = &roster_colony;
            if ((uint8_t)legacy_world::Encode_Player_Slot(colony->owner) < MAX_PLAYERS && colony->outpost_flag == 0) {
                has_colonies[(uint8_t)legacy_world::Encode_Player_Slot(colony->owner)] = 1;
            }
        }

        // Check each player to see if they should be eliminated
        for (int i = 0; i < (int)state.player_count; ++i) {
            s_player* player = &state.players[i];

            if (player->eliminated == 0) {
                // If the player has no colonies left, eliminate them from the game
                if (has_colonies[i] == 0) {
                    Eliminate_Player(state, player);
                    EVENTS::Event_Race_Eliminated(state, player->id);
                }

                // Reset the last attacker info for this turn
                player->last_attacker = game::NO_OWNER;
            }
        }
    }

    static bool Star_Has_Asteroid_Or_Gas_Giant(const game::s_game_state& state, game::id_star star);

    static void Delete_Obsolete_Artifical_Planets_Under_Construction(game::s_game_state& state, game::id_star star) {
        if (!Star_Has_Asteroid_Or_Gas_Giant(state, star)) {
            for (int32_t planet_slot = 0; planet_slot < 5; ++planet_slot) {
                const auto planet_idx = state.stars.at(star).orbit_planet_ids[planet_slot];
                if (planet_idx != game::NO_PLANET) {
                    const game::id_colony colony_idx = state.planets.at(planet_idx).colony_id;
                    if (colony_idx != game::NO_COLONY) {
                        COLBLDG::Delete_Prod_From_Colony_Queue(state, colony_idx, BUILDING_ARTIFICIAL_PLANET);
                    }
                }
            }
        }
    }

    void __cdecl Delete_Obsolete_Artifical_Planets_Under_Construction(int16_t star_idx) {
        Delete_Obsolete_Artifical_Planets_Under_Construction(current_state, game::Star_Key_At_Row(current_state, star_idx));
    }

    char* __cdecl Format_Quotient(int32_t numerator, int32_t denominator) {
        int32_t val = numerator;

        if (val < 0) {
            val = (int32_t)(0u - (uint32_t)val);
            tmp_quotient[0] = '-';
        } else {
            tmp_quotient[0] = '+';
        }

        int32_t n_chars = snprintf(&tmp_quotient[1], sizeof(tmp_quotient) - 1, "%d", val / denominator);
        char* fraction_ptr = &tmp_quotient[1] + n_chars;

        int32_t remainder = val % denominator;
        if (remainder != 0) {
            int32_t multiplier = 10;
            int32_t count = 1;
            int32_t scaled_remainder = (int32_t)((uint32_t)remainder * (uint32_t)multiplier);

            while (((scaled_remainder / denominator) * denominator) != scaled_remainder) {
                if (count >= 5) {
                    break;
                }

                multiplier = (int32_t)((uint32_t)multiplier * 10u);
                count++;
                scaled_remainder = (int32_t)((uint32_t)remainder * (uint32_t)multiplier);
            }

            if (multiplier != 0 && n_chars >= 0 && static_cast<size_t>(n_chars) < sizeof(tmp_quotient) - 1) {
                size_t remaining_size = sizeof(tmp_quotient) - 1 - static_cast<size_t>(n_chars);
                snprintf(fraction_ptr, remaining_size, ".%d", scaled_remainder / denominator);
            }
        }

        return tmp_quotient;
    }

    short __cdecl N_Prods_In_Colony_Queue(game::id_colony colony_idx, short item_id) {
        short count = 0;
        for (short i = 0; i < 7; i++) {
            if (game::current_state.colonies.at(colony_idx).producing[i] == item_id) {
                count++;
            }
        }
        return count;
    }

    bool __cdecl Star_Has_Asteroid_Or_Gas_Giant(int16_t star_index) {
        return Star_Has_Asteroid_Or_Gas_Giant(current_state, game::Star_Key_At_Row(current_state, star_index));
    }

    static bool Star_Has_Asteroid_Or_Gas_Giant(const game::s_game_state& state, game::id_star star) {
        bool found = false;

        for (int i = 0; i < 5; ++i) {
            const auto planet_index = state.stars.at(star).orbit_planet_ids[i];

            if (planet_index != game::NO_PLANET) {
                // s_planet_data size is 17 (0x11). planet_type is at offset 0x4.
                int8_t planet_type = state.planets.at(planet_index).planet_type;

                // Checks for specific planet types (likely 1 = Asteroids, 2 = Gas Giant)
                if (planet_type == PLANET_TYPE_ASTEROID || planet_type == PLANET_TYPE_GAS_GIANT) {
                    found = true;
                }
            }
        }

        return found;
    }

    static void Eliminate_Player(game::s_game_state& state, s_player* player) {
        int16_t player_idx = static_cast<int16_t>(player->id.id);

        player->eliminated = 1;

        // Destroy all outposts owned by the eliminated player
        for (auto& [roster_id, roster_colony] : game::Colonies_In_Slot_Order(state)) {
            s_colony* colony = &roster_colony;
            if (legacy_world::Encode_Player_Slot(colony->owner) == player_idx && colony->outpost_flag != 0) {
                BOMB::Destroy_Colony(state, roster_id, -1);
            }
        }

        // Release all leaders hired by the eliminated player
        for (auto& leader : state.leaders) {
            if (player->id != game::NO_PLAYER && leader.employer == player->id) {
                leader.status = -2 /* STATUS_RELEASED? */;
                leader.eta = 0;
                if (leader.type == LEADER_TYPE_SHIP) {
                    if (auto* ship = game::Find_Leader_Ship(state, leader)) ship->officer_id = game::NO_LEADER;
                } else if (const auto star = state.stars.find(leader.star_location);
                    star != state.stars.end() && star->second.officer_id[player_idx] == leader.id) {
                    star->second.officer_id[player_idx] = game::NO_LEADER;
                }
                leader.Clear_Location();
                leader.employer = game::NO_PLAYER;
            }
        }

        // Destroy all ships owned by the eliminated player
        for (int16_t i = 0; i < static_cast<int16_t>(state.ship_slots.size()); ++i) {
            if (state.ship_slots[i] == ::game::NO_SHIP) continue;
            auto& ship = ship_slots::At(state, i);
            if (factions::Legacy_Code(ship.owner) == player_idx) {
                SHIPS::Kill_Ship(state, ship);
            }
        }

        MAINSCR::Update_Ship_Icons_In_Between_Turns(state);

        // Clean up diplomatic relations and spies for/against this player
        for (int i = 0; i < (int)state.player_count; ++i) {
            BILL::Set_Their_Spy_Number(state, player->id, state.players[i].id, 0);
            if (player_idx != i) {
                spy::Bring_Home_Spies_Vs(state, state.players[i].id, player->id);
            }

            // Clear treaties from others towards the eliminated player
            state.players[i].treaty[player_idx] = 0;
            state.players[i].trade_treaty[player_idx] = 0;
            state.players[i].research_treaty[player_idx] = 0;
            state.players[i].tribute_treaty[player_idx] = 0;

            // Clear treaties from the eliminated player towards others
            player->treaty[i] = 0;
            player->trade_treaty[i] = 0;
            player->research_treaty[i] = 0;
            player->tribute_treaty[i] = 0;
        }

        // Reset economic/logistic stats
        player->n_freighters = 0;
        player->bc = 0;
        player->settlers_freighted = 0;

        // Record the date of defeat for the attacker
        if (auto* attacker = player_roster::Find(state, factions::Player(player->last_attacker))) {
            attacker->player_defeated[player_idx] = static_cast<uint16_t>(state.stardate);
        }
    }

    const char* Combatant_Name(const game::s_game_state& world, game::owner_slot owner) {
        if (const auto player = factions::Player(owner); player != game::NO_PLAYER) {
            return world.players[player.id].race_name;
        }
        if (owner.code >= MAX_PLAYERS && owner.code < 15) return MOX::race_names[owner.code + 5];
        return "";
    }

    int16_t __cdecl Colony_Planetary_Shield(s_colony* colony) {
        if (colony->buildings[BUILDING_BARRIER_SHIELD] != 0) {
            return 3;
        }

        if (colony->buildings[BUILDING_FLUX_SHIELD] != 0) {
            return 2;
        }

        if (colony->buildings[BUILDING_RADIATION_SHIELD] != 0) {
            return 1;
        }

        return 0;
    }

    uint8_t __cdecl Colony_Can_Build_Product(s_colony* colony, game::colony_product product) {
        return Colony_Can_Build_Product(current_state, colony, product);
    }

    uint8_t Colony_Can_Build_Product(const game::s_game_state& world, s_colony* colony, game::colony_product product) {
        uint8_t owner = legacy_world::Encode_Player_Slot(colony->owner);
        const auto code = production::Code_Or(product, COLONY_PRODUCTION_QUEUED_SHIP_BASE);

        if (COLBLDG::Colony_Production_Is_Building(product)) {
            if (world.players[owner].tech_applications[TECHDATA::buildings[code].tech_app] == TECH_RESEARCH_STATUS_RESEARCHED &&
                colony->buildings[code] == 0) {
                switch (code) {
                    case BUILDING_ALIEN_CONTROL_CENTER: {
                        if (colony->n_pops > 0) {
                            auto first_player = game::NO_PLAYER;
                            for (int i = 0; i < colony->n_pops; ++i) {
                                if (colony->pop[i].conquered) {
                                    return 1;
                                }
                                const auto player = POP::Group_Player(colony->pop[i]);
                                if (player != game::NO_PLAYER) {
                                    if (first_player == game::NO_PLAYER) {
                                        first_player = player;
                                    } else if (first_player != player) {
                                        uint8_t government =
                                            world.players[owner].traits[TRAIT_CURRENT_GOVERNMENT];
                                        if (government / 2 != GOVERNMENT_UNIFICATION / 2 &&
                                            (government != GOVERNMENT_FEDERATION ||
                                                ignore_mixed_race_penalty[GOVERNMENT_FEDERATION] == 0)) {
                                            return 1;
                                        }
                                    }
                                }
                            }
                        }
                        return 2;
                    }
                    case BUILDING_ARTEMIS_SYSTEM_NET:
                    case BUILDING_DIMENSIONAL_PORTAL: {
                        uint8_t retval = 1;
                        for (int i = 0; i < 5; ++i) {
                            const auto p = world.stars.at(world.planets.at(colony->planet_id).star_id).orbit_planet_ids[i];
                            if (p != game::NO_PLANET) {
                                game::id_colony c = world.planets.at(p).colony_id;
                                if (c != game::NO_COLONY && legacy_world::Encode_Player_Slot(world.colonies.at(c).owner) == owner) {
                                    const auto& sibling = world.colonies.at(c);
                                    if (sibling.buildings[code] != 0 ||
                                        std::ranges::find(sibling.producing, product) != std::end(sibling.producing)) {
                                        retval = 2;
                                    }
                                }
                            }
                        }
                        return retval;
                    }
                    case BUILDING_ATMOSPHERE_RENEWER:
                    case BUILDING_POLLUTION_PROCESSOR: {
                        if (colony->buildings[BUILDING_CORE_WASTE_DUMP] != 0) return 0;
                        return 1;
                    }
                    case BUILDING_CAPITOL: {
                        if (world.players[owner].traits[TRAIT_CURRENT_GOVERNMENT] / 2 == 3) return 0;
                        const auto home_planet_id = world.players[owner].home_planet_id;
                        if (home_planet_id == game::NO_PLANET) return 1;
                        game::id_colony c = world.planets.at(home_planet_id).colony_id;
                        if (world.colonies.at(c).buildings[BUILDING_CAPITOL] != 0) return 0;
                        return 1;
                    }
                    case BUILDING_COLONY_BASE: {
                        bool has_planet_type_3 = false;
                        for (int i = 0; i < 5; ++i) {
                            const auto p = world.stars.at(world.planets.at(colony->planet_id).star_id).orbit_planet_ids[i];
                            if (p != game::NO_PLANET) {
                                if (world.planets.at(p).planet_type == PLANET_TYPE_PLANET) {
                                    has_planet_type_3 = true;
                                    if (world.planets.at(p).colony_id == game::NO_COLONY) {
                                        return 1;
                                    }
                                }
                            }
                        }
                        if (has_planet_type_3) return 2;
                        return 0;
                    }
                    case BUILDING_GAIA_TRANSFORMATION: {
                        if (colony->climate == PLANET_CLIMATE_TERRAN) return 1;
                        return 0;
                    }
                    case BUILDING_CURRENCY_EXCHANGE: {
                        return 0;
                    }
                    case BUILDING_HOLO_SIMULATOR:
                    case BUILDING_PLEASURE_DOME: {
                        if (world.players[owner].traits[TRAIT_CURRENT_GOVERNMENT] / 2 == 3) return 0;
                        return 1;
                    }
                    case BUILDING_GRAVITY_GENERATOR: {
                        if (colony->n_pops > 0) {
                            int8_t gravity = world.planets.at(colony->planet_id).gravity_class;
                            for (int i = 0; i < colony->n_pops; ++i) {
                                const auto player = POP::Group_Player(colony->pop[i]);
                                if (player != game::NO_PLAYER) {
                                    if (gravity == PLANET_GRAVITY_LOW_G) {
                                        if (world.players[player.id].traits[TRAIT_LOW_G_WORLD] == 0) return 1;
                                    } else if (gravity == PLANET_GRAVITY_NORMAL_G) {
                                        if (world.players[player.id].traits[TRAIT_LOW_G_WORLD] != 0) return 1;
                                    } else if (gravity == PLANET_GRAVITY_HEAVY_G) {
                                        if (world.players[player.id].traits[TRAIT_HEAVY_G_WORLD] == 0) return 1;
                                    }
                                }
                            }
                        }
                        return 2;
                    }
                    case BUILDING_RADIATION_SHIELD:
                        if (colony->buildings[BUILDING_FLUX_SHIELD] != 0) return 0;
                        // fallthrough
                    case BUILDING_FLUX_SHIELD:
                        if (colony->buildings[BUILDING_BARRIER_SHIELD] != 0) return 0;
                        return 1;
                    case BUILDING_SOIL_ENRICHMENT: {
                        if ((world.planets.at(colony->planet_id).environmental_alterations & 2) != 0) return 0;
                        if (colony->climate >= PLANET_CLIMATE_DESERT && colony->climate <= PLANET_CLIMATE_GAIA) return 1;
                        return 0;
                    }
                    case BUILDING_STAR_BASE:
                        if (colony->buildings[BUILDING_BATTLESTATION] != 0) return 0;
                        // fallthrough
                    case BUILDING_BATTLESTATION:
                        if (colony->buildings[BUILDING_STAR_FORTRESS] != 0) return 0;
                        return 1;
                    case BUILDING_TERRAFORMING: {
                        if (colony->climate >= PLANET_CLIMATE_BARREN && colony->climate <= PLANET_CLIMATE_ARID) return 1;
                        return 0;
                    }
                    case BUILDING_WEATHER_CONTROLLER: {
                        if (colony->food2_per_farmer == 0) return 2;
                        if (weather_control_climate == PLANET_CLIMATE_RADIATED) {
                            return (colony->climate == PLANET_CLIMATE_RADIATED) ? 2 : 1;
                        }
                        return (uint8_t)colony->climate < weather_control_climate ? 2 : 1;
                    }
                    case BUILDING_ARTIFICIAL_PLANET: {
                        const auto& star = world.stars.at(world.planets.at(colony->planet_id).star_id);
                        return std::ranges::any_of(star.orbit_planet_ids, [&](auto key) {
                            const auto planet = world.planets.find(key);
                            return planet != world.planets.end() && (planet->second.planet_type == PLANET_TYPE_ASTEROID || planet->second.planet_type == PLANET_TYPE_GAS_GIANT);
                        });
                    }
                    default:
                        return 1;
                }
            }
        } else {
            if (COLBLDG::Colony_Production_Is_Ship(product)) {
                if (world.players[owner].ship_range == 0 || world.players[owner].ship_speed == 0) return 0;

                const s_ship_design* ship_design;
                if (COLBLDG::Colony_Production_Is_Queued_Ship(product)) {
                    const auto* ship = game::Find_Queued_Ship(world, product);
                    if (!ship) return 0;
                    ship_design = &ship->d;
                } else {
                    ship_design = &world.players[owner].ship_designs[COLBLDG::Colony_Production_Ship_Design_Index(product)];
                }

                switch (ship_design->ship_type) {
                    case SHIP_TYPE_COMBAT:
                        if (ship_design->size < minimum_orbital_base_ship_class) return 1;
                        if (COLCALC::Colony_Can_Build_Large_Ships(colony)) {
                            if (ship_design->size == 4) {
                                if (world.players[owner].tech_applications[TECH_APP_TITAN_CONSTRUCTION] == TECH_RESEARCH_STATUS_RESEARCHED) return 1;
                                return 0;
                            }
                            if (ship_design->size == 5) {
                                if (world.players[owner].tech_applications[TECH_APP_DOOM_STAR_CONSTRUCTION] == TECH_RESEARCH_STATUS_RESEARCHED) return 1;
                                return 0;
                            }
                            return 1;
                        }
                        return 0;
                    case SHIP_TYPE_COLONY:
                        if (world.players[owner].tech_applications[TECH_APP_COLONY_SHIP] == TECH_RESEARCH_STATUS_RESEARCHED) return 1;
                        return 0;
                    case SHIP_TYPE_TRANSPORT:
                        if (colony->buildings[BUILDING_MARINE_BARRACKS] != 0 && world.players[owner].tech_applications[TECH_APP_TRANSPORT] == TECH_RESEARCH_STATUS_RESEARCHED) return 1;
                        return 0;
                    case SHIP_TYPE_OUTPOST:
                        if (world.players[owner].tech_applications[TECH_APP_OUTPOST_SHIP] == TECH_RESEARCH_STATUS_RESEARCHED) return 1;
                        return 0;
                    default:
                        return 0;
                }
            } else {
                switch (code) {
                    case COLONY_PRODUCTION_AI_UNASSIGNED:
                    case COLONY_PRODUCTION_AI_TRADE_GOODS:
                    case COLONY_PRODUCTION_TRADE_GOODS:
                    case COLONY_PRODUCTION_NONE:
                        return 1;
                    case COLONY_PRODUCTION_SPY:
                        return world.players[owner].tech_applications[TECH_APP_SPY_NETWORK] ==
                            TECH_RESEARCH_STATUS_RESEARCHED;
                    case COLONY_PRODUCTION_FREIGHTERS:
                        if (world.players[owner].tech_applications[TECH_APP_FREIGHTERS] == TECH_RESEARCH_STATUS_RESEARCHED) return 1;
                        return 0;
                    case COLONY_PRODUCTION_SCIENTIST:
                        if (androids_available != 0 ||
                            world.players[owner].tech_applications[TECH_APP_ANDROID_SCIENTISTS] == TECH_RESEARCH_STATUS_RESEARCHED) {
                            return SETTLER::Room_For_Another(world, colony, 8, 0) ? 1 : 2;
                        }
                        return 0;
                    case COLONY_PRODUCTION_WORKER:
                        if (androids_available != 0 ||
                            world.players[owner].tech_applications[TECH_APP_ANDROID_WORKERS] == TECH_RESEARCH_STATUS_RESEARCHED) {
                            return SETTLER::Room_For_Another(world, colony, 8, 0) ? 1 : 2;
                        }
                        return 0;
                    case COLONY_PRODUCTION_FARMER:
                        if (androids_available != 0 ||
                            world.players[owner].tech_applications[TECH_APP_ANDROID_FARMERS] == TECH_RESEARCH_STATUS_RESEARCHED) {
                            return SETTLER::Room_For_Another(world, colony, 8, 0) ? 1 : 2;
                        }
                        return 0;
                    case COLONY_PRODUCTION_HOUSING:
                        return disable_housing == 0;
                    default:
                        return 0;
                }
            }
        }
        return 0;
    }

    /**
     * @brief Identifies systems owned by a player that are eligible for surrender.
     * @param player_idx Index of the player potentially surrendering systems.
     * @param target_player_idx Index of the player the systems would surrender to.
     * @param star_list Output array to store indices of eligible stars.
     * @return Number of eligible systems found.
     */
    static int16_t Get_Possible_Surrender_Systems(const game::s_game_state& state, game::id_player player_key,
        game::id_player target_player_key, int16_t* star_list) {
        int player_idx = legacy_world::Encode_Player_Slot(player_key);
        int target_player_idx = legacy_world::Encode_Player_Slot(target_player_key);
        int16_t result_count = 0;
        int16_t range = state.players[target_player_idx].ship_range;
        int16_t colony_system_count = 0;

        for (int16_t i = 0; i < std::ssize(state.star_order); ++i) {
            const auto star_id = state.star_order[i];
            const auto* star = &state.stars.at(star_id);

            // Check if player has any colony in this system via bitmask
            if (star->has_colony.test_slot(player_idx & 0x1f)) {
                colony_system_count++;

                if (SHIPMOVE::Star_In_Range_Of_Player(state, *star, target_player_key, range)) {
                    bool has_capitol = false;

                    // Check if any colony owned by the surrendering player is their capitol.
                    for (int p = 4; p >= 0; --p) {
                        const auto id = star->orbit_planet_ids[p];
                        if (id != game::NO_PLANET) {
                            const auto colony_idx = state.planets.at(id).colony_id;
                            if (colony_idx != game::NO_COLONY) {
                                const auto* colony = &state.colonies.at(colony_idx);
                                if (legacy_world::Encode_Player_Slot(colony->owner) == (char)player_idx && colony->buildings[BUILDING_CAPITOL] != 0) {
                                    has_capitol = true;
                                    break;
                                }
                            }
                        }
                    }

                    // A player's capitol system is not eligible for surrender.
                    if (!has_capitol) {
                        if (star_list != nullptr) {
                            star_list[result_count] = i;
                        }
                        result_count++;
                    }
                }
            }
        }

        // A player will not surrender if they only have one system remaining
        if (colony_system_count == 1) {
            result_count = 0;
        }

        return result_count;
    }

    int16_t __cdecl Get_Possible_Surrender_Systems(game::id_player player, game::id_player target, int16_t* star_list) {
        return Get_Possible_Surrender_Systems(current_state, player, target, star_list);
    }

    int16_t __cdecl Get_Surrender_System(game::id_player player, game::id_player target, int16_t selection_mode) {
        return Get_Surrender_System(current_state, player, target, selection_mode);
    }

    int16_t Get_Surrender_System(game::s_game_state& state, game::id_player player_key, game::id_player target_player_key, int16_t selection_mode) {
        int player_idx = legacy_world::Encode_Player_Slot(player_key);
        int16_t possible_stars[MAX_STARS];
        s_star_weight star_weights[MAX_STARS];
        int16_t result_star_idx = -1;

        // Populate potential stars to surrender
        int16_t num_stars = Get_Possible_Surrender_Systems(state, player_key, target_player_key, possible_stars);

        if (num_stars != 0) {
            for (int i = 0; i < (int)num_stars; ++i) {
                int16_t star_idx = possible_stars[i];
                star_weights[i].star_idx = star_idx;
                star_weights[i].weight = 0;

                // Calculate weight based on total population of colonies owned by the player in this system
                for (int p = 0; p < 5; ++p) {
                    const auto planet_idx = state.stars.at(game::Star_Key_At_Row(state, star_idx)).orbit_planet_ids[p];
                    if (planet_idx != game::NO_PLANET) {
                        game::id_colony colony_idx = state.planets.at(planet_idx).colony_id;
                        if (colony_idx != game::NO_COLONY && legacy_world::Encode_Player_Slot(state.colonies.at(colony_idx).owner) == player_idx) {
                            star_weights[i].weight += state.colonies.at(colony_idx).n_pops;
                        }
                    }
                }
            }

            // Sort systems by population weight
            qsort(star_weights, (size_t)num_stars, sizeof(s_star_weight), Sort_star_weights);

            int half_count = (num_stars + 1) / 2;
            int chosen_idx;

            if (selection_mode == 0) {
                // Pick from the "bottom" (lower weight) half
                chosen_idx = game_random::Random(state, half_count) - 1;
            } else {
                // Pick from the "top" (higher weight) half
                chosen_idx = num_stars - game_random::Random(state, half_count);
            }

            result_star_idx = star_weights[chosen_idx].star_idx;
        }

        return result_star_idx;
    }

    bool __cdecl Room_For_Another_Dude(s_colony* colony, int race_idx) {
        return SETTLER::Room_For_Another(current_state, colony, (int16_t)race_idx, 0);
    }

    void Compute_Total_Building_Costs(const game::s_game_state& state, int32_t* player_costs) {
        memset(player_costs, 0, MAX_PLAYERS * sizeof(int32_t));

        for (const auto& [id, record] : state.colonies) {
            const auto* colony = &record;

            if (legacy_world::Encode_Player_Slot(colony->owner) != -1 && colony->outpost_flag == 0) {
                for (int b = 0; b < BUILDING_COUNT; ++b) {
                    if (colony->buildings[b] != 0) {
                        player_costs[colony->owner.id] += TECHDATA::buildings[b].cost;
                    }
                }
            }
        }
    }

    int32_t __cdecl Sort_star_weights(const void* a, const void* b) {
        auto lhs = static_cast<const s_star_weight*>(a);
        auto rhs = static_cast<const s_star_weight*>(b);
        return static_cast<int32_t>(lhs->weight) - static_cast<int32_t>(rhs->weight);
    }

    char* __cdecl Load_Colcalc_Strings(char* strings) {
        char* cursor = strings;

        COLCALC::anomaly_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::no_barracks_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::unification_has_no_morale_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::government_morale_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::no_capital_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::mixed_races_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::bonus_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::leader_bonus_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::total_morale_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::morale_summary_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::produced_by_farmers_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::aquatic_bonus_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::native_bonus_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::android_bonus_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::base_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::gravity_penalty_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::conquered_penalty_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::blockaded_penalty_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::morale_bonus_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::morale_penalty_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::government_bonus_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::government_penalty_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::total_food_produced_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::food_summary_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::produced_by_workers_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::used_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::pollution_penalty_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::replicated_to_d_food_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::taxed_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::total_industry_produced_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::industry_summary_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::produced_by_scientists_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::artifacts_bonus_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::intelligence_bonus_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::total_research_produced_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::research_summary_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::taxes_collected_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::special_income_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::trade_goods_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::taxed_from_industry_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::total_income_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::bc_summary_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::starting_command_points_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::d_from_d_star_bases_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::d_from_1_star_base_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::d_from_d_battlestations_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::d_from_1_battlestation_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::d_from_d_fortresses_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::d_from_1_fortress_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::from_warlord_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::from_imperium_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::total_command_points_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::d_from_1_s_ship_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::d_from_d_s_ships_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::d_from_1_noncombat_ship_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::d_from_d_noncombat_ships_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::total_command_point_used_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::total_command_points_used_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::ship_maintenance_costs_msg = cursor;
        cursor += strlen(cursor) + 1;

        COLCALC::command_summary_msg = cursor;
        return cursor + strlen(cursor) + 1;
    }

    void __cdecl Apply_Assimilation(game::id_colony colony_id, s_colony* colony) {
        Apply_Assimilation(current_state, colony_id, colony);
    }

    static void Apply_Assimilation(game::s_game_state& state, game::id_colony colony_id, s_colony* colony) {
        if (EVENTS::Event_Check_Space_Anomaly(state, colony_id) != 0) {
            return;
        }

        if (colony->occupation_policy != 3) {
            return;
        }

        const int32_t colony_owner = static_cast<int8_t>(legacy_world::Encode_Player_Slot(colony->owner));
        const uint8_t pop_count = static_cast<uint8_t>(colony->n_pops);

        uint32_t occupation_points = static_cast<uint8_t>(colony->occupation_points);
        uint32_t assimilation_gain =
            static_cast<uint8_t>(
                COLCALC::assimilation_rate_by_government[static_cast<int8_t>(state.players[colony_owner].traits[TRAIT_CURRENT_GOVERNMENT])]);

        for (s_colony_pop* pop_record_ptr = colony->pop;
             pop_record_ptr < colony->pop + pop_count;
             ++pop_record_ptr) {
            const auto pop_owner = pop_record_ptr->original_owner;

            if (pop_owner.id < MAX_PLAYERS &&
                state.players[pop_owner.id].traits[TRAIT_CURRENT_GOVERNMENT] == GOVERNMENT_FEUDAL) {
                pop_record_ptr->original_owner = colony->owner;
            }
        }

        if (colony->buildings[BUILDING_ALIEN_CONTROL_CENTER] != 0) {
            assimilation_gain = 0x78;
        }

        if (state.players[colony_owner].traits[TRAIT_CHARISMATIC] != 0) {
            assimilation_gain *= 2;
        } else if (state.players[colony_owner].traits[TRAIT_REPULSIVE] != 0) {
            assimilation_gain /= 2;
        }

        occupation_points += assimilation_gain;

        if (occupation_points >= 0xF0) {
            uint32_t conversions_remaining = occupation_points / 0xF0;
            occupation_points %= 0xF0;

            do {
                int16_t candidate_count = 0;
                int16_t chosen_pop_idx = -1;

                for (int16_t pop_idx = 0; pop_idx < pop_count; ++pop_idx) {
                    const auto pop_record = colony->pop[pop_idx];
                    if (pop_record.conquered && POP::Group_Player(pop_record) != game::NO_PLAYER) {
                        ++candidate_count;
                        if (game_random::Random(state, candidate_count) == 1) {
                            chosen_pop_idx = pop_idx;
                        }
                    }
                }

                if (candidate_count != 0) {
                    if (candidate_count == 1) {
                        colony->occupation_policy = 4;

                        s_MSG msg = {};
                        msg.msg_type = MSG_TYPE_COLONY;
                        msg.u.colony.planet_id = colony->planet_id;
                        msg.u.colony.subtype = MSG_COLONY_SUBTYPE_ASSIMILATION;
                        msg.u.colony.c.assimilation.population_group =
                            colony->pop[chosen_pop_idx].group;

                        MSG_QUEUE::Add(state, colony->owner, msg);
                    }

                    s_colony_pop pop_record = colony->pop[chosen_pop_idx];
                    pop_record.conquered = false;
                    pop_record.original_owner = colony->owner;
                    colony->pop[chosen_pop_idx] = pop_record;
                }

                --conversions_remaining;
            } while (conversions_remaining != 0);
        }

        colony->occupation_points = static_cast<char>(occupation_points);
    }

    void __cdecl Apply_Production(game::id_colony colony_id) {
        Apply_Production(current_state, AIDATA::state, colony_id,
            ship_slots::Peer_For_Game_Type(MOX::game_type, MOX::local_player));
    }

    void Apply_Production(game::s_game_state& state, AIDATA::s_state& ai, game::id_colony colony_id,
        std::optional<game::id_player> allocation_peer) {
        const auto it = state.colonies.find(colony_id);
        if (it == state.colonies.end()) return;
        auto* colony = &it->second;
        const int32_t owner_player_idx = static_cast<int32_t>(legacy_world::Encode_Player_Slot(colony->owner));
        s_player& player = state.players[owner_player_idx];

        if (EVENTS::Event_Check_Space_Anomaly(state, colony_id) != 0) {
            return;
        }

        if (colony->producing[0] == COLONY_PRODUCTION_TRADE_GOODS ||
            colony->producing[0] == COLONY_PRODUCTION_AI_TRADE_GOODS ||
            colony->producing[0] == COLONY_PRODUCTION_NONE) {
            // Income for this turn was calculated before legacy autobuild selects a new item.
            Prepare_Production_Item(state, ai, colony_id, colony);
            return;
        }

        int32_t production_pool = (int32_t)colony->production_spent;
        const int32_t current_net_production = std::max(
            (int32_t)colony->production[ECON_INDUSTRY] -
                (int32_t)(uint8_t)colony->maintenance[ECON_INDUSTRY],
            0);
        bool added_turn_production = false;
        bool completed_product = false;
        for (;;) {
            bool removed_existing_pop = false;
            const auto current_product = Prepare_Production_Item(state, ai, colony_id, colony);
            const bool builds_ship = COLBLDG::Colony_Production_Is_Queued_Ship(current_product);
            auto* queued_ship = builds_ship ? game::Find_Queued_Ship(state, current_product) : nullptr;
            if (builds_ship && (!queued_ship || !game::Can_Complete_Queued_Hull(state, *colony, *queued_ship))) {
                production::Cancel_Queue_Order(state, *colony, 0);
                COLONY::Fix_Colony_Queue(*colony);
                continue;
            }

            if (current_product == COLONY_PRODUCTION_HOUSING) {
                if (disable_housing != 0) {
                    colony->producing[0] = COLONY_PRODUCTION_NONE;
                    COLONY::Fix_Colony_Queue(*colony);
                    continue;
                }
                if (!Housing_Is_Useless(state, *colony)) {
                    break;
                }

                colony->just_produced = current_product;
                colony->producing[0] = COLONY_PRODUCTION_NONE;
                COLONY::Fix_Colony_Queue(*colony);
                break;
            }

            if (current_product == COLONY_PRODUCTION_TRADE_GOODS ||
                current_product == COLONY_PRODUCTION_AI_TRADE_GOODS ||
                current_product == COLONY_PRODUCTION_NONE) {
                break;
            }

            if (completed_product && multibuild_nonbuilding_products_only != 0 &&
                !Is_Multibuild_Nonbuilding_Product(current_product)) {
                break;
            }

            if (multibuild == 0) {
                production_pool += current_net_production;
            } else if (!added_turn_production) {
                production_pool += current_net_production;
                added_turn_production = true;
            }

            production_pool += static_cast<int32_t>(colony->bought_outright);
            colony->bought_outright = 0;

            const int32_t product_cost = Colony_Product_Cost(state, colony, current_product);

            if (production_pool >= product_cost) {
                s_MSG build_msg{};
                build_msg.msg_type = MSG_TYPE_COLONY;
                build_msg.u.colony.planet_id = colony->planet_id;
                build_msg.u.colony.subtype = MSG_COLONY_SUBTYPE_PRODUCTION_COMPLETED;
                build_msg.u.colony.c.build.completed_product = game::Production_Notice_Code(state, current_product);
                if (game::Is_Keyed_Ship_Notice(build_msg.u.colony.c.build.completed_product)) {
                    build_msg.u.colony.c.build.built_ship = game::Queued_Ship_Key(current_product);
                }

                if (queued_ship) {
                    auto* ship = queued_ship;

                    if (ship->status == 4) {
                        build_msg.u.colony.c.build.is_refit = 1;
                    } else {
                        const int8_t base_crew_quality =
                            colony->buildings[BUILDING_SPACE_ACADEMY] != 0
                            ? CREW_QUALITY_REGULAR
                            : CREW_QUALITY_GREEN;
                        ship->crew_quality = base_crew_quality;
                        ship->crew_experience =
                            MOX::crew_data[base_crew_quality].experience;

                        if (player.traits[TRAIT_WARLORD] != 0) {
                            ++ship->crew_quality;
                        }
                    }
                }

                if (colony->producing[1] == COLONY_PRODUCTION_NONE) {
                    colony->just_produced = colony->producing[0];
                }

                if (COLBLDG::Colony_Production_Is_Building(current_product)) {
                    ERICNET::Add_Building(state, colony_id, production::Code_Or(current_product));

                    if (colony->producing[1] == COLONY_PRODUCTION_REPEAT) {
                        Recalculate_Colony_And_Player(state, colony_id);
                        if (!Colony_Can_Build_Product(state, colony, current_product)) {
                            colony->producing[0] = COLONY_PRODUCTION_NONE;
                        }
                    } else {
                        colony->producing[0] = COLONY_PRODUCTION_NONE;
                    }

                    if (current_product == BUILDING_TERRAFORMING) {
                        if (!Colony_Can_Build_Product(state, colony, BUILDING_TERRAFORMING)) {
                            COLBLDG::Delete_Prod_From_Colony_Queue(state, colony_id, BUILDING_TERRAFORMING);
                        }
                    } else if (current_product == BUILDING_ARTIFICIAL_PLANET) {
                        Delete_Obsolete_Artifical_Planets_Under_Construction(state, state.planets.at(colony->planet_id).star_id);
                    }
                } else {
                    if (queued_ship) {
                        auto* ship = queued_ship;

                        if (ship->status == 4) {
                            ship->status = 0;
                            ship->d.cost = DESIGN::Calculate_Design(state, colony->owner, &ship->d, nullptr);
                            colony->producing[0] = COLONY_PRODUCTION_NONE;
                        } else if (ship->status == 6) {
                            ship->status = 0;

                            if (colony->producing[1] == COLONY_PRODUCTION_REPEAT) {
                                const auto key =
                                    COLBLDG::Create_Ship(state, colony->owner, 0, colony_id, allocation_peer);

                                if (const auto created_entry = state.ships.find(key); created_entry != state.ships.end()) {
                                    auto* created = &created_entry->second;
                                    created->d = ship->d;
                                    created->status = 6;
                                    colony->producing[0] = game::Queued_Ship_Product(key);
                                } else {
                                    colony->producing[0] = COLONY_PRODUCTION_NONE;
                                }
                            } else {
                                colony->producing[0] = COLONY_PRODUCTION_NONE;
                            }
                        }

                        ship->just_built = 1;
                        auto& star = state.stars.at(ship->position.star_id);
                        star.ignore_combat_ships.reset();

                        if (ship->d.ship_type == SHIP_TYPE_COLONY || ship->d.ship_type == SHIP_TYPE_OUTPOST) {
                            star.ignore_colony_ships.set(factions::Player(ship->owner));
                        }
                    } else {
                        switch (production::Code_Or(current_product)) {
                            case COLONY_PRODUCTION_FREIGHTERS:
                                player.n_freighters = static_cast<int16_t>(player.n_freighters + 5);
                                player.bc += freighters_cash_bonus;
                                break;

                            case COLONY_PRODUCTION_SPY:
                                if (BILL::Add_Their_Spy(state, colony->owner, colony->owner) == 0) {
                                    player.bc += product_cost / 2;
                                    COLBLDG::Delete_Prod_From_Colony_Queue(state, colony_id, COLONY_PRODUCTION_SPY);
                                }
                                break;

                            case COLONY_PRODUCTION_SCIENTIST:
                            case COLONY_PRODUCTION_WORKER:
                            case COLONY_PRODUCTION_FARMER: {
                                bool can_add_pop = true;
                                const int32_t empire_pop_limit =
                                    static_cast<int32_t>(Colony_Race_Pop_Limit(state, colony, 8));
                                const int32_t empire_pop_count =
                                    std::count_if(colony->pop, colony->pop + colony->n_pops, POP::Is_Android);

                                if (empire_pop_limit <= empire_pop_count) {
                                    can_add_pop = false;
                                } else if (!SETTLER::Room_For_Another(state, colony, 8, 0)) {
                                    s_colony_pop* type_9_pop = nullptr;
                                    s_colony_pop* flagged_pop = nullptr;
                                    s_colony_pop* foreign_pop = nullptr;
                                    s_colony_pop* own_pop = nullptr;

                                    s_colony_pop* pop_ptr = &colony->pop[0];
                                    s_colony_pop* pop_end = &colony->pop[static_cast<uint8_t>(colony->n_pops)];

                                    while (pop_ptr < pop_end) {
                                        const auto pop_value = *pop_ptr;

                                        if (POP::Is_Native(pop_value)) {
                                            type_9_pop = pop_ptr;
                                        } else if (!POP::Is_Android(pop_value)) {
                                            if (pop_value.conquered) {
                                                flagged_pop = pop_ptr;
                                            } else if (POP::Group_Player(pop_value) != colony->owner) {
                                                foreign_pop = pop_ptr;
                                            } else {
                                                own_pop = pop_ptr;
                                            }
                                        }

                                        ++pop_ptr;
                                    }

                                    s_colony_pop* selected_pop = type_9_pop;
                                    if (selected_pop == nullptr) {
                                        selected_pop = flagged_pop;
                                    }
                                    if (selected_pop == nullptr) {
                                        selected_pop = foreign_pop;
                                    }
                                    if (selected_pop == nullptr) {
                                        selected_pop = own_pop;
                                    }

                                    if (selected_pop == nullptr) {
                                        can_add_pop = false;
                                    } else {
                                        s_MSG pop_removed_msg{};
                                        pop_removed_msg.msg_type = MSG_TYPE_COLONY;
                                        pop_removed_msg.u.colony.planet_id = colony->planet_id;
                                        pop_removed_msg.u.colony.subtype = MSG_COLONY_SUBTYPE_ANDROID_KILLED_ORGANIC;
                                        pop_removed_msg.u.colony.c.android_killed.race_idx =
                                            static_cast<int8_t>(selected_pop->group);
                                        MSG_QUEUE::Add(state, colony->owner, pop_removed_msg);

                                        const uint8_t last_pop_index =
                                            static_cast<uint8_t>(static_cast<uint8_t>(colony->n_pops) - 1);
                                        colony->n_pops = last_pop_index;
                                        *selected_pop = colony->pop[last_pop_index];
                                        removed_existing_pop = true;
                                    }
                                }

                                if (can_add_pop) {
                                    s_colony_pop new_pop{};
                                    new_pop.assigned = true;
                                    new_pop.group = POP::RACE_ANDROID;
                                    new_pop.original_owner = colony->owner;

                                    if (current_product == COLONY_PRODUCTION_SCIENTIST) {
                                        new_pop.profession = POP::PROF_SCIENTIST;
                                    } else if (current_product == COLONY_PRODUCTION_WORKER) {
                                        new_pop.profession = POP::PROF_WORKER;
                                    } else if (current_product == COLONY_PRODUCTION_FARMER) {
                                        new_pop.profession = POP::PROF_FARMER;
                                    }

                                    colony->pop[static_cast<uint8_t>(colony->n_pops)] = new_pop;
                                    colony->n_pops = static_cast<uint8_t>(colony->n_pops + 1);
                                } else {
                                    s_MSG pop_failed_msg{};
                                    pop_failed_msg.msg_type = MSG_TYPE_COLONY;
                                    pop_failed_msg.u.colony.planet_id = colony->planet_id;
                                    pop_failed_msg.u.colony.subtype = MSG_COLONY_SUBTYPE_NO_ROOM_FOR_ANDROID;
                                    MSG_QUEUE::Add(state, colony->owner, pop_failed_msg);

                                    production_pool += product_cost;
                                }
                                break;
                            }

                            default:
                                break;
                        }

                        if (colony->producing[1] == COLONY_PRODUCTION_REPEAT) {
                            if (removed_existing_pop) {
                                colony->producing[0] = COLONY_PRODUCTION_NONE;
                                colony->producing[1] = COLONY_PRODUCTION_NONE;
                            }
                        } else {
                            colony->producing[0] = COLONY_PRODUCTION_NONE;
                        }
                    }
                }

                production_pool -= product_cost;
                COLONY::Fix_Colony_Queue(*colony);

                if (colony->producing[0] == COLONY_PRODUCTION_NONE &&
                    BUILD_QUEUE::Is_Legacy_Autobuild(colony->auto_building)) {
                    AIBUILD::Player_Colony_Autobuild(&ai, &state, state.rules.game_difficulty, colony_id, colony);
                    build_msg.u.colony.c.build.auto_build_wording = 1;
                }

                build_msg.u.colony.c.build.next_product = game::Production_Notice_Code(state, colony->producing[0]);
                if (game::Is_Keyed_Ship_Notice(build_msg.u.colony.c.build.next_product)) {
                    build_msg.u.colony.c.build.next_ship = game::Queued_Ship_Key(colony->producing[0]);
                }
                MSG_QUEUE::Add(state, colony->owner, build_msg);
                if (multibuild != 0) {
                    if (multibuild_nonbuilding_products_only != 0 &&
                        !Is_Multibuild_Nonbuilding_Product(current_product)) {
                        break;
                    }
                    completed_product = true;
                    continue;
                }
            }

            break;
        }

        if (production_pool >= 0x7FFF) {
            colony->production_spent = 0x7FFF;
            return;
        }

        colony->production_spent = static_cast<int16_t>(production_pool);
    }

    void __cdecl Ghost_Colony_Stuff(game::id_colony colony_id) {
        Ghost_Colony_Stuff(current_state, colony_id);
    }

    static void Ghost_Colony_Stuff(game::s_game_state& state, game::id_colony colony_id) {
        const auto* colony = &state.colonies.at(colony_id);
        int32_t building_idx = 0;
        int32_t surviving_building_count = 0;

        for (building_idx = 0; building_idx < BUILDING_COUNT; ++building_idx) {
            if (colony->buildings[building_idx] != 0) {
                if (game_random::Random(state, 10) == 1) {
                    ERICNET::Remove_Building(state, colony_id, static_cast<int16_t>(building_idx));
                } else {
                    ++surviving_building_count;
                }
            }
        }

        if (surviving_building_count == 0) {
            bool has_incoming_settlers = false;

            for (int32_t player_idx = 0; player_idx < state.player_count; ++player_idx) {
                const auto* player = &state.players[player_idx];

                if (player->settlers_freighted > 0) {
                    for (int32_t settler_idx = 0; settler_idx < player->settlers_freighted; ++settler_idx) {
                        if (player->settlers[settler_idx].destination == colony->planet_id) {
                            has_incoming_settlers = true;
                        }
                    }
                }
            }

            if (zero_colony_lost || !has_incoming_settlers) {
                BOMB::Destroy_Colony(state, colony_id, 3);
            }
        }
    }
} // namespace COLCALC
