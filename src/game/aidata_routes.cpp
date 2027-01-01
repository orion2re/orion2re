#include "pch.h"

#include "legacy_ids.h"
#include "ship_location_queries.h"
#include "ship_ids.h"

namespace AIDATA {
    using game::e_ship_location;

    // Preserve the existing travel-search budget independently of result availability.
    constexpr uint16_t MAX_CACHED_TRAVEL_TURNS = 254;

    std::optional<s_route> Player_N_Turns_From_Star_To_Star_With_Intermediate(
        s_route_cache& routes, const t_star_assessments& star_assessments, const game::s_game_state& world,
        id_player player_id, id_star source_star, id_star destination_star, bool use_extended_range,
        s_intermediate_search* search) {
        const auto source = world.stars.find(source_star);
        const auto destination = world.stars.find(destination_star);
        if (source == world.stars.end() || destination == world.stars.end()) return std::nullopt;
        const uint32_t player_index = player_id.id;
        const s_route_key key{player_id, source_star, destination_star};
        auto cached = routes.intermediate.find(key);
        if (cached != routes.intermediate.end()) {
            return use_extended_range ? cached->second.extended : cached->second.normal;
        }

        s_route_choices choices;
        const s_player* player = &world.players[player_index];
        const auto& direct_routes = routes.direct;
        const auto source_row = direct_routes.Find_Row_Index(source_star, player_id);
        const auto destination_offset = direct_routes.Find_Destination(destination_star);
        const auto direct = direct_routes.Find_Cell(source_row, destination_offset);
        bool direct_is_best = false;
        if (player->ship_speed != 0 &&
            player->tech_applications[TECH_APP_JUMP_GATE] != TECH_RESEARCH_STATUS_RESEARCHED &&
            player->tech_applications[TECH_APP_STAR_GATE] != TECH_RESEARCH_STATUS_RESEARCHED &&
            !world.stars.contains(source->second.wormhole_star_id) &&
            !world.stars.contains(destination->second.wormhole_star_id) && direct) {
            const auto& from = source->second;
            const auto& to = destination->second;
            const auto distance = GEO::Parsecs_Between_Points(from.x, from.y, to.x, to.y);
            const auto turns_at_speed = (distance + player->ship_speed - 1) / player->ship_speed;
            if (*direct <= turns_at_speed) {
                const uint16_t turns = static_cast<uint8_t>(turns_at_speed);
                const auto destination_assessment = star_assessments.find(destination_star);
                if (destination_assessment != star_assessments.end() && (destination_assessment->second.in_range.test_slot(player_index))) {
                    choices.normal = s_route{destination_star, turns};
                }
                choices.extended = s_route{destination_star, turns};
                direct_is_best = true;
            }
        }

        if (!direct_is_best && source_row && destination_offset) {
            const auto make_stop = [&](id_star star_id) -> std::optional<s_intermediate_search::s_stop> {
                const auto assessment = star_assessments.find(star_id);
                if (assessment == star_assessments.end()) return std::nullopt;
                const auto& star_assessment = assessment->second;
                if (!star_assessment.in_extended_range.test_slot(player_index)) return std::nullopt;
                const auto first_leg = direct_routes.Find_Cell(source_row, direct_routes.Find_Destination(star_id));
                if (!first_leg || *first_leg > MAX_CACHED_TRAVEL_TURNS) return std::nullopt;
                const auto row = direct_routes.Find_Row_Index(star_id, player_id);
                if (!row) return std::nullopt;
                const auto& star = world.stars.at(star_id);
                const bool ordinary_stop = star.spectral_class != STAR_CLASS_BLACK_HOLE &&
                    star.system_special != SYSTEM_SPECIAL_SPACE_MONSTER &&
                    (star.has_colony.test_slot(player_index) || star.has_colony.none());
                return s_intermediate_search::s_stop{star_id, *row, *first_leg,
                    star_assessment.in_range.test_slot(player_index), ordinary_stop};
            };
            const auto consider = [&](const s_intermediate_search::s_stop& stop) {
                if (!stop.ordinary_stop && stop.star != destination_star) return false;
                const auto second_leg = direct_routes.Find_Cell(stop.row, destination_offset);
                if (!second_leg) return false;
                const uint16_t turns = stop.first_leg + *second_leg;
                if (turns > MAX_CACHED_TRAVEL_TURNS) return false;
                const auto next_star = stop.star == source_star ? destination_star : stop.star;
                if (stop.normal_range && (!choices.normal || turns < choices.normal->turns)) {
                    choices.normal = s_route{next_star, turns};
                }
                if (!choices.extended || turns < choices.extended->turns) {
                    choices.extended = s_route{next_star, turns};
                }
                return choices.normal && choices.normal->turns <= 1;
            };

            if (search) {
                const auto origin = (uint64_t{player_index} << 32) | source_star.id;
                auto [entry, inserted] = search->stops_by_origin.try_emplace(origin);
                if (inserted) {
                    for (auto index = std::ssize(world.stars); index-- > 0;) {
                        if (auto stop = make_stop(game::Star_Key_At_Slot(world, index))) entry->second.push_back(*stop);
                    }
                }
                for (const auto& stop : entry->second) {
                    if (consider(stop)) break;
                }
            } else {
                for (auto index = std::ssize(world.stars); index-- > 0;) {
                    if (auto stop = make_stop(game::Star_Key_At_Slot(world, index)); stop && consider(*stop)) break;
                }
            }
        }
        routes.intermediate.emplace(key, choices);
        return use_extended_range ? choices.extended : choices.normal;
    }

    std::optional<s_route> Ship_N_Turns_To_Star_With_Intermediate(s_route_cache& routes, const t_star_assessments& star_assessments,
        const game::s_game_state& world, id_ship ship_id, id_star destination_star) {
        const auto ship_entry = world.ships.find(ship_id);
        const auto* ship = ship_entry == world.ships.end() ? nullptr : &ship_entry->second;
        if (!ship || ship->status == 5) return std::nullopt;
        const uint64_t key = Ship_Route_Key(ship_id, destination_star);
        auto cached = routes.ship_intermediate.find(key);
        if (cached != routes.ship_intermediate.end()) return cached->second;

        std::optional<s_route> result;
        const bool has_stargate = struct_::Read_Bit_Field(ship->d.special_device_flags, 11);
        const auto& location = ship->position;
        const bool has_target = location.target != game::e_ship_target::none;
        if (has_target && location.kind == e_ship_location::in_flight) {
            const id_star destination = location.star_id;
            const uint32_t owner = (uint32_t)ship->owner.code;
            for (int32_t index = std::ssize(world.stars) - 1; index >= 0; --index) {
                const id_star star_id = game::Star_Key_At_Slot(world, index);
                const auto assessment = star_assessments.find(star_id);
                if (assessment == star_assessments.end()) continue;
                const auto& star_assessment = assessment->second;
                const bool in_range = star_assessment.in_range.test_slot(owner);
                const bool in_extended_range = star_assessment.in_extended_range.test_slot(owner);
                const auto* star = &world.stars.at(star_id);
                if ((in_range || (in_extended_range && has_stargate)) &&
                    (star_id == destination_star || star_id == destination ||
                        (star->spectral_class != STAR_CLASS_BLACK_HOLE &&
                            star->system_special != SYSTEM_SPECIAL_SPACE_MONSTER &&
                            ((star->has_colony.test_slot(owner)) || star->has_colony.none())))) {
                    if (!GEO::Black_Hole_Blocks_Points(world, ship->x, ship->y, star->x, star->y)) {
                        const auto first_leg = Ship_N_Turns_To(&routes, ship_id, star_id);
                        const auto second_leg = N_Turns_From_To(&routes, star_id, destination_star, factions::Player(ship->owner));
                        if (first_leg && second_leg) {
                            const uint16_t turns = *first_leg + *second_leg;
                            if (turns <= MAX_CACHED_TRAVEL_TURNS && (!result || turns < result->turns)) {
                                result = s_route{star_id, turns};
                            }
                        }
                    }
                }
                if (result && result->turns <= 1) break;
            }
        } else {
            auto source = has_target && location.kind == e_ship_location::in_wormhole
                ? game::Find_Star_At_Coordinates(world, ship->x, ship->y)
                : has_target ? std::optional<id_star>{location.star_id} : std::nullopt;
            if (source) {
                result = Player_N_Turns_From_Star_To_Star_With_Intermediate(
                    routes, star_assessments, world, factions::Player(ship->owner), *source, destination_star, has_stargate);
            }
        }
        routes.ship_intermediate.emplace(key, result);
        return result;
    }
} // namespace AIDATA
