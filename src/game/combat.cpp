#include "pch.h"
#include "strategic_combat_state.h"
#include "combat_fleets.h"

#include "legacy_ids.h"

#include "lua/lua_game.h"

namespace {
    void Apply_Strategic_Crew_Bonuses(const game::s_game_state& world, game::s_strategic_combat_state& battle) {
        if (COMBAT::strategic_xp_bonus == 0) {
            return;
        }

        for (int16_t i = 1; i < battle.combat_total_ship_count; ++i) {
            s_qship* combat_ship = &battle.qcombat_data[i];
            const auto ship_entry = world.ships.find(combat_ship->ship_id);
            const auto* ship = ship_entry == world.ships.end() ? nullptr : &ship_entry->second;
            if (!ship) {
                continue;
            }

            const uint8_t crew_quality = (uint8_t)ship->crew_quality;
            if (crew_quality >= CREW_QUALITY_COUNT) {
                continue;
            }

            const s_crew_data* crew = &MOX::crew_data[crew_quality];
            combat_ship->base_ocv += crew->attack;
            combat_ship->beam_defense_bonus += crew->defense;
            combat_ship->missile_defense_bonus += crew->defense / 2;
        }
    }
} // namespace

namespace COMBAT {
    constexpr size_t kQCombatDataShipCount = MAX_SHIPS + 1;
    constexpr size_t kQCombatDataSize = kQCombatDataShipCount * sizeof(s_qship);

    const char s_Crystal_00557e24[8] = "Crystal";
    const char s_Eel_00557e2c[4] = "Eel";
    const char s_Hydra_00557e30[8] = "Hydra";
    const char s_Dragon_00557e38[8] = "Dragon";
    const char s_Amoeba_00557e40[8] = "Amoeba";
    const char s_Guardian_00557e48[12] = "Guardian";
    const char s_Antaran_00557e54[8] = "Antaran";

    struct s_strategic_matchup {
        int row;
        game::owner_slot attacker;
        game::owner_slot defender;
    };

    static std::optional<s_strategic_matchup> Strategic_Matchup(const game::s_game_state& world,
        std::span<const game::id_ship> attackers, std::span<const game::id_ship> defenders,
        game::s_star_destination destination, game::id_colony colony) {
        const auto row = game::Destination_Row(world, destination);
        if (row < 0 || attackers.empty()) return std::nullopt;
        const auto attacker = world.ships.find(attackers.front());
        const auto defender = defenders.empty() ? world.ships.end() : world.ships.find(defenders.front());
        if (attacker == world.ships.end() || (colony != game::NO_COLONY && !world.colonies.contains(colony))) return std::nullopt;
        const bool antares = destination.kind == game::e_star_destination::antares;
        if (!antares && defender == world.ships.end() && colony == game::NO_COLONY) return std::nullopt;
        const auto defender_owner = antares ? game::owner_slot{NONPLAYER_SHIP_TYPE_ANTARAN} :
            defender != world.ships.end() ? defender->second.owner : factions::From_Player(world.colonies.at(colony).owner);
        return s_strategic_matchup{row, attacker->second.owner, defender_owner};
    }

    struct s_strategic_report {
        char* summary;
        int32_t summary_size;
        char* details;
        int32_t details_size;
    };

    struct s_captain_bonuses {
        int16_t helmsman = 0;
        int16_t ordnance = 0;
        int16_t engineer = 0;
        int16_t weaponry = 0;
    };

    static s_captain_bonuses Strategic_Captain_Bonuses(const game::s_game_state& world, std::span<const game::id_ship> keys);
    static void Qload_Ships(game::s_game_state& world, game::s_strategic_combat_state& battle,
        std::span<const game::id_ship> keys, int16_t defense, int16_t damage, int16_t ocv);
    static void QLoad_Antaran_Defense_Fleet(game::s_game_state& world, game::s_strategic_combat_state& battle);
    static void Resolve_Strat_Colony_Damage(game::s_game& owner, game::s_strategic_combat_state& battle);
    static void Build_End_Of_Combat_Message(game::s_game& owner, const game::s_strategic_combat_state& battle,
        char* result_msg, int32_t result_msg_size, char* stats_msg, int32_t stats_msg_size,
        int16_t star_idx, int16_t colony_damage_flags, int16_t outcome_type);

    enum class e_strategic_execution { live, detached };

    static int16_t Run_Strategic_Combat(game::s_game& owner, game::s_strategic_combat_state& battle,
        std::span<const game::id_ship> plr1_ships, std::span<const game::id_ship> plr2_ships,
        game::s_star_destination destination, game::id_colony colony_idx, const s_strategic_matchup& matchup,
        e_strategic_execution execution, const s_strategic_report* report) {
        auto& world = owner.world;
        const auto star_idx = matchup.row;
        const bool antares = destination.kind == game::e_star_destination::antares;
        const bool runtime_battle = execution == e_strategic_execution::live;
        auto* const queue = battle.qcombat_data;
        battle.cmbt_colony_id = colony_idx;
        battle.combat_turn = 0;
        battle.attacking_faction = matchup.attacker;
        battle.defending_faction = matchup.defender;
        int16_t engineer[20]{};

        if (battle.attacking_faction.code == 9 && battle.defending_faction.code >= MAX_PLAYERS) {
            for (const auto key : plr2_ships) {
                if (const auto entry = world.ships.find(key); entry != world.ships.end()) SHIPS::Kill_Ship(world, entry->second);
            }
            return 1;
        }

        if (battle.defending_faction.code == 9 && battle.attacking_faction.code >= MAX_PLAYERS) {
            for (const auto key : plr1_ships) {
                if (const auto entry = world.ships.find(key); entry != world.ships.end()) SHIPS::Kill_Ship(world, entry->second);
            }
            return -1;
        }

        battle.colony_defense_flags = 0;
        battle.combat_total_ship_count = 1;
        const auto attack_bonus = Strategic_Captain_Bonuses(world, plr1_ships);
        engineer[battle.attacking_faction.code] = attack_bonus.engineer;
        Qload_Ships(world, battle, plr1_ships, attack_bonus.helmsman, attack_bonus.ordnance, attack_bonus.weaponry);
        const int16_t attacker_ship_count = battle.combat_total_ship_count - 1;
        battle.combat_attacker_count = attacker_ship_count;

        int16_t result = 0;
        int16_t colony_defense_flags = 0;
        int16_t size_sum = 0;
        std::vector<game::id_leader> survived_officer_ids;
        bool skip_combat = false;

        if (battle.defending_faction.code < MAX_PLAYERS && !antares) {
            if (HAROLD::Player_Has_Artemis_Net(&world.players[battle.defending_faction.code], &world.stars.at(destination.star_id.get()))) {
                if (runtime_battle) CMBTFIR2::Restore_Artemis_Random_Seed(owner);
                if (CMBTFIR2::Apply_Strategic_Artemis_Net(world, battle)) {
                    result = -1;
                    skip_combat = true;
                }
            }
        }

        if (!skip_combat) {
            if (game::ANTARES_POSITION == star_idx) {
                QLoad_Antaran_Defense_Fleet(world, battle);
            } else {
                const auto defense_bonus = Strategic_Captain_Bonuses(world, plr2_ships);
                engineer[battle.defending_faction.code] = defense_bonus.engineer;
                Qload_Ships(world, battle, plr2_ships, defense_bonus.helmsman, defense_bonus.ordnance, defense_bonus.weaponry);
            }

            Apply_Strategic_Crew_Bonuses(world, battle);

            battle.combat_defender_count = battle.combat_total_ship_count - attacker_ship_count;
            if (battle.colony_defense_flags == 0) {
                battle.combat_defender_count--;
            }

            colony_defense_flags = battle.colony_defense_flags;

            while (battle.combat_attacker_count > 0 && battle.combat_defender_count > 0) {
                if (battle.combat_turn >= 50) {
                    break;
                }

                battle.combat_turn++;

                for (int i = 0; i < battle.combat_total_ship_count; i++) {
                    if (queue[i].status == 2) {
                        continue;
                    }

                    int16_t target = QGet_Target(world, battle, i);
                    if (target != -1) {
                        if (i == 0 && (battle.colony_defense_flags & 4)) {
                            int16_t sc_target = QGet_Target_SC(battle, i);
                            if (sc_target != -1) Stellar_Converter_Attack(battle, sc_target);
                            target = QGet_Target(world, battle, 0);
                        }

                        if (target != -1) {
                            if (battle.combat_turn < 4 || queue[i].size > 5 || i == 0) {
                                if (queue[i].player.code == 8) {
                                    Beam_Attack(owner, battle, i, target);
                                } else {
                                    Missile_Attack(world, battle, i, target);
                                }
                            }

                            if (battle.combat_turn > 2 || i == 0) {
                                Strat_Special_Attack(world, battle, i, target);
                            }

                            if (battle.combat_turn > 2 || i == 0) {
                                Beam_Attack(owner, battle, i, target);
                            }
                        }
                    }

                    if (battle.combat_turn > 3) {
                        if (queue[i].player == battle.attacking_faction && queue[0].status == 0 && colony_idx != game::NO_COLONY) {
                            Strat_Bomb_Attack(world, battle, i);
                        }
                    }
                }

                Resolve_Strat_Colony_Damage(owner, battle);

                for (int i = 0; i < battle.combat_total_ship_count; i++) {
                    if (queue[i].status == 1) {
                        queue[i].status = 2;
                        if (queue[i].player == battle.attacking_faction) {
                            battle.combat_attacker_count--;
                        } else {
                            battle.combat_defender_count--;
                        }
                    }
                }
            }

            if (battle.combat_turn < 50) {
                result = battle.combat_attacker_count - battle.combat_defender_count;
            } else {
                result = (battle.combat_defender_count <= 0) ? 0 : -1;
            }
        }

        for (int i = 0; i < battle.combat_total_ship_count; i++) {
            auto& unit = queue[i];
            if (unit.status != 0 && unit.size > 4 && !antares) {
                int16_t building_id = 0;
                if (unit.size == HULL_STAR_BASE) {
                    building_id = BUILDING_STAR_BASE;
                } else if (unit.size == HULL_BATTLESTATION) {
                    building_id = BUILDING_BATTLESTATION;
                } else if (unit.size == HULL_STAR_FORTRESS) {
                    building_id = BUILDING_STAR_FORTRESS;
                }

                if (building_id != 0) {
                    ERICNET::Remove_Building(owner, colony_idx, building_id);
                }
            }

            const auto ship_entry = world.ships.find(unit.ship_id);
            auto* ship = ship_entry == world.ships.end() ? nullptr : &ship_entry->second;
            if (ship) {
                uint8_t player = (uint8_t)unit.player.code;
                if (engineer[player] <= 0 &&
                    (player >= MAX_PLAYERS || (world.players[player].tech_applications[TECH_APP_ADVANCED_DAMAGE_CONTROL] != TECH_RESEARCH_STATUS_RESEARCHED && world.players[player].traits[TRAIT_CYBERNETIC] == 0))) {
                    if (world.rules.strategic_combat_flag == 1) {
                        ship->structural_damage = unit.structural_damage;
                    } else {
                        int32_t struct_dmg = unit.structural_damage;
                        int32_t max_hits = unit.max_hits;
                        int32_t percentage = (struct_dmg * 100) / max_hits;
                        int32_t structure = INITSHIP::Get_Ship_Structure(*ship, world.rules.strategic_combat_flag != 0);
                        ship->structural_damage = (structure * percentage) / 100;
                    }
                } else {
                    unit.structural_damage = 0;
                    ship->structural_damage = 0;
                }
            }

            if (unit.status != 0 && ship) {
                if (battle.attacking_faction != unit.player) {
                    size_sum += unit.size + 1;
                }

                const auto officer_idx = unit.officer_id;
                if (officer_idx != game::NO_LEADER) {
                    if (world.leaders.at(officer_idx.id).eta <= 0) {
                        if (world.players[unit.player.code].tech_applications[TECH_APP_SURVIVAL_PODS] == TECH_RESEARCH_STATUS_RESEARCHED) {
                            survived_officer_ids.push_back(officer_idx);
                        } else {
                            OFFICER::Kill_Officer(owner, officer_idx);
                        }
                    } else {
                        OFFICER::Move_Officer_To_Pool(owner, officer_idx);
                        ship->officer_id = game::NO_LEADER;
                    }
                }
            }
        }

        const auto attacking_player = factions::Player(battle.attacking_faction);
        const auto defending_player = factions::Player(battle.defending_faction);
        if (attacking_player != game::NO_PLAYER && defending_player != game::NO_PLAYER) {
            const auto relations = [&](int16_t amount, int16_t reason, int16_t value) {
                if (runtime_battle) NETMOX::Russ_Change_Relations(owner, amount, attacking_player, defending_player, reason, star_idx, value);
                else diplomac::Change_Relations(world, amount, attacking_player, defending_player, reason, star_idx, value);
            };
            if (colony_idx != game::NO_COLONY) {
                relations(-10000, 10, 1);
            }
            relations(size_sum * -15, 11, 0);
        }

        if (!survived_officer_ids.empty()) {
            for (const auto officer_idx : survived_officer_ids) {
                bool found = false;
                bool move_to_pool = false;
                auto& leader = world.leaders.at(officer_idx.id);
                int16_t player_idx = legacy_world::Encode_Player_Slot(leader.employer);

                for (int16_t i = 1; i < battle.combat_total_ship_count; i++) {
                    auto& unit = queue[i];
                    const auto ship_entry = world.ships.find(unit.ship_id);
                    auto* ship = ship_entry == world.ships.end() ? nullptr : &ship_entry->second;
                    if (unit.status == 0 && ship) {
                        if ((uint8_t)unit.player.code == player_idx) {
                            if (unit.officer_id == game::NO_LEADER) {
                                found = true;
                                ship->officer_id = officer_idx;
                                unit.officer_id = officer_idx;
                                if (auto* original = game::Find_Leader_Ship(world, leader)) original->officer_id = game::NO_LEADER;
                                game::Set_Leader_Ship(leader, *ship, -1);
                                break;
                            }
                            move_to_pool = true;
                        }
                    }
                }

                if (!found) {
                    if (move_to_pool) {
                        OFFICER::Move_Officer_To_Pool(owner, officer_idx);
                    } else {
                        OFFICER::Kill_Officer(owner, officer_idx);
                    }
                }
            }
        }

        for (int i = 0; i < battle.combat_total_ship_count; i++) {
            const auto& unit = queue[i];
            if (antares && unit.player.code == 8 && unit.status != 0 && unit.size <= 5) {
                antarans::Kill_Antaran_Defensive_Ship(world, unit.size);
            } else {
                const auto ship_entry = world.ships.find(unit.ship_id);
                auto* ship = ship_entry == world.ships.end() ? nullptr : &ship_entry->second;
                if (unit.status != 0 && ship) {
                    if (unit.player.code == 8) {
                        antarans::Kill_Antaran_Offensive_Ship(world, unit.size);
                    }
                    if (ship->officer_id != game::NO_LEADER) {
                        OFFICER::Move_Officer_To_Pool(owner, ship->officer_id);
                    }
                    SHIPS::Kill_Ship(world, *ship);
                }
            }
        }

        const auto retire_monster = [&](std::span<const game::id_ship> fleet, game::owner_slot monster, game::owner_slot victor) {
            if (fleet.empty()) return false;
            const auto ship = world.ships.find(fleet.front());
            if (ship == world.ships.end() || ship->second.d.ftl_type <= 0) return false;
            if (runtime_battle) NETMOX::Russ_Event_Monster_Update(owner, monster, game::NO_PLANET, victor);
            else EVENTS::Event_Monster_Update(world, monster, game::NO_PLANET, victor);
            return true;
        };
        if (result >= 1 && battle.attacking_faction.code < MAX_PLAYERS && battle.defending_faction.code >= 10) {
            if (retire_monster(plr2_ships, battle.defending_faction, battle.attacking_faction)) {
                result = 1;
            }
        }

        if (result <= -1 && battle.defending_faction.code < MAX_PLAYERS && battle.attacking_faction.code >= 10) {
            if (retire_monster(plr1_ships, battle.attacking_faction, battle.defending_faction)) {
                result = -1;
            }
        }

        if (report) Build_End_Of_Combat_Message(owner, battle, report->summary, report->summary_size, report->details,
            report->details_size, star_idx, colony_defense_flags, result);

        if (colony_idx != game::NO_COLONY) {
            const auto& colony = world.colonies.at(colony_idx);
            if (colony.n_pops == 0) {
                int16_t has_buildings = 0;
                for (int i = 0; i < BUILDING_COUNT; i++) {
                    has_buildings += colony.buildings[i];
                }

                if (has_buildings == 0) {
                    BOMB::Destroy_Colony(owner, colony_idx, 1);
                }
            }
        }

        return result;
    }

    int16_t Strategic_Combat(game::s_game& owner, std::span<const game::id_ship> attackers, std::span<const game::id_ship> defenders,
        game::s_star_destination destination, game::id_colony colony, char* summary, int32_t summary_size, char* details, int32_t details_size) {
        auto& world = owner.world;
        const auto matchup = Strategic_Matchup(world, attackers, defenders, destination, colony);
        if (!matchup) return 0;
        MOX2::action_func_t auto_fn;
        MOX2::Get_Auto_Function(&auto_fn);
        fields::Assign_Auto_Function(static_cast<MOX2::owned_action_func_t>(MAINSCR::Draw_Mini_Main_Screen), 1);
        game::s_strategic_combat_state battle{
            static_cast<s_qship*>(allocate::Allocate_First_Block_Aligned(MOX::screen_seg, kQCombatDataSize, alignof(s_qship)))};
        struct_::Clear_Structure(battle.qcombat_data, kQCombatDataSize);
        const s_strategic_report report{summary, summary_size, details, details_size};
        const auto result = Run_Strategic_Combat(owner, battle, attackers, defenders, destination, colony,
            *matchup, e_strategic_execution::live, &report);
        MOX2::Put_Auto_Function(&auto_fn);
        return result;
    }

    int16_t Strategic_Combat(game::s_game& owner, std::span<const game::id_ship> attackers,
        std::span<const game::id_ship> defenders, game::s_star_destination destination, game::id_colony colony) {
        auto& world = owner.world;
        const auto matchup = Strategic_Matchup(world, attackers, defenders, destination, colony);
        if (!matchup || matchup->attacker.code < 0 || matchup->attacker.code >= 15 ||
            matchup->defender.code < 0 || matchup->defender.code >= 15) return 0;
        size_t capacity = attackers.size() + defenders.size() + 2; // Planet and optional satellite.
        if (destination.kind == game::e_star_destination::antares) {
            for (int size = 0; size < 5; ++size) {
                capacity += std::max<int>(world.antarans.defensive_ships[size], size == 4 ? 1 : 0);
            }
        }
        if (capacity > INT16_MAX) return 0;
        std::vector<s_qship> queue(capacity);
        game::s_strategic_combat_state battle{queue.data()};
        return Run_Strategic_Combat(owner, battle, attackers, defenders, destination, colony,
            *matchup, e_strategic_execution::detached, nullptr);
    }

    static s_captain_bonuses Strategic_Captain_Bonuses(const game::s_game_state& world, std::span<const game::id_ship> keys) {
        s_captain_bonuses bonuses;
        for (const auto key : keys) {
            const auto ship = world.ships.find(key);
            if (ship == world.ships.end()) continue;
            if (!game::Assigned_Captain(world, ship->second)) continue;
            const auto captain = ship->second.officer_id;
            bonuses.helmsman = std::max(bonuses.helmsman, CMBTFIR2::Helmsman_Bonus(world, captain));
            bonuses.ordnance = std::max(bonuses.ordnance, CMBTFIR2::Leader_Ordnance_Bonus(world, captain));
            bonuses.engineer = std::max(bonuses.engineer, CMBTFIR2::Engineer_Bonus(world, captain));
            bonuses.weaponry = std::max(bonuses.weaponry, CMBTFIR2::Weaponry_Bonus(world, captain));
        }
        return bonuses;
    }

    static int16_t Get_Colony_Hits(const s_colony& colony);

    static void Qload_Ships(game::s_game_state& world, game::s_strategic_combat_state& battle,
        std::span<const game::id_ship> keys, int16_t beam_defense_bonus, int16_t damage_bonus, int16_t base_ocv_bonus) {
        int16_t player_idx;
        int16_t warp_bonus;
        int16_t best_armor_id;
        int16_t armor_absorption;
        int16_t special_ocv = 0;
        int16_t special_missile_dmg = 0;
        int16_t special_beam_def = 0;
        int16_t special_missile_def = 0;
        int16_t special_beam_dmg = 0;

        if (keys.empty()) {
            player_idx = legacy_world::Encode_Player_Slot(world.colonies.at(battle.cmbt_colony_id).owner);
        } else {
            const auto lead_entry = world.ships.find(keys.front());
            const auto* lead = lead_entry == world.ships.end() ? nullptr : &lead_entry->second;
            if (!lead) return;
            player_idx = lead->owner.code;
        }

        const auto owner = game::owner_slot{static_cast<int>(player_idx)};
        int16_t best_missile = INITSHIP::Best_Missile_Weapon(world, owner);
        int16_t best_beam = INITSHIP::Best_Beam_Weapon(world, owner);
        int16_t best_bomb = INITSHIP::Best_Bomb_Weapon(world, world.rules.strategic_combat_flag, owner);
        int16_t best_shield = INITSHIP::Best_Ship_Shield(world, owner);
        int16_t base_ocv = AIPOWER::Base_Generic_Ocv(world, owner);
        int16_t best_warp = INITSHIP::Best_Warp_Drive(world, owner);

        warp_bonus = (best_warp - 1) * 10;
        if (player_idx < MAX_PLAYERS) {
            warp_bonus += world.players[player_idx].traits[6];
        }

        best_armor_id = INITSHIP::Best_Armor(world, owner);
        armor_absorption = TECHDATA::armor[best_armor_id].ships_bonus;

        if (!keys.empty()) {
            for (const auto key : keys) {
                const auto ship_entry = world.ships.find(key);
                auto* ship = ship_entry == world.ships.end() ? nullptr : &ship_entry->second;
                if (ship && ship->d.ship_type == SHIP_TYPE_COMBAT) {
                    uint8_t ship_size = ship->d.size;
                    int16_t best_strat_special = INITSHIP::Best_Strat_Special_Weapon(world, owner, ship_size);
                    INITSHIP::Update_Strategic_Ship(world, world.rules.strategic_combat_flag, *ship);

                    s_qship* q = &battle.qcombat_data[battle.combat_total_ship_count];
                    q->player = ship->owner;
                    q->ship_id = key;
                    q->size = ship_size;
                    q->status = 0;
                    q->field3_0x4 = -1;
                    q->missile_weapon_id = best_missile;
                    q->beam_weapon_id = best_beam;
                    q->bomb_weapon_id = best_bomb;
                    q->special_weapon_id = best_strat_special;
                    q->shield_id = best_shield;

                    if ((uint8_t)q->player.code < 10) {
                        q->max_hits = (int16_t)(((int32_t)TECHDATA::hull_data[ship_size].strat_hits * (armor_absorption + 100)) / 100);
                    } else {
                        q->max_hits = TECHDATA::hull_data[ship_size].strat_hits;
                    }

                    q->missile_defense_bonus = 0;
                    q->beam_defense_bonus = TECHDATA::hull_data[ship_size].strat_def_bonus + warp_bonus;
                    q->base_ocv = base_ocv;
                    q->missile_damage_modifier = 0;
                    q->beam_damage_modifier = 0;

                    for (int16_t device_idx = 0; device_idx < 39; ++device_idx) {
                        if (struct_::Read_Bit_Field(ship->d.special_device_flags, device_idx) != 0 &&
                            struct_::Read_Bit_Field(ship->special_device_damage_flags, device_idx) == 0) {
                            int16_t bonus = TECHDATA::specials[device_idx].strategic;
                            switch (TECHDATA::specials[device_idx].category) {
                                case SPECIAL_CATEGORY_BEAM_ACCURACY:
                                    if (special_ocv < bonus) special_ocv = bonus;
                                    break;
                                case SPECIAL_CATEGORY_BEAM_DAMAGE:
                                    if (special_beam_dmg < bonus) special_beam_dmg = bonus;
                                    break;
                                case SPECIAL_CATEGORY_BEAM_DEFENSE:
                                    if (special_beam_def < bonus) special_beam_def = bonus;
                                    break;
                                case SPECIAL_CATEGORY_MISSILE_DEFENSE:
                                    if (special_missile_def < bonus) special_missile_def = bonus;
                                    break;
                                case SPECIAL_CATEGORY_MISSILE_DAMAGE:
                                    if (special_missile_dmg < bonus) special_missile_dmg = bonus;
                                    break;
                                case SPECIAL_CATEGORY_BEAM_MISSILE_DEFENSE:
                                    if (special_beam_def < bonus) special_beam_def = bonus;
                                    if (special_missile_def < bonus) special_missile_def = bonus;
                                    break;
                                case SPECIAL_CATEGORY_BEAM_MISSILE_DAMAGE:
                                    if (special_beam_dmg < bonus) special_beam_dmg = bonus;
                                    if (special_missile_dmg < bonus) special_missile_dmg = bonus;
                                    break;
                            }
                        }
                    }

                    q->base_ocv += base_ocv_bonus + special_ocv;
                    q->beam_defense_bonus += beam_defense_bonus + special_beam_def;
                    q->missile_defense_bonus += special_missile_def;
                    q->beam_damage_modifier += damage_bonus + special_beam_dmg;
                    q->missile_damage_modifier += damage_bonus + special_missile_dmg;
                    q->officer_id = game::Assigned_Captain(world, *ship) ? ship->officer_id : game::NO_LEADER;
                    q->structural_damage = ship->structural_damage;

                    battle.combat_total_ship_count++;
                }
            }
        }

        int16_t best_colony_strat_special = INITSHIP::Best_Strat_Special_Weapon(world, owner, 5);
        s_qship* q0 = &battle.qcombat_data[0];
        q0->size = 4;
        q0->ship_id = game::NO_SHIP;
        q0->field3_0x4 = -1;
        q0->structural_damage = 0;
        q0->max_hits = 0;
        q0->missile_weapon_id = 0;
        q0->beam_weapon_id = 0;
        q0->bomb_weapon_id = 0;
        q0->special_weapon_id = 0;
        q0->missile_defense_bonus = 0;
        q0->beam_defense_bonus = 0;

        if (battle.cmbt_colony_id == game::NO_COLONY || battle.defending_faction.code != player_idx) {
            q0->status = 2 /* INACTIVE */;
        } else {
            const auto& colony = world.colonies.at(battle.cmbt_colony_id);
            q0->player = factions::From_Player(colony.owner);
            q0->max_hits = Get_Colony_Hits(colony);
            q0->ship_id = game::NO_SHIP;

            if (colony.buildings[BUILDING_RADIATION_SHIELD] != 0) {
                q0->missile_defense_bonus += 10;
                q0->beam_defense_bonus = (int16_t)(q0->beam_defense_bonus * 10);
            }
            if (colony.buildings[BUILDING_BARRIER_SHIELD] != 0) {
                q0->missile_defense_bonus += 30;
                q0->beam_defense_bonus = (int16_t)(q0->beam_defense_bonus * 30);
            }
            if (colony.buildings[BUILDING_FLUX_SHIELD] != 0) {
                q0->missile_defense_bonus += 20;
                q0->beam_defense_bonus = (int16_t)(q0->beam_defense_bonus * 20);
            }

            q0->missile_weapon_id = 0;
            if (colony.buildings[BUILDING_MISSILE_BASE] != 0) {
                q0->missile_weapon_id = best_missile;
                battle.colony_defense_flags += 1;
            }
            if (colony.buildings[BUILDING_FIGHTER_GARRISON] != 0) {
                q0->special_weapon_id = best_colony_strat_special;
                battle.colony_defense_flags += 8;
            }
            if (colony.buildings[BUILDING_GROUND_BATTERIES] != 0) {
                q0->beam_weapon_id = best_beam;
                battle.colony_defense_flags += 2;
            }
            if (colony.buildings[BUILDING_STELLAR_CONVERTER] != 0) {
                battle.colony_defense_flags += 4;
            }

            if (battle.colony_defense_flags == 0) {
                q0->status = 2 /* INACTIVE */;
            } else {
                q0->status = 0 /* ACTIVE */;
            }

            const auto* colony_ptr = &colony;
            if (colony_ptr->buildings[BUILDING_STAR_BASE] != 0) {
                s_qship* qs = &battle.qcombat_data[battle.combat_total_ship_count];
                qs->player = factions::From_Player(colony_ptr->owner);
                qs->ship_id = game::NO_SHIP;
                qs->size = HULL_STAR_BASE;
                qs->status = 0;
                qs->field3_0x4 = -1;
                qs->missile_weapon_id = best_missile;
                qs->beam_weapon_id = best_beam;
                qs->bomb_weapon_id = best_bomb;
                qs->special_weapon_id = best_colony_strat_special;
                qs->shield_id = best_shield;
                qs->max_hits = (int16_t)(((armor_absorption + 100) * (int32_t)TECHDATA::hull_data[HULL_STAR_BASE].strat_hits) / 100);
                qs->missile_defense_bonus = 0;
                qs->beam_defense_bonus = TECHDATA::hull_data[HULL_STAR_BASE].strat_def_bonus;
                qs->base_ocv = base_ocv;
                qs->structural_damage = 0;
                battle.combat_total_ship_count++;
                return;
            }
            if (colony_ptr->buildings[BUILDING_BATTLESTATION] != 0) {
                s_qship* qs = &battle.qcombat_data[battle.combat_total_ship_count];
                qs->player = factions::From_Player(colony_ptr->owner);
                qs->ship_id = game::NO_SHIP;
                qs->size = HULL_BATTLESTATION;
                qs->status = 0;
                qs->field3_0x4 = -1;
                qs->missile_weapon_id = best_missile;
                qs->beam_weapon_id = best_beam;
                qs->bomb_weapon_id = best_bomb;
                qs->special_weapon_id = best_colony_strat_special;
                qs->shield_id = best_shield;
                qs->max_hits = (int16_t)(((armor_absorption + 100) * (int32_t)TECHDATA::hull_data[HULL_BATTLESTATION].strat_hits) / 100);
                qs->missile_defense_bonus = 0;
                qs->beam_defense_bonus = TECHDATA::hull_data[HULL_BATTLESTATION].strat_def_bonus;
                qs->base_ocv = base_ocv;
                qs->structural_damage = 0;
                battle.combat_total_ship_count++;
                return;
            }
            if (colony_ptr->buildings[BUILDING_STAR_FORTRESS] != 0) {
                s_qship* qs = &battle.qcombat_data[battle.combat_total_ship_count];
                qs->player = factions::From_Player(colony_ptr->owner);
                qs->ship_id = game::NO_SHIP;
                qs->size = HULL_STAR_FORTRESS;
                qs->status = 0;
                qs->field3_0x4 = -1;
                qs->missile_weapon_id = best_missile;
                qs->beam_weapon_id = best_beam;
                qs->bomb_weapon_id = best_bomb;
                qs->special_weapon_id = best_colony_strat_special;
                qs->shield_id = best_shield;
                qs->max_hits = (int16_t)(((armor_absorption + 100) * (int32_t)TECHDATA::hull_data[HULL_STAR_FORTRESS].strat_hits) / 100);
                qs->missile_defense_bonus = 0;
                qs->beam_defense_bonus = TECHDATA::hull_data[HULL_STAR_FORTRESS].strat_def_bonus;
                qs->base_ocv = base_ocv;
                qs->structural_damage = 0;
                battle.combat_total_ship_count++;
                return;
            }
        }
    }

    static void QLoad_Combat_Antaran_Ship(game::s_game_state& world, s_qship& ship, int16_t size_idx) {
        int16_t missile_id;
        int16_t beam_id;
        int16_t bomb_id;
        int16_t shield_id;
        int16_t ocv;
        int16_t armor_idx;
        int16_t absorption_percent;
        int16_t special_weapon_id;

        constexpr game::owner_slot antaran{NONPLAYER_SHIP_TYPE_ANTARAN};
        missile_id = INITSHIP::Best_Missile_Weapon(world, antaran);
        beam_id = INITSHIP::Best_Beam_Weapon(world, antaran);
        bomb_id = INITSHIP::Best_Bomb_Weapon(world, world.rules.strategic_combat_flag, antaran);
        shield_id = INITSHIP::Best_Ship_Shield(world, antaran);
        ocv = AIPOWER::Base_Generic_Ocv(world, antaran);
        armor_idx = INITSHIP::Best_Armor(world, antaran);

        // Explicit lookup based on struct layout and assembly
        absorption_percent = TECHDATA::armor[armor_idx].ships_bonus;

        special_weapon_id = INITSHIP::Best_Strat_Special_Weapon(world, antaran, size_idx);

        ship.player = game::owner_slot{8};
        ship.ship_id = game::NO_SHIP;
        ship.size = (uint8_t)size_idx;
        ship.status = 0;
        ship.field3_0x4 = -1;
        ship.missile_weapon_id = missile_id;
        ship.beam_weapon_id = beam_id;
        ship.bomb_weapon_id = bomb_id;
        ship.special_weapon_id = special_weapon_id;
        ship.shield_id = shield_id;

        if (ship.player.code <= 9) {
            ship.max_hits = (int16_t)(((int32_t)TECHDATA::hull_data[size_idx].strat_hits * (absorption_percent + 100)) / 100);
        } else {
            ship.max_hits = TECHDATA::hull_data[size_idx].strat_hits;
        }

        ship.missile_defense_bonus = 0;
        ship.beam_defense_bonus = TECHDATA::hull_data[size_idx].strat_def_bonus + 95 /* 0x5f */;
        ship.base_ocv = ocv + 45 /* 0x2d */;
        ship.missile_damage_modifier = 0;
        ship.beam_damage_modifier = 105 /* 0x69 */;
        ship.officer_id = game::NO_LEADER;
        ship.structural_damage = 0;
    }

    static void QLoad_Antaran_Defense_Fleet(game::s_game_state& world, game::s_strategic_combat_state& battle) {
        auto& defensive_ships = world.antarans.defensive_ships;
        if (defensive_ships[4] < 1) {
            defensive_ships[4] = 1;
        }

        for (int16_t ship_type = 0; ship_type < 5; ++ship_type) {
            int16_t count = defensive_ships[ship_type];
            if (count > 0) {
                for (int16_t i = 0; i < count; ++i) {
                    QLoad_Combat_Antaran_Ship(world, battle.qcombat_data[battle.combat_total_ship_count], ship_type);
                    battle.combat_total_ship_count++;
                    battle.combat_defender_count++;
                }
            }
        }

        s_qship* qship = &battle.qcombat_data[battle.combat_total_ship_count];

        qship->player = game::owner_slot{8};
        qship->ship_id = game::NO_SHIP;
        qship->size = HULL_STAR_FORTRESS;
        qship->status = 0;
        qship->field3_0x4 = -1;
        qship->missile_weapon_id = INITSHIP::Best_Missile_Weapon(world, game::owner_slot{8});
        qship->beam_weapon_id = INITSHIP::Best_Beam_Weapon(world, game::owner_slot{8});
        qship->bomb_weapon_id = 0;
        qship->special_weapon_id = 0;
        qship->shield_id = 7;
        qship->max_hits = (int16_t)(((int32_t)TECHDATA::hull_data[HULL_STAR_FORTRESS].strat_hits * 1000) / 100);
        qship->missile_defense_bonus = 0;
        qship->beam_defense_bonus = TECHDATA::hull_data[HULL_STAR_FORTRESS].strat_def_bonus + 45 /* 0x2d */;
        qship->base_ocv = AIPOWER::Base_Generic_Ocv(world, qship->player) + 45 /* 0x2d */;
        qship->missile_damage_modifier = 0;
        qship->beam_damage_modifier = 105 /* 0x69 */;
        qship->structural_damage = 0;

        battle.combat_total_ship_count++;
        battle.combat_defender_count++;
    }

    void Message_Box_Titled(game::s_game& owner, char* summary, char* details) {
        TEXTBOX::Do_Text_Box(owner, summary, details, 0);
    }

    static void Resolve_Strat_Colony_Damage(game::s_game& owner, game::s_strategic_combat_state& battle) {
        auto& world = owner.world;
        auto& planet = battle.qcombat_data[0];
        if (static_cast<uint8_t>(planet.status) > 1 || planet.structural_damage < 40 || battle.cmbt_colony_id == game::NO_COLONY) return;
        const auto remove = [&](uint8_t flag, int16_t building) {
            if (planet.structural_damage < 40 || (battle.colony_defense_flags & flag) == 0) return;
            battle.colony_defense_flags ^= flag;
            ERICNET::Remove_Building(owner, battle.cmbt_colony_id, building);
            if (building == BUILDING_GROUND_BATTERIES) planet.missile_defense_bonus -= 10;
            planet.structural_damage -= 40;
        };
        remove(0x4, BUILDING_STELLAR_CONVERTER);
        remove(0x1, BUILDING_MISSILE_BASE);
        remove(0x2, BUILDING_GROUND_BATTERIES);
        remove(0x8, BUILDING_FIGHTER_GARRISON);
        planet.structural_damage %= 40;
        if (battle.colony_defense_flags == 0 && planet.status == 0) {
            planet.status = 1;
        }
    }

    int16_t __cdecl Combat_Satelite_Check(uint8_t type) {
        if (type == BUILDING_BATTLESTATION || type == BUILDING_STAR_BASE || type == BUILDING_STAR_FORTRESS) {
            return 1;
        }
        return 0;
    }

    /**
     * Calculates total hits for a colony during combat based on population, 
     * military units, and non-satellite buildings.
     */
    static int16_t Get_Colony_Hits(const s_colony& colony) {

        // Start hits count with population and military units (tanks/infantry)
        // Note: population is treated as unsigned byte here.
        int16_t hits = (uint8_t)colony.n_pops + colony.military[0] + colony.military[1];

        // Add 1 hit for every building that is not a combat satellite
        for (uint8_t i = 0; i < BUILDING_COUNT; ++i) {
            if (colony.buildings[i] != 0) {
                if (Combat_Satelite_Check(i) == 0) {
                    hits++;
                }
            }
        }

        // Each "hit" unit represents 40 actual hit points
        return hits * 40;
    }

    void __cdecl Get_Non_Player_Name(game::owner_slot owner, char* out_name, int32_t out_name_size) {
        if (out_name_size <= 0) {
            return;
        }

        const char* name = "";

        switch (owner.code) {
            case 8:
                name = s_Antaran_00557e54;
                break;
            case 9:
                name = s_Guardian_00557e48;
                break;
            case 10:
                name = s_Amoeba_00557e40;
                break;
            case 11:
                name = s_Crystal_00557e24;
                break;
            case 12:
                name = s_Dragon_00557e38;
                break;
            case 13:
                name = s_Eel_00557e2c;
                break;
            case 14:
                name = s_Hydra_00557e30;
                break;
            default:
                break;
        }

        strlcpy(out_name, name, (size_t)out_name_size);
    }

    static void Build_End_Of_Combat_Message(game::s_game& owner, const game::s_strategic_combat_state& battle,
        char* result_msg, int32_t result_msg_size, char* stats_msg, int32_t stats_msg_size,
        int16_t star_idx, int16_t colony_damage_flags, int16_t outcome_type) {
        const auto& world = owner.world;
        if (result_msg_size <= 0 || stats_msg_size <= 0) {
            return;
        }

        const size_t result_capacity = (size_t)result_msg_size;
        const size_t stats_capacity = (size_t)stats_msg_size;
        int16_t attacker_total_ships[SHIP_SIZE_COUNT];
        int16_t attacker_lost_ships[SHIP_SIZE_COUNT];
        int16_t defender_total_ships[SHIP_SIZE_COUNT];
        int16_t defender_lost_ships[SHIP_SIZE_COUNT];
        int16_t special_hull_idx = -1;
        int16_t special_alive = 1;
        char attacker_race_name[20];
        char defender_race_name[20];
        char itoa_buffer[12];
        char result_prefix[80];
        char msg_buffer[80];

        for (int i = 0; i < SHIP_SIZE_COUNT; ++i) {
            attacker_total_ships[i] = 0;
            attacker_lost_ships[i] = 0;
            defender_total_ships[i] = 0;
            defender_lost_ships[i] = 0;
        }

        if (battle.combat_total_ship_count > 1) {
            for (int i = 1; i < battle.combat_total_ship_count; ++i) {
                const s_qship* ship = &battle.qcombat_data[i];
                uint8_t size = ship->size;
                if (size < SHIP_SIZE_COUNT) {
                    if (ship->player == battle.attacking_faction) {
                        if (ship->status == 0) {
                            attacker_total_ships[size]++;
                        } else {
                            attacker_lost_ships[size]++;
                        }
                    } else {
                        if (ship->status == 0) {
                            defender_total_ships[size]++;
                        } else {
                            defender_lost_ships[size]++;
                        }
                    }
                } else {
                    special_hull_idx = (int16_t)size;
                    special_alive = (ship->status == 0);
                }
            }
        }

        for (int i = 0; i < SHIP_SIZE_COUNT; ++i) {
            attacker_total_ships[i] += attacker_lost_ships[i];
            defender_total_ships[i] += defender_lost_ships[i];
        }

        KEN::Ken_Get_Text_Message(owner, 98 /* 0x62 */, result_prefix, 80);
        strlcpy(result_msg, result_prefix, result_capacity);

        const char* location_name;
        if (star_idx == game::ANTARES_POSITION) {
            location_name = string::s_Antares;
        } else if (battle.cmbt_colony_id == game::NO_COLONY) {
            location_name = world.stars.at(game::Star_Key_At_Slot(world, star_idx)).name;
        } else {
            location_name = HACCESS::Get_Planet_Name(world, world.colonies.at(battle.cmbt_colony_id).planet_id);
        }
        strlcat(result_msg, location_name, result_capacity);

        if (battle.attacking_faction.code < MAX_PLAYERS) {
            strlcpy(attacker_race_name, world.players[battle.attacking_faction.code].race_name, sizeof(attacker_race_name));
        } else {
            Get_Non_Player_Name(battle.attacking_faction, attacker_race_name, sizeof(attacker_race_name));
        }

        if (battle.defending_faction.code < MAX_PLAYERS) {
            strlcpy(defender_race_name, world.players[battle.defending_faction.code].race_name, sizeof(defender_race_name));
        } else {
            Get_Non_Player_Name(battle.defending_faction, defender_race_name, sizeof(defender_race_name));
        }

        strlcpy(stats_msg, string::s_X35, stats_capacity);
        strlcat(stats_msg, attacker_race_name, stats_capacity);
        strlcat(stats_msg, string::s_X255, stats_capacity);
        strlcat(stats_msg, defender_race_name, stats_capacity);
        strlcat(stats_msg, string::s_Newline, stats_capacity);

        KEN::Ken_Get_Text_Message(owner, 99 /* 0x63 */, msg_buffer, 80);
        strlcat(stats_msg, msg_buffer, stats_capacity);
        strlcat(stats_msg, string::s_Xplus25, stats_capacity);

        KEN::Ken_Get_Text_Message(owner, 100 /* 0x64 */, msg_buffer, 80);
        strlcat(stats_msg, msg_buffer, stats_capacity);
        strlcat(stats_msg, string::s_X227, stats_capacity);

        KEN::Ken_Get_Text_Message(owner, 99 /* 0x63 */, msg_buffer, 80);
        strlcat(stats_msg, msg_buffer, stats_capacity);
        strlcat(stats_msg, string::s_Xplus21, stats_capacity);

        KEN::Ken_Get_Text_Message(owner, 100 /* 0x64 */, msg_buffer, 80);
        strlcat(stats_msg, msg_buffer, stats_capacity);
        strlcat(stats_msg, string::s_Newline, stats_capacity);

        for (int i = 0; i < SHIP_SIZE_COUNT; ++i) {
            if (attacker_total_ships[i] + defender_total_ships[i] > 0) {
                strlcat(stats_msg, string::s_X18, stats_capacity);
                if (attacker_total_ships[i] == 0) {
                    strlcat(stats_msg, string::s_Dash, stats_capacity);
                } else {
                    snprintf(itoa_buffer, sizeof(itoa_buffer), "%i", attacker_total_ships[i]);
                    strlcat(stats_msg, itoa_buffer, stats_capacity);
                }

                strlcat(stats_msg, string::s_X80, stats_capacity);
                if (attacker_lost_ships[i] == 0) {
                    strlcat(stats_msg, string::s_Dash, stats_capacity);
                } else {
                    snprintf(itoa_buffer, sizeof(itoa_buffer), "%i", attacker_lost_ships[i]);
                    strlcat(stats_msg, itoa_buffer, stats_capacity);
                }

                strlcat(stats_msg, string::s_X120, stats_capacity);
                strlcat(stats_msg, TECHDATA::hull_data[i].size_name, stats_capacity);

                strlcat(stats_msg, string::s_X250, stats_capacity);
                if (defender_total_ships[i] == 0) {
                    strlcat(stats_msg, string::s_Dash, stats_capacity);
                } else {
                    snprintf(itoa_buffer, sizeof(itoa_buffer), "%i", defender_total_ships[i]);
                    strlcat(stats_msg, itoa_buffer, stats_capacity);
                }

                strlcat(stats_msg, string::s_X312, stats_capacity);
                if (defender_lost_ships[i] == 0) {
                    strlcat(stats_msg, string::s_Dash, stats_capacity);
                } else {
                    snprintf(itoa_buffer, sizeof(itoa_buffer), "%i", defender_lost_ships[i]);
                    strlcat(stats_msg, itoa_buffer, stats_capacity);
                }
                strlcat(stats_msg, string::s_Newline, stats_capacity);
            }
        }

        if (special_hull_idx != -1) {
            strlcat(stats_msg, string::s_X120, stats_capacity);
            strlcat(stats_msg, TECHDATA::hull_data[special_hull_idx].name, stats_capacity);
            strlcat(stats_msg, string::s_X250, stats_capacity);
            strlcat(stats_msg, string::s_1, stats_capacity);
            strlcat(stats_msg, string::s_X312, stats_capacity);
            if (special_alive) {
                strlcat(stats_msg, string::s_Dash, stats_capacity);
            } else {
                strlcat(stats_msg, string::s_1, stats_capacity);
            }
            strlcat(stats_msg, string::s_Newline, stats_capacity);
        }

        if (colony_damage_flags & 0x1) {
            strlcat(stats_msg, string::s_X120, stats_capacity);
            strlcat(stats_msg, TECHDATA::buildings[BUILDING_MISSILE_BASE].name, stats_capacity);
            strlcat(stats_msg, string::s_X250, stats_capacity);
            strlcat(stats_msg, string::s_1, stats_capacity);
            strlcat(stats_msg, string::s_X312, stats_capacity);
            if (owner.Combat().colony_defense_flags & 0x1) {
                strlcat(stats_msg, string::s_Dash, stats_capacity);
            } else {
                strlcat(stats_msg, string::s_1, stats_capacity);
            }
            strlcat(stats_msg, string::s_Newline, stats_capacity);
        }

        if (colony_damage_flags & 0x2) {
            strlcat(stats_msg, string::s_X120, stats_capacity);
            strlcat(stats_msg, TECHDATA::buildings[BUILDING_GROUND_BATTERIES].name, stats_capacity);
            strlcat(stats_msg, string::s_X250, stats_capacity);
            strlcat(stats_msg, string::s_1, stats_capacity);
            strlcat(stats_msg, string::s_X312, stats_capacity);
            if (owner.Combat().colony_defense_flags & 0x2) {
                strlcat(stats_msg, string::s_Dash, stats_capacity);
            } else {
                strlcat(stats_msg, string::s_1, stats_capacity);
            }
            strlcat(stats_msg, string::s_Newline, stats_capacity);
        }

        if (colony_damage_flags & 0x8) {
            strlcat(stats_msg, string::s_X120, stats_capacity);
            strlcat(stats_msg, TECHDATA::buildings[BUILDING_FIGHTER_GARRISON].name, stats_capacity);
            strlcat(stats_msg, string::s_X250, stats_capacity);
            strlcat(stats_msg, string::s_1, stats_capacity);
            strlcat(stats_msg, string::s_X312, stats_capacity);
            if (owner.Combat().colony_defense_flags & 0x8) {
                strlcat(stats_msg, string::s_Dash, stats_capacity);
            } else {
                strlcat(stats_msg, string::s_1, stats_capacity);
            }
            strlcat(stats_msg, string::s_Newline, stats_capacity);
        }

        if (colony_damage_flags & 0x4) {
            strlcat(stats_msg, string::s_X120, stats_capacity);
            strlcat(stats_msg, TECHDATA::buildings[BUILDING_STELLAR_CONVERTER].name, stats_capacity);
            strlcat(stats_msg, string::s_X250, stats_capacity);
            strlcat(stats_msg, string::s_1, stats_capacity);
            strlcat(stats_msg, string::s_X312, stats_capacity);
            if (owner.Combat().colony_defense_flags & 0x4) {
                strlcat(stats_msg, string::s_Dash, stats_capacity);
            } else {
                strlcat(stats_msg, string::s_1, stats_capacity);
            }
            strlcat(stats_msg, string::s_Newline, stats_capacity);
        }

        strlcat(stats_msg, string::s_Newline2, stats_capacity);
        strlcat(stats_msg, string::s_2, stats_capacity);
        if (outcome_type > 0) {
            KEN::Ken_Get_Text_Message(owner, 101 /* 0x65 */, msg_buffer, 80);
        } else if (outcome_type < 0) {
            KEN::Ken_Get_Text_Message(owner, 102 /* 0x66 */, msg_buffer, 80);
        } else {
            KEN::Ken_Get_Text_Message(owner, 103 /* 0x67 */, msg_buffer, 80);
        }
        strlcat(stats_msg, msg_buffer, stats_capacity);
    }

    static int16_t Run_Strategic_Bombardment(game::s_game& owner, game::s_strategic_combat_state& battle,
        std::span<const game::id_ship> attackers, game::id_colony colony_id, game::owner_slot attacker) {
        auto& world = owner.world;
        battle.cmbt_colony_id = colony_id;
        battle.combat_attacker_count = static_cast<int16_t>(attackers.size());
        battle.combat_defender_count = 0;
        battle.attacking_faction = attacker;
        battle.defending_faction = factions::From_Player(world.colonies.at(colony_id).owner);
        battle.combat_total_ship_count = 1;
        battle.colony_defense_flags = 0;

        Qload_Ships(world, battle, attackers, 0, 0, 0);
        Qload_Ships(world, battle, {}, 0, 0, 0);

        int16_t rounds = 0;
        do {
            int16_t ship_idx = 1;
            if (battle.combat_total_ship_count > 1) {
                do {
                    Missile_Attack(world, battle, ship_idx, 0);
                    Beam_Attack(owner, battle, ship_idx, 0);
                    Strat_Bomb_Attack(world, battle, ship_idx);

                    if (battle.qcombat_data->structural_damage > 30000) {
                        rounds = 6;
                        break;
                    }
                    ship_idx++;
                } while (ship_idx < battle.combat_total_ship_count);
            }
            rounds++;
        } while (rounds < 3);

        return battle.qcombat_data->structural_damage / 40;
    }

    static int16_t Strategic_Bombardment(game::s_game& owner, std::span<const game::id_ship> attackers, game::id_colony colony_id) {
        auto& world = owner.world;
        if (attackers.empty()) return 0;
        const auto lead = world.ships.find(attackers.front());
        if (lead == world.ships.end()) return 0;
        game::s_strategic_combat_state battle{
            static_cast<s_qship*>(allocate::Allocate_First_Block_Aligned(MOX::screen_seg, kQCombatDataSize, alignof(s_qship)))};
        return Run_Strategic_Bombardment(owner, battle, attackers, colony_id, lead->second.owner);
    }

    static std::vector<game::id_ship> Collect_Bombardment_Fleet(const game::s_game_state& world, const s_combat_bomb_result& result) {
        std::vector<game::id_ship> ships;
        const auto planet_idx = world.colonies.at(result.colony_id.get()).planet_id;
        const auto star_row = game::Star_Slot(world, world.planets.at(planet_idx).star_id);
        for (const auto key : game::Ships_In_Battle_Orbit(world, star_row, game::Received_Combat_Order(world, star_row))) {
            const auto ship_entry = world.ships.find(key);
            const auto* ship = ship_entry == world.ships.end() ? nullptr : &ship_entry->second;
            if (ship && ship->owner == result.attacker.get() && ship->status == 0 && ship->d.ship_type == SHIP_TYPE_COMBAT) {
                ships.push_back(key);
            }
        }
        return ships;
    }

    static void Set_Strategic_Hits(s_combat_bomb_result& result, int16_t hits) {
        result.bomb_hits_remaining = hits;
        result.is_planetary_hit = 1;
        result.bio_hits_remaining = 0;
        result.is_bio_weapon = 0;
    }

    void Strategic_Bombardment(game::s_game& owner, s_combat_bomb_result& result) {
        auto& world = owner.world;
        const auto colony_id = result.colony_id.get();
        const auto attackers = world.colonies.contains(colony_id) ? Collect_Bombardment_Fleet(world, result) : std::vector<game::id_ship>{};
        if (attackers.empty()) {
            Set_Strategic_Hits(result, 0);
            return;
        }

        // Slot zero represents the planet; the loader may add one orbital satellite.
        std::vector<s_qship> queue(attackers.size() + 2);
        game::s_strategic_combat_state battle{queue.data()};
        Set_Strategic_Hits(result, Run_Strategic_Bombardment(owner, battle, attackers, colony_id, result.attacker.get()));
    }

    void Bombardment(game::s_game& owner, s_combat_bomb_result* result) {
        struct_::Clear_Structure(&MOX::combat_bomb_result, sizeof(s_combat_bomb_result));
        auto ships = Collect_Bombardment_Fleet(owner.world, *result);
        if (owner.world.rules.strategic_combat_flag == 1) {
            Set_Strategic_Hits(*result, Strategic_Bombardment(owner, ships, result->colony_id.get()));
        } else {
            Tactical_Bombardment(owner, ships, result);
        }
    }

} // namespace COMBAT
