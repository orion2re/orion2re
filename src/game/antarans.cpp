#include "pch.h"
#include "game/fleet_movement.h"
#include "game/ship_location_queries.h"

namespace antarans {
    s_antaran_fleet_config fleet_config = {
        .growth_delay = {200, 100, 0},
        .resource_growth = {
            .frequency = 25,
            .offensive_multiplier = {100, 150, 200},
            .defensive_multiplier = {100, 150, 200},
        },
        .attack = {
            .roll_range = 200,
            .minimum_offensive_force_shift = 2,
            .impossible_human_weight_multiplier = 3,
            .lucky_victim_weight_divisor = 3,
        },
        .ship_limit = {
            .offensive = {4, 4, 3, 2, 2},
            .defensive = {0, 0, 3, 2, 7},
        },
        .ship_cost = {2, 5, 12, 30, 75},
        .retirement = {
            {100, {100, 150, 200}},
            {199, {100, 150, 200}},
        },
    };

    namespace {
        int Difficulty_Band(int16_t difficulty) {
            if (difficulty == GAME_DIFFICULTY_HARD) {
                return ANTARAN_DIFFICULTY_HARD;
            }
            if (difficulty == GAME_DIFFICULTY_IMPOSSIBLE) {
                return ANTARAN_DIFFICULTY_IMPOSSIBLE;
            }
            return ANTARAN_DIFFICULTY_NORMAL;
        }

        uint8_t Effective_Ship_Cost(const game::s_antaran_progression& fleet, int ship_class) {
            if (ship_class < 0 || ship_class >= ANTARAN_SHIP_CLASS_COUNT) {
                return 0;
            }
            uint16_t cost = fleet_config.ship_cost[ship_class];
            if (fleet.offensive_titan_built != 0) {
                cost = (uint16_t)((cost * 90) / 100);
            }
            return (uint8_t)cost;
        }

        uint8_t Effective_Ship_Limit(const game::s_antaran_progression& fleet, const uint8_t* limits, int ship_class, bool is_offensive) {
            if (ship_class < 0 || ship_class >= ANTARAN_SHIP_CLASS_COUNT) {
                return 0;
            }
            if (is_offensive &&
                (fleet.offensive_limit_exhausted_mask &
                    (uint8_t)(1u << ship_class)) != 0) {
                return 0;
            }
            return limits[ship_class];
        }
    } // namespace

    int32_t __cdecl Delta_Stardate() {
        return game::current_state.stardate - 35000;
    }

    static uint16_t Antaran_Delay(const game::s_game_state& state) {
        uint8_t level = Starting_Civilization_Level_For_Classic_Rules_(
            state.rules.starting_civilization_level);

        switch (level) {
            case STARTING_CIVILIZATION_LEVEL_PRE_WARP:
                return fleet_config.growth_delay[ANTARAN_CIVILIZATION_PREWARP];
            case STARTING_CIVILIZATION_LEVEL_AVERAGE:
                return fleet_config.growth_delay[ANTARAN_CIVILIZATION_AVERAGE];
            case STARTING_CIVILIZATION_LEVEL_ADVANCED:
            default:
                return fleet_config.growth_delay[ANTARAN_CIVILIZATION_ADVANCED];
        }
    }

    uint16_t __cdecl Antaran_Delay() { return Antaran_Delay(game::current_state); }

    int16_t __cdecl Antarans_Defensive_Resource_Bonus() {
        return (int16_t)fleet_config.resource_growth
            .defensive_multiplier[Difficulty_Band(game::current_state.rules.game_difficulty)];
    }

    int16_t __cdecl Antarans_Offensive_Resource_Bonus() {
        return (int16_t)fleet_config.resource_growth
            .offensive_multiplier[Difficulty_Band(game::current_state.rules.game_difficulty)];
    }

    static int16_t Retirement_Turn(int16_t difficulty, const s_antaran_retirement_policy& policy, int32_t numerator) {
        if (difficulty < GAME_DIFFICULTY_HARD) {
            return (int16_t)policy.normal_turn_limit;
        }
        return (int16_t)(numerator / (int32_t)policy.divisor[Difficulty_Band(difficulty)]);
    }

    int16_t __cdecl No_Small_Ships_After_N_Turns() {
        return Retirement_Turn(game::current_state.rules.game_difficulty, fleet_config.retirement[ANTARAN_RETIREMENT_RAIDER], 12500);
    }

    int16_t __cdecl No_Medium_Ships_After_N_Turns() {
        return Retirement_Turn(game::current_state.rules.game_difficulty, fleet_config.retirement[ANTARAN_RETIREMENT_MARAUDER], 20000);
    }

    int16_t Next_Antaran_Ship_Size(const game::s_antaran_progression& fleet) {
        int16_t result = -1;

        for (int16_t i = HULL_CLASS_COUNT - 1; i >= 0; --i) {
            if (result != -1) {
                break;
            }

            int32_t available = (int32_t)fleet.offensive_ships[i] -
                (int32_t)fleet.offensive_deployed[i];

            if (available > 0) {
                result = i;
            }
        }

        return result;
    }

    bool Antaran_Defensive_Force_At_Maximum(const game::s_antaran_progression& fleet) {
        for (int i = 0; i < ANTARAN_SHIP_CLASS_COUNT; ++i) {
            uint8_t max_val = fleet_config.ship_limit.defensive[i];

            // If a ship type has a maximum threshold specified, check if current count meets it
            if (max_val != 0) {
                if (fleet.defensive_ships[i] < (int16_t)max_val) {
                    return false;
                }
            }
        }
        return true;
    }

    static void Increment_Antaran_Resource_Level(const game::s_game_state& state, game::s_antaran_progression& fleet) {
        int32_t delta_stardate = state.stardate - 35000;
        uint16_t antaran_delay = Antaran_Delay(state);
        int32_t diff_stardate = delta_stardate - (int32_t)antaran_delay;
        uint16_t frequency = fleet_config.resource_growth.frequency;

        if (diff_stardate > 0 && (diff_stardate % frequency == 0)) {
            int32_t intervals = diff_stardate / frequency;
            const auto band = Difficulty_Band(state.rules.game_difficulty);
            int16_t defensive_bonus = (int16_t)fleet_config.resource_growth.defensive_multiplier[band];
            int16_t offensive_bonus = (int16_t)fleet_config.resource_growth.offensive_multiplier[band];

            int16_t defensive_increment =
                (int16_t)((defensive_bonus * intervals + 99) / 100);
            int16_t offensive_increment =
                (int16_t)((offensive_bonus * intervals + 99) / 100);

            fleet.resource_offensive += offensive_increment;

            if (Antaran_Defensive_Force_At_Maximum(fleet)) {
                fleet.resource_offensive += defensive_increment;
            } else {
                fleet.resource_defensive += defensive_increment;
            }
        }
    }

    void Increment_Antaran_Resource_Level(game::s_antaran_progression& fleet) {
        Increment_Antaran_Resource_Level(game::current_state, fleet);
    }

    static void Build_Antaran_Ships(const game::s_game_state& state, game::s_antaran_progression& fleet, bool is_offensive) {
        auto* resources = is_offensive ? &fleet.resource_offensive : &fleet.resource_defensive;
        auto& ships = is_offensive ? fleet.offensive_ships : fleet.defensive_ships;
        const auto& max_ships = is_offensive ? fleet_config.ship_limit.offensive : fleet_config.ship_limit.defensive;
        int32_t stardate_delta = state.stardate - 35000;
        uint16_t antaran_delay = Antaran_Delay(state);
        int32_t time_ref = stardate_delta - (int32_t)antaran_delay;
        const auto difficulty = state.rules.game_difficulty;

        while (true) {
            // Check if we can afford the smallest possible ship
            if (*resources < (short)Effective_Ship_Cost(fleet, ANTARAN_SHIP_RAIDER)) {
                return;
            }

            int32_t chosen_size = -1;
            uint16_t starting_size =
                (state.rules.starting_civilization_level ==
                    STARTING_CIVILIZATION_LEVEL_ADVANCED);

            for (uint16_t size = starting_size; size < ANTARAN_SHIP_CLASS_COUNT; ++size) {
                bool is_allowed_by_time = false;
                if (size == SHIP_SIZE_SMALL) {
                    if (Retirement_Turn(difficulty, fleet_config.retirement[ANTARAN_RETIREMENT_RAIDER], 12500) >= time_ref) {
                        is_allowed_by_time = true;
                    }
                } else if (size == SHIP_SIZE_MEDIUM) {
                    if (Retirement_Turn(difficulty, fleet_config.retirement[ANTARAN_RETIREMENT_MARAUDER], 20000) >= time_ref) {
                        is_allowed_by_time = true;
                    }
                } else {
                    is_allowed_by_time = true;
                }

                if (is_allowed_by_time) {
                    uint8_t cost = Effective_Ship_Cost(fleet, size);
                    uint8_t limit = Effective_Ship_Limit(
                        fleet, max_ships, size, is_offensive);
                    if (cost != 0 && *resources >= (short)cost && limit > ships[size]) {
                        chosen_size = (int32_t)size;
                        break;
                    }
                }
            }

            if (chosen_size == -1) {
                return;
            }

            // Perform construction
            short current_count = ships[chosen_size];
            ships[chosen_size] = current_count + 1;

            // The offensive cap is permanently exhausted when either fleet reaches it.
            if (chosen_size <= SHIP_SIZE_LARGE &&
                fleet_config.ship_limit.offensive[chosen_size] ==
                    current_count + 1) {
                fleet.offensive_limit_exhausted_mask |=
                    (uint8_t)(1u << chosen_size);
            }

            uint8_t cost = Effective_Ship_Cost(fleet, chosen_size);
            *resources = (short)(*resources - cost);

            // Special Titan logic (size 4) on Hard/Impossible difficulty
            if (chosen_size == SHIP_SIZE_TITAN &&
                fleet.offensive_titan_built == 0 &&
                difficulty > GAME_DIFFICULTY_AVERAGE) {
                fleet.offensive_titan_built = 1;
            }
        }
    }

    void Build_Antaran_Ships(game::s_antaran_progression& fleet, bool is_offensive) {
        Build_Antaran_Ships(game::current_state, fleet, is_offensive);
    }

    static game::id_star Choose_Target_Star(game::s_game_state& state, game::id_player player) {
        std::array<game::id_star, MAX_STARS> candidates;
        int16_t count = 0;
        for (const auto star : state.star_order) {
            if (HACCESS::N_Colonies_At_Star(state, star, player)) candidates[count++] = star;
        }

        for (int16_t i = 0; i < count / 2; ++i) {
            const auto first = game_random::Random(state, count) - 1;
            const auto second = game_random::Random(state, count) - 1;
            std::swap(candidates[first], candidates[second]);
        }

        auto target = game::NO_STAR;
        for (int16_t i = 0; i < count; ++i) {
            if (game_random::Random(state, i + 1) == 1) target = candidates[i];
        }
        return target;
    }

    static bool Antarans_Should_Attack(game::s_game_state& state, game::s_antaran_progression& fleet);
    static bool Deploy_Antaran_Ships(game::s_game_state& state, game::id_star target, const s_raid_spawn& spawn);

    void __cdecl Antaran_Invasion_Check() {
        Antaran_Invasion_Check(game::current_state, SHIPS::Live_Nonplayer_Placement());
    }

    void Antaran_Invasion_Check(game::s_game_state& state, const SHIPS::s_nonplayer_placement& placement) {
        const s_raid_spawn spawn{
            .lead = [placement](game::s_game_state& world, game::id_star target, const s_ship_design& design) {
                return SHIPS::Set_Nonplayer_Ship_XY(world, {game::e_star_destination::star, target},
                    NONPLAYER_SHIP_TYPE_ANTARAN, &design, 1, placement);
            },
            .escort = [](game::s_game_state& world, int16_t x, int16_t y, const s_ship_design& design) {
                return SHIPMOVE::Create_Nonplayer_Ship(world, game::owner_slot{NONPLAYER_SHIP_TYPE_ANTARAN}, &design, x, y);
            },
        };
        Antaran_Invasion_Check(state, spawn);
    }

    void Antaran_Invasion_Check(game::s_game_state& state, const s_raid_spawn& spawn) {
        auto& fleet = state.antarans;
        Increment_Antaran_Resource_Level(state, fleet);
        Build_Antaran_Ships(state, fleet, true);
        Build_Antaran_Ships(state, fleet, false);

        if (Antarans_Should_Attack(state, fleet)) {
            fleet.attack_pressure = 0;

            const auto victim = EVENTS::Get_Antaran_Victim(state);
            const auto target = Choose_Target_Star(state, victim);
            if (Deploy_Antaran_Ships(state, target, spawn)) {
                fleet.invasion_stardate = state.stardate;
            }
        }
    }

    int16_t Antaran_Defensive_Force(const game::s_antaran_progression& fleet) {
        int16_t total_force = 0;
        for (int32_t i = 0; i < ANTARAN_SHIP_CLASS_COUNT; ++i) {
            total_force += (int16_t)(fleet.defensive_ships[i] *
                (uint16_t)Effective_Ship_Cost(fleet, i));
        }
        return total_force;
    }

    int16_t Antaran_Total_Resources(const game::s_antaran_progression& fleet) {
        int16_t total_force;

        total_force = Antaran_Defensive_Force(fleet);
        total_force += Antaran_Offensive_Force(fleet);
        total_force += fleet.resource_offensive;
        total_force += fleet.resource_defensive;

        return total_force;
    }

    static bool Deploy_Antaran_Ships(game::s_game_state& state, game::id_star target, const s_raid_spawn& spawn) {
        auto& fleet = state.antarans;
        const game::s_star_destination destination{game::e_star_destination::star, target};
        int16_t x = 0, y = 0;
        for (int ship_count = 0; ship_count < 6; ++ship_count) {
            const auto size_idx = Next_Antaran_Ship_Size(fleet);
            if (size_idx < 0) break;
            if (target == game::NO_STAR) return false;

            s_ship_design design{};
            INITSHIP::Load_Antaran_Ship_Design(state, &design, size_idx);
            const auto ship_key = ship_count == 0 ? spawn.lead(state, target, design) : spawn.escort(state, x, y, design);
            const auto entry = state.ships.find(ship_key);
            if (ship_key == game::NO_SHIP || entry == state.ships.end()) return ship_count > 0;
            auto& ship = entry->second;

            if (ship_count == 0) {
                x = ship.x;
                y = ship.y;
            }

            const game::id_ship ship_list[] = {ship_key};
            fleet.offensive_deployed[size_idx]++;

            s_ship_move_info move_info{};
            SHIPMOVE::Evaluate_Fleet_Move(state, ship_list, destination, &move_info);
            if (move_info.moving != 0 && SHIPMOVE::Order_Fleet_Move(state, ship_list, destination, &move_info)) {
                ship.status = 1;
                ship.position.Set(ships::Location_At(game::e_ship_location::in_flight, destination));
                const auto quality = offensive_crew == e_offensive_crew::elite ? CREW_QUALITY_ELITE : CREW_QUALITY_VETERAN;
                ship.crew_quality = quality;
                ship.crew_experience = MOX::crew_data[quality].experience + 1;
            }
        }

        return true;
    }

    int16_t Antaran_Offensive_Force(const game::s_antaran_progression& fleet) {
        int16_t total_force = 0;

        for (int i = 0; i < ANTARAN_SHIP_CLASS_COUNT; ++i) {
            uint8_t ship_cost = Effective_Ship_Cost(fleet, i);
            int16_t ship_count = fleet.offensive_ships[i];

            total_force += (int16_t)(ship_count * ship_cost);
        }

        return total_force;
    }

    void __cdecl Kill_Antaran_Defensive_Ship(int16_t ship_idx) {
        Kill_Antaran_Defensive_Ship(game::current_state, ship_idx);
    }

    void Kill_Antaran_Defensive_Ship(game::s_game_state& state, int16_t ship_idx) {
        auto& fleet = state.antarans;
        int32_t defensive_count = (int32_t)fleet.defensive_ships[ship_idx] - 1;

        if (defensive_count < 1) {
            defensive_count = 0;
        }

        fleet.defensive_ships[ship_idx] = (int16_t)defensive_count;

        if (fleet.offensive_ships[ship_idx] > 0) {
            int32_t offensive_count = (int32_t)fleet.offensive_ships[ship_idx] - 1;

            if (offensive_count < 1) {
                offensive_count = 0;
            }

            fleet.offensive_ships[ship_idx] = (int16_t)offensive_count;
            fleet.defensive_ships[ship_idx]++;
        }
    }

    void __cdecl Kill_Antaran_Offensive_Ship(int16_t ship_idx) {
        Kill_Antaran_Offensive_Ship(game::current_state, ship_idx);
    }

    void Kill_Antaran_Offensive_Ship(game::s_game_state& state, int16_t ship_idx) {
        auto& ships = state.antarans.offensive_ships;
        int32_t count = (int32_t)ships[ship_idx] - 1;

        if (count < 1) {
            count = 0;
        }

        ships[ship_idx] = (int16_t)count;

        Restock_Antaran_Ship(state, ship_idx);
    }

    void __cdecl Restock_Antaran_Ship(int16_t ship_type_idx) {
        Restock_Antaran_Ship(game::current_state, ship_type_idx);
    }

    void Restock_Antaran_Ship(game::s_game_state& state, int16_t ship_type_idx) {
        auto& deployed = state.antarans.offensive_deployed;
        int32_t count = (int32_t)deployed[ship_type_idx] - 1;

        if (count < 1) {
            count = 0;
        }

        deployed[ship_type_idx] = (int16_t)count;
    }

    static bool Antarans_Should_Attack(game::s_game_state& state, game::s_antaran_progression& fleet) {
        bool should_attack = false;

        int16_t total_resources = Antaran_Total_Resources(fleet);
        int16_t offensive_force = Antaran_Offensive_Force(fleet);

        uint8_t force_shift =
            fleet_config.attack.minimum_offensive_force_shift & 31;
        int64_t required_force =
            (int64_t)offensive_force * ((int64_t)1 << force_shift);
        if (required_force < (int32_t)total_resources) {
            return false;
        }

        bool has_available_offensive_ships = false;
        for (int16_t i = 0; i < ANTARAN_SHIP_CLASS_COUNT && !has_available_offensive_ships; ++i) {
            int32_t available_ships =
                (int32_t)fleet.offensive_ships[i] -
                (int32_t)fleet.offensive_deployed[i];

            if (available_ships > 0) {
                has_available_offensive_ships = true;
            }
        }

        // If Antarans have ships that aren't already deployed elsewhere, build up pressure
        if (has_available_offensive_ships) {
            fleet.attack_pressure++;
        }

        // If there's built-up pressure, perform a random check to decide on the attack
        if (fleet.attack_pressure > 0) {
            int32_t random_val =
                (int32_t)game_random::Random(state, fleet_config.attack.roll_range) - 1;
            if ((int32_t)fleet.attack_pressure + 1 > (int32_t)random_val) {
                should_attack = true;
            }
        }

        return should_attack;
    }

    bool Antarans_Should_Attack(game::s_antaran_progression& fleet) {
        return Antarans_Should_Attack(game::current_state, fleet);
    }
} // namespace antarans
