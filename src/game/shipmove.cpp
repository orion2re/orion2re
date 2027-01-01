#include "pch.h"
#include "player_roster.h"
#include "ship_slots.h"
#include "fleet_movement.h"
#include "msg_queue.h"
#include "ship_ids.h"

#include <unordered_set>
#include <type_traits>

#include "ship_location_queries.h"
#include "legacy_ids.h"

#include "lua/lua_game_ship_identity.h"

namespace SHIPS {
    void __cdecl Clear_Auto_Colonization_Flag(s_ship_data* ship) {
        ship->colonization_target = game::NO_PLANET;
    }
} // namespace SHIPS

namespace SHIPMOVE {
    uint8_t jump_gate_speed_bonus = 3;
    uint16_t warp_interdictor_range = 8100;
    bool jump_gate_pass_nebula = false;

    namespace {
        using t_fleet = std::span<s_ship_data* const>;
        using t_fleet_view = std::span<const s_ship_data* const>;

        const s_star_data* Find_Destination(const game::s_game_state& state, const game::s_star_destination& destination) {
            if (destination.kind == game::e_star_destination::antares && destination.star_id.get() == game::NO_STAR) {
                return &state.antares_destination;
            }
            if (destination.kind != game::e_star_destination::star) return nullptr;
            const auto entry = state.stars.find(destination.star_id.get());
            return entry == state.stars.end() ? nullptr : &entry->second;
        }

        template<class World>
        auto Resolve_Fleet(World& state, std::span<const game::id_ship> keys) {
            using t_ship = std::conditional_t<std::is_const_v<World>, const s_ship_data, s_ship_data>;
            std::vector<t_ship*> ships;
            if (keys.size() > MAX_SHIPS) return ships;
            ships.reserve(keys.size());
            for (const auto key : keys) {
                const auto ship_entry = state.ships.find(key);
                auto* ship = ship_entry == state.ships.end() ? nullptr : &ship_entry->second;
                if (!ship || ship->status == 5) return decltype(ships){};
                ships.push_back(ship);
            }
            return ships;
        }

        bool Ship_Uses_Jump_Gate(const s_ship_data* ship) {
            return (ship->special_device_damage_flags[0] & JUMP_GATE_ROUTE_MASK) != 0;
        }

        bool Ship_Used_Jump_Gate_To(const game::s_game_state& state, const s_ship_data* ship, const game::s_star_destination& destination) {
            return destination.kind == game::e_star_destination::star && ship->prior_jump_gate_stardate == state.stardate &&
                ship->prior_jump_gate_destination != game::NO_STAR &&
                ship->prior_jump_gate_destination == destination.star_id.get();
        }

        void Set_Ship_Uses_Jump_Gate(s_ship_data* ship, bool uses_jump_gate) {
            if (uses_jump_gate) {
                ship->special_device_damage_flags[0] |= JUMP_GATE_ROUTE_MASK;
            } else {
                ship->special_device_damage_flags[0] &= (uint8_t)~JUMP_GATE_ROUTE_MASK;
            }
        }

        bool Ship_Is_In_Same_Moving_Fleet(const s_ship_data* first, const s_ship_data* ship) {
            return SHIPMOVE::Ship_Is_Moving(ship) &&
                ship->owner == first->owner &&
                ship->status == first->status &&
                ship->position == first->position &&
                ship->x == first->x &&
                ship->y == first->y;
        }

        std::vector<s_ship_data*> Moving_Fleet(game::s_game_state& state, const s_ship_data* first) {
            if (!first || !SHIPMOVE::Ship_Is_Moving(first)) return {};
            std::vector<s_ship_data*> ships;
            for (int row = 0; row < static_cast<int16_t>(state.ship_slots.size()) && ships.size() < MAX_SHIPS - 1; ++row) {
                if (state.ship_slots[row] == game::NO_SHIP) continue;
                auto* ship = &ship_slots::At(state, row);
                if (Ship_Is_In_Same_Moving_Fleet(first, ship)) {
                    ships.push_back(ship);
                }
            }
            return ships;
        }

        struct s_move_position {
            game::s_ship_location location;
            int16_t x;
            int16_t y;
        };

        struct s_move_origin {
            s_move_position position;
        };

        game::s_ship_location Movement_Location(const s_ship_data& ship) {
            return ship.position;
        }

        int16_t Destination_At_Location(const game::s_game_state& state, const game::s_ship_location& location) {
            return static_cast<int16_t>(game::Destination_Row(state, ships::Destination(location)));
        }

        s_move_position Movement_Position(const s_ship_data& ship, const s_move_origin* origin) {
            if (origin != nullptr) return origin->position;
            return {Movement_Location(ship), ship.x, ship.y};
        }

        bool Same_Moving_Fleet_At_Positions(const s_ship_data* first, const s_move_position* first_position, const s_ship_data* ship, const s_move_position* position) {
            return Ship_Is_Moving(ship) && ship->owner == first->owner && ship->status == first->status &&
                position->location == first_position->location && position->x == first_position->x && position->y == first_position->y;
        }

        bool Moving_Fleet_List_Is_Complete(const game::s_game_state& state, t_fleet_view ships, const s_move_origin* origin = nullptr) {
            if (ships.empty()) return false;
            const auto* first = ships.front();
            const auto first_position = Movement_Position(*first, origin);
            for (const auto* ship : ships) {
                const auto position = Movement_Position(*ship, origin);
                if (!Same_Moving_Fleet_At_Positions(first, &first_position, ship, &position)) {
                    return false;
                }
            }
            const std::unordered_set<const s_ship_data*> members(ships.begin(), ships.end());
            return !game::Any_Ship(state, [&](const s_ship_data& ship) {
                const auto position = Movement_Position(ship, nullptr);
                return Same_Moving_Fleet_At_Positions(first, &first_position, &ship, &position) && !members.contains(&ship);
            });
        }

        bool Fleet_Uses_Jump_Gate(const game::s_game_state& state, t_fleet_view ships, const game::s_star_destination& destination, const s_move_origin* origin) {
            bool uses_prior_destination = false;
            for (const auto* ship : ships) {
                const auto position = Movement_Position(*ship, origin);
                if (ship->status != 1) {
                    return false;
                }
                if (position.location.kind == game::e_ship_location::in_flight &&
                    ships::Destination(position.location) == destination &&
                    Ship_Uses_Jump_Gate(ship)) {
                    continue;
                }
                if (!Ship_Used_Jump_Gate_To(state, ship, destination)) {
                    return false;
                }
                uses_prior_destination = true;
            }
            return !ships.empty() && (!uses_prior_destination || Moving_Fleet_List_Is_Complete(state, ships, origin));
        }

        s_fleet_warning Fleet_Route_Warning(const s_ship_data* ship, const s_ship_move_info& route) {
            if (!ship || !Ship_Is_Moving(ship)) return {};
            if (!route.moving) return {e_fleet_warning::black_hole};
            const auto delay = static_cast<int16_t>(int(route.turns_left) - uint8_t(ship->turns_left));
            return delay > 0 ? s_fleet_warning{e_fleet_warning::delayed, delay} : s_fleet_warning{};
        }

        bool Confirm_Fleet_Warning(game::s_game& owner, s_fleet_warning warning) {
            if (warning.reason == e_fleet_warning::none) return true;

            if (warning.reason == e_fleet_warning::black_hole) {
                return GENDRAW::Do_Confirmation_Box(owner,
                           "The fleet on course to pass the black hole will have no navigator. "
                           "If this is not remedied the fleet will be lost at the end of the turn. Continue?") != 0;
            }

            const int delay = warning.delay;
            char message[200];
            snprintf(
                message,
                sizeof(message),
                "The fleet without navigator will be delayed by %d turn%s. Continue?",
                delay,
                delay == 1 ? "" : "s");
            return GENDRAW::Do_Confirmation_Box(owner, message) != 0;
        }

        std::vector<s_ship_data> Capture_Fleet(t_fleet_view ships) {
            std::vector<s_ship_data> records;
            records.reserve(ships.size());
            for (const auto* ship : ships) {
                records.push_back(*ship);
            }
            return records;
        }

        bool Fleet_Matches(t_fleet_view ships, std::span<const s_ship_data> records) {
            return std::ranges::equal(ships, records, {}, [](const s_ship_data* ship) -> const s_ship_data& { return *ship; });
        }

        std::vector<s_ship_data*> Resolve_For_Commit(game::s_game_state& world, t_fleet_view ships) {
            std::vector<s_ship_data*> result;
            result.reserve(ships.size());
            for (const auto* ship : ships) result.push_back(&world.ships.at(ship->id));
            return result;
        }

    } // namespace

    /**
     * Reserves available ship slots for Antarans and players based on current production demand.
     */
    void Allocate_New_Ship_Slots(game::s_game_state& world) {
        ship_slots::Allocate_Reservations(world, MOX::local_player, MOX::game_type, world.stardate);
    }

    /**
     * Iterates through all players to refresh their ship ranges,
     * best warp drive technology, and current FTL speed.
     */
    void Update_All_Ship_Ranges(game::s_game_state& state) {
        for (int16_t i = 0; i < state.player_count; ++i) {
            s_player* current_player = &state.players[i];

            Update_Player_Ship_Range(current_player);

            current_player->best_ftl_drive = (char)INITSHIP::Best_Warp_Drive(state, game::owner_slot{static_cast<int>(i)});
            current_player->ship_speed = (uint8_t)INITSHIP::Calc_Player_FTL_Speed(state, current_player->id);
        }
    }

    /**
     * Updates the movement range of the player's ships based on their researched fuel tech tiers.
     * Iterates backwards through fuel tiers 5 down to 1, checking if the required tech is researched.
     */
    void __cdecl Update_Player_Ship_Range(s_player* player) {
        for (int i = FUEL_COUNT - 1; i > FUEL_NO_FUEL_CELLS; --i) {
            int16_t tech_idx = TECHDATA::fuel[i].tech_app_id;

            // Check if the tech application for this fuel tier is fully researched
            if (player->tech_applications[tech_idx] == TECH_RESEARCH_STATUS_RESEARCHED) {
                player->ship_range = TECHDATA::fuel[i].ship_range;
                return;
            }
        }

        // If no fuel upgrades (tiers 1-5) are researched, range is set to 0.
        player->ship_range = 0;
    }

    /**
     * Checks if any star colonized by a specific player is within a given range of the target star.
     * Considers black hole blockages.
     * @param star The target star to check from.
     * @param player_idx Index of the player to check colonies for.
     * @param dist The maximum range (in parsecs, where 1 parsec is roughly 30 pixels).
     */
    static bool Star_In_Range_Of_Player_Aux1(const game::s_game_state& state, const s_star_data* star, game::id_player player,
        int16_t dist, const t_supply_stars* sources) {
        const auto star_position = game::Star_Slot(state, star->id);
        // dist is scaled by 30 pixels per unit (30^2 = 900)
        int32_t dist_sq_limit = (int32_t)dist * dist * 900;

        const auto reaches = [&](const s_star_data* current_star) {
            if (star_position >= 0 && struct_::Read_Bit_Field(current_star->black_hole_blocks, star_position)) return false;
            const int32_t dx = int32_t{star->x} - current_star->x;
            const int32_t dy = int32_t{star->y} - current_star->y;
            return dx * dx + dy * dy <= dist_sq_limit;
        };
        if (sources) return std::ranges::any_of((*sources)[player.id], reaches);
        for (const auto& [key, record] : state.stars) {
            if (record.has_colony.test(player) && reaches(&record)) return true;
        }

        return false;
    }

    /**
     * Checks if a star is in range of a player, considering colonies, direct range, and wormholes.
     * @param star The target star to check.
     * @param player_idx Index of the player.
     * @param dist Maximum range in parsecs.
     * @return True if the star is in range.
     */
    static bool Star_In_Range_Of_Player_Aux2(const game::s_game_state& state, const s_star_data* star, game::id_player player,
        int16_t dist, const t_supply_stars* sources) {
        // Check if player has a colony in this star system
        if (star->has_colony.test(player)) {
            return true;
        }

        // Check range normally
        if (Star_In_Range_Of_Player_Aux1(state, star, player, dist, sources)) {
            return true;
        }

        // Check range via wormhole if the destination star is visited
        const auto exit = state.stars.find(star->wormhole_star_id);
        if (exit != state.stars.end()) {
            const auto* wormhole_star = &exit->second;

            if (wormhole_star->visited.test(player)) {
                if (Star_In_Range_Of_Player_Aux1(state, wormhole_star, player, dist, sources)) {
                    return true;
                }
            }
        }

        return false;
    }

    /**
     * Checks if a star is within the normal ship range of a player.
     * @param star The target star.
     * @param player_idx Index of the player.
     * @return True if in range.
     */
    bool Star_In_Normal_Range_Of_Player(const game::s_game_state& state, const s_star_data& star, game::id_player player) {
        const auto* record = player_roster::Find(state, player);
        return record && Star_In_Range_Of_Player(state, star, player, record->ship_range);
    }

    /**
     * Checks if a star system is within the extended ship range of a player.
     * The extended range is calculated as 150% of the player's standard ship range.
     */
    bool Star_In_Extended_Range_Of_Player(const game::s_game_state& state, const s_star_data& star, game::id_player player) {
        const auto* record = player_roster::Find(state, player);
        return record && Star_In_Range_Of_Player(state, star, player, (record->ship_range * 3 + 1) / 2);
    }

    /**
     * Checks if a star is within the extended range of a player, considering alliances.
     * @param star The target star.
     * @param player_idx Index of the player.
     * @param dist Maximum range in parsecs.
     * @return True if in range for the player or any ally.
     */
    static bool Star_In_Range_With_Sources(const game::s_game_state& state, const s_star_data& star,
        game::id_player player, int16_t dist, const t_supply_stars* sources) {
        const auto* record = player_roster::Find(state, player);
        if (!record) return false;
        if (Star_In_Range_Of_Player_Aux2(state, &star, player, dist, sources)) {
            return true;
        }

        for (uint32_t slot = 0; slot < state.player_count; ++slot) {
            if (slot != player.id && record->treaty[slot] == 2 &&
                Star_In_Range_Of_Player_Aux2(state, &star, game::id_player{slot}, dist, sources)) return true;
        }

        return false;
    }

    bool Star_In_Range_Of_Player(const game::s_game_state& state, const s_star_data& star, game::id_player player, int16_t dist) {
        return Star_In_Range_With_Sources(state, star, player, dist, nullptr);
    }

    s_fuel_range_queries::s_fuel_range_queries(const game::s_game_state& world) : world_(world) {
        for (const auto& [id, star] : world.stars) {
            if (star.has_colony.none()) continue;
            for (uint32_t player = 0; player < sources_.size(); ++player) {
                if (star.has_colony.test_slot(player)) sources_[player].push_back(&star);
            }
        }
    }

    e_fuel_reach s_fuel_range_queries::Reach(const s_star_data& star, game::id_player player) {
        const auto* record = player_roster::Find(world_, player);
        if (!record) return e_fuel_reach::outside;
        auto [entry, inserted] = results_[player.id].try_emplace(star.id, e_fuel_reach::outside);
        if (inserted) {
            const int16_t range = record->ship_range;
            const int16_t extended = (range * 3 + 1) / 2;
            if (Star_In_Range_With_Sources(world_, star, player, extended, &sources_)) {
                entry->second = Star_In_Range_With_Sources(world_, star, player, range, &sources_)
                    ? e_fuel_reach::normal : e_fuel_reach::extended;
            }
        }
        return entry->second;
    }

    /**
     * Returns whether the ship is currently travelling between stars.
     * @param ship Ship record to inspect.
     */
    bool __cdecl Ship_Is_Moving(const s_ship_data* ship) {
        if (ship->status >= 1 && ship->status <= 2) {
            return true;
        }
        return false;
    }

    /**
     * Determines if a ship can receive orders, based on its status and player's communications technology.
     * @param ship The ship to check.
     * @return True if the ship can be ordered.
     */
    bool Can_Order_Ship(const game::s_game_state& state, const s_ship_data& ship) {
        const auto owner = factions::Player(ship.owner);
        const auto* player = player_roster::Find(state, owner);
        if (!player) return false;

        if (ship.status == 0 || ship.status == 2) {
            return true;
        }

        if (ship.status != 1) {
            return false;
        }

        // Check for Hyperspace Communications
        if (player->tech_applications[TECH_APP_HYPERSPACE_COMMUNICATIONS] == TECH_RESEARCH_STATUS_RESEARCHED) {
            return true;
        }

        // Check if player has simpler comms tech and is near a relay
        if (player->tech_applications[TECH_APP_TACHYON_COMMUNICATIONS] == TECH_RESEARCH_STATUS_RESEARCHED ||
            player->tech_applications[TECH_APP_SUB_SPACE_COMMUNICATIONS] == TECH_RESEARCH_STATUS_RESEARCHED) {

            for (const auto& [star_id, record] : state.stars) {
                const auto* star = &record;
                int dist = GEO::Parsecs_Between_Points(star->x, star->y, ship.x, ship.y);

                if (dist <= ship_communication_range.sub_space) {
                    if (star->has_subspace.test(owner)) {
                        return true;
                    }
                    if (dist <= ship_communication_range.tachyon) {
                        if (star->has_tachyon.test(owner)) {
                            return true;
                        }
                    }
                }
            }
        }

        return false;
    }

    /**
     * Returns the ship's travel range, including the extended-range special when present.
     * @param ship Ship record to inspect.
     */
    int16_t Ship_Range(const game::s_game_state& state, const s_ship_data* ship) {
        if (ship->owner.code >= MAX_PLAYERS) {
            return 0xFF;
        }

        int16_t range = state.players.at(factions::Player(ship->owner).id).ship_range;

        if (struct_::Read_Bit_Field(ship->d.special_device_flags, SPECIAL_EXTENDED_FUEL_TANKS)) {
            range = (range * 3 + 1) / 2;
        }

        return range;
    }

    /**
     * Returns the destination star index encoded in the ship's current location field.
     * @param ship Ship record to inspect.
     */
    int16_t Ship_Destination_Star(const game::s_game_state& world, const s_ship_data* ship) {
        return Destination_At_Location(world, Movement_Location(*ship));
    }

    /**
     * Creates a non-player ship in the first available slot and returns its index.
     * @param owner Owner slot to assign.
     * @param design Optional design to copy into the new ship.
     * @param x Initial x-coordinate.
     * @param y Initial y-coordinate.
     */
    game::id_ship Create_Nonplayer_Ship(game::s_game_state& state, game::owner_slot owner,
        const s_ship_design* design, int16_t x, int16_t y, std::optional<game::id_player> allocation_peer) {
        const auto i = ship_slots::First_Available_Reservation(state, game::owner_slot{NONPLAYER_SHIP_TYPE_ANTARAN});
        if (i < 0) return game::NO_SHIP;
        const auto id = ship_slots::Allocate_Key(state, allocation_peer);
        if (id == game::NO_SHIP || !orion2re::lua::game::Advance_Ship_Generation(state, i)) {
            return game::NO_SHIP;
        }

        s_ship_data ship{};
        ship.id = id;
        if (design) ship.d = *design;
        ship.owner = owner;
        ship.d.previous_owner = owner;
        game::s_star_destination destination;
        if (const auto star = game::Find_Star_At_Coordinates(state, x, y)) {
            destination = {game::e_star_destination::star, *star};
        } else if (state.antares_destination.x == x && state.antares_destination.y == y) {
            destination = {game::e_star_destination::antares, game::NO_STAR};
        }
        ship.position = ships::Location_At(game::e_ship_location::at_star, destination);
        ship.x = x;
        ship.y = y;
        ship.officer_id = game::NO_LEADER;
        ship.d.date_of_design = static_cast<uint16_t>(state.stardate);
        ship_slots::Grow(state, i + 1);
        ship_slots::Put(state, i, ship);
        return id;
    }

    static void Make_Ship_Arrive_At_Star(game::s_game_state& state, s_ship_data* ship, game::s_star_destination target);

    /**
     * Advances each moving ship by one turn and finalizes any arrivals.
     */
    void Move_All_Ships_Toward_Stars(game::s_game_state& state, bool reset_just_visited) {
        int8_t unused_navigator_flag;
        int8_t unused_direction;

        if (reset_just_visited) {
            for (auto& [star_id, star] : state.stars) {
                star.just_visited.reset();
            }
        }

        const auto nebulas = GEO::Session_Nebulas_For(state);
        for (int16_t i = 0; i < static_cast<int16_t>(state.ship_slots.size()); ++i) {
            if (state.ship_slots[i] == game::NO_SHIP) continue;
            s_ship_data* ship = &ship_slots::At(state, i);

            if (Ship_Is_Moving(ship)) {
                auto location = Movement_Location(*ship);
                const auto star_idx = Destination_At_Location(state, location);
                if (location.kind == game::e_ship_location::at_star || star_idx < 0 ||
                    (location.target == game::e_ship_target::star && !state.stars.contains(location.star_id))) continue;
                if (location.kind == game::e_ship_location::in_wormhole) {
                    location.kind = game::e_ship_location::in_flight;
                    ship->position = location;
                }
                const auto& destination = game::Destination_Record_At_Row(state, star_idx);
                int16_t star_x = destination.x;
                int16_t star_y = destination.y;

                if (ship->travelling_speed == UINT8_MAX) {
                    ship->x = star_x;
                    ship->y = star_y;
                } else {
                    // ship->x/y are packed fields, so move through aligned locals.
                    int16_t new_x = ship->x;
                    int16_t new_y = ship->y;
                    GEO::Move_Player_1_Turn_To_Star(
                        ship->owner,
                        ship->x,
                        ship->y,
                        destination,
                        (uint16_t)(uint8_t)ship->travelling_speed,
                        &new_x,
                        &new_y,
                        (ship->group_has_navigator == 0 &&
                            (!jump_gate_pass_nebula || !Ship_Uses_Jump_Gate(ship)))
                            ? &unused_navigator_flag
                            : nullptr,
                        &unused_direction, nebulas);
                    ship->x = new_x;
                    ship->y = new_y;
                }

                ship->turns_left--;

                if (ship->x == star_x && ship->y == star_y) {
                    Make_Ship_Arrive_At_Star(state, ship, ships::Destination(location));
                } else {
                    ship->status = 1;
                }
            } else {
                ship->mission = 0;
            }
        }

    }

    static bool Apply_Resolved_Move(game::s_game_state& state, t_fleet ships, game::s_star_destination target, const s_ship_move_info* move_info) {
        if (ships.empty() || !move_info || !Find_Destination(state, target)) return false;
        int8_t move_status = 0;
        auto kind = game::e_ship_location::at_star;
        if (move_info->turns_left != 0) {
            const auto first = Movement_Location(*ships.front());
            const bool already_in_flight = first.kind == game::e_ship_location::in_flight;
            kind = already_in_flight ? game::e_ship_location::in_flight : game::e_ship_location::in_wormhole;
            move_status = already_in_flight ? 1 : 2;
        }
        const bool normal_star = target.kind == game::e_star_destination::star;
        const game::s_ship_location destination{kind, target.star_id.get(),
            normal_star ? game::e_ship_target::star : game::e_ship_target::antares};

        const bool complete_moving_fleet = Moving_Fleet_List_Is_Complete(state, ships);
        for (auto* ship : ships) {

            if (Ship_Used_Jump_Gate_To(state, ship, target) &&
                !complete_moving_fleet) {
                for (int16_t other_ship_idx = 0;
                     other_ship_idx < static_cast<int16_t>(state.ship_slots.size());
                     ++other_ship_idx) {
                    if (state.ship_slots[other_ship_idx] == ::game::NO_SHIP) continue;
                    s_ship_data* other_ship = &ship_slots::At(state, other_ship_idx);
                    if (Ship_Is_In_Same_Moving_Fleet(ship, other_ship) &&
                        Ship_Used_Jump_Gate_To(state, other_ship, target)) {
                        other_ship->prior_jump_gate_destination = game::NO_STAR;
                        other_ship->prior_jump_gate_stardate = 0;
                    }
                }
            }

            if (ship->status == 1 &&
                Ship_Uses_Jump_Gate(ship) &&
                ships::Destination(Movement_Location(*ship)) != target) {
                ship->prior_jump_gate_destination = ship->position.target == game::e_ship_target::star
                    ? ship->position.star_id : game::NO_STAR;
                ship->prior_jump_gate_stardate = state.stardate;
            }
            if (Ship_Used_Jump_Gate_To(state, ship, target)) {
                ship->prior_jump_gate_destination = game::NO_STAR;
                ship->prior_jump_gate_stardate = 0;
            }

            ship->position = destination;
            ship->turns_left = move_info->turns_left;
            ship->group_has_navigator = move_info->has_navigator;
            ship->travelling_speed = move_info->traveling_speed;
            Set_Ship_Uses_Jump_Gate(ship, move_info->has_jumpgate_route != 0);
            ship->status = move_status;

            if (ship->d.ship_type == SHIP_TYPE_COLONY || ship->d.ship_type == SHIP_TYPE_OUTPOST) {
                const auto planet = state.planets.find(ship->colonization_target);
                if (!normal_star || planet == state.planets.end() || planet->second.star_id != target.star_id.get()) {
                    SHIPS::Clear_Auto_Colonization_Flag(ship);
                }
            }

        }
        return true;
    }

    bool Order_Fleet_Move(game::s_game_state& state, std::span<const game::id_ship> ships, game::s_star_destination destination, const s_ship_move_info* result) {
        return Apply_Resolved_Move(state, Resolve_Fleet(state, ships), destination, result);
    }

    static void Apply_Movement_Result(game::s_game_state& state, t_fleet ships, game::s_star_destination destination, const s_ship_move_info& result) {
        if (result.moving) Apply_Resolved_Move(state, ships, destination, &result);
        else for (auto* ship : ships) ship->status = 8;
    }

    static e_fleet_evaluation Evaluate_Ship_Movement(const game::s_game_state& state, t_fleet_view ships, game::s_star_destination destination,
        s_ship_move_info* move_info, const s_move_origin* origin, const game::s_planning_context& context);

    static e_fleet_evaluation Evaluate_Ship_Movement(const game::s_game_state& state, t_fleet_view ships, game::s_star_destination destination,
        s_ship_move_info* move_info, const s_move_origin* origin) {
        return Evaluate_Ship_Movement(state, ships, destination, move_info, origin, EVENTS::Planning_Context_For(state));
    }

    struct s_player_movement_plan {
        std::vector<const s_ship_data*> target;
        std::vector<const s_ship_data*> remainder;
        game::s_star_destination remainder_destination;
        s_ship_move_info target_route{};
        s_ship_move_info remainder_route{};
        s_player_movement_effects effects;
    };

    static e_fleet_evaluation Plan_Player_Movement_Order(const game::s_game_state& world,
        std::span<const game::id_ship> keys, game::s_star_destination destination, s_player_movement_plan& plan) {
        const auto selected = Resolve_Fleet(world, keys);
        if (selected.empty() || world.ship_slots.size() > MAX_SHIPS || !Find_Destination(world, destination)) {
            return e_fleet_evaluation::invalid_input;
        }

        const auto& first = *selected.front();
        // Retain the old extent limit and the selection's first-occurrence order.
        constexpr size_t capacity = MAX_SHIPS - 1;
        std::unordered_set<const s_ship_data*> target_members;
        for (const auto* ship : std::span(selected).first(std::min(selected.size(), capacity))) {
            if (target_members.insert(ship).second) plan.target.push_back(ship);
        }

        if (Ship_Is_Moving(&first)) {
            for (int row = 0; row < std::ssize(world.ship_slots) && plan.remainder.size() < capacity; ++row) {
                if (world.ship_slots[row] == game::NO_SHIP) continue;
                const auto* ship = &ship_slots::At(world, row);
                if (ship->id != game::NO_SHIP && Ship_Is_In_Same_Moving_Fleet(&first, ship) && !target_members.contains(ship)) {
                    plan.remainder.push_back(ship);
                }
            }
        }

        const s_ship_data* target_baseline = nullptr;
        for (int row = 0; row < std::ssize(world.ship_slots) && plan.target.size() < capacity; ++row) {
            if (world.ship_slots[row] == game::NO_SHIP) continue;
            const auto* ship = &ship_slots::At(world, row);
            if (ship->id != game::NO_SHIP && !target_members.contains(ship) &&
                Ship_Is_Moving(ship) &&
                ship->owner == first.owner &&
                ship->status == first.status &&
                ship->x == first.x &&
                ship->y == first.y &&
                ships::Destination(Movement_Location(*ship)) == destination) {
                if (!target_baseline) target_baseline = ship;
                target_members.insert(ship);
                plan.target.push_back(ship);
            }
        }
        std::erase_if(plan.remainder, [&](const auto* ship) { return target_members.contains(ship); });

        plan.effects.destination_count = static_cast<uint16_t>(plan.target.size());
        plan.effects.remainder_count = static_cast<uint16_t>(plan.remainder.size());
        const auto evaluation = Evaluate_Ship_Movement(world, plan.target, destination, &plan.target_route, nullptr);
        if (evaluation != e_fleet_evaluation::can_move) return evaluation;

        if (!plan.remainder.empty()) {
            const auto* baseline = plan.remainder.front();
            plan.remainder_destination = ships::Destination(Movement_Location(*baseline));
            Evaluate_Ship_Movement(world, plan.remainder, plan.remainder_destination, &plan.remainder_route, nullptr);
            plan.effects.remainder_warning = Fleet_Route_Warning(baseline, plan.remainder_route);
        }
        plan.effects.destination_warning = Fleet_Route_Warning(target_baseline, plan.target_route);
        return evaluation;
    }

    e_fleet_evaluation Preview_Player_Movement_Order(const game::s_game_state& world,
        std::span<const game::id_ship> keys, game::s_star_destination destination,
        s_ship_move_info& route, s_player_movement_effects& effects) {
        s_player_movement_plan plan;
        const auto evaluation = Plan_Player_Movement_Order(world, keys, destination, plan);
        route = plan.target_route;
        effects = plan.effects;
        return evaluation;
    }

    e_fleet_order_result Apply_Player_Movement_Order(game::s_game& owner, std::span<const game::id_ship> keys,
        game::s_star_destination destination, s_ship_move_info& route) {
        auto& world = owner.world;
        using result = e_fleet_order_result;
        s_player_movement_plan plan;
        const auto evaluation = Plan_Player_Movement_Order(world, keys, destination, plan);
        if (evaluation == e_fleet_evaluation::invalid_input) return result::invalid_input;
        if (evaluation == e_fleet_evaluation::blocked) return result::blocked;

        const auto target_warning = plan.effects.destination_warning;
        const auto remainder_warning = plan.effects.remainder_warning;
        if (target_warning.reason != e_fleet_warning::none || remainder_warning.reason != e_fleet_warning::none) {
            const std::vector<game::id_ship> selection(keys.begin(), keys.end());
            const auto target_before = Capture_Fleet(plan.target);
            const auto remainder_before = Capture_Fleet(plan.remainder);
            const auto date = world.stardate;
            if (!Confirm_Fleet_Warning(owner, target_warning) || !Confirm_Fleet_Warning(owner, remainder_warning)) {
                return result::declined;
            }

            // The dialog can pump updates. Rebuild membership and routes without using old pointers.
            s_player_movement_plan refreshed;
            if (world.stardate != date || Plan_Player_Movement_Order(world, selection, destination, refreshed) != e_fleet_evaluation::can_move ||
                refreshed.target_route != plan.target_route || refreshed.remainder_route != plan.remainder_route ||
                refreshed.remainder_destination != plan.remainder_destination || refreshed.effects != plan.effects ||
                !Fleet_Matches(refreshed.target, target_before) || !Fleet_Matches(refreshed.remainder, remainder_before)) {
                return result::changed;
            }
            plan = std::move(refreshed);
        }

        const auto target = Resolve_For_Commit(world, plan.target);
        const auto remainder = Resolve_For_Commit(world, plan.remainder);
        if (!Apply_Resolved_Move(world, target, destination, &plan.target_route)) return result::invalid_input;
        Apply_Movement_Result(world, remainder, plan.remainder_destination, plan.remainder_route);
        route = plan.target_route;
        return result::applied;
    }

    /**
     * Clears the just_built flag on AI-controlled ships.
     */
    void Unmark_Just_Built_AI_Ships(game::s_game_state& state) {
        int32_t num_ships = static_cast<int16_t>(state.ship_slots.size());

        for (int16_t i = 0; i < num_ships; ++i) {
            if (state.ship_slots[i] == game::NO_SHIP) continue;
            s_ship_data& ship = ship_slots::At(state, i);

            // AI players (owner 0-7) who aren't the primary human player
            // have their just_built flag cleared.
            if (ship.owner.code < MAX_PLAYERS && state.players.at(factions::Player(ship.owner).id).objectives != PLAYER_OBJECTIVE_HUMAN) {
                ship.just_built = 0;
            }
        }
    }

    bool Stop_Ship_Transit(const game::s_game_state& state, s_ship_data* ship, game::s_star_destination destination) {
        auto location = game::NO_SHIP_LOCATION;
        if (destination.kind != game::e_star_destination::none) {
            if (!Find_Destination(state, destination)) return false;
            location = {game::e_ship_location::at_star, destination.star_id.get(),
                destination.kind == game::e_star_destination::star ? game::e_ship_target::star : game::e_ship_target::antares};
        }
        ship->position = location;
        ship->status = 0;
        return true;
    }

    /** Finalizes arrival, including coordinates, visibility and mission effects. */
    static void Make_Ship_Arrive_At_Star(game::s_game_state& state, s_ship_data* ship, game::s_star_destination target) {
        if (!Stop_Ship_Transit(state, ship, target)) return;
        Set_Ship_Uses_Jump_Gate(ship, false);
        ship->prior_jump_gate_destination = game::NO_STAR;
        ship->prior_jump_gate_stardate = 0;
        auto& destination = target.kind == game::e_star_destination::antares
            ? state.antares_destination : state.stars.at(target.star_id.get());
        ship->x = destination.x;
        ship->y = destination.y;
        ship->mission = 0;

        destination.ignore_combat_ships.reset();

        int8_t owner = ship->owner.code;
        const auto player = factions::Player(ship->owner);

        if (player != game::NO_PLAYER) {
            // Check for Orion discovery
            if (destination.system_special == SYSTEM_SPECIAL_ORION_STAR && destination.visited.none()) {
                EVENTS::Event_Orion_Discovered(state, player);
            }

            // Update colony ship arrival flags
            if (ship->d.ship_type == SHIP_TYPE_COLONY || ship->d.ship_type == SHIP_TYPE_OUTPOST) {
                destination.ignore_colony_ships.reset(player);
            }

            // Mark system as visited by player
            if (!destination.visited.test(player)) {
                destination.visited.set(player);
                destination.just_visited.set(player);
            }
        } else if (owner == 13 /* Monster/Antaran */) {
            ship->d.date_of_design = 0;
        }

        if (owner < MAX_PLAYERS) {
            state.report_progress.something_interesting_happened[owner] = 1;

            if (state.players[owner].objectives == PLAYER_OBJECTIVE_HUMAN) {
                destination.not_used3 = 0;
            }
        }
    }

    static int32_t Phase_Shifter_Speed(int32_t base_speed) {
        const auto [numerator, denominator] = phase_shifter_speed_multiplier;
        if (base_speed <= 0 || numerator == denominator) {
            return base_speed;
        }
        if (numerator <= 0) {
            return 0;
        }
        // UINT8_MAX is reserved for instantaneous travel routes.
        return std::clamp(base_speed * numerator / denominator, 1, UINT8_MAX - 1);
    }

    int32_t Effective_FTL_Speed(const game::s_game_state& world, game::owner_slot owner, int16_t drive, bool has_phase_shifter) {
        if (drive <= DRIVE_NO_DRIVE || drive >= DRIVE_COUNT) {
            return 0;
        }
        const int32_t base_speed = factions::Player(owner) != game::NO_PLAYER
            ? INITSHIP::Get_FTL_Speed(world, owner, drive)
            : TECHDATA::drives[drive].warp_speed;
        return has_phase_shifter ? Phase_Shifter_Speed(base_speed) : base_speed;
    }

    /**
     * Evaluates whether the listed ships can move to the target star and fills out move_info.
     * @param ship_list Sentinel-terminated ship index list.
     * @param target_star_idx Destination star index.
     * @param move_info Output movement analysis record.
     */
    static e_fleet_evaluation Evaluate_Ship_Movement(const game::s_game_state& state, t_fleet_view ships, game::s_star_destination destination,
        s_ship_move_info* move_info, const s_move_origin* origin, const game::s_planning_context& context) {
        if (!move_info) return e_fleet_evaluation::invalid_input;
        *move_info = {};
        const auto* target_star = Find_Destination(state, destination);
        if (ships.empty() || !target_star) return e_fleet_evaluation::invalid_input;
        const bool to_antares = destination.kind == game::e_star_destination::antares;
        const auto target_star_idx = game::Destination_Row(state, destination);
        int16_t start_x = 0;
        int16_t start_y = 0;
        int32_t navigator_bonus = 0;
        int32_t min_range = 30000;
        int8_t have_start_position = 0;
        bool any_phase_shifter = false;
        bool all_phase_shifters = true;
        int8_t player_idx;
        int32_t ship_speed;

        const auto* first = ships.front();
        const auto first_position = Movement_Position(*first, origin);
        player_idx = first->owner.code;
        const auto player = factions::Player(first->owner);

        if (player_idx < MAX_PLAYERS) {
            const s_ship_data* first_ship = first;
            if (first_ship->status == 1) {
                uint8_t departure_speed = first_ship->travelling_speed;
                departure_speed -= (uint8_t)first_ship->group_has_navigator;
                if (Ship_Uses_Jump_Gate(first_ship)) {
                    departure_speed -= jump_gate_speed_bonus;
                }
                ship_speed = departure_speed;
            } else {
                ship_speed = (uint8_t)state.players[player_idx].ship_speed;
            }
        } else {
            ship_speed = 1;
        }

        if (!to_antares && player_idx < MAX_PLAYERS) {
            if (state.players[player_idx].traits[TRAIT_TRANS_DIMENSIONAL] == 0) {
                if (context.hyperspace_flux &&
                    first->status != 1) {
                    move_info->hyperspace_flux = 1;
                    return e_fleet_evaluation::blocked;
                }
            }
        }

        for (auto* ship : ships) {
            int16_t range = SHIPMOVE::Ship_Range(state, ship);
            bool has_phase_shifter = struct_::Read_Bit_Field(ship->d.special_device_flags, SPECIAL_PHASE_SHIFTER) != 0;
            any_phase_shifter |= has_phase_shifter;
            all_phase_shifters &= has_phase_shifter;

            if (const auto captain = game::Arrived_Captain(state, *ship); captain != game::NO_LEADER) {
                const auto& leader = state.leaders.at(captain.id);
                int32_t bonus = 0;
                if ((leader.special_skills & LEADER_SHIP_SKILL_NAVIGATOR2) != 0) {
                    bonus = (OFFICER::Owned_Officer_Level(state, captain) / 3) + 1;
                } else if ((leader.special_skills & LEADER_SHIP_SKILL_NAVIGATOR) != 0) {
                    bonus = (OFFICER::Owned_Officer_Level(state, captain) / 4) + 1;
                }
                if (navigator_bonus < bonus) {
                    navigator_bonus = bonus;
                }
            }

            if (have_start_position == 0) {
                have_start_position = 1;
                start_x = first_position.x;
                start_y = first_position.y;
            }

            if (range < min_range) {
                min_range = range;
            }
        }

        // In-flight player fleets already include the multiplier in their departure speed.
        bool phase_speed_modified = any_phase_shifter &&
            phase_shifter_speed_multiplier.numerator != phase_shifter_speed_multiplier.denominator;
        bool scale_phase_speed = phase_speed_modified &&
            (first->status != 1 || player_idx >= MAX_PLAYERS);
        if (scale_phase_speed) {
            const int32_t phase_speed = Phase_Shifter_Speed(ship_speed);
            ship_speed = all_phase_shifters ? phase_speed : std::min(ship_speed, phase_speed);
        }

        const auto start_key = game::Find_Star_At_Coordinates(state, start_x, start_y);
        const int16_t start_star_id = start_key ? game::Star_Slot(state, *start_key)
            : state.antares_destination.x == start_x && state.antares_destination.y == start_y ? game::ANTARES_POSITION : -1;
        auto* start_star = start_star_id >= 0
            ? &game::Destination_Record_At_Row(state, start_star_id) : nullptr;
        bool continuing_existing_route = first->status == 1 &&
            first_position.location.kind == game::e_ship_location::in_flight &&
            ships::Destination(first_position.location) == destination;
        bool continuing_jump_gate_route = Fleet_Uses_Jump_Gate(state, ships, destination, origin);

        // Dimensional Portal logic for Antares
        if (to_antares && start_star) {
            if (start_star->has_dimensional_portal.test_slot(player_idx & 0x1F)) {
                move_info->turns_left = 1;
                move_info->moving = 1;
                move_info->traveling_speed = UINT8_MAX;
                return e_fleet_evaluation::can_move;
            }
        }

        if (player != game::NO_PLAYER) {
            if (!SHIPMOVE::Star_In_Range_Of_Player(state, *target_star, player, (int16_t)min_range)) {
                const auto closest_star = to_antares || target_star_idx < 0 ? game::NO_STAR
                    : COMBFIND::Closest_Other_Colony_Star(state, player, destination.star_id.get());
                if (closest_star != game::NO_STAR) {
                    const auto& closest = state.stars.at(closest_star);
                    move_info->parsecs = static_cast<uint8_t>(GEO::Parsecs_Between_Points(closest.x, closest.y, target_star->x, target_star->y));
                }
                move_info->out_of_range = 1;
            }

            if (start_star) {
                if (!to_antares && start_star->wormhole_star_id == destination.star_id.get()) {
                    move_info->uses_wormhole = 1;
                }

                if ((start_star->has_stargate.test_slot(player_idx & 0x1F)) &&
                    (target_star->has_stargate.test_slot(player_idx & 0x1F))) {
                    move_info->has_stargate_route = 1;
                }

                if ((start_star->has_jumpgate.test_slot(player_idx & 0x1F)) &&
                    (target_star->has_jumpgate.test_slot(player_idx & 0x1F))) {
                    move_info->has_jumpgate_route = 1;
                }

                if (!to_antares && target_star_idx >= 0 && struct_::Read_Bit_Field(start_star->black_hole_blocks, target_star_idx)) {
                    if (navigator_bonus == 0 && move_info->uses_wormhole == 0) {
                        if (move_info->has_stargate_route == 0 && move_info->has_jumpgate_route == 0) {
                            move_info->blackhole_blocks = 1;
                        }
                    }
                }
            } else {
                if (continuing_jump_gate_route) {
                    move_info->has_jumpgate_route = 1;
                }
                if (GEO::Black_Hole_Blocks_Points(state, start_x, start_y, target_star->x, target_star->y)) {
                    move_info->blackhole_blocks = 1;
                }
            }
        }

        int32_t base_speed = ship_speed + navigator_bonus;
        if (move_info->has_stargate_route == 0 && move_info->uses_wormhole == 0) {
            if (ship_speed <= 0) {
                move_info->immobile = 1;
            } else {
                int16_t cur_x = start_x;
                int16_t cur_y = start_y;
                uint8_t turn_count = 0;
                if (move_info->has_jumpgate_route != 0) {
                    base_speed += jump_gate_speed_bonus;
                }
                if (phase_speed_modified) {
                    // UINT8_MAX is reserved for instantaneous travel routes.
                    base_speed = std::min(base_speed, int32_t{UINT8_MAX - 1});
                }

                while (cur_x != target_star->x || cur_y != target_star->y) {
                    int8_t unused_direction;
                    int8_t unused_navigator_flag;
                    turn_count++;
                    GEO::Move_Player_1_Turn_To_Star(
                        first->owner,
                        cur_x,
                        cur_y,
                        *target_star,
                        (int16_t)base_speed,
                        &cur_x,
                        &cur_y,
                        (navigator_bonus == 0 &&
                            (!jump_gate_pass_nebula || move_info->has_jumpgate_route == 0))
                            ? &unused_navigator_flag
                            : nullptr,
                        &unused_direction, context.nebulas);
                }
                move_info->turns_left = turn_count;
            }
        } else {
            move_info->turns_left = 0;
            if (game::Destination_At_Row(state, start_star_id) != destination) {
                move_info->turns_left = 1;
            }
        }

        move_info->has_navigator = (int8_t)navigator_bonus;

        // Final validation
        if ((move_info->blackhole_blocks != 0 &&
                move_info->has_jumpgate_route == 0 &&
                move_info->has_stargate_route == 0 &&
                navigator_bonus <= 0) ||
            (move_info->out_of_range != 0 && !continuing_existing_route) ||
            (ship_speed == 0 &&
                !continuing_existing_route &&
                (target_star->x != start_x || target_star->y != start_y))) {
            move_info->turns_left = -1;
            move_info->moving = 0;
            return e_fleet_evaluation::blocked;
        }

        if (move_info->has_stargate_route == 0 && move_info->uses_wormhole == 0) {
            move_info->moving = 1;
            move_info->traveling_speed = (uint8_t)base_speed;
        } else {
            move_info->traveling_speed = UINT8_MAX;
            move_info->moving = 1;
        }
        return e_fleet_evaluation::can_move;
    }

    e_fleet_evaluation Evaluate_Fleet_Move(game::s_game_state& state, std::span<const game::id_ship> keys, game::s_star_destination destination,
        s_ship_move_info* result, std::optional<game::id_star> origin) {
        return Evaluate_Fleet_Move(state, keys, destination, result, EVENTS::Planning_Context_For(state), origin);
    }

    e_fleet_evaluation Evaluate_Fleet_Move(game::s_game_state& state, std::span<const game::id_ship> keys, game::s_star_destination destination,
        s_ship_move_info* result, std::optional<game::id_star> origin, std::span<const s_nebula> nebulas) {
        auto context = EVENTS::Planning_Context_For(state);
        context.nebulas = nebulas;
        return Evaluate_Fleet_Move(state, keys, destination, result, context, origin);
    }

    e_fleet_evaluation Evaluate_Fleet_Move(game::s_game_state& state, std::span<const game::id_ship> keys, game::s_star_destination destination,
        s_ship_move_info* result, const game::s_planning_context& context, std::optional<game::id_star> origin) {
        std::optional<s_move_origin> start;
        if (origin) {
            const auto star = state.stars.find(*origin);
            if (star == state.stars.end()) {
                if (result) *result = {};
                return e_fleet_evaluation::invalid_input;
            }
            start = s_move_origin{{{game::e_ship_location::at_star, *origin}, star->second.x, star->second.y}};
        }
        return Evaluate_Ship_Movement(state, Resolve_Fleet(state, keys), destination, result, start ? &*start : nullptr, context);
    }

    /**
     * Recomputes ETAs for moving ships that do not belong to the specified player.
     * @param player_key Player to exclude from the update, or game::NO_PLAYER to update all moving ships.
     */
    void Update_Ship_ETAs(game::s_game_state& world, game::id_player player_key) {
        Update_Ship_ETAs(world, player_key, GEO::Session_Nebulas_For(world));
    }

    void Update_Ship_ETAs(game::s_game_state& world, game::id_player player_key, std::span<const s_nebula> nebulas) {
        int player_id = legacy_world::Encode_Player_Slot(player_key);
        int num_ships = static_cast<int16_t>(world.ship_slots.size());

        for (int16_t i = 0; i < num_ships; ++i) {
            if (world.ship_slots[i] == game::NO_SHIP) continue;
            s_ship_data* ship = &ship_slots::At(world, i);

            // Only process ships that are active/moving and do not belong to player_id
            if ((ship->status == 1 || ship->status == 2) && (int16_t)ship->owner.code != (int16_t)player_id) {
                const auto dest_star_idx = game::Destination_Row(world, ships::Destination(ship->position));
                if (dest_star_idx < 0) continue;
                const auto& star = game::Destination_Record_At_Row(world, dest_star_idx);

                int16_t target_x = star.x;
                int16_t target_y = star.y;

                int16_t current_x = ship->x;
                int16_t current_y = ship->y;
                uint8_t turn_count = 0;

                int8_t unused_navigator_flag;
                int8_t unused_direction;

                // Simulate movement turn by turn until destination is reached
                while (current_x != target_x || current_y != target_y) {
                    turn_count++;

                    int8_t* navigator_ptr = nullptr;
                    if (ship->group_has_navigator == 0 &&
                        (!jump_gate_pass_nebula || !Ship_Uses_Jump_Gate(ship))) {
                        navigator_ptr = &unused_navigator_flag;
                    }

                    GEO::Move_Player_1_Turn_To_Star(
                        ship->owner,
                        current_x,
                        current_y,
                        star,
                        (int16_t)(uint8_t)ship->travelling_speed,
                        &current_x,
                        &current_y,
                        navigator_ptr,
                        &unused_direction, nebulas);
                }

                ship->turns_left = turn_count;
            }
        }
    }

    s_officer_route_warnings Preview_Officer_Change(game::s_game_state& world, game::id_leader key,
        s_ship_data* target, int8_t target_eta) {
        if (key.id >= world.leaders.size() || world.leaders.at(key.id).type != LEADER_TYPE_SHIP) {
            return {};
        }

        auto* leader = &world.leaders.at(key.id);
        auto* source = game::Find_Leader_Ship(world, *leader);
        const struct s_restore_assignment {
            s_leader_data& leader;
            s_leader_data prior_leader;
            s_ship_data* source;
            s_ship_data* target;
            game::id_leader source_officer;
            game::id_leader target_officer;
            ~s_restore_assignment() {
                if (source) source->officer_id = source_officer;
                if (target) target->officer_id = target_officer;
                leader = prior_leader;
            }
        } restore{*leader, *leader, source, target, source ? source->officer_id : game::NO_LEADER,
            target ? target->officer_id : game::NO_LEADER};
        if (source) source->officer_id = game::NO_LEADER;
        if (target) {
            target->officer_id = key;
            game::Set_Leader_Ship(*leader, *target, -1);
            leader->status = 1;
            leader->eta = target_eta;
        } else {
            leader->eta = 0;
        }

        const auto source_list = Moving_Fleet(world, source);
        auto target_list = Moving_Fleet(world, target);
        s_ship_move_info source_info{};
        s_ship_move_info target_info{};
        if (!source_list.empty()) {
            const auto destination = ships::Destination(Movement_Location(*source_list.front()));
            Evaluate_Ship_Movement(world, source_list, destination, &source_info, nullptr);
        }
        if (!target_list.empty()) {
            if (std::ranges::find(source_list, target_list.front()) != source_list.end()) {
                target_list.clear();
            } else {
                const auto destination = ships::Destination(Movement_Location(*target_list.front()));
                Evaluate_Ship_Movement(world, target_list, destination, &target_info, nullptr);
            }
        }

        return {
            Fleet_Route_Warning(source_list.empty() ? nullptr : source_list.front(), source_info),
            Fleet_Route_Warning(target_list.empty() ? nullptr : target_list.front(), target_info),
        };
    }

    bool Confirm_Officer_Routes(game::s_game& owner, const s_officer_route_warnings& warnings) {
        return Confirm_Fleet_Warning(owner, warnings.source) && Confirm_Fleet_Warning(owner, warnings.target);
    }

    bool Confirm_Officer_Change(game::s_game& owner, game::id_leader key, s_ship_data* target, int8_t target_eta) {
        return Confirm_Officer_Routes(owner, Preview_Officer_Change(owner.world, key, target, target_eta));
    }

    static void Recalculate_Fleet(game::s_game_state& state, t_fleet ships) {
        if (ships.empty()) return;
        const auto destination = ships::Destination(Movement_Location(*ships.front()));
        s_ship_move_info result{};
        Evaluate_Ship_Movement(state, ships, destination, &result, nullptr);
        Apply_Movement_Result(state, ships, destination, result);
    }

    void Recalculate_Moving_Fleet(game::s_game_state& world, const s_ship_data* ship) {
        Recalculate_Fleet(world, Moving_Fleet(world, ship));
    }

    void Recalculate_All_Moving_Fleets(game::s_game_state& state) {
        std::unordered_set<const s_ship_data*> processed;
        // Departures consume RNG in roster order.
        for (int row = 0; row < static_cast<int16_t>(state.ship_slots.size()); ++row) {
            if (state.ship_slots[row] == ::game::NO_SHIP) continue;
            const auto* ship = &ship_slots::At(std::as_const(state), row);
            if (processed.contains(ship)) continue;
            const auto fleet = Moving_Fleet(state, ship);
            processed.insert(fleet.begin(), fleet.end());
            Recalculate_Fleet(state, fleet);
        }
    }

    /**
     * Clears ignore-combat flags from stars where no opposing force remains.
     */
    void Reset_Needless_Ignore_Combat_Ships_Flags(game::s_game_state& state) {
        std::array<game::owner_bitmap, MAX_STARS> presence_mask{};

        // Mark player presence via ships
        if (!state.ship_slots.empty()) {
            for (int16_t i = 0; i < static_cast<int16_t>(state.ship_slots.size()); ++i) {
                if (state.ship_slots[i] == game::NO_SHIP) continue;
                const auto* ship = &ship_slots::At(state, i);
                // Only active ships with a valid owner count
                if (ship->owner.code >= 0 && ship->owner.code < 16 && ship->status == 0) {
                    const auto slot = Destination_At_Location(state, ship->position);
                    if (slot >= 0 && slot < std::ssize(state.stars)) presence_mask[slot].set(ship->owner.code);
                }
            }
        }

        // Mark player presence via colonies
        if (!state.colonies.empty()) {
            for (const auto& [roster_id, roster_colony] : state.colonies) {
                const auto* colony = &roster_colony;
                if (colony->owner.id < MAX_PLAYERS) {
                    int16_t star_index = game::Star_Slot(state, state.planets.at(colony->planet_id).star_id);
                    if (star_index >= 0) presence_mask[star_index].set(colony->owner.id);
                }
            }
        }

        // Review stars and clear ignore_combat_ships flags where no longer applicable
        if (!state.stars.empty()) {
            for (int16_t i = 0; i < std::ssize(state.star_order); ++i) {
                const auto star_id = state.star_order[i];
                auto* star = &state.stars.at(star_id);

                if (star->ignore_combat_ships.any()) {
                    for (int player_idx = 0; player_idx < state.player_count; ++player_idx) {
                        // If the flag is set for this player at this star
                        if (star->ignore_combat_ships.test_slot(player_idx)) {
                            // Clear the flag if no other player has presence at this star
                            auto other = presence_mask[i];
                            if (other.reset(player_idx).none()) {
                                star->ignore_combat_ships.reset_slot(player_idx);
                            }
                        }
                    }
                }
            }
        }
    }

    /**
     * Returns whether the player has an orbiting ship at a star colonized only by another player.
     * @param player_idx Player whose ships are checked.
     * @param colony_bit_idx Colony-owner bit to test for.
     */
    bool Player_Has_Ships_Pestering_Other_Player(const game::s_game_state& world, game::id_player player, game::id_player other) {
        if (player.id >= MAX_PLAYERS || other.id >= MAX_PLAYERS) return false;
        const auto owner = factions::From_Player(player);
        return game::Any_Ship(world, [&](const s_ship_data& ship) {
            if (ship.owner != owner || ship.status != 0 || ship.position.target != game::e_ship_target::star) return false;
            const auto star = world.stars.find(ship.position.star_id);
            return star != world.stars.end() && star->second.has_colony.test(other) &&
                !star->second.has_colony.test(player);
        });
    }

    /**
     * Returns the number of turns the player needs to travel between two stars.
     * @param player_idx Player whose travel rules are used.
     * @param start_star_idx Starting star index.
     * @param end_star_idx Destination star index.
     */
    int16_t Player_N_Turns_From_Star_To_Star(const game::s_game_state& state, game::id_player player,
        game::id_star source, game::id_star destination) {
        return Player_N_Turns_From_Star_To_Star(state, player, source, destination, GEO::Session_Nebulas_For(state));
    }

    int16_t Player_N_Turns_From_Star_To_Star(const game::s_game_state& state, game::id_player player,
        game::id_star source, game::id_star destination, std::span<const s_nebula> nebulas,
        const GEO::s_nebula_index* nebula_index) {
        const auto* record = player_roster::Find(state, player);
        if (!record) return -1;
        const auto from = state.stars.find(source);
        const auto to = state.stars.find(destination);
        const auto end_star_idx = game::Star_Slot(state, destination);
        if (from == state.stars.end() || to == state.stars.end() || end_star_idx < 0) return -1;
        if (source == destination) return 0;
        const auto* start_star = &from->second;
        const auto* target_star = &to->second;
        const auto player_bit = player.id;

        // Check stargate connectivity (player bitmask)
        if ((start_star->has_stargate.test_slot(player_bit)) &&
            (target_star->has_stargate.test_slot(player_bit))) {
            return 1;
        }

        // Check wormhole link
        if (start_star->wormhole_star_id == destination) {
            return 1;
        }

        int16_t speed = record->ship_speed;
        bool is_jumpgate_used = false;

        // Check jumpgate connectivity (player bitmask)
        if ((start_star->has_jumpgate.test_slot(player_bit)) &&
            (target_star->has_jumpgate.test_slot(player_bit))) {
            speed += jump_gate_speed_bonus;
            is_jumpgate_used = true;
        }

        if (!is_jumpgate_used) {
            // Black holes block travel unless jumpgates are used
            if (struct_::Read_Bit_Field(start_star->black_hole_blocks, end_star_idx)) {
                return -1;
            }
        }

        if (speed == 0) {
            return -1;
        }

        int16_t current_x = start_star->x;
        int16_t current_y = start_star->y;
        int16_t target_x = target_star->x;
        int16_t target_y = target_star->y;
        int16_t n_turns = 0;

        int8_t unused_navigator_flag;
        int8_t unused_direction;

        while (current_x != target_x || current_y != target_y) {
            n_turns++;
            GEO::Move_Player_1_Turn_To_Star(
                factions::From_Player(player),
                current_x,
                current_y,
                *target_star,
                (int16_t)speed,
                &current_x,
                &current_y,
                (jump_gate_pass_nebula && is_jumpgate_used) ? nullptr : &unused_navigator_flag,
                &unused_direction, nebulas, nebula_index);
        }

        return n_turns;
    }

    /**
     * Resolves the Hyperspace Beast event for one player's moving ships.
     * @param player_idx Owning player to search, or -1 for no eligible ship.
     */
    void Do_Hyperspace_Beast(game::s_game& game_owner, game::id_player player_key) {
        auto& state = game_owner.world;
        int player_idx = legacy_world::Encode_Player_Slot(player_key);
        s_MSG msg;
        msg.msg_type = MSG_TYPE_HYPERSPACE_BEAST;

        s_ship_data* selected_ship = nullptr;
        int16_t ship_index = -1;

        if (player_idx != -1) {
            int32_t candidate_count = 0;
            for (int16_t i = 0; i < static_cast<int16_t>(state.ship_slots.size()); ++i) {
                if (state.ship_slots[i] == ::game::NO_SHIP) continue;
                s_ship_data* ship = &ship_slots::At(state, i);
                if (ship->owner.code == player_idx && ship->status == 1) {
                    candidate_count++;
                    if (game_random::Random(state, candidate_count) == 1) {
                        selected_ship = ship;
                        ship_index = i;
                    }
                }
            }
        }

        if (selected_ship == nullptr) {
            msg.u.hyperspace_beast.ship_idx = -1;
        } else {
            const auto officer = selected_ship->officer_id;

            game::Set_Ship_Notice(msg.u.hyperspace_beast, ship_index, selected_ship->id);
            msg.u.hyperspace_beast.officer_idx = leader_slots::Encode(officer);
            msg.u.hyperspace_beast.destination = ships::Destination(selected_ship->position);

            if (officer != game::NO_LEADER) {
                OFFICER::Move_Officer_To_Pool(game_owner, officer);

                auto* leader = &state.leaders.at(officer.id);
                if (leader->eta > 0) {
                    msg.u.hyperspace_beast.leader_status = 1;
                } else {
                    if (state.players.at(factions::Player(selected_ship->owner).id).tech_applications[TECH_APP_SURVIVAL_PODS] == TECH_RESEARCH_STATUS_RESEARCHED) {
                        s_ship_data* replacement_ship = nullptr;
                        int16_t replacement_row = -1;
                        bool found_similar = false;

                        for (int16_t i = 0; i < static_cast<int16_t>(state.ship_slots.size()); ++i) {
                            if (state.ship_slots[i] == ::game::NO_SHIP) continue;
                            s_ship_data* ship = &ship_slots::At(state, i);
                            if (ship->owner.code == player_idx &&
                                ship->status == selected_ship->status &&
                                ship->x == selected_ship->x &&
                                ship->y == selected_ship->y &&
                                ship != selected_ship &&
                                ship->position == selected_ship->position &&
                                ship->travelling_speed == selected_ship->travelling_speed) {
                                found_similar = true;

                                if (ship->officer_id == game::NO_LEADER) {
                                    if (replacement_ship == nullptr ||
                                        replacement_ship->d.size < ship->d.size) {
                                        if (ship->d.ship_type == SHIP_TYPE_COMBAT) {
                                            replacement_ship = ship;
                                            replacement_row = i;
                                        }
                                    }
                                }
                            }
                        }

                        if (replacement_ship != nullptr) {
                            replacement_ship->officer_id = officer;
                            game::Set_Leader_Ship(*leader, *replacement_ship, replacement_row);
                            msg.u.hyperspace_beast.leader_status = 2;
                            leader->status = 1;
                        } else {
                            msg.u.hyperspace_beast.leader_status = 1;
                            if (!found_similar) {
                                msg.u.hyperspace_beast.leader_status = 0;
                            }
                        }
                    } else {
                        msg.u.hyperspace_beast.leader_status = 0;
                    }

                    if (msg.u.hyperspace_beast.leader_status == 0) {
                        OFFICER::Kill_Officer(game_owner, officer);
                    }
                }
            }

            MAINSCR::Update_Ship_Icons_In_Between_Turns(state);
            selected_ship->status = 8;
        }

        for (int16_t i = 0; i < state.player_count; ++i) {
            msg.u.hyperspace_beast.victim_is_recipient = (player_idx == i) ? 1 : 0;
            MSG_QUEUE::Add(state, state.players[i].id, msg);
        }
    }

    /**
     * Resolves the wormhole event by selecting one moving fleet and snapping matching ships to arrival.
     * @param player_idx Player whose ships are eligible.
     * @param wormhole Output event result record.
     */
    void Do_Wormhole_Event(game::s_game_state& state, game::id_player player_key, s_wormhole_data* wormhole) {
        int player_idx = legacy_world::Encode_Player_Slot(player_key);
        *wormhole = {};

        int32_t candidate_count = 0;
        s_ship_data* selected_ship = nullptr;
        int16_t selected_star = -1;

        for (int16_t i = 0; i < static_cast<int16_t>(state.ship_slots.size()); ++i) {
            if (state.ship_slots[i] == game::NO_SHIP) continue;
            auto* ship = &ship_slots::At(state, i);
            if (ship->owner.code == player_idx && ship->status == 1 && ship->turns_left != 0) {
                const auto location = Movement_Location(*ship);
                if (location.kind != game::e_ship_location::in_flight) continue;
                const auto star_idx = Destination_At_Location(state, location);
                if (star_idx < 0) continue;
                candidate_count++;
                if (game_random::Random(state, candidate_count) == 1) {
                    selected_ship = ship;
                    selected_star = star_idx;
                }
            }
        }

        if (selected_ship != nullptr) {
            const auto location = Movement_Location(*selected_ship);
            int32_t x = selected_ship->x;
            int32_t y = selected_ship->y;
            wormhole->success = 1;
            wormhole->destination = game::Destination_At_Row(state, selected_star);

            for (int16_t i = 0; i < static_cast<int16_t>(state.ship_slots.size()); ++i) {
                if (state.ship_slots[i] == game::NO_SHIP) continue;
                auto* ship = &ship_slots::At(state, i);
                if (ship->owner.code == player_idx &&
                    ship->status == 1 &&
                    ship->x == x &&
                    ship->y == y &&
                    Movement_Location(*ship) == location &&
                    ship->travelling_speed == selected_ship->travelling_speed) {
                    Make_Ship_Arrive_At_Star(state, ship, ships::Destination(location));
                    wormhole->ships_moved++;
                }
            }
        }

    }
} // namespace SHIPMOVE
