#include "pch.h"
#include "ship_scrap.h"

#include <unordered_set>

namespace ship_scrap {
    namespace {
        bool At_Owned_Colony(const game::s_game_state& world, const s_ship_data& first, game::id_player player) {
            const auto key = game::Find_Star_At_Coordinates(world, first.x, first.y);
            return key && world.stars.at(*key).has_colony.test(player);
        }

        int32_t Refund(const game::s_game_state& world, std::span<const s_ship_data> ships) {
            int32_t total = 0;
            for (const auto& ship : ships) total += maintain::Ship_Scrap_Value(world, ship);
            return total;
        }

        bool Can_Scrap(const s_ship_data& ship, game::id_player player) {
            return ship.owner == factions::From_Player(player) && ship.status != 5 &&
                (ship.officer_id == game::NO_LEADER || ship.officer_id.id < MAX_LEADERS);
        }
    }

    std::optional<s_plan> Prepare(const game::s_game_state& world, game::id_player player,
        std::span<const game::id_ship> keys) {
        if (player.id >= MAX_PLAYERS || keys.empty() || keys.size() > MAX_SHIPS) return std::nullopt;
        s_plan plan{player, world.stardate, {}};
        plan.ships.reserve(keys.size());
        std::unordered_set<game::id_ship> seen;
        for (const auto key : keys) {
            const auto ship = world.ships.find(key);
            if (ship == world.ships.end() || !seen.insert(key).second || !Can_Scrap(ship->second, player)) return std::nullopt;
            plan.ships.push_back(ship->second);
        }
        plan.at_owned_colony = At_Owned_Colony(world, plan.ships.front(), player);
        plan.quoted_refund = Refund(world, plan.ships);
        return plan;
    }

    bool Is_Current(const game::s_game_state& world, const s_plan& plan) {
        if (plan.player.id >= MAX_PLAYERS || plan.ships.empty() || plan.ships.size() > MAX_SHIPS ||
            world.stardate != plan.stardate) return false;
        std::unordered_set<game::id_ship> seen;
        for (const auto& before : plan.ships) {
            const auto ship = world.ships.find(before.id);
            if (ship == world.ships.end() || ship->second != before ||
                !Can_Scrap(before, plan.player) || !seen.insert(before.id).second) return false;
        }
        return At_Owned_Colony(world, plan.ships.front(), plan.player) == plan.at_owned_colony &&
            Refund(world, plan.ships) == plan.quoted_refund;
    }

    std::optional<s_salvage> Recover_Technology(game::s_game& owner, const s_ship_data& ship,
        game::id_player player, const game::s_tech_grant_context& context) {
        auto& world = owner.world;
        if (player.id >= MAX_PLAYERS) return std::nullopt;
        auto& recipient = world.players[player.id];
        const auto& design = ship.d;
        std::array<int16_t, SCRAP_TECH_CANDIDATE_CAPACITY> candidates;
        int count = 0;
        const auto add = [&](uint16_t tech) {
            if (tech < TECH_APP_COUNT && recipient.tech_applications[tech] != TECH_RESEARCH_STATUS_RESEARCHED) {
                candidates[count++] = tech;
            }
        };
        const auto fuel = INITSHIP::Best_Ship_Fuel(world, ship.owner);
        if (fuel >= 0 && fuel < FUEL_COUNT) add(TECHDATA::fuel[fuel].tech_app_id);
        if (design.shield_type > 0 && design.shield_type < SHIELD_COUNT) add(TECHDATA::shields[design.shield_type].tech_app_id);
        if (design.ftl_type > 0 && design.ftl_type < DRIVE_COUNT) add(TECHDATA::drives[design.ftl_type].tech_app_id);
        if (design.computer_type > 0 && design.computer_type < COMPUTER_COUNT) add(TECHDATA::computers[design.computer_type].tech_app_id);
        if (design.armor_type > 0 && design.armor_type < ARMOR_COUNT) add(TECHDATA::armor[design.armor_type].tech_app_id);
        for (int i = 0; i < SCRAP_TECH_WEAPON_SLOT_COUNT; ++i) {
            const auto weapon = design.ship_weapon[i].type;
            if (weapon > 0 && weapon < WEAPON_COUNT) add(TECHDATA::weapons[weapon].tech_app_id);
        }
        for (int i = 1; i < SPECIAL_REGENERATION; ++i) {
            if (struct_::Read_Bit_Field(design.special_device_flags, i)) add(TECHDATA::specials[i].tech_app_id);
        }
        if (!count) return std::nullopt;

        // Duplicate components occupy separate roll slots; deduplicate only when granting tech.
        std::array<int16_t, SCRAP_TECH_ACQUIRED_CAPACITY> acquired;
        const int first = game_random::Random(world, count) - 1;
        int acquired_count = 1;
        acquired[0] = candidates[first];
        for (int i = 0; i < count; ++i) {
            if (i == first) continue;
            const int roll = game_random::Random(world, 100) - 1;
            if (roll < (SCRAP_TECH_ACQUIRED_CAPACITY - acquired_count) * 5) acquired[acquired_count++] = candidates[i];
        }

        s_salvage result{std::string(design.name, std::ranges::find(design.name, '\0')), {}};
        for (const auto tech : std::span(acquired).first(acquired_count)) {
            if (tech != 0 && std::ranges::find(result.applications, tech) == result.applications.end()) {
                COLCALC::Player_Gets_Tech_App(owner, &recipient, tech, context);
                result.applications.push_back(tech);
            }
        }
        return result;
    }

    std::optional<s_result> Apply(game::s_game& owner, const s_plan& plan,
        e_recovery recovery, const game::s_tech_grant_context& context) {
        auto& world = owner.world;
        if (!Is_Current(world, plan)) return std::nullopt;

        s_result result;
        if (recovery == e_recovery::refund_and_salvage && plan.at_owned_colony && plan.quoted_refund > 0) {
            result.refund = plan.quoted_refund;
            world.players[plan.player.id].bc += result.refund;
            for (const auto& entry : plan.ships) {
                // Learning tech can upgrade another hull before its salvage roll.
                const auto ship = world.ships.at(entry.id);
                if (ship.d.previous_owner != ship.owner) {
                    if (auto salvage = Recover_Technology(owner, ship, plan.player, context)) {
                        result.salvaged.push_back(std::move(*salvage));
                    }
                }
            }
        }
        for (const auto& entry : plan.ships) {
            auto& ship = world.ships.at(entry.id);
            if (ship.officer_id.id < MAX_LEADERS) {
                auto& leader = world.leaders.at(ship.officer_id.id);
                leader.status = 0;
                leader.Clear_Location();
                leader.eta = 0;
                ship.officer_id = game::NO_LEADER;
            }
        }
        for (const auto& entry : plan.ships) SHIPS::Kill_Ship(world, world.ships.at(entry.id));
        SHIPMOVE::Recalculate_All_Moving_Fleets(world);
        COLCALC::Do_Player_Colony_Calculations(owner, plan.player);
        return result;
    }
}
