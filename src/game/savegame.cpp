#include "pch.h"
#include "antaran_serialization.h"
#include "council_serialization.h"

#include "leader_serialization.h"
#include "legacy_ids.h"
#include "ship_ids.h"
#include "planet_serialization.h"
#include "player_contact_serialization.h"
#include "star_serialization.h"
#include "ship_serialization.h"
#include "notice_serialization.h"
#include "event_serialization.h"
#include "colony_serialization.h"
#include "colony_roster_serialization.h"
#include "settler_serialization.h"

#include "game/savegame.h"
#include "game/game_origin.h"
#include "creation_serialization.h"
#include "history_serialization.h"
#include "nebula_serialization.h"
#include "colony_reservations.h"
#include "game_runtime.h"

#include "config/config_loader.h"
#include "config/config_snapshot.h"
#include "config/mod_manager.h"
#include "game/save_sections.h"
#include "lua/lua_game.h"
#include "lua/lua_game_ship_identity.h"
#include "lua/lua_network.h"
#include "lua/lua_registry.h"
#include "lua/lua_save.h"

namespace SAVEGAME {
    namespace {
        constexpr uint16_t LEGACY_VERSION = 0;
        constexpr uint16_t ANTARAN_RUNTIME_STATE_VERSION = 3;
        constexpr uint16_t FREIGHT_CAPACITY_VERSION = 3;
        constexpr uint16_t CONFIG_SNAPSHOT_VERSION = 3;
        constexpr uint16_t JUMP_GATE_REDIRECT_STATE_VERSION = 4;
        constexpr uint16_t LUA_SAVE_SNAPSHOT_VERSION = 5;
        constexpr uint16_t EXPANDED_SHIP_CAPACITY_VERSION = 6;
        constexpr int PREVIOUS_MAX_SHIPS = 9000;
        constexpr size_t SETTINGS_RESERVED_OFFSET = 0xE4;
        const uint8_t ZEROES[512] = {};
        bool pending_loaded_config_message = false;

        static_assert(ORIGINAL_MAX_STARS == 72, "save version 0 requires 72 stars");
        static_assert(MAX_STARS >= ORIGINAL_MAX_STARS, "star capacity cannot load version 0 saves");
        static_assert(MAX_PLANETS >= ORIGINAL_MAX_PLANETS, "planet capacity cannot load version 0 saves");
        static_assert(MAX_COLONIES >= ORIGINAL_MAX_COLONIES, "colony capacity cannot load version 0 saves");
        static_assert(ORIGINAL_MAX_SHIPS == 500, "save version 0 requires 500 ship records");
        static_assert(MAX_SHIPS >= ORIGINAL_MAX_SHIPS, "ship capacity cannot load version 0 saves");
        static_assert(MAX_SHIPS >= PREVIOUS_MAX_SHIPS, "ship capacity cannot load version 5 saves");
        static_assert(ORIGINAL_MAX_FREIGHTED_SETTLERS == 25,
            "save versions 0 through 2 require 25 freight records");
        static_assert(MAX_FREIGHTED_SETTLERS >= ORIGINAL_MAX_FREIGHTED_SETTLERS,
            "freight capacity cannot load classic saves");
        static_assert(offsetof(s_settings, version) == 0xE2, "settings version offset mismatch");

        void Initialize_Unused_Star(s_star_data* star) {
            memset(star, 0, sizeof(*star));
            star->owner = game::NO_OWNER;
            star->colonize_player = game::NO_OWNER;
            star->wormhole_star_id = game::NO_STAR;
            star->next_wfi_in_list = game::NO_STAR;
            std::ranges::fill(star->officer_id, game::NO_LEADER);
            // Packed fields: fill bytewise rather than through int16_t&.
            for (auto& link : star->orbit_planet_ids) link = game::NO_PLANET;
            memset(star->relocate_ship_to, 0xFF, sizeof(star->relocate_ship_to));
            std::ranges::fill(star->surrender_to, game::star_surrender_order::None());
        }

        void Write_Zeroes(SERIAL::Writer_* writer, size_t size) {
            while (size != 0) {
                size_t chunk = size < sizeof(ZEROES) ? size : sizeof(ZEROES);
                writer->Write_Bytes(ZEROES, chunk);
                size -= chunk;
            }
        }

        // These arrays are members of packed structures and may not be
        // naturally aligned, so copy each element bytewise.
        void Write_Int16_Array(SERIAL::Writer_* writer, const void* values, size_t count) {
            const uint8_t* bytes = static_cast<const uint8_t*>(values);
            for (size_t i = 0; i < count; ++i) {
                writer->Write_Int16(unaligned::Load<int16_t>(bytes + i * sizeof(int16_t)));
            }
        }

        void Read_Int16_Array(SERIAL::Reader_* reader, void* values, size_t count) {
            uint8_t* bytes = static_cast<uint8_t*>(values);
            for (size_t i = 0; i < count; ++i) {
                unaligned::Store<int16_t>(bytes + i * sizeof(int16_t), reader->Read_Int16());
            }
        }

        void Write_Uint16_Array(SERIAL::Writer_* writer, const void* values, size_t count) {
            const uint8_t* bytes = static_cast<const uint8_t*>(values);
            for (size_t i = 0; i < count; ++i) {
                writer->Write_Uint16(unaligned::Load<uint16_t>(bytes + i * sizeof(uint16_t)));
            }
        }

        void Read_Uint16_Array(SERIAL::Reader_* reader, void* values, size_t count) {
            uint8_t* bytes = static_cast<uint8_t*>(values);
            for (size_t i = 0; i < count; ++i) {
                unaligned::Store<uint16_t>(bytes + i * sizeof(uint16_t), reader->Read_Uint16());
            }
        }

        void Write_Int32_Array(SERIAL::Writer_* writer, const void* values, size_t count) {
            const uint8_t* bytes = static_cast<const uint8_t*>(values);
            for (size_t i = 0; i < count; ++i) {
                writer->Write_Int32(unaligned::Load<int32_t>(bytes + i * sizeof(int32_t)));
            }
        }

        void Read_Int32_Array(SERIAL::Reader_* reader, void* values, size_t count) {
            uint8_t* bytes = static_cast<uint8_t*>(values);
            for (size_t i = 0; i < count; ++i) {
                unaligned::Store<int32_t>(bytes + i * sizeof(int32_t), reader->Read_Int32());
            }
        }

        void Write_Settings(SERIAL::Writer_* writer, const s_settings* settings) {
            writer->Write_Uint8(settings->end_of_turn_summary);
            writer->Write_Uint8(settings->end_of_turn_wait);
            writer->Write_Uint8(settings->random_events);
            writer->Write_Uint8(settings->enemy_moves);
            writer->Write_Uint8(settings->expanding_help);
            writer->Write_Uint8(settings->auto_select_ships);
            writer->Write_Uint8(settings->animations_on);
            writer->Write_Uint8(settings->auto_select_colony);
            writer->Write_Uint8(settings->show_relocation_lines);
            writer->Write_Uint8(settings->show_gnn_report);
            writer->Write_Uint8(settings->auto_delete_tg_housing);
            writer->Write_Uint8(settings->auto_saves);
            writer->Write_Uint8(settings->only_show_serious_turn_summary_reports);
            writer->Write_Uint8(settings->ship_initiative);
            writer->Write_Int8(settings->tactical_combat_speed);
            writer->Write_Int8(settings->message_delay);
            writer->Write_Uint8(settings->field16_0x10);
            writer->Write_Uint8(settings->sound_fx_on);
            writer->Write_Int8(settings->sound_fx_level);
            writer->Write_Uint8(settings->music_on);
            writer->Write_Int8(settings->music_level);
            writer->Write_Int8(settings->active_save_slot);
            writer->Write_Uint8(settings->multi_player_game_type);
            writer->Write_Bytes(settings->net_game_name, sizeof(settings->net_game_name));
            writer->Write_Bytes(settings->online_settings.reserved_0x00, sizeof(settings->online_settings.reserved_0x00));
            writer->Write_Bytes(settings->online_settings.endpoint, sizeof(settings->online_settings.endpoint));
            writer->Write_Bytes(settings->online_settings.reserved_0x2f, sizeof(settings->online_settings.reserved_0x2f));
            writer->Write_Bytes(settings->online_init_string, sizeof(settings->online_init_string));
            writer->Write_Bytes(reinterpret_cast<const uint8_t*>(settings) + 0xAE, 5);
            writer->Write_Int8(settings->online_initialized);
            writer->Write_Int8(settings->combat_speedx2_flag);
            writer->Write_Int8(settings->combat_legal_moves_flag);
            writer->Write_Int8(settings->combat_missile_impact_flag);
            writer->Write_Int8(settings->combat_shields_arc_flag);
            writer->Write_Int8(settings->combat_grid_flag);
            writer->Write_Bytes(reinterpret_cast<const uint8_t*>(settings) + 0xB9, 0x19);
            writer->Write_Uint8(settings->language);
            writer->Write_Uint8(settings->xenons_exist);
            writer->Write_Int8(settings->game_difficulty);
            writer->Write_Int8(settings->number_of_players);
            writer->Write_Int8(settings->galaxy_size);
            writer->Write_Int8(settings->galaxy_age);
            writer->Write_Uint8(settings->strategic_combat_flag);
            writer->Write_Int8(settings->starting_civilization_level);
            writer->Write_Uint32(settings->start_of_game_seed);
            writer->Write_Int16(settings->sound_driver_id);
            writer->Write_Int16(settings->music_driver_id);
            writer->Write_Uint16(settings->version);
            writer->Write_Bytes(reinterpret_cast<const uint8_t*>(settings) + SETTINGS_RESERVED_OFFSET,
                SETTINGS_BYTES - SETTINGS_RESERVED_OFFSET);
        }

        void Read_Settings(SERIAL::Reader_* reader, s_settings* settings) {
            settings->end_of_turn_summary = reader->Read_Uint8();
            settings->end_of_turn_wait = reader->Read_Uint8();
            settings->random_events = reader->Read_Uint8();
            settings->enemy_moves = reader->Read_Uint8();
            settings->expanding_help = reader->Read_Uint8();
            settings->auto_select_ships = reader->Read_Uint8();
            settings->animations_on = reader->Read_Uint8();
            settings->auto_select_colony = reader->Read_Uint8();
            settings->show_relocation_lines = reader->Read_Uint8();
            settings->show_gnn_report = reader->Read_Uint8();
            settings->auto_delete_tg_housing = reader->Read_Uint8();
            settings->auto_saves = reader->Read_Uint8();
            settings->only_show_serious_turn_summary_reports = reader->Read_Uint8();
            settings->ship_initiative = reader->Read_Uint8();
            settings->tactical_combat_speed = reader->Read_Int8();
            settings->message_delay = reader->Read_Int8();
            settings->field16_0x10 = reader->Read_Uint8();
            settings->sound_fx_on = reader->Read_Uint8();
            settings->sound_fx_level = reader->Read_Int8();
            settings->music_on = reader->Read_Uint8();
            settings->music_level = reader->Read_Int8();
            settings->active_save_slot = reader->Read_Int8();
            settings->multi_player_game_type = reader->Read_Uint8();
            reader->Read_Bytes(settings->net_game_name, sizeof(settings->net_game_name));
            reader->Read_Bytes(settings->online_settings.reserved_0x00, sizeof(settings->online_settings.reserved_0x00));
            reader->Read_Bytes(settings->online_settings.endpoint, sizeof(settings->online_settings.endpoint));
            reader->Read_Bytes(settings->online_settings.reserved_0x2f, sizeof(settings->online_settings.reserved_0x2f));
            reader->Read_Bytes(settings->online_init_string, sizeof(settings->online_init_string));
            reader->Read_Bytes(reinterpret_cast<uint8_t*>(settings) + 0xAE, 5);
            settings->online_initialized = reader->Read_Int8();
            settings->combat_speedx2_flag = reader->Read_Int8();
            settings->combat_legal_moves_flag = reader->Read_Int8();
            settings->combat_missile_impact_flag = reader->Read_Int8();
            settings->combat_shields_arc_flag = reader->Read_Int8();
            settings->combat_grid_flag = reader->Read_Int8();
            reader->Read_Bytes(reinterpret_cast<uint8_t*>(settings) + 0xB9, 0x19);
            settings->language = reader->Read_Uint8();
            settings->xenons_exist = reader->Read_Uint8();
            settings->game_difficulty = reader->Read_Int8();
            settings->number_of_players = reader->Read_Int8();
            settings->galaxy_size = reader->Read_Int8();
            settings->galaxy_age = reader->Read_Int8();
            settings->strategic_combat_flag = reader->Read_Uint8();
            settings->starting_civilization_level = reader->Read_Int8();
            settings->start_of_game_seed = reader->Read_Uint32();
            settings->sound_driver_id = reader->Read_Int16();
            settings->music_driver_id = reader->Read_Int16();
            settings->version = reader->Read_Uint16();
            reader->Read_Bytes(reinterpret_cast<uint8_t*>(settings) + SETTINGS_RESERVED_OFFSET,
                SETTINGS_BYTES - SETTINGS_RESERVED_OFFSET);
        }

        void Write_Player(SERIAL::Writer_* writer, const s_player* player, const game::s_game_state& state) {
            writer->Write_Int8(player->picture);
            writer->Write_Bytes(player->name, sizeof(player->name));
            writer->Write_Bytes(player->race_name, sizeof(player->race_name));
            writer->Write_Uint8(player->eliminated);
            writer->Write_Uint8(player->race);
            writer->Write_Uint8(player->color);
            writer->Write_Uint8(player->personality);
            writer->Write_Uint8(player->objectives);
            writer->Write_Uint32(player->home_planet_id.id);
            writer->Write_Int16(player->network_player_id);
            writer->Write_Int8(player->player_done_flags);
            writer->Write_Int16(player->dead_field);
            writer->Write_Int8(player->research_breakthrough);
            writer->Write_Uint8(player->tax_rate);
            writer->Write_Int32(player->bc);
            writer->Write_Int16(player->n_freighters);
            writer->Write_Int16(player->surplus_freighters);
            writer->Write_Int16(player->command_points);
            writer->Write_Int16(player->command_points_used);
            writer->Write_Int16(player->food_freighted);
            writer->Write_Int16(player->settlers_freighted);
            for (int i = 0; i < ORIGINAL_MAX_FREIGHTED_SETTLERS; ++i) {
                SERIAL::Write_Settler(*writer, player->settlers[i]);
            }
            writer->Write_Int16(player->total_pop);
            writer->Write_Int16(player->food_produced);
            writer->Write_Int16(player->industry_produced);
            writer->Write_Int16(player->research_produced);
            writer->Write_Int16(player->bc_produced);
            writer->Write_Int16(player->surplus_food);
            writer->Write_Int16(player->surplus_bc);
            writer->Write_Int32(player->total_maintenance);
            Write_Int16_Array(writer, player->maintenance, 6);
            writer->Write_Bytes(player->tech_fields, sizeof(player->tech_fields));
            writer->Write_Bytes(player->tech_applications, sizeof(player->tech_applications));
            writer->Write_Int32(player->research_accumulated);
            writer->Write_Int8(player->captured_orion);
            writer->Write_Int8(player->captured_antares);
            writer->Write_Int8(player->won_council_vote);
            Write_Uint16_Array(writer, player->player_defeated, MAX_PLAYERS);
            writer->Write_Int16(player->captured_population);
            writer->Write_Int8(static_cast<int8_t>(player->last_attacker.code));
            writer->Write_Uint8(player->ship_design_theme);
            writer->Write_Int8(player->ship_special_theme);
            writer->Write_Bytes(player->tech_apps_learned, sizeof(player->tech_apps_learned));
            writer->Write_Bytes(player->tech_modifiers, sizeof(player->tech_modifiers));
            writer->Write_Bytes(player->hyper_advanced_tech, sizeof(player->hyper_advanced_tech));
            writer->Write_Int32(player->total_known_tech_cost);
            writer->Write_Int8(player->knows_racial_stats);
            Write_Int32_Array(writer, player->last_tech_report_date, MAX_PLAYERS);
            writer->Write_Bytes(player->player_tech_applications, sizeof(player->player_tech_applications));
            writer->Write_Int8(player->current_research_field);
            writer->Write_Int8(player->current_research_application);
            writer->Write_Int8(player->got_new_app);
            writer->Write_Int16(player->ship_range);
            for (int i = 0; i < 6; ++i) SERIAL::Write_Ship_Design(writer, &player->ship_designs[i]);
            Write_Int16_Array(writer, player->ships_built, 6);
            writer->Write_Uint8(player->contact.To_Byte());
            writer->Write_Uint8(player->just_established_contact.To_Byte());
            writer->Write_Bytes(player->n_times_established_contact, sizeof(player->n_times_established_contact));
            writer->Write_Bytes(player->within_range, sizeof(player->within_range));
            writer->Write_Int8(player->do_not_research);
            writer->Write_Int16(game::Star_Slot(state, player->offensive_stagepoint));
            writer->Write_Int8(player->best_ftl_drive);
            writer->Write_Uint8(player->ship_speed);
            writer->Write_Int8(static_cast<int8_t>(leader_slots::Encode(player->officer_for_hire)));
            writer->Write_Int16(player->n_trade_pops);
            Write_Int16_Array(writer, player->current_trade_agreement_level, MAX_PLAYERS);
            Write_Int16_Array(writer, player->trade_agreement_goal, MAX_PLAYERS);
            writer->Write_Int16(player->n_research_pops);
            Write_Int16_Array(writer, player->current_research_agreement_level, MAX_PLAYERS);
            Write_Int16_Array(writer, player->research_agreement_goal, MAX_PLAYERS);
            writer->Write_Int8(player->fighter_beam_type);
            writer->Write_Int8(player->fighter_bomb_type);
            writer->Write_Int16(player->total_research);
            writer->Write_Int16(player->total_ships);
            Write_Int32_Array(writer, player->total_ship_strength, MAX_PLAYERS);
            writer->Write_Int16(player->total_colonies);
            writer->Write_Int8(player->failed_to_expand);
            writer->Write_Bytes(player->first_contact, sizeof(player->first_contact));
            writer->Write_Bytes(player->relations, sizeof(player->relations));
            writer->Write_Bytes(player->base_relations, sizeof(player->base_relations));
            writer->Write_Bytes(player->treaty, sizeof(player->treaty));
            writer->Write_Bytes(player->trade_treaty, sizeof(player->trade_treaty));
            writer->Write_Bytes(player->research_treaty, sizeof(player->research_treaty));
            Write_Int16_Array(writer, player->tribute_treaty, MAX_PLAYERS);
            writer->Write_Bytes(player->diplomacy_incident, sizeof(player->diplomacy_incident));
            writer->Write_Bytes(player->diplomacy_message, sizeof(player->diplomacy_message));
            Write_Int16_Array(writer, player->diplomacy_severity, MAX_PLAYERS);
            Write_Int16_Array(writer, player->diplomacy_value, MAX_PLAYERS);
            for (auto star : player->diplomacy_system) writer->Write_Int16(game::Star_Slot(state, star));
            Write_Int16_Array(writer, player->treaty_modifier, MAX_PLAYERS);
            Write_Int16_Array(writer, player->trade_modifier, MAX_PLAYERS);
            Write_Int16_Array(writer, player->tech_exchange_modifier, MAX_PLAYERS);
            Write_Int16_Array(writer, player->peace_modifier, MAX_PLAYERS);
            writer->Write_Bytes(player->last_bad_diplomatic_incident, sizeof(player->last_bad_diplomatic_incident));
            writer->Write_Bytes(player->broken_treaties_modifier, sizeof(player->broken_treaties_modifier));
            writer->Write_Bytes(player->last_broken_treaty, sizeof(player->last_broken_treaty));
            writer->Write_Bytes(player->last_gift, sizeof(player->last_gift));
            Write_Int16_Array(writer, player->ship_war_losses, MAX_PLAYERS);
            Write_Int16_Array(writer, player->colony_war_losses, MAX_PLAYERS);
            writer->Write_Bytes(player->biological_weapons_flag, sizeof(player->biological_weapons_flag));
            writer->Write_Bytes(player->time_since_last_attack, sizeof(player->time_since_last_attack));
            writer->Write_Bytes(player->threats, sizeof(player->threats));
            writer->Write_Bytes(player->dishonored_flag, sizeof(player->dishonored_flag));
            writer->Write_Bytes(player->peace_duration, sizeof(player->peace_duration));
            Write_Int16_Array(writer, player->last_turn_diplomacy_severity, MAX_PLAYERS);
            writer->Write_Bytes(player->last_broken_treaty_type, sizeof(player->last_broken_treaty_type));
            writer->Write_Bytes(player->last_turn_treaty, sizeof(player->last_turn_treaty));
            writer->Write_Bytes(player->diplomacy_proposal_request, sizeof(player->diplomacy_proposal_request));
            writer->Write_Bytes(player->diplomacy_proposal_tribute_bribe, sizeof(player->diplomacy_proposal_tribute_bribe));
            writer->Write_Bytes(player->diplomacy_proposal_tech_bribe1, sizeof(player->diplomacy_proposal_tech_bribe1));
            writer->Write_Bytes(player->diplomacy_proposal_tech_bribe2, sizeof(player->diplomacy_proposal_tech_bribe2));
            Write_Int16_Array(writer, player->diplomacy_proposal_gold_bribe, MAX_PLAYERS);
            for (const auto& target : player->diplomacy_proposal_war_player) writer->Write_Int8(static_cast<int8_t>(target.id));
            Write_Int32_Array(writer, player->diplomacy_proposal_exchange_max_value, MAX_PLAYERS);
            writer->Write_Bytes(player->diplomacy_proposal_exchange_tech, sizeof(player->diplomacy_proposal_exchange_tech));
            for (auto star : player->diplomacy_proposal_system_bribe) writer->Write_Int16(game::Star_Slot(state, star));
            writer->Write_Uint32(player->sneak_attack_planet.id);
            writer->Write_Int8(player->sneak_attack_message);
            writer->Write_Int8(static_cast<int8_t>(player->sneak_attack_player.id));
            writer->Write_Int8(static_cast<int8_t>(player->council_threat.id));
            Write_Int16_Array(writer, player->reward_amount, MAX_PLAYERS);
            writer->Write_Bytes(player->reward_tech, sizeof(player->reward_tech));
            for (const auto& target : player->reward_attack_player) writer->Write_Int8(static_cast<int8_t>(target.id));
            writer->Write_Int16(player->food_shortage_duration);
            writer->Write_Bytes(player->trust_worthiness, sizeof(player->trust_worthiness));
            for (const auto& target : player->trust_breaker_player) writer->Write_Int8(static_cast<int8_t>(target.id));
            writer->Write_Bytes(player->trust_breaker_treaty, sizeof(player->trust_breaker_treaty));
            writer->Write_Bytes(player->stop_spying_duration, sizeof(player->stop_spying_duration));
            writer->Write_Bytes(player->stop_blockading_duration, sizeof(player->stop_blockading_duration));
            writer->Write_Int8(player->war_buildup_duration);
            Write_Int16_Array(writer, player->last_diplomacy_proposal_turn, MAX_PLAYERS);
            Write_Int16_Array(writer, player->diplomacy_proposal_rejection, MAX_PLAYERS);
            for (const auto& target : player->opportunity_planet_id) writer->Write_Uint32(target.id);
            Write_Int16_Array(writer, player->opportunity_planet_value, MAX_PLAYERS);
            Write_Int32_Array(writer, player->opportunity_actual_attacker_ratio, MAX_PLAYERS);
            Write_Int16_Array(writer, player->temp_diplomacy_dummy1, MAX_PLAYERS);
            writer->Write_Bytes(player->diplomacy_demand_rejection_message, sizeof(player->diplomacy_demand_rejection_message));
            writer->Write_Bytes(player->last_diplomacy_threat_turn, sizeof(player->last_diplomacy_threat_turn));
            writer->Write_Bytes(player->delayed_diplomacy_orders, sizeof(player->delayed_diplomacy_orders));
            writer->Write_Bytes(player->traits, sizeof(player->traits));
            writer->Write_Bytes(player->evolutionary_upgrade_traits, sizeof(player->evolutionary_upgrade_traits));
            writer->Write_Int8(player->picked_evolutionary_upgrade);
            writer->Write_Int8(player->applied_evolutionary_upgrade);
            writer->Write_Bytes(player->fleet_history, sizeof(player->fleet_history));
            writer->Write_Bytes(player->tech_history, sizeof(player->tech_history));
            writer->Write_Bytes(player->population_history, sizeof(player->population_history));
            writer->Write_Bytes(player->production_history, sizeof(player->production_history));
            writer->Write_Bytes(player->spies, sizeof(player->spies));
            writer->Write_Int8(player->history_btns);
            writer->Write_Uint8(player->ignoring.To_Byte());
            writer->Write_Bytes(player->peace_flags, sizeof(player->peace_flags));
            writer->Write_Int8(player->cheated);
            writer->Write_Uint16(player->stardate_last_offered_hero);
            writer->Write_Int8(player->current_zoom_level);
            writer->Write_Int16(player->cur_map_x);
            writer->Write_Int16(player->cur_map_y);
            writer->Write_Int8(static_cast<int8_t>(player->council_voted_for.id));
            writer->Write_Int8(static_cast<int8_t>(player->surrender_to.id));
            writer->Write_Int16(player->time_since_last_lucky_event);
            writer->Write_Int8(player->has_galactic_lore);
            writer->Write_Uint8(player->warned_about_cheating_player.To_Byte());
            writer->Write_Int8(player->cheated_this_turn);
            writer->Write_Int32(player->tribute_income);
            writer->Write_Bytes(player->filler, sizeof(player->filler));
        }

        void Read_Player(SERIAL::Reader_* reader, s_player* player, uint16_t version, const game::s_game_state& state) {
            player->picture = reader->Read_Int8();
            reader->Read_Bytes(player->name, sizeof(player->name));
            reader->Read_Bytes(player->race_name, sizeof(player->race_name));
            player->eliminated = reader->Read_Uint8();
            player->race = reader->Read_Uint8();
            player->color = reader->Read_Uint8();
            player->personality = reader->Read_Uint8();
            player->objectives = reader->Read_Uint8();
            player->home_planet_id = version >= SERIAL::KEYED_STATE_VERSION ? game::id_planet{reader->Read_Uint32()}
                : SERIAL::Decode_Legacy_Planet_Reference(reader->Read_Int16());
            player->network_player_id = reader->Read_Int16();
            player->player_done_flags = reader->Read_Int8();
            player->dead_field = reader->Read_Int16();
            player->research_breakthrough = reader->Read_Int8();
            player->tax_rate = reader->Read_Uint8();
            player->bc = reader->Read_Int32();
            player->n_freighters = reader->Read_Int16();
            player->surplus_freighters = reader->Read_Int16();
            player->command_points = reader->Read_Int16();
            player->command_points_used = reader->Read_Int16();
            player->food_freighted = reader->Read_Int16();
            player->settlers_freighted = reader->Read_Int16();
            for (int i = 0; i < ORIGINAL_MAX_FREIGHTED_SETTLERS; ++i) {
                player->settlers[i] = version >= SERIAL::KEYED_STATE_VERSION ? SERIAL::Read_Settler(*reader)
                    : version == LEGACY_VERSION ? SERIAL::Decode_Classic_Settler(reader->Read_Uint32())
                    : SERIAL::Decode_Packed_Settler(reader->Read_Uint64());
            }
            memset(player->settlers + ORIGINAL_MAX_FREIGHTED_SETTLERS, 0, (MAX_FREIGHTED_SETTLERS - ORIGINAL_MAX_FREIGHTED_SETTLERS) * sizeof(player->settlers[0]));
            player->total_pop = reader->Read_Int16();
            player->food_produced = reader->Read_Int16();
            player->industry_produced = reader->Read_Int16();
            player->research_produced = reader->Read_Int16();
            player->bc_produced = reader->Read_Int16();
            player->surplus_food = reader->Read_Int16();
            player->surplus_bc = reader->Read_Int16();
            player->total_maintenance = reader->Read_Int32();
            Read_Int16_Array(reader, player->maintenance, 6);
            reader->Read_Bytes(player->tech_fields, sizeof(player->tech_fields));
            reader->Read_Bytes(player->tech_applications, sizeof(player->tech_applications));
            player->research_accumulated = reader->Read_Int32();
            player->captured_orion = reader->Read_Int8();
            player->captured_antares = reader->Read_Int8();
            player->won_council_vote = reader->Read_Int8();
            Read_Uint16_Array(reader, player->player_defeated, MAX_PLAYERS);
            player->captured_population = reader->Read_Int16();
            player->last_attacker = game::owner_slot{reader->Read_Int8()};
            player->ship_design_theme = reader->Read_Uint8();
            player->ship_special_theme = reader->Read_Int8();
            reader->Read_Bytes(player->tech_apps_learned, sizeof(player->tech_apps_learned));
            reader->Read_Bytes(player->tech_modifiers, sizeof(player->tech_modifiers));
            reader->Read_Bytes(player->hyper_advanced_tech, sizeof(player->hyper_advanced_tech));
            player->total_known_tech_cost = reader->Read_Int32();
            player->knows_racial_stats = reader->Read_Int8();
            Read_Int32_Array(reader, player->last_tech_report_date, MAX_PLAYERS);
            reader->Read_Bytes(player->player_tech_applications, sizeof(player->player_tech_applications));
            player->current_research_field = reader->Read_Int8();
            player->current_research_application = reader->Read_Int8();
            player->got_new_app = reader->Read_Int8();
            player->ship_range = reader->Read_Int16();
            for (int i = 0; i < 6; ++i) SERIAL::Read_Ship_Design(reader, &player->ship_designs[i]);
            Read_Int16_Array(reader, player->ships_built, 6);
            player->contact = version >= SERIAL::KEYED_STATE_VERSION
                ? game::player_bitmap::From_Byte(reader->Read_Uint8())
                : SERIAL::Read_Legacy_Player_Contact(*reader);
            player->just_established_contact = game::player_bitmap::From_Byte(reader->Read_Uint8());
            reader->Read_Bytes(player->n_times_established_contact, sizeof(player->n_times_established_contact));
            reader->Read_Bytes(player->within_range, sizeof(player->within_range));
            player->do_not_research = reader->Read_Int8();
            player->offensive_stagepoint = game::Star_Key_At_Slot(state, version == LEGACY_VERSION ? reader->Read_Int8() : reader->Read_Int16());
            player->best_ftl_drive = reader->Read_Int8();
            player->ship_speed = reader->Read_Uint8();
            player->officer_for_hire = leader_slots::Decode(reader->Read_Int8());
            player->n_trade_pops = reader->Read_Int16();
            Read_Int16_Array(reader, player->current_trade_agreement_level, MAX_PLAYERS);
            Read_Int16_Array(reader, player->trade_agreement_goal, MAX_PLAYERS);
            player->n_research_pops = reader->Read_Int16();
            Read_Int16_Array(reader, player->current_research_agreement_level, MAX_PLAYERS);
            Read_Int16_Array(reader, player->research_agreement_goal, MAX_PLAYERS);
            player->fighter_beam_type = reader->Read_Int8();
            player->fighter_bomb_type = reader->Read_Int8();
            player->total_research = reader->Read_Int16();
            player->total_ships = reader->Read_Int16();
            Read_Int32_Array(reader, player->total_ship_strength, MAX_PLAYERS);
            player->total_colonies = reader->Read_Int16();
            player->failed_to_expand = reader->Read_Int8();
            reader->Read_Bytes(player->first_contact, sizeof(player->first_contact));
            reader->Read_Bytes(player->relations, sizeof(player->relations));
            reader->Read_Bytes(player->base_relations, sizeof(player->base_relations));
            reader->Read_Bytes(player->treaty, sizeof(player->treaty));
            reader->Read_Bytes(player->trade_treaty, sizeof(player->trade_treaty));
            reader->Read_Bytes(player->research_treaty, sizeof(player->research_treaty));
            Read_Int16_Array(reader, player->tribute_treaty, MAX_PLAYERS);
            reader->Read_Bytes(player->diplomacy_incident, sizeof(player->diplomacy_incident));
            reader->Read_Bytes(player->diplomacy_message, sizeof(player->diplomacy_message));
            Read_Int16_Array(reader, player->diplomacy_severity, MAX_PLAYERS);
            Read_Int16_Array(reader, player->diplomacy_value, MAX_PLAYERS);
            for (auto& star : player->diplomacy_system) star = game::Star_Key_At_Slot(state, reader->Read_Int16());
            Read_Int16_Array(reader, player->treaty_modifier, MAX_PLAYERS);
            Read_Int16_Array(reader, player->trade_modifier, MAX_PLAYERS);
            Read_Int16_Array(reader, player->tech_exchange_modifier, MAX_PLAYERS);
            Read_Int16_Array(reader, player->peace_modifier, MAX_PLAYERS);
            reader->Read_Bytes(player->last_bad_diplomatic_incident, sizeof(player->last_bad_diplomatic_incident));
            reader->Read_Bytes(player->broken_treaties_modifier, sizeof(player->broken_treaties_modifier));
            reader->Read_Bytes(player->last_broken_treaty, sizeof(player->last_broken_treaty));
            reader->Read_Bytes(player->last_gift, sizeof(player->last_gift));
            Read_Int16_Array(reader, player->ship_war_losses, MAX_PLAYERS);
            Read_Int16_Array(reader, player->colony_war_losses, MAX_PLAYERS);
            reader->Read_Bytes(player->biological_weapons_flag, sizeof(player->biological_weapons_flag));
            reader->Read_Bytes(player->time_since_last_attack, sizeof(player->time_since_last_attack));
            reader->Read_Bytes(player->threats, sizeof(player->threats));
            reader->Read_Bytes(player->dishonored_flag, sizeof(player->dishonored_flag));
            reader->Read_Bytes(player->peace_duration, sizeof(player->peace_duration));
            Read_Int16_Array(reader, player->last_turn_diplomacy_severity, MAX_PLAYERS);
            reader->Read_Bytes(player->last_broken_treaty_type, sizeof(player->last_broken_treaty_type));
            reader->Read_Bytes(player->last_turn_treaty, sizeof(player->last_turn_treaty));
            reader->Read_Bytes(player->diplomacy_proposal_request, sizeof(player->diplomacy_proposal_request));
            reader->Read_Bytes(player->diplomacy_proposal_tribute_bribe, sizeof(player->diplomacy_proposal_tribute_bribe));
            reader->Read_Bytes(player->diplomacy_proposal_tech_bribe1, sizeof(player->diplomacy_proposal_tech_bribe1));
            reader->Read_Bytes(player->diplomacy_proposal_tech_bribe2, sizeof(player->diplomacy_proposal_tech_bribe2));
            Read_Int16_Array(reader, player->diplomacy_proposal_gold_bribe, MAX_PLAYERS);
            for (auto& target : player->diplomacy_proposal_war_player) target = game::id_player{static_cast<uint32_t>(reader->Read_Int8())};
            Read_Int32_Array(reader, player->diplomacy_proposal_exchange_max_value, MAX_PLAYERS);
            reader->Read_Bytes(player->diplomacy_proposal_exchange_tech, sizeof(player->diplomacy_proposal_exchange_tech));
            for (auto& star : player->diplomacy_proposal_system_bribe) star = game::Star_Key_At_Slot(state, reader->Read_Int16());
            player->sneak_attack_planet = version >= SERIAL::KEYED_STATE_VERSION ? game::id_planet{reader->Read_Uint32()}
                : SERIAL::Decode_Legacy_Planet_Reference(reader->Read_Int16());
            player->sneak_attack_message = reader->Read_Int8();
            player->sneak_attack_player = game::id_player{static_cast<uint32_t>(reader->Read_Int8())};
            player->council_threat = game::id_player{static_cast<uint32_t>(reader->Read_Int8())};
            Read_Int16_Array(reader, player->reward_amount, MAX_PLAYERS);
            reader->Read_Bytes(player->reward_tech, sizeof(player->reward_tech));
            for (auto& target : player->reward_attack_player) target = game::id_player{static_cast<uint32_t>(reader->Read_Int8())};
            player->food_shortage_duration = reader->Read_Int16();
            reader->Read_Bytes(player->trust_worthiness, sizeof(player->trust_worthiness));
            for (auto& target : player->trust_breaker_player) target = game::id_player{static_cast<uint32_t>(reader->Read_Int8())};
            reader->Read_Bytes(player->trust_breaker_treaty, sizeof(player->trust_breaker_treaty));
            reader->Read_Bytes(player->stop_spying_duration, sizeof(player->stop_spying_duration));
            reader->Read_Bytes(player->stop_blockading_duration, sizeof(player->stop_blockading_duration));
            player->war_buildup_duration = reader->Read_Int8();
            Read_Int16_Array(reader, player->last_diplomacy_proposal_turn, MAX_PLAYERS);
            Read_Int16_Array(reader, player->diplomacy_proposal_rejection, MAX_PLAYERS);
            for (auto& target : player->opportunity_planet_id) {
                target = version >= SERIAL::KEYED_STATE_VERSION ? game::id_planet{reader->Read_Uint32()}
                    : SERIAL::Decode_Legacy_Planet_Reference(reader->Read_Int16());
            }
            Read_Int16_Array(reader, player->opportunity_planet_value, MAX_PLAYERS);
            Read_Int32_Array(reader, player->opportunity_actual_attacker_ratio, MAX_PLAYERS);
            Read_Int16_Array(reader, player->temp_diplomacy_dummy1, MAX_PLAYERS);
            reader->Read_Bytes(player->diplomacy_demand_rejection_message, sizeof(player->diplomacy_demand_rejection_message));
            reader->Read_Bytes(player->last_diplomacy_threat_turn, sizeof(player->last_diplomacy_threat_turn));
            reader->Read_Bytes(player->delayed_diplomacy_orders, sizeof(player->delayed_diplomacy_orders));
            reader->Read_Bytes(player->traits, sizeof(player->traits));
            reader->Read_Bytes(player->evolutionary_upgrade_traits, sizeof(player->evolutionary_upgrade_traits));
            player->picked_evolutionary_upgrade = reader->Read_Int8();
            player->applied_evolutionary_upgrade = reader->Read_Int8();
            reader->Read_Bytes(player->fleet_history, sizeof(player->fleet_history));
            reader->Read_Bytes(player->tech_history, sizeof(player->tech_history));
            reader->Read_Bytes(player->population_history, sizeof(player->population_history));
            reader->Read_Bytes(player->production_history, sizeof(player->production_history));
            reader->Read_Bytes(player->spies, sizeof(player->spies));
            player->history_btns = reader->Read_Int8();
            player->ignoring = game::player_bitmap::From_Byte(reader->Read_Uint8());
            reader->Read_Bytes(player->peace_flags, sizeof(player->peace_flags));
            player->cheated = reader->Read_Int8();
            player->stardate_last_offered_hero = reader->Read_Uint16();
            player->current_zoom_level = reader->Read_Int8();
            player->cur_map_x = reader->Read_Int16();
            player->cur_map_y = reader->Read_Int16();
            player->council_voted_for = game::id_player{static_cast<uint32_t>(reader->Read_Int8())};
            player->surrender_to = game::id_player{static_cast<uint32_t>(reader->Read_Int8())};
            player->time_since_last_lucky_event = reader->Read_Int16();
            player->has_galactic_lore = reader->Read_Int8();
            player->warned_about_cheating_player = game::player_bitmap::From_Byte(reader->Read_Uint8());
            player->cheated_this_turn = reader->Read_Int8();
            player->tribute_income = reader->Read_Int32();
            reader->Read_Bytes(player->filler, sizeof(player->filler));
        }

        void Write_Movable_Box(SERIAL::Writer_* writer, const s_movable_box* box) {
            writer->Write_Int16(box->index);
            writer->Write_Int16(box->id);
            writer->Write_Int16(box->height);
            writer->Write_Int16(box->width);
            writer->Write_Int16(box->x);
            writer->Write_Int16(box->y);
            writer->Write_Int16(box->active);
            writer->Write_Int16(box->drag_field);
            writer->Write_Int16(box->close_btn);
            writer->Write_Int16(box->window_field_id);
            writer->Write_Int16(box->unselected_width);
            writer->Write_Int16(box->unselected_height);
            writer->Write_Int16(box->content_offset_x);
            writer->Write_Int16(box->content_offset_y);
        }

        void Read_Movable_Box(SERIAL::Reader_* reader, s_movable_box* box) {
            box->star_id = game::NO_STAR;
            box->index = reader->Read_Int16();
            box->id = reader->Read_Int16();
            box->height = reader->Read_Int16();
            box->width = reader->Read_Int16();
            box->x = reader->Read_Int16();
            box->y = reader->Read_Int16();
            box->active = reader->Read_Int16();
            box->drag_field = reader->Read_Int16();
            box->close_btn = reader->Read_Int16();
            box->window_field_id = reader->Read_Int16();
            box->unselected_width = reader->Read_Int16();
            box->unselected_height = reader->Read_Int16();
            box->content_offset_x = reader->Read_Int16();
            box->content_offset_y = reader->Read_Int16();
        }

        bool Loaded_Event_Is_Valid(const game::s_game_state& state, int type, const game::s_event_data& event) {
            if (event.status < 0 || event.status > 6) return false;
            if (event.status == 0 || event.status == 3) return true;
            if (legacy_world::Encode_Player_Slot(event.player) < -1 || legacy_world::Encode_Player_Slot(event.player) >= state.player_count) return false;

            const int target = event.target_id;
            const auto targets_planet = [&] {
                return state.planets.contains(event.planet_target);
            };
            const bool has_colony_target = state.colonies.contains(event.colony_target) ||
                (event.status == 5 && event.colony_target == game::NO_COLONY && targets_planet());
            switch (type) {
                case EVENT_DERELICT:
                    return legacy_world::Encode_Player_Slot(event.player) >= 0 && target >= 0 && target < TECH_APP_COUNT &&
                        event.amount >= 0 && event.amount < TECH_APP_COUNT;
                case EVENT_COMPUTER_VIRUS:
                case EVENT_DONATION:
                case EVENT_PIRATE_RAID:
                case EVENT_SERENDIPITY:
                    return legacy_world::Encode_Player_Slot(event.player) >= 0;
                case EVENT_DIPLOMATIC_BLUNDER:
                case EVENT_DIPLOMATIC_MARRIAGE:
                case EVENT_EMPIRE_SURRENDERS:
                    return legacy_world::Encode_Player_Slot(event.player) >= 0 && target >= 0 && target < state.player_count;
                case EVENT_CLIMATIC_CHANGE:
                case EVENT_INDUSTRIAL_ACCIDENT:
                case EVENT_MINERAL_DEPLETION:
                case EVENT_MINERAL_DEPOSIT:
                    return targets_planet();
                case EVENT_COMET:
                    return has_colony_target && event.max_amount != 0;
                case EVENT_EARTHQUAKE:
                case EVENT_PLAGUE:
                case EVENT_POPULATION_BOOM:
                    return has_colony_target;
                case EVENT_FREAK_ACCIDENT:
                    return (event.ship_target != game::NO_SHIP
                            ? event.status == 5 || state.ships.contains(event.ship_target)
                            : target >= 0 && target < static_cast<int16_t>(state.ship_slots.size())) &&
                        event.amount >= -1 && event.amount < MAX_LEADERS;
                case EVENT_PIRATE_ACTIVITY:
                    return state.stars.contains(event.star_target) && event.max_amount != 0;
                case EVENT_SUPERNOVA:
                case EVENT_TIME_SPACE_ANOMALY:
                    return state.stars.contains(event.star_target);
                case EVENT_SPACE_AMOEBA:
                case EVENT_SPACE_CRYSTAL:
                case EVENT_SPACE_DRAGON:
                case EVENT_SPACE_EEL:
                case EVENT_SPACE_HYDRA:
                    // Status 1 carries a spawn star; displaying status 6 clears it.
                    // Status 4 carries an attacked planet, not a star.
                    if (event.status == 1 || event.status == 6) return event.star_target == game::NO_STAR || state.stars.contains(event.star_target);
                    if (event.status == 5) return true;
                    if (event.status == 4 || (event.status == 2 && event.colony_target != game::NO_COLONY)) {
                        return event.planet_target == game::NO_PLANET || targets_planet();
                    }
                    return event.star_target == game::NO_STAR || state.stars.contains(event.star_target) || targets_planet();
                case EVENT_UNSTABLE_WORMHOLE:
                    return state.stars.contains(event.star_target) ||
                        (event.star_target == game::NO_STAR && event.amount == EVENTS::UNSTABLE_WORMHOLE_ANTARES);
                case EVENT_EMPIRE_GROWN_IN_STRENGTH:
                case EVENT_EMPIRES_RANKING:
                    return event.amount >= 0 && event.amount <= 3;
                default:
                    return true;
            }
        }

        // Validate incoming state once, before gameplay or config callbacks can use it.
        // Rollback checkpoints are decoded without applying this policy.
        void Repair_Legacy_Colony_Links(game::s_game_state& state) {
            // Slot-based saves could retain obsolete backlinks and dead records.
            // Keep reciprocal links first, then recover unambiguous claims in
            // historical slot order. Do not create colonies for stale backlinks.
            for (auto& [id, planet] : state.planets) {
                const auto colony = state.colonies.find(planet.colony_id);
                if (colony == state.colonies.end() || colony->second.planet_id != id) {
                    planet.colony_id = game::NO_COLONY;
                }
            }
            std::erase_if(state.colonies, [&](const auto& entry) {
                const auto planet = state.planets.find(entry.second.planet_id);
                if (planet == state.planets.end()) return true;
                auto& link = planet->second.colony_id;
                if (link != game::NO_COLONY && link != entry.first) return true;
                link = entry.first;
                return false;
            });
        }

        bool Loaded_State_Is_Valid(const game::s_game_state& state, const game::s_session_state& session) {
            if (state.player_count < 1 || state.player_count > MAX_PLAYERS ||
                session.local_player.id >= static_cast<uint32_t>(state.player_count) ||
                session.map.max_map_scale < 1 || session.map.cur_map_scale < 1 ||
                state.report_count < 0 || state.report_count > MAX_REPORTS) return false;

            for (int i = 0; i < MAX_PLAYERS; ++i) {
                if (state.first_message[i] + state.message_count[i] > MAX_MESSAGES ||
                    state.first_message[i] + state.message_capacity[i] > MAX_MESSAGES) return false;
            }
            for (const auto& [id, planet] : state.planets) {
                if ((planet.star_id != game::NO_STAR && !state.stars.contains(planet.star_id)) ||
                    planet.orbit < 0 || planet.orbit >= 5) return false;
                if (planet.colony_id != game::NO_COLONY) {
                    const auto colony = state.colonies.find(planet.colony_id);
                    if (colony == state.colonies.end() || colony->second.planet_id != id) return false;
                }
            }
            for (const auto& [id, colony] : state.colonies) {
                const auto planet = state.planets.find(colony.planet_id);
                if (planet == state.planets.end() || planet->second.colony_id != id) return false;
            }
            for (const auto& [id, star] : state.stars) {
                for (int j = 0; j < 5; ++j) {
                    const auto planet = star.orbit_planet_ids[j];
                    if (planet != game::NO_PLANET && !state.planets.contains(planet)) return false;
                }
            }
            for (const auto& leader : state.leaders) {
                if (leader.ship_location == game::NO_SHIP) continue;
                if (leader.type != LEADER_TYPE_SHIP || !state.ships.contains(leader.ship_location)) return false;
            }
            for (int i = 0; i < EVENT_COUNT; ++i) {
                if (!Loaded_Event_Is_Valid(state, i, state.events.records[i])) return false;
            }
            return true;
        }

        enum class e_state_stream { save, rollback };

        void Write_Game_State(const game::s_game_state& state, const game::s_session_state& session,
                              SERIAL::Writer_* writer, const s_settings* settings,
                              uint32_t random_seed, e_state_stream stream = e_state_stream::save) {
            const auto& map = session.map;
            Write_Settings(writer, settings);
            writer->Write_Uint32(random_seed);
            SERIAL::Write_Keyed_Colony_Block(state, *writer);
            SERIAL::Write_Planet_Block(state, *writer);
            SERIAL::Write_Star_Block(state, *writer);
            if (stream == e_state_stream::save) SERIAL::Write_Leader_State(state, *writer);
            writer->Write_Uint16(state.player_count);
            for (int i = 0; i < MAX_PLAYERS; ++i) Write_Player(writer, &state.players[i], state);
            const auto extent = static_cast<uint16_t>(state.ship_slots.size());
            writer->Write_Uint16(extent | (stream == e_state_stream::save ? SERIAL::SHIP_RESERVATION_TAIL_FLAG : 0));
            writer->Write_Uint32(state.next_ship_id);
            for (int i = 0; i < static_cast<int16_t>(state.ship_slots.size()); ++i) {
                const auto id = state.ship_slots[i];
                if (id == game::NO_SHIP) SERIAL::Write_Ship(*writer, ship_slots::Vacant(state.spare_ship_owners[i]));
                else SERIAL::Write_Ship(*writer, state.ships.at(id));
                writer->Write_Uint32(id.id);
            }
            if (stream == e_state_stream::save) {
                for (size_t row = extent; row < MAX_SHIPS; ++row) {
                    writer->Write_Int8(static_cast<int8_t>(state.spare_ship_owners[row].code));
                }
            }
            for (const auto& box : map.moveable_box) Write_Movable_Box(writer, &box);
            Write_Int16_Array(writer, map.moveable_box_order, std::size(map.moveable_box_order));
            writer->Write_Int16(legacy_world::Encode_Player_Slot(session.local_player));
            writer->Write_Int16(map.max_map_scale);
            writer->Write_Int16(map.max_zoom_count);
            writer->Write_Uint8(map.star_bg_index);
            writer->Write_Int16(state.geometry.max_x);
            writer->Write_Int16(state.geometry.max_y);
            writer->Write_Uint16(map.fleet_icon_button_count);
            writer->Write_Uint8(state.geometry.nebula_count);
            for (int i = 0; i < state.geometry.nebula_count; ++i) SERIAL::Write_Nebula(*writer, state.geometry.nebulas[i]);
            SERIAL::Write_History_Metadata(*writer, state.history_metadata);
            writer->Write_Uint16(state.report_count);
            for (const auto& report : state.reports) SERIAL::Write_Report(writer, &report);
            const auto& progress = state.report_progress;
            writer->Write_Uint8(progress.done_player_reports.To_Byte());
            writer->Write_Bytes(progress.something_interesting_happened, sizeof(progress.something_interesting_happened));
            writer->Write_Bytes(progress.done_colonize_check, sizeof(progress.done_colonize_check));
            for (int i = 0; i < EVENT_COUNT; ++i) SERIAL::Write_Event(*writer, state, state.events.records[i], i);
            for (const auto& msg : state.messages) SERIAL::Write_Message(writer, &msg);
            writer->Write_Bytes(state.first_message, sizeof(state.first_message));
            writer->Write_Bytes(state.message_capacity, sizeof(state.message_capacity));
            writer->Write_Bytes(state.message_count, sizeof(state.message_count));
            writer->Write_Uint8(progress.displayed_msgs.To_Byte());
            writer->Write_Uint8(progress.displayed_gnn.To_Byte());
            SERIAL::Write_Council(*writer, state.council);
            writer->Write_Uint16(session.save_load_ui_lock_code);
            writer->Write_Uint32(state.events.last_event_stardate);
            writer->Write_Int16(state.events.delay_count);
            SERIAL::Write_Antaran_Base(*writer, state.antarans);
            writer->Write_Int16(map.cur_map_scale);
            writer->Write_Int16(map.cur_map_x);
            writer->Write_Int16(map.cur_map_y);
            writer->Write_Uint32(map.moveable_box[0].star_id.get().id);
            Write_Zeroes(writer, 1000 - sizeof(uint32_t));
            SERIAL::Write_Antaran_History(*writer, state.antarans);
            for (int player_idx = 0; player_idx < MAX_PLAYERS; ++player_idx) {
                for (int settler_idx = ORIGINAL_MAX_FREIGHTED_SETTLERS;
                     settler_idx < MAX_FREIGHTED_SETTLERS;
                     ++settler_idx) {
                    SERIAL::Write_Settler(*writer, state.players[player_idx].settlers[settler_idx]);
                }
            }
            for (int ship_idx = 0; ship_idx < static_cast<int16_t>(state.ship_slots.size()); ++ship_idx) {
                if (state.ship_slots[ship_idx] == game::NO_SHIP) {
                    // An empty row has no redirect history.
                    writer->Write_Uint32(game::NO_STAR.id);
                    writer->Write_Int32(0);
                    continue;
                }
                const auto& ship = ship_slots::At(std::as_const(state), ship_idx);
                const auto key = ship.prior_jump_gate_destination;
                writer->Write_Uint32(state.stars.contains(key) ? key.id : game::NO_STAR.id);
                writer->Write_Int32(ship.prior_jump_gate_stardate);
            }
        }

        bool Read_Game_State(game::s_game_state& state, game::s_session_state& session, SERIAL::Reader_* reader,
            uint16_t version, s_settings* settings, uint32_t* random_seed, e_state_stream stream = e_state_stream::save,
            bool* has_native_reservations = nullptr) {
            auto& map = session.map;
            const bool validate_references = stream == e_state_stream::save;
            Read_Settings(reader, settings);
            *random_seed = reader->Read_Uint32();
            const auto colony_count = reader->Read_Uint16();
            std::vector<SERIAL::s_colony_queue_key> queue_keys;
            if (!(version >= SERIAL::KEYED_STATE_VERSION ? SERIAL::Read_Keyed_Colony_Block(state, *reader, colony_count, &queue_keys)
                        : SERIAL::Read_Legacy_Colony_Block(state, *reader, version, colony_count))) return false;
            if (!SERIAL::Read_Planet_Block(state, *reader, version)) return false;
            if (version < SERIAL::KEYED_STATE_VERSION) Repair_Legacy_Colony_Links(state);
            if (!SERIAL::Read_Star_Block(state, *reader, version)) return false;
            if (stream == e_state_stream::save && !SERIAL::Read_Leader_State(state, *reader, version)) return false;
            const uint16_t player_count = reader->Read_Uint16();
            if (player_count > MAX_PLAYERS) return false;
            state.player_count = static_cast<int16_t>(player_count);
            for (int i = 0; i < MAX_PLAYERS; ++i) {
                Read_Player(reader, &state.players[i], version, state);
            }
            if (reader->Failed()) return false;
            const auto ship_count = reader->Read_Uint16();
            const bool has_tail = validate_references && version >= SERIAL::KEYED_STATE_VERSION &&
                (ship_count & SERIAL::SHIP_RESERVATION_TAIL_FLAG) != 0;
            const int extent = has_tail ? ship_count & ~SERIAL::SHIP_RESERVATION_TAIL_FLAG : ship_count;
            const int ship_capacity = version < EXPANDED_SHIP_CAPACITY_VERSION
                ? PREVIOUS_MAX_SHIPS
                : MAX_SHIPS;
            if (extent < 0 || extent > ship_capacity) return false;
            state.next_ship_id = version >= SERIAL::KEYED_STATE_VERSION ? reader->Read_Uint32() : static_cast<uint32_t>(extent);
            const int ship_record_count = version == LEGACY_VERSION ? ORIGINAL_MAX_SHIPS : extent;
            if (extent > ship_record_count) return false;
            state.ship_slots.assign(extent, game::NO_SHIP);
            state.ships.clear();
            state.spare_ship_owners.fill({});
            for (int i = 0; i < ship_record_count; ++i) {
                s_ship_data ship{};
                if (!SERIAL::Read_Ship(*reader, ship, version, std::ssize(state.stars))) return false;
                if (i >= extent) {
                    state.spare_ship_owners[i] = ship.owner;
                    continue;
                }
                if (version >= SERIAL::KEYED_STATE_VERSION) {
                    const game::id_ship id{reader->Read_Uint32()};
                    if (id != game::NO_SHIP && (id.id >= state.next_ship_id || state.ships.contains(id))) return false;
                    ship.id = id;
                    if (id == game::NO_SHIP && ship.status != 5) return false;
                } else {
                    ship.id = game::id_ship{static_cast<uint32_t>(i)};
                }
                ship_slots::Put(state, i, ship);
            }
            if (has_tail) {
                if (!reader->Require(MAX_SHIPS - extent)) return false;
                for (int row = extent; row < MAX_SHIPS; ++row) {
                    const auto code = reader->Read_Int8();
                    if (!SERIAL::Valid_Ship_Reservation_Owner(code)) return false;
                    state.spare_ship_owners[row] = game::owner_slot{static_cast<int>(code)};
                }
            }
            if (has_native_reservations) *has_native_reservations = has_tail;
            if (!queue_keys.empty()) {
                for (const auto& entry : queue_keys) {
                    auto& colony = state.colonies.at(entry.colony);
                    const auto product = game::Queued_Ship_Product(entry.ship);
                    if (entry.slot == SERIAL::COLONY_COMPLETION_SLOT) {
                        // Completion is history; the hull may already be gone.
                        if (entry.ship.id >= state.next_ship_id) return false;
                        colony.just_produced = product;
                    } else {
                        // Import preserves the order; player-facing loads diagnose damaged builds.
                        colony.producing[entry.slot] = product;
                    }
                }
            }
            if (validate_references) {
                for (auto& [id, colony] : state.colonies) game::Import_Colony_Queue(state, colony, version < SERIAL::KEYED_STATE_VERSION);
                game::Import_Leader_Ship_Assignments(state);
            }
            if (reader->Failed()) return false;
            for (auto& box : map.moveable_box) Read_Movable_Box(reader, &box);
            Read_Int16_Array(reader, map.moveable_box_order, std::size(map.moveable_box_order));
            session.local_player = legacy_world::Decode_Player_Slot(reader->Read_Int16());
            map.max_map_scale = reader->Read_Int16();
            map.max_zoom_count = reader->Read_Int16();
            map.star_bg_index = reader->Read_Uint8();
            auto& geometry = state.geometry;
            geometry.max_x = reader->Read_Int16();
            geometry.max_y = reader->Read_Int16();
            map.fleet_icon_button_count = reader->Read_Uint16();
            if (version == LEGACY_VERSION) {
                for (int i = 0; i < ORIGINAL_MAX_NEBULAS; ++i) {
                    if (!SERIAL::Read_Nebula(*reader, geometry.nebulas[i])) return false;
                }
                geometry.nebula_count = reader->Read_Uint8();
                if (geometry.nebula_count > ORIGINAL_MAX_NEBULAS) return false;
            } else {
                geometry.nebula_count = reader->Read_Uint8();
                if (geometry.nebula_count > MAX_NEBULAS) return false;
                for (int i = 0; i < geometry.nebula_count; ++i) {
                    if (!SERIAL::Read_Nebula(*reader, geometry.nebulas[i])) return false;
                }
            }
            std::fill(geometry.nebulas.begin() + geometry.nebula_count, geometry.nebulas.end(), s_nebula{});
            if (version != LEGACY_VERSION) {
                for (int i = 0; i < geometry.nebula_count; ++i) {
                    if (geometry.nebulas[i].type < 0 || geometry.nebulas[i].type >= 12) return false;
                }
            }
            if (!SERIAL::Read_History_Metadata(*reader, state.history_metadata)) return false;
            const uint16_t report_count = reader->Read_Uint16();
            if (report_count > MAX_REPORTS) return false;
            state.report_count = report_count;
            for (auto& report : state.reports) SERIAL::Read_Report(reader, &report, version);
            auto& progress = state.report_progress;
            progress.done_player_reports = game::player_bitmap::From_Byte(reader->Read_Uint8());
            reader->Read_Bytes(progress.something_interesting_happened, sizeof(progress.something_interesting_happened));
            const size_t colonize_check_size = version == LEGACY_VERSION ? BITMAP(ORIGINAL_MAX_STARS) : sizeof(progress.done_colonize_check);
            reader->Read_Bytes(progress.done_colonize_check, colonize_check_size);
            memset(progress.done_colonize_check + colonize_check_size, 0, sizeof(progress.done_colonize_check) - colonize_check_size);
            for (int i = 0; i < EVENT_COUNT; ++i) {
                auto& event = state.events.records[i];
                SERIAL::Read_Event(*reader, state, event, i, version);
                if (validate_references) SERIAL::Import_Event_Ship_Target(state, event, i);
            }
            for (auto& msg : state.messages) {
                SERIAL::Read_Message(reader, &msg, version, &state);
            }
            reader->Read_Bytes(state.first_message, sizeof(state.first_message));
            reader->Read_Bytes(state.message_capacity, sizeof(state.message_capacity));
            reader->Read_Bytes(state.message_count, sizeof(state.message_count));
            progress.displayed_msgs = game::player_bitmap::From_Byte(reader->Read_Uint8());
            progress.displayed_gnn = game::player_bitmap::From_Byte(reader->Read_Uint8());
            if (!SERIAL::Read_Council(*reader, state.council)) return false;
            if (version < SERIAL::KEYED_STATE_VERSION) reader->Skip(LEGACY_UNUSED_ANTARAN_BYTES);
            session.save_load_ui_lock_code = reader->Read_Uint16();
            state.events.last_event_stardate = reader->Read_Uint32();
            state.events.delay_count = reader->Read_Int16();
            if (!SERIAL::Read_Antaran_Base(*reader, state.antarans)) return false;
            map.cur_map_scale = reader->Read_Int16();
            map.cur_map_x = reader->Read_Int16();
            map.cur_map_y = reader->Read_Int16();
            auto& system_box = map.moveable_box[0];
            if (version >= SERIAL::KEYED_STATE_VERSION) {
                system_box.star_id = game::id_star{reader->Read_Uint32()};
                reader->Skip(1000 - sizeof(uint32_t));
                if (system_box.star_id.get() != game::NO_STAR && !state.stars.contains(system_box.star_id.get())) return false;
            } else {
                system_box.star_id = game::Star_Key_At_Slot(state, system_box.id);
                reader->Skip(1000);
            }
            if (system_box.id >= 0) system_box.id = system_box.star_id.get() == game::NO_STAR ? -1 : 0;
            if (reader->Failed()) return false;
            if (version >= ANTARAN_RUNTIME_STATE_VERSION) {
                if (!SERIAL::Read_Antaran_History(*reader, state.antarans)) return false;
            } else {
                state.antarans.offensive_titan_built = 0;
                state.antarans.offensive_limit_exhausted_mask = 0;
            }
            if (version >= FREIGHT_CAPACITY_VERSION) {
                for (int player_idx = 0; player_idx < MAX_PLAYERS; ++player_idx) {
                    for (int settler_idx = ORIGINAL_MAX_FREIGHTED_SETTLERS;
                         settler_idx < MAX_FREIGHTED_SETTLERS;
                         ++settler_idx) {
                        state.players[player_idx].settlers[settler_idx] = version >= SERIAL::KEYED_STATE_VERSION
                            ? SERIAL::Read_Settler(*reader)
                            : SERIAL::Decode_Packed_Settler(reader->Read_Uint64());
                    }
                }
            }
            if (version >= JUMP_GATE_REDIRECT_STATE_VERSION) {
                for (int ship_idx = 0; ship_idx < static_cast<int16_t>(state.ship_slots.size()); ++ship_idx) {
                    game::id_star destination = game::NO_STAR;
                    if (version >= SERIAL::KEYED_STATE_VERSION) {
                        const game::id_star key{reader->Read_Uint32()};
                        if (key != game::NO_STAR && !state.stars.contains(key)) return false;
                        destination = key;
                    } else {
                        const auto row = reader->Read_Int16();
                        if (row < -1 || row >= std::ssize(state.stars)) return false;
                        destination = game::Star_Key_At_Slot(state, row);
                    }
                    const auto stardate = reader->Read_Int32();
                    if (const auto id = state.ship_slots[ship_idx]; id != game::NO_SHIP) {
                        auto& ship = state.ships.at(id);
                        ship.prior_jump_gate_destination = destination;
                        ship.prior_jump_gate_stardate = stardate;
                    }
                }
            }
            if (validate_references) {
                for (auto& [key, ship] : state.ships) {
                    if (SERIAL::Ship_Star_References_Are_Valid(ship, state)) continue;
                    if (version >= SERIAL::KEYED_STATE_VERSION) return false;
                    // Legacy numeric locations may fit the capacity without
                    // identifying a saved star. Never publish that hull as active.
                    const auto slot = ::ship_slots::Slot(state, key);
                    for (auto& leader : state.leaders) {
                        if (leader.type != LEADER_TYPE_SHIP || (leader.ship_location != key &&
                            !(leader.status == 1 && leader.location == slot))) continue;
                        leader.Clear_Location();
                        leader.eta = 0;
                        if (leader.status >= 0) leader.status = 0;
                    }
                    ship.officer_id = game::NO_LEADER;
                    ship.status = 5;
                    ship.position = game::NO_SHIP_LOCATION;
                    ship.prior_jump_gate_destination = game::NO_STAR;
                    ship.prior_jump_gate_stardate = 0;
                }
            }
            return !reader->Failed();
        }
    } // namespace

    t_settings_bytes Encode_Settings(const s_settings& settings) {
        t_settings_bytes bytes;
        SERIAL::Writer_ writer(bytes.data(), bytes.size(), "settings overflow");
        Write_Settings(&writer, &settings);
        return bytes;
    }

    void Decode_Settings(const t_settings_bytes& bytes, s_settings& settings) {
        SERIAL::Reader_ reader(bytes.data(), bytes.size(), "settings underflow");
        Read_Settings(&reader, &settings);
    }

    std::string Consume_Loaded_Config_Message(const game::s_game& owner) {
        if (!pending_loaded_config_message) return {};
        pending_loaded_config_message = false;

        std::string message = "Loaded config";
        const config::s_active_config* active_config = config::Get_Active_Config(owner);
        if (active_config == nullptr) return message;

        if (!active_config->required_mods.empty()) {
            message += ": ";
            for (size_t i = 0; i < active_config->required_mods.size(); ++i) {
                if (i != 0) message += ", ";
                const auto& id = active_config->required_mods[i].id;
                const auto* mod = config::Find_Loaded_Mod(id);
                message += mod != nullptr ? mod->manifest.name : id;
            }
        } else if (!active_config->base_package.empty()) {
            message += ": ";
            message += active_config->base_package;
        }
        return message;
    }

    int16_t Convert_Legacy_Ship_Location(int16_t location) {
        constexpr int16_t legacy_moving_offset = ORIGINAL_MAX_SHIPS;
        constexpr int16_t legacy_wormhole_offset = ORIGINAL_MAX_SHIPS * 2;
        constexpr int16_t legacy_location_limit = ORIGINAL_MAX_SHIPS * 3;

        if (location >= legacy_moving_offset && location < legacy_wormhole_offset) {
            return location - legacy_moving_offset + SHIP_LOCATION_MOVING_OFFSET;
        }
        if (location >= legacy_wormhole_offset && location < legacy_location_limit) {
            return location - legacy_wormhole_offset + SHIP_LOCATION_WORMHOLE_OFFSET;
        }
        return location;
    }

    bool Write_Game(const game::s_game& game, const game::s_session_state& session,
        const s_settings& settings, const game_origin::s_origin& origin,
        SERIAL::Writer_* writer, const char* description, uint32_t random_seed, std::string* error_text) {
        if (error_text != nullptr) error_text->clear();
        const auto& world = game.world;
        if (world.ship_slots.size() > MAX_SHIPS) {
            if (error_text != nullptr) *error_text = "invalid ship count";
            return false;
        }
        if (!std::ranges::all_of(std::span(world.spare_ship_owners).subspan(world.ship_slots.size()), [](auto owner) {
                return SERIAL::Valid_Ship_Reservation_Owner(owner.code);
            })) {
            if (error_text) *error_text = "invalid ship slot reservation owner";
            return false;
        }
        const bool save_allowances = world.creation_budget.enabled && session.Is_Networked();
        if (save_allowances && !entity_allocation::Valid(world, world.creation_budget)) {
            if (error_text) *error_text = "invalid creation allowances";
            return false;
        }
        const config::s_prepared_config_snapshot* config_snapshot = nullptr;
        config::s_cfg_diagnostic config_diagnostic;
        if (!game.runtime ||
            !config::Get_Prepared_Config_Snapshot(game.runtime->ruleset,
                &config::saved_config_snapshot,
                &config_snapshot,
                &config_diagnostic)) {
            if (error_text != nullptr) {
                *error_text = "unable to save game configuration";
            }
            return false;
        }
        orion2re::lua::s_lua_save_snapshot lua_snapshot;
        std::string lua_diagnostic;
        if (!orion2re::lua::Capture_Lua_Save_Snapshot(game, &lua_snapshot, &lua_diagnostic)) {
            if (error_text != nullptr) {
                *error_text = "unable to save Lua runtime";
                if (!lua_diagnostic.empty()) {
                    *error_text += ": " + lua_diagnostic;
                }
            }
            return false;
        }
        const std::vector<uint8_t>* config_identity = nullptr;
        if (!config::Get_Canonical_Config_Identity(game.runtime->ruleset,
                &config_identity, &config_diagnostic) ||
            !orion2re::lua::Finalize_Registry_Fingerprint_With_Config_Identity(
                &lua_snapshot.registry,
                config_identity,
                &lua_diagnostic)) {
            if (error_text != nullptr) {
                *error_text = "unable to save Lua runtime identity";
                if (!lua_diagnostic.empty()) {
                    *error_text += ": " + lua_diagnostic;
                }
            }
            return false;
        }
        const uint32_t lua_snapshot_size =
            orion2re::lua::Lua_Save_Snapshot_Size(&lua_snapshot);
        const uint32_t config_snapshot_size =
            static_cast<uint32_t>(config_snapshot->bytes.size());
        const uint64_t total_payload_size = static_cast<uint64_t>(config_snapshot_size) +
            lua_snapshot_size + game_origin::SERIALIZED_SIZE + (save_allowances ? SERIAL::CREATION_ALLOWANCES_BYTES : 0);
        if (config_snapshot_size == 0 || lua_snapshot_size == 0 ||
            total_payload_size > UINT32_MAX) {
            if (error_text != nullptr) {
                *error_text = "save extension payload exceeds its size limit";
            }
            return false;
        }
        const auto payload_size = static_cast<uint32_t>(total_payload_size);
        const uint32_t section_count = save_allowances ? 4 : 3;
        const uint32_t extension_size = Extension_Size(payload_size, section_count);
        writer->Write_Uint32(VERSIONED_HEADER);
        writer->Write_Bytes(description, sizeof(s_metadata::description));
        writer->Write_Int32(world.stardate);
        writer->Write_Int8(session.game_type);
        writer->Write_Uint16(CURRENT_VERSION);
        auto saved_settings = settings;
        MOX::Write_Rules(saved_settings, world.rules);
        Write_Game_State(world, session, writer, &saved_settings, random_seed);
        if (extension_size == 0 || writer->Length() > BUFFER_CAPACITY ||
            extension_size > BUFFER_CAPACITY - writer->Length()) {
            if (error_text != nullptr) {
                *error_text = "save extensions exceed the game save capacity";
            }
            return false;
        }
        Write_Extension_Header(writer, payload_size, section_count);
        Write_Section_Header(writer,
            SECTION_TYPE_CONFIG,
            SECTION_FORMAT_VERSION,
            SECTION_FLAG_REQUIRED,
            config_snapshot_size);
        config::Write_Prepared_Config_Snapshot(writer, config_snapshot);
        Write_Section_Header(writer,
            SECTION_TYPE_LUA,
            SECTION_FORMAT_VERSION,
            SECTION_FLAG_REQUIRED,
            lua_snapshot_size);
        orion2re::lua::Write_Lua_Save_Snapshot(writer, &lua_snapshot);
        if (save_allowances) {
            Write_Section_Header(writer, SECTION_TYPE_ALLOCATION, SECTION_FORMAT_VERSION,
                SECTION_FLAG_REQUIRED, SERIAL::CREATION_ALLOWANCES_BYTES);
            SERIAL::Write_Creation_Allowances(*writer, world.creation_budget);
        }
        Write_Section_Header(writer, SECTION_TYPE_ORIGIN, SECTION_FORMAT_VERSION,
            SECTION_FLAG_REQUIRED, game_origin::SERIALIZED_SIZE);
        game_origin::Write(writer, &origin);
        return true;
    }

    bool Read_Game(game::s_game& owner, SERIAL::Reader_* reader, s_metadata* metadata, s_settings* saved_settings, uint32_t* random_seed, std::string* error_text) {
        pending_loaded_config_message = false;
        if (error_text != nullptr) error_text->clear();
        if (reader == nullptr || metadata == nullptr || saved_settings == nullptr || random_seed == nullptr) return false;

        metadata->has_ship_slot_reservations = false;
        metadata->header = reader->Read_Uint32();
        if (metadata->header != LEGACY_HEADER && metadata->header != VERSIONED_HEADER) return false;

        reader->Read_Bytes(metadata->description, sizeof(metadata->description));
        metadata->stardate = reader->Read_Int32();
        metadata->game_type = reader->Read_Int8();
        metadata->version = metadata->header == LEGACY_HEADER ? LEGACY_VERSION : reader->Read_Uint16();
        if (metadata->version > CURRENT_VERSION) {
            if (error_text != nullptr) {
                *error_text = "Cannot load this save: its save format is newer than this game supports.\nSave format: " +
                    std::to_string(metadata->version) + ".\nHighest supported format: " +
                    std::to_string(CURRENT_VERSION) + ". Use a compatible newer game version.";
            }
            return false;
        }

        uint8_t* prior_state = static_cast<uint8_t*>(malloc(BUFFER_CAPACITY));
        if (prior_state == nullptr) return false;
        SERIAL::Writer_ prior_writer(
            prior_state, BUFFER_CAPACITY, "native load rollback overflow");
        auto& world = owner.world;
        const auto prior_session = game::current_session;
        Write_Game_State(world, prior_session, &prior_writer, &MOX::settings,
            world.random_seed, e_state_stream::rollback);
        const uint32_t prior_state_size = prior_writer.Length();
        const auto prior_stardate = world.stardate;
        const auto prior_random_seed = world.random_seed;
        const auto prior_rules = world.rules;
        auto prior_ship_stacks = world.ship_stacks;
        const auto prior_spare_ship_owners = world.spare_ship_owners;
        const auto prior_ship_generations =
            std::make_unique<decltype(world.ship_generations)>(world.ship_generations);
        const auto prior_creation = world.creation_budget;
        // A load from the menu can replace a world with no leader catalog yet.
        const auto prior_leaders = world.leaders;
        orion2re::lua::game::s_semantic_state_replacement
            semantic_state_replacement;
        bool queued_network_lua_state = false;
        const auto restore_prior_state = [&]() {
            SERIAL::Reader_ prior_reader(prior_state, prior_state_size, "native load rollback underflow");
            s_settings ignored_settings = {};
            uint32_t ignored_seed = 0;
            auto prior = std::make_unique<game::s_game_state>();
            game::s_session_state ignored_session;
            if (!Read_Game_State(*prior, ignored_session, &prior_reader, CURRENT_VERSION, &ignored_settings, &ignored_seed, e_state_stream::rollback)) {
                exitm::Exit_With_Message("unable to restore native load checkpoint");
            }
            prior->stardate = prior_stardate;
            prior->random_seed = ignored_seed;
            prior->rules = prior_rules;
            prior->spare_ship_owners = prior_spare_ship_owners;
            prior->creation_budget = prior_creation;
            prior->leaders = prior_leaders;
            prior->ship_generations = *prior_ship_generations;
            prior->ship_stacks = std::move(prior_ship_stacks);
            world = std::move(*prior);
            game::current_session = prior_session;
        };
        const auto fail_after_native_read = [&]() {
            if (queued_network_lua_state) {
                orion2re::lua::Clear_Queued_Lua_Network_Load_State();
            }
            orion2re::lua::game::Abort_Semantic_State_Replacement(
                &semantic_state_replacement);
            restore_prior_state();
            free(prior_state);
            return false;
        };
        bool has_native_ship_reservations = false;
        {
            auto storage = std::make_unique<game::s_game_state>();
            auto& loaded = *storage;
            auto loaded_session = prior_session;
            if (!Read_Game_State(loaded, loaded_session, reader, metadata->version, saved_settings, random_seed,
                    e_state_stream::save, &has_native_ship_reservations) ||
                reader->Failed()) {
                return fail_after_native_read();
            }
            for (int i = 0; i < EVENT_COUNT; ++i) {
                auto& event = loaded.events.records[i];
                const auto target = event.colony_target;
                if (SERIAL::Event_Targets_Colony(i) && event.status == 5 &&
                    target.id < loaded.next_colony_id && !loaded.colonies.contains(target)) {
                    // Older writers left a finished report pointing at an
                    // erased colony without recording its planet.
                    event.colony_target = game::NO_COLONY;
                    if (!loaded.planets.contains(event.planet_target)) {
                        event.status = 3;
                        event.player = legacy_world::Decode_Player_Slot(-1);
                    }
                }
            }
            if (!Loaded_State_Is_Valid(loaded, loaded_session)) return fail_after_native_read();
            // Keep the previous date through load-time reconstruction and callbacks.
            loaded.stardate = prior_stardate;
            loaded.random_seed = prior_random_seed;
            loaded.rules = prior_rules;
            // The staged Lua runtime supplies the replacement generation table.
            loaded.ship_generations = *prior_ship_generations;
            world = std::move(loaded);
            game::current_session = loaded_session;
        }
        if (metadata->version == LEGACY_VERSION) {
            for (int16_t slot = 0; slot < MAX_PLAYERS; ++slot) {
                auto& design = world.players[slot].ship_designs[SHIP_SIZE_DOOM_STAR];
                if (design.ship_type != SHIP_TYPE_COMBAT) {
                    INITSHIP::Load_Doom_Star_Ship_Design(owner, legacy_world::Decode_Player_Slot(slot), &design,
                        saved_settings->strategic_combat_flag != 0, world.rules.game_difficulty, world.stardate, MOX::cur_combat_x);
                }
            }
        }
        orion2re::lua::game::Begin_Semantic_State_Replacement(
            &semantic_state_replacement);
        bool config_snapshot_applied = false;
        game_origin::s_origin loaded_origin;
        bool found_origin = false;
        game::s_multiplayer_creation_budget loaded_creation;
        bool found_creation = false;
        const uint8_t* legacy_ship_reservations = nullptr;
        config::s_config_snapshot snapshot;
        orion2re::lua::s_lua_save_snapshot lua_snapshot;
        const orion2re::lua::s_lua_save_snapshot* lua_snapshot_ptr = nullptr;
        if (metadata->version >= LUA_SAVE_SNAPSHOT_VERSION) {
            s_section_view sections[MAX_EXTENSION_SECTIONS];
            uint32_t section_count = 0;
            std::string extension_diagnostic;
            if (!Read_Extension(reader,
                    sections,
                    MAX_EXTENSION_SECTIONS,
                    &section_count,
                    &extension_diagnostic) ||
                reader->Remaining() != 0) {
                if (error_text != nullptr) {
                    *error_text = "Error loading save extensions: " +
                        extension_diagnostic;
                }
                return fail_after_native_read();
            }
            bool found_config = false;
            bool found_lua = false;
            for (uint32_t section_index = 0;
                 section_index < section_count;
                 ++section_index) {
                const s_section_view& section = sections[section_index];
                if (section.version != SECTION_FORMAT_VERSION) {
                    if ((section.flags & SECTION_FLAG_REQUIRED) != 0) {
                        if (error_text != nullptr) {
                            std::string section_name = "required data";
                            if (section.type == SECTION_TYPE_CONFIG) section_name = "game configuration";
                            if (section.type == SECTION_TYPE_LUA) section_name = "mod data";
                            if (section.type == SECTION_TYPE_ORIGIN) section_name = "game origin";
                            if (section.type == SECTION_TYPE_LEGACY_SHIP_RESERVATIONS) section_name = "ship slot reservations";
                            *error_text = "Cannot load this save: its '" + section_name +
                                "' section uses an unsupported format.\nSaved format: " + std::to_string(section.version) +
                                ".\nSupported format: " + std::to_string(SECTION_FORMAT_VERSION) + ".";
                        }
                        return fail_after_native_read();
                    }
                    continue;
                }
                SERIAL::Reader_ section_reader(section.data, section.size, "invalid save extension section payload", true);
                if (section.type == SECTION_TYPE_CONFIG) {
                    std::string config_diagnostic;
                    if ((section.flags & SECTION_FLAG_REQUIRED) == 0 ||
                        found_config ||
                        !config::Read_Config_Snapshot(&section_reader,
                            &config::saved_config_snapshot,
                            &snapshot,
                            &config_diagnostic) ||
                        section_reader.Remaining() != 0) {
                        if (error_text != nullptr) {
                            *error_text = found_config
                                ? "Cannot load this save: it contains duplicate game configuration data."
                                : "Cannot load this save: its game configuration data is incomplete or unsupported.";
                            if (!config_diagnostic.empty()) *error_text = "Cannot load this save: " + config_diagnostic;
                        }
                        return fail_after_native_read();
                    }
                    found_config = true;
                } else if (section.type == SECTION_TYPE_LUA) {
                    std::string lua_diagnostic;
                    if ((section.flags & SECTION_FLAG_REQUIRED) == 0 ||
                        found_lua ||
                        !orion2re::lua::Read_Lua_Save_Snapshot(
                            &section_reader, world.ship_slots.size(), &lua_snapshot, &lua_diagnostic) ||
                        section_reader.Remaining() != 0) {
                        if (error_text != nullptr) {
                            *error_text = found_lua
                                ? "Cannot load this save: it contains duplicate mod data."
                                : "Cannot load this save: its mod data is incomplete or unsupported.";
                            if (!lua_diagnostic.empty()) *error_text += "\n" + lua_diagnostic;
                        }
                        return fail_after_native_read();
                    }
                    found_lua = true;
                    lua_snapshot_ptr = &lua_snapshot;
                } else if (metadata->version == GAME_ORIGIN_VERSION &&
                    section.type == SECTION_TYPE_LEGACY_SHIP_RESERVATIONS) {
                    if (legacy_ship_reservations || section.flags != 0 ||
                        section.size != MAX_SHIPS - world.ship_slots.size() ||
                        !std::all_of(section.data, section.data + section.size, [](uint8_t byte) {
                            return SERIAL::Valid_Ship_Reservation_Owner(static_cast<int8_t>(byte));
                        })) {
                        if (error_text) *error_text = "Cannot load this save: invalid or duplicate ship slot reservations.";
                        return fail_after_native_read();
                    }
                    legacy_ship_reservations = section.data;
                } else if (section.type == SECTION_TYPE_ALLOCATION) {
                    if (found_creation || metadata->version < SERIAL::KEYED_STATE_VERSION ||
                        (metadata->game_type != 2 && metadata->game_type != 3) ||
                        section.flags != SECTION_FLAG_REQUIRED || section.size != SERIAL::CREATION_ALLOWANCES_BYTES ||
                        !SERIAL::Read_Creation_Allowances(section_reader, game::current_session.local_player, loaded_creation) ||
                        !loaded_creation.enabled || !entity_allocation::Valid(world, loaded_creation) ||
                        section_reader.Remaining() != 0) {
                        if (error_text) *error_text = "Cannot load this save: invalid creation allowances.";
                        return fail_after_native_read();
                    }
                    found_creation = true;
                } else if (section.type == SECTION_TYPE_ORIGIN) {
                    if (found_origin || (section.flags & SECTION_FLAG_REQUIRED) == 0 ||
                        section.size != game_origin::SERIALIZED_SIZE ||
                        !game_origin::Read(&section_reader, &loaded_origin) || section_reader.Remaining() != 0) {
                        if (error_text != nullptr) *error_text = "Cannot load this save: invalid or duplicate game origin.";
                        return fail_after_native_read();
                    }
                    found_origin = true;
                } else if ((section.flags & SECTION_FLAG_REQUIRED) != 0) {
                    if (error_text != nullptr) {
                        *error_text = "Cannot load this save: it contains required data this game does not recognize. Use a compatible game version.";
                    }
                    return fail_after_native_read();
                }
            }
            if (!found_config || !found_lua || !snapshot.has_required_mods) {
                if (error_text != nullptr) {
                    *error_text = "Cannot load this save: required data is missing.";
                    if (!found_config) *error_text += "\nMissing: game configuration.";
                    if (!found_lua) *error_text += "\nMissing: mod data.";
                    if (found_config && !snapshot.has_required_mods) *error_text += "\nMissing: required mod list.";
                }
                return fail_after_native_read();
            }
        } else if (metadata->version >= CONFIG_SNAPSHOT_VERSION &&
            reader->Remaining() != 0) {
            std::string config_diagnostic;
            if (!config::Read_Config_Snapshot(
                    reader, &config::saved_config_snapshot, &snapshot, &config_diagnostic) ||
                reader->Remaining() != 0) {
                if (error_text != nullptr) {
                    *error_text = "Cannot load this save: its game configuration data is incomplete or unsupported.";
                    if (!config_diagnostic.empty()) *error_text = "Cannot load this save: " + config_diagnostic;
                }
                return fail_after_native_read();
            }
        }
        const bool has_saved_config_snapshot =
            metadata->version >= LUA_SAVE_SNAPSHOT_VERSION ||
            snapshot.state.values.size() != 0;
        if (metadata->version >= GAME_ORIGIN_VERSION && !found_origin) {
            if (error_text != nullptr) *error_text = "Cannot load this save: missing game origin.";
            return fail_after_native_read();
        }
        if (!has_saved_config_snapshot) {
            if (!config::Initialize_Defaults(&snapshot.state)) {
                if (error_text != nullptr) {
                    *error_text = "Error loading default config";
                }
                return fail_after_native_read();
            }
            snapshot.has_required_mods = true;
        }
        queued_network_lua_state = lua_snapshot_ptr != nullptr && game::current_session.Is_Networked();
        {
            config::s_cfg_diagnostic diagnostic;
            const bool applied = snapshot.has_required_mods
                ? config::Reapply_Config_Snapshot(owner,
                      snapshot.required_mods,
                      &config::saved_config_snapshot,
                      &snapshot.state,
                      &diagnostic,
                      lua_snapshot_ptr,
                      queued_network_lua_state ? &orion2re::lua::Queue_Lua_Network_Load_State : nullptr)
                : config::Commit_Config_Snapshot(owner,
                      &config::saved_config_snapshot, &snapshot.state, &diagnostic);
            if (!applied) {
                if (error_text != nullptr) {
                    *error_text = "Cannot load this save: its game configuration could not be restored.";
                    if (!diagnostic.message.empty()) {
                        *error_text += "\n";
                        *error_text += diagnostic.message;
                    }
                }
                return fail_after_native_read();
            }
            config_snapshot_applied = has_saved_config_snapshot;
        }
        pending_loaded_config_message =
            config_snapshot_applied && loaded_config_prompt;
        if (metadata->version < LUA_SAVE_SNAPSHOT_VERSION) {
            orion2re::lua::game::Restore_Legacy_Ship_Generations(world);
        }
        orion2re::lua::game::Commit_Semantic_State_Replacement(
            &semantic_state_replacement);
        game_origin::state = found_origin ? loaded_origin :
            game_origin::Capture(world.players.data(), world.player_count, game_origin::Local_Date());
        // V0 stores a fixed block; versioned saves store only the live extent.
        const auto saved_ship_extent = metadata->version == LEGACY_VERSION
            ? size_t{ORIGINAL_MAX_SHIPS} : world.ship_slots.size();
        if (found_creation) {
            world.creation_budget = loaded_creation;
            game::Clear_Colony_Reservations(world);
        } else if ((!has_native_ship_reservations && !legacy_ship_reservations) || metadata->game_type == 2 || metadata->game_type == 3) {
            ship_slots::Allocate_Reservations(world, game::current_session.local_player,
                metadata->game_type, metadata->stardate, saved_ship_extent);
            if (world.creation_budget.enabled) {
                game::Fill_Colony_Reservations(world, world.player_count, metadata->stardate);
            }
        }
        if (legacy_ship_reservations) {
            for (size_t row = saved_ship_extent; row < MAX_SHIPS; ++row) {
                world.spare_ship_owners[row] = game::owner_slot{static_cast<int8_t>(legacy_ship_reservations[row - saved_ship_extent])};
            }
        }
        metadata->has_ship_slot_reservations = has_native_ship_reservations || legacy_ship_reservations != nullptr;
        world.stardate = metadata->stardate;
        world.random_seed = *random_seed;
        world.rules = MOX::Read_Rules(*saved_settings);
        game::Reset_AI_State(owner);
        owner.combat_progress = {};
        owner.tactical_combat.reset();
        free(prior_state);
        return true;
    }

} // namespace SAVEGAME
