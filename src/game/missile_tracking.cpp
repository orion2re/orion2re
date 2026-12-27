#include "pch.h"

#include "missile_tracking.h"

namespace CMBTMIS {
    using game::s_failed_fighter_target;
    using game::s_fighter_pursuit_history;

    // A sortie remembers several recent chases so switching targets cannot
    // immediately erase escape evidence. Old entries permit periodic retries.
    static constexpr int kFailedTargetCooldown = 3;

    static s_failed_fighter_target* Failed_Fighter_Target(
        game::s_combat_context& combat, int16_t missile_idx, int16_t target_idx, bool is_missile) {
        for (s_failed_fighter_target& entry : combat.failed_fighter_targets[missile_idx]) {
            const int32_t age = (int32_t)combat.combat_turn - entry.round;
            if (entry.valid && (age < 0 || age > kFailedTargetCooldown)) entry = {};
            if (entry.valid && entry.target_idx == target_idx &&
                entry.target_is_missile == is_missile) {
                return &entry;
            }
        }
        return nullptr;
    }

    static void Remember_Failed_Fighter_Target(game::s_combat_context& combat, int16_t missile_idx) {
        const s_missile& fighter = combat.missile[missile_idx];
        s_failed_fighter_target* entry = Failed_Fighter_Target(
            combat, missile_idx, fighter.target_unit_idx, fighter.target_is_missile != 0);
        if (entry == nullptr) {
            entry = &combat.failed_fighter_targets[missile_idx][0];
            for (s_failed_fighter_target& candidate : combat.failed_fighter_targets[missile_idx]) {
                if (!candidate.valid) {
                    entry = &candidate;
                    break;
                }
                if (candidate.round < entry->round) entry = &candidate;
            }
            *entry = {};
        }
        entry->valid = true;
        entry->target_idx = fighter.target_unit_idx;
        entry->target_is_missile = fighter.target_is_missile != 0;
        entry->round = combat.combat_turn;
        if (entry->failures < 2) ++entry->failures;
    }

    void Clear_Fighter_Slot_History(int16_t missile_idx) {
        Clear_Fighter_Slot_History(game::current_combat, missile_idx);
    }

    void Clear_Fighter_Slot_History(game::s_combat_context& combat, int16_t missile_idx) {
        combat.fighter_pursuit[missile_idx] = {};
        std::ranges::fill(combat.failed_fighter_targets[missile_idx], game::s_failed_fighter_target{});
        for (int i = 0; i < MAX_COMBAT_FLYERS; ++i) {
            for (auto& entry : combat.failed_fighter_targets[i]) {
                if (entry.valid && entry.target_is_missile && entry.target_idx == missile_idx) entry = {};
            }
            auto& history = combat.fighter_pursuit[i];
            if (history.valid && history.target_is_missile && history.target_idx == missile_idx) {
                history = {};
            }
        }
    }

    void Reset_Fighter_Pursuit_History() {
        Reset_Fighter_Pursuit_History(game::current_combat);
    }

    void Reset_Fighter_Pursuit_History(game::s_combat_context& combat) {
        memset(combat.fighter_pursuit, 0, sizeof(combat.fighter_pursuit));
        memset(combat.failed_fighter_targets, 0, sizeof(combat.failed_fighter_targets));
    }

    static void Fighter_Target_Position(
        const game::s_game_state& world, const game::s_combat_context& combat,
        const s_missile& fighter, int16_t* x, int16_t* y) {
        if (fighter.target_is_missile) {
            *x = combat.missile[fighter.target_unit_idx].x;
            *y = combat.missile[fighter.target_unit_idx].y;
        } else {
            COMBINIT::Ship_Center_Offsets(world, combat, fighter.target_unit_idx, x, y);
            *x += combat.combat_data[fighter.target_unit_idx].x * 20;
            *y += combat.combat_data[fighter.target_unit_idx].y * 20;
        }
    }

    void Reconsider_Fighter_Target(int16_t missile_idx) {
        Reconsider_Fighter_Target(game::current_state, game::current_combat, missile_idx);
    }

    void Reconsider_Fighter_Target(const game::s_game_state& world, game::s_combat_context& combat, int16_t missile_idx) {
        const s_missile& fighter = combat.missile[missile_idx];
        s_fighter_pursuit_history& history = combat.fighter_pursuit[missile_idx];
        if (history.valid && history.round == combat.combat_turn) return;

        int16_t x, y;
        Fighter_Target_Position(world, combat, fighter, &x, &y);
        const int32_t range = special::Range(fighter.x, fighter.y, x, y);
        const int32_t elapsed = (int32_t)combat.combat_turn - history.round;
        if (history.valid && elapsed > 0 &&
            history.target_idx == fighter.target_unit_idx &&
            history.target_is_missile == (fighter.target_is_missile != 0)) {
            const int32_t dx = (int32_t)history.target_x - history.fighter_x;
            const int32_t dy = (int32_t)history.target_y - history.fighter_y;
            const int32_t moved_x = (int32_t)x - history.target_x;
            const int32_t moved_y = (int32_t)y - history.target_y;
            // Only outward motion is evidence of escape. A fast ship holding
            // position or crossing the pursuit line is not assumed to retreat.
            history.escaping = (int64_t)moved_x * dx + (int64_t)moved_y * dy > 0;
            history.closing = (history.range - range) / elapsed;
            if (history.escaping && history.closing <= 0) {
                if (history.failed_rounds < 2) ++history.failed_rounds;
                Remember_Failed_Fighter_Target(combat, missile_idx);
            } else {
                history.failed_rounds = 0;
                s_failed_fighter_target* entry = Failed_Fighter_Target(
                    combat, missile_idx, fighter.target_unit_idx, fighter.target_is_missile != 0);
                if (entry != nullptr) *entry = {};
            }
        } else {
            history.escaping = false;
            history.failed_rounds = 0;
        }

        Retarget_Missile(world, combat, missile_idx);
        if (fighter.type <= WEAPON_NO_WEAPONS) return;
        if (history.target_idx != fighter.target_unit_idx ||
            history.target_is_missile != (fighter.target_is_missile != 0)) {
            history.escaping = false;
            history.failed_rounds = 0;
        }
        Fighter_Target_Position(world, combat, fighter, &x, &y);
        history.valid = true;
        history.target_idx = fighter.target_unit_idx;
        history.target_is_missile = fighter.target_is_missile != 0;
        history.round = combat.combat_turn;
        history.fighter_x = fighter.x;
        history.fighter_y = fighter.y;
        history.target_x = x;
        history.target_y = y;
        history.range = special::Range(fighter.x, fighter.y, x, y);
    }

    static int32_t Fighter_Contact_Distance(
        const s_missile& fighter, int16_t target_x, int16_t target_y, int32_t radius) {
        int32_t x = fighter.x;
        int32_t y = fighter.y;
        int32_t travel = 0;
        const int32_t budget = fighter.travel_dist > 0 ? fighter.travel_dist : 0;
        for (;;) {
            const int32_t dx = (int32_t)target_x - x;
            const int32_t dy = (int32_t)target_y - y;
            if ((int64_t)dx * dx + (int64_t)dy * dy < (int64_t)radius * radius) {
                return travel;
            }
            if (fighter.speed == 0) return INT32_MAX;

            // Match seeking's integer movement and strict contact test without
            // moving the real sortie. Split the last step at its remaining budget.
            int32_t step = fighter.speed;
            if (travel < budget && budget - travel < step) step = budget - travel;
            int32_t move_x, move_y;
            if (abs(dx) >= abs(dy)) {
                move_x = dx < 0 ? -step : step;
                move_y = move_x * dy / dx;
            } else {
                move_y = dy < 0 ? -step : step;
                move_x = move_y * dx / dy;
            }
            if (move_x > 0) x = x + move_x < target_x - 3 ? x + move_x : target_x - 3;
            if (move_x < 0) x = x + move_x > target_x + 3 ? x + move_x : target_x + 3;
            if (move_y > 0) y = y + move_y < target_y - 3 ? y + move_y : target_y - 3;
            if (move_y < 0) y = y + move_y > target_y + 3 ? y + move_y : target_y + 3;
            travel += step;
        }
    }

    struct s_fighter_target_score {
        int16_t target_idx = -1;
        bool is_missile = false;
        int16_t rank = 3;
        int16_t range = INT16_MAX;
        int32_t time = INT32_MAX;
        int32_t speed = INT32_MAX;
        int16_t size = INT16_MAX;
        bool worthwhile = false;
        bool current = false;
    };

    static bool Fighter_Target_Is_Better(
        const s_fighter_target_score& candidate, const s_fighter_target_score& best) {
        if (best.target_idx == -1) return true;
        if (candidate.rank != best.rank) return candidate.rank < best.rank;
        if (candidate.worthwhile != best.worthwhile) return candidate.worthwhile;
        // Pursue keeps a poor assignment when every alternative is also poor,
        // rather than alternating between previously unsuccessful chases.
        if (!candidate.worthwhile && candidate.current != best.current) return candidate.current;
        const int32_t band = candidate.time == INT32_MAX ? INT32_MAX : (candidate.time + 1023) / 1024;
        const int32_t best_band = best.time == INT32_MAX ? INT32_MAX : (best.time + 1023) / 1024;
        if (band != best_band) return band < best_band;
        if (candidate.speed != best.speed) return candidate.speed < best.speed;
        if (candidate.size != best.size) return candidate.size < best.size;
        if (candidate.time != best.time) return candidate.time < best.time;
        return candidate.range < best.range;
    }

    static void Consider_Fighter_Target(
        game::s_combat_context& combat,
        int16_t missile_idx, int16_t target_idx, bool is_missile, int16_t rank, int16_t x, int16_t y, int32_t speed, int32_t radius, int16_t size, s_fighter_target_score* best) {
        const s_missile& fighter = combat.missile[missile_idx];
        s_fighter_target_score candidate;
        candidate.target_idx = target_idx;
        candidate.is_missile = is_missile;
        candidate.rank = rank;
        candidate.speed = speed;
        candidate.size = size;
        candidate.current = fighter.target_unit_idx == target_idx &&
            (fighter.target_is_missile != 0) == is_missile;
        candidate.range = special::Range(fighter.x, fighter.y, x, y);
        const int32_t distance = Fighter_Contact_Distance(fighter, x, y, radius);
        const int32_t budget = fighter.travel_dist > 0 ? fighter.travel_dist : 0;
        if (distance != INT32_MAX && distance <= budget) {
            candidate.time = 0;
        } else {
            int32_t closing = (int32_t)fighter.speed * 20;
            const s_fighter_pursuit_history& history = combat.fighter_pursuit[missile_idx];
            const s_failed_fighter_target* failure = Failed_Fighter_Target(
                combat, missile_idx, target_idx, is_missile);
            uint8_t failed_rounds = failure != nullptr ? failure->failures : 0;
            if (history.valid && history.target_idx == target_idx &&
                history.target_is_missile == is_missile && history.escaping) {
                if (history.failed_rounds > failed_rounds) failed_rounds = history.failed_rounds;
                if (history.closing > 0 && history.closing < closing) {
                    closing = history.closing;
                }
            }
            if (failed_rounds >= 2 || (failure != nullptr && !candidate.current)) closing = 0;
            if (distance != INT32_MAX && closing > 0) {
                candidate.time = (int32_t)(((int64_t)(distance - budget) * 1024 +
                                               closing - 1) /
                                     closing) +
                    failed_rounds * 1024;
            }
        }
        candidate.worthwhile = candidate.time != INT32_MAX &&
            candidate.time <= (int32_t)fighter_max_pursuit_turns * 1024;
        if (!candidate.worthwhile && fighter_pursuit_fallback == FIGHTER_PURSUIT_RETURN) return;
        if (Fighter_Target_Is_Better(candidate, *best)) *best = candidate;
    }

    static void Find_Smarter_Fighter_Target(
        const game::s_game_state& world, game::s_combat_context& combat,
        int16_t missile_idx, int16_t target_player, int16_t* best_target, bool* best_is_missile) {
        const s_missile& fighter = combat.missile[missile_idx];
        s_fighter_target_score best;

        for (int16_t ship_idx = 1; ship_idx < combat.combat_total_ship_count; ++ship_idx) {
            const s_combat_data& ship = combat.combat_data[ship_idx];
            if (factions::Legacy_Code(ship.owner) != target_player || ship.is_captured != 0 ||
                ship.special_status_flag == 4 ||
                ship.stasis_source_idx != COMBAT_SHIP_NONE ||
                ship.unit_status != 0 ||
                !CMBTFIRE::Unit_Is_Legal_For_Weapon(ship, false, fighter.type)) {
                continue;
            }

            const int16_t rank = COMBINIT::Is_Combat_Satellite(&ship) ? 1 : 0;
            int16_t center_x, center_y;
            COMBINIT::Ship_Center_Offsets(world, combat, ship_idx, &center_x, &center_y);
            Consider_Fighter_Target(combat, missile_idx, ship_idx, false, rank, ship.x * 20 + center_x, ship.y * 20 + center_y, ship.current_speed, MOX::missile_hit_radius[ship.size_class], ship.size_class, &best);
        }

        if (CMBTFIRE::Weapon_Can_Fire_At_Missiles(fighter.type, fighter.specials)) {
            for (int16_t i = 0; i < MAX_COMBAT_FLYERS; ++i) {
                const s_missile& other = combat.missile[i];
                if (i == missile_idx || other.type <= WEAPON_NO_WEAPONS ||
                    other.quantity <= 0 || other.owner.get().code != target_player ||
                    (other.target_is_missile == 0 &&
                        other.target_unit_idx == other.source_unit_idx) ||
                    TECHDATA::weapons[other.type].type != WEAPON_TYPE_FIGHTER ||
                    !CMBTFIRE::Flyer_Is_Legal_For_Weapon(other.type, fighter.type, 0)) {
                    continue;
                }

                int16_t chain_idx = i;
                int16_t chain_length = 0;
                while (combat.missile[chain_idx].target_is_missile != 0 &&
                    chain_length++ < MAX_COMBAT_FLYERS) {
                    chain_idx = combat.missile[chain_idx].target_unit_idx;
                    if (chain_idx < 0 || chain_idx >= MAX_COMBAT_FLYERS ||
                        chain_idx == missile_idx) {
                        break;
                    }
                }
                if (chain_length > MAX_COMBAT_FLYERS || chain_idx == missile_idx ||
                    chain_idx < 0 || chain_idx >= MAX_COMBAT_FLYERS) {
                    continue;
                }

                Consider_Fighter_Target(combat, missile_idx, i, true, 0, other.x, other.y, other.speed, 8, -1, &best);
            }
        }

        if (combat.combat_total_ship_count > 0 &&
            factions::Legacy_Code(combat.combat_data[0].owner) == target_player &&
            combat.combat_data[0].unit_status == 0 &&
            CMBTFIRE::Combat_Planet_Defenses(world, combat) &&
            CMBTFIRE::Unit_Is_Legal_For_Weapon(combat.combat_data[0], true, fighter.type)) {
            int16_t center_x, center_y;
            COMBINIT::Ship_Center_Offsets(world, combat, 0, &center_x, &center_y);
            const s_combat_data& planet = combat.combat_data[0];
            Consider_Fighter_Target(combat, missile_idx, 0, false, 2, planet.x * 20 + center_x, planet.y * 20 + center_y, 0, MOX::missile_hit_radius[planet.size_class], planet.size_class, &best);
        }
        *best_target = best.target_idx;
        *best_is_missile = best.is_missile;
    }

    void __cdecl Retarget_Missile(int16_t missile_idx) {
        Retarget_Missile(game::current_state, game::current_combat, missile_idx);
    }

    void Retarget_Missile(const game::s_game_state& world, game::s_combat_context& combat, int16_t missile_idx) {
        int16_t best_target = -1;
        bool best_is_missile = false;
        s_missile& missile = combat.missile[missile_idx];
        if (smarter_fighter_retargeting &&
            TECHDATA::weapons[missile.type].type == WEAPON_TYPE_FIGHTER &&
            missile.target_is_missile == 0 &&
            missile.target_unit_idx == missile.source_unit_idx) {
            return;
        }
        int16_t owner_player = factions::Legacy_Code(combat.combat_data[missile.source_unit_idx].owner);

        if (TECHDATA::weapons[missile.type].type == WEAPON_TYPE_FIGHTER ||
            (owner_player < MAX_PLAYERS && world.players[owner_player].tech_applications[TECH_APP_DAUNTLESS_GUIDANCE_SYSTEM] == TECH_RESEARCH_STATUS_RESEARCHED)) {
            int16_t min_range = 30000;
            int16_t target_player = combat.attacking_faction.code;
            if (owner_player == combat.attacking_faction.code) {
                target_player = combat.defending_faction.code;
            }

            if (smarter_fighter_retargeting &&
                TECHDATA::weapons[missile.type].type == WEAPON_TYPE_FIGHTER &&
                missile.fighter_count > 0) {
                Find_Smarter_Fighter_Target(
                    world, combat, missile_idx, target_player, &best_target, &best_is_missile);
            } else {
                for (int16_t ship_idx = 0; ship_idx < combat.combat_total_ship_count; ++ship_idx) {
                    const auto& ship = combat.combat_data[ship_idx];
                    if (CMBTFIRE::Unit_Is_Legal_For_Weapon(ship, ship_idx == 0, missile.type)) {
                        // Index 0 is the planet/base defenses
                        if (ship_idx != 0 || CMBTFIRE::Combat_Planet_Defenses(world, combat)) {

                            if (factions::Legacy_Code(ship.owner) == target_player &&
                                ship.is_captured == 0 &&
                                ship.special_status_flag != 4 /* Stasis */ &&
                                ship.stasis_source_idx == COMBAT_SHIP_NONE &&
                                ship.unit_status == 0 &&
                                !Missile_Targets_Ship(&missile, ship_idx)) {
                                int16_t range = CMBTAI::Range_To_Missile(world, combat, ship_idx, missile_idx);
                                if (range < min_range) {
                                    min_range = range;
                                    best_target = ship_idx;
                                }
                            }
                        }
                    }
                }
            }
        }

        if (best_target == -1) {
            if (TECHDATA::weapons[missile.type].type == WEAPON_TYPE_FIGHTER &&
                combat.combat_data[missile.source_unit_idx].unit_status == 0) {
                missile.target_unit_idx = missile.source_unit_idx;
                missile.target_is_missile = 0;
            } else {
                Kill_Missile(world, combat, missile_idx);
            }
        } else {
            if (missile.target_unit_idx != best_target ||
                (missile.target_is_missile != 0) != best_is_missile) {
                combat.fighter_pursuit[missile_idx] = {};
            }
            missile.target_unit_idx = best_target;
            missile.target_is_missile = best_is_missile;
        }
    }

    s_incoming_point Missile_Approach_Point(const game::s_combat_context& combat, int16_t missile_idx) {
        const auto& missile = combat.missile[missile_idx];
        return combat.incoming_valid[missile_idx]
            ? s_incoming_point{combat.incoming_x[missile_idx], combat.incoming_y[missile_idx]}
            : s_incoming_point{missile.x, missile.y};
    }

    int16_t __cdecl Missile_Shield_Bearing(int16_t missile_idx, int16_t target_idx) {
        const auto [x, y] = Missile_Approach_Point(game::current_combat, missile_idx);
        return CMBTDRW1::Relative_Bearing_XY(target_idx, x, y);
    }

    void __cdecl Land_Returning_Fighters(
        s_combat_data* source, int16_t type, int16_t returned_count) {
        for (int16_t i = 0; i < 8 && returned_count > 0; ++i) {
            s_combat_weapon_slot* slot = &source->weapons[i];
            if (slot->weapon_id != type) {
                continue;
            }

            int16_t capacity = COMBINIT::Surviving_Weapon_Count_From_Hits(
                source->weapon_hits[i],
                source->weapon_hits_per_unit[i]);

            if (slot->ammo == 0) {
                slot->count = 0;
            }

            int16_t missing_count = capacity - slot->count;
            if (missing_count <= 0) {
                continue;
            }

            int16_t restored_count =
                returned_count < missing_count ? returned_count : missing_count;
            slot->count = (uint8_t)(slot->count + restored_count);
            returned_count -= restored_count;
            slot->ammo = 1;
            slot->shots_left = 0;
        }
    }

    void __cdecl Kill_Missile(int16_t missile_idx) {
        Kill_Missile(game::current_state, game::current_combat, missile_idx);
    }

    template<class Retarget>
    static void Retire_Flyer(game::s_combat_context& combat, int16_t missile_idx, Retarget retarget) {
        combat.incoming_valid[missile_idx] = false;
        Clear_Fighter_Slot_History(combat, missile_idx);
        // Clear the missile data structure
        memset(&combat.missile[missile_idx], 0, sizeof(s_missile));

        // Scan for all active anti-missile rockets that were targeting this missile
        for (int16_t i = 0; i < MAX_COMBAT_FLYERS; ++i) {
            if (combat.missile[i].target_unit_idx == missile_idx && combat.missile[i].target_is_missile == 1) {
                retarget(i);
            }
        }
    }

    void Kill_Missile(const game::s_game_state& world, game::s_combat_context& combat, int16_t missile_idx) {
        Retire_Flyer(combat, missile_idx, [&](int16_t i) { Retarget_Missile(world, combat, i); });
    }

    void Kill_Missile(game::s_combat_context& combat, int16_t missile_idx,
        void (&retarget)(game::s_combat_context&, int16_t)) {
        Retire_Flyer(combat, missile_idx, [&](int16_t i) { retarget(combat, i); });
    }

    bool Try_Land_Returning_Flyer(game::s_combat_context& combat, int16_t missile_idx,
        void (&retarget)(game::s_combat_context&, int16_t)) {
        const auto& flyer = combat.missile[missile_idx];
        if (flyer.is_active != 1 || flyer.target_is_missile != 0 || flyer.target_unit_idx != flyer.source_unit_idx) return false;
        Land_Returning_Fighters(&combat.combat_data[flyer.source_unit_idx], flyer.type, flyer.quantity / 4);
        Kill_Missile(combat, missile_idx, retarget);
        return true;
    }

    void __cdecl Apply_Beam_Volley_To_Missile(int16_t missile_idx, const s_beam_fx_entry* fx_entries) {
        const auto retarget = +[](game::s_combat_context&, int16_t i) { Retarget_Missile(i); };
        // Damage entries carry reflected damage for the shooter, not missile kills.
        for (int16_t i = 0; i < 16 && fx_entries[i].weapon_id > WEAPON_NO_WEAPONS; ++i) {
            const s_beam_fx_entry* fx = &fx_entries[i];
            if (fx->is_damage_entry == 0) Apply_Flyer_Kills(game::current_combat, missile_idx, fx->accum_hit_x, *retarget);
        }
    }

    void Apply_Flyer_Kills(game::s_combat_context& combat, int16_t missile_idx, int16_t kills,
        void (&retarget)(game::s_combat_context&, int16_t)) {
        if (kills <= 0) return;
        auto& flyer = combat.missile[missile_idx];
        flyer.quantity -= kills;
        if (flyer.quantity <= 0) Kill_Missile(combat, missile_idx, retarget);
    }

    void __cdecl Merge_Missile(int16_t missile_idx) {
        const auto retarget = +[](game::s_combat_context&, int16_t i) { Retarget_Missile(i); };
        Merge_Missile(game::current_combat, missile_idx, MOX::apply_damage_to_planet != 0, *retarget);
    }

    void Merge_Missile(game::s_combat_context& combat, int16_t missile_idx, bool keep_in_flight,
        void (&retarget)(game::s_combat_context&, int16_t)) {
        if (!keep_in_flight) {
            Kill_Missile(combat, missile_idx, retarget);
            return;
        }

        auto* missile = &combat.missile[missile_idx];
        if (missile->type <= WEAPON_NO_WEAPONS) {
            return;
        }

        for (int16_t i = 0; i < MAX_COMBAT_FLYERS; ++i) {
            auto* other = &combat.missile[i];
            if (missile != other &&
                missile->type == other->type &&
                missile->specials == other->specials &&
                missile->target_unit_idx == other->target_unit_idx &&
                missile->target_is_missile == other->target_is_missile &&
                missile->x == other->x &&
                missile->y == other->y &&
                missile->owner.get() == other->owner.get() &&
                (missile_cross_round_merge ||
                    missile->fighter_count == other->fighter_count)) {
                // Keep oversized groups separate without losing flyers. MIRV
                // needs room for its fourfold expansion when resolving impact.
                const int32_t quantity_limit =
                    (missile->specials & WEAPON_MOD_FLAG_MIRV) != 0
                    ? INT16_MAX / 4
                    : INT16_MAX;
                if ((int32_t)other->quantity + missile->quantity > quantity_limit) {
                    continue;
                }
                other->quantity += missile->quantity;
                Kill_Missile(combat, missile_idx, retarget);
                return;
            }
        }
    }

    void __cdecl Next_Missile_Id(int16_t* missile_id, game::owner_slot owner) {
        *missile_id = Next_Missile_Id(game::current_combat, owner);
    }

    int16_t Next_Missile_Id(const game::s_combat_context& combat, game::owner_slot owner) {
        int16_t slot = -1;
        int16_t active_total = 0;
        int16_t active_side = 0;
        for (int16_t i = 0; i < MAX_COMBAT_FLYERS; ++i) {
            if (combat.missile[i].type == WEAPON_NO_WEAPONS) {
                if (slot == -1) {
                    slot = i;
                }
            } else {
                ++active_total;
                if (combat.missile[i].owner.get() == owner) {
                    ++active_side;
                }
            }
        }
        if (active_total >= COMBINIT::max_flyers_total ||
            (owner.code >= 0 && active_side >= COMBINIT::max_flyers_per_side)) {
            return -1;
        }
        return slot;
    }
} // namespace CMBTMIS
