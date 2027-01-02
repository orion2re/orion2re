#pragma once

#include <cassert>

#include "planet_reference.h"
#include "exitm.h"
#include "legacy_ship_location_codec.h"
#include "report_data.h"
#include "serialization.h"
#include "star_destination_serialization.h"
#include "ship_ids.h"

namespace SERIAL {
    inline void Import_Legacy_Notice_Ships(const game::s_game_state& state, s_MSG& message,
        uint32_t first_extension, uint32_t second_extension) {
        // Nonzero extension bytes blocked migration in the positional format.
        // Record an unavailable hull instead of trying that row again later.
        const auto saved_key = [&](int slot, uint32_t extension) {
            return extension == 0 ? game::Ship_Key_At_Slot(state, slot) : game::NO_SHIP;
        };
        if (message.msg_type == MSG_TYPE_COLONY) {
            if (message.u.colony.subtype != MSG_COLONY_SUBTYPE_PRODUCTION_COMPLETED) return;
            const auto bind_product = [&](int16_t code, auto& key, uint32_t extension) {
                if (game::Is_Keyed_Ship_Notice(code)) return code;
                const int slot = game::Legacy_Queued_Ship_Row(code);
                if (slot < 0 || slot >= MAX_SHIPS) return code;
                key = saved_key(slot, extension);
                return static_cast<int16_t>(INT16_MIN + slot);
            };
            auto& build = message.u.colony.c.build;
            build.completed_product = bind_product(build.completed_product, build.built_ship, first_extension);
            build.next_product = bind_product(build.next_product, build.next_ship, second_extension);
            return;
        }
        const auto bind = [&](auto& notice) {
            if (notice.ship_idx < 0 || notice.ship_idx >= MAX_SHIPS) return;
            // The existing keyed code with NO_SHIP records an unavailable hull.
            notice.ship_id = saved_key(notice.ship_idx, first_extension);
            notice.ship_idx = static_cast<int16_t>(INT16_MIN + notice.ship_idx);
        };
        switch (message.msg_type) {
            case MSG_TYPE_LOST_SHIP: bind(message.u.lost_ship); break;
            case MSG_TYPE_SCRAP_SHIP: bind(message.u.scrap_ship); break;
            case MSG_TYPE_HYPERSPACE_BEAST: bind(message.u.hyperspace_beast); break;
            default: break;
        }
    }

    inline constexpr size_t LEGACY_REPORT_BYTES = 20;
    inline constexpr size_t LEGACY_MESSAGE_BYTES = 19;
    inline constexpr size_t REPORT_BYTES = LEGACY_REPORT_BYTES + 2;
    inline constexpr size_t MESSAGE_BYTES = LEGACY_MESSAGE_BYTES + 2;
    inline constexpr size_t REPORT_PADDING_BYTES = 11;
    inline constexpr size_t MESSAGE_SHIP_KEY_BYTES = 2 * sizeof(uint32_t);

    inline bool Report_Targets_Planet(uint8_t type, uint8_t action) {
        return type == 3 || ((type == 1 || type == 2) && action == 1);
    }
    inline bool Message_Targets_Planet(int8_t type) {
        return type == MSG_TYPE_COLONY || type == MSG_TYPE_LOST_COLONY;
    }
    inline bool Message_Targets_Star(int8_t type) {
        switch (type) {
            case MSG_TYPE_LOST_SHIP:
            case MSG_TYPE_SCRAP_SHIP:
            case MSG_TYPE_HYPERSPACE_BEAST:
            case MSG_TYPE_ARTEMIS:
            case MSG_TYPE_ARTEMIS_LEADER:
            case MSG_TYPE_FAILED_RETREAT:
            case MSG_TYPE_ANOMALY:
            case MSG_TYPE_EEL_SPAWNED:
            case MSG_TYPE_EEL_VANISHED:
            case MSG_TYPE_ARTIFACTS:
                return true;
            default:
                return false;
        }
    }
    inline void Pad_Notice(Writer_* writer, size_t size) {
        while (size--) writer->Write_Uint8(0);
    }
    template<uint16_t Version>
    inline void Write_Notice_Planet(Writer_* writer, game::id_planet id) {
        static_assert(Version == 7 || Version == KEYED_STATE_VERSION);
        if constexpr (Version == KEYED_STATE_VERSION) writer->Write_Uint32(id.id);
        else writer->Write_Int16(Encode_Legacy_Planet_Reference(id));
    }
    inline game::id_planet Read_Notice_Planet(Reader_* reader, uint16_t version, bool classic_byte) {
        if (version >= KEYED_STATE_VERSION) return game::id_planet{reader->Read_Uint32()};
        if (classic_byte) return game::id_planet{reader->Read_Uint8()};
        return Decode_Legacy_Planet_Reference(reader->Read_Int16());
    }

    template<uint16_t Version>
    inline void Write_Report_Fields(Writer_* writer, const s_report* report) {
        static_assert(Version == 7 || Version == KEYED_STATE_VERSION);
        const auto write_header = [&](uint8_t type, uint8_t action) {
            writer->Write_Uint8(type);
            writer->Write_Int16(static_cast<int16_t>(report->recipient.id));
            writer->Write_Uint8(action);
        };
        bool planet = false;
        std::visit([&]<class Payload>(const Payload& data) {
            if constexpr (std::is_same_v<Payload, std::monostate>) {
                if (report->type != e_report_type::none) exitm::Exit_With_Message("mismatched report payload");
                write_header(0, 0);
                Pad_Notice(writer, 5);
            } else {
                if (report->type != Payload::kind) exitm::Exit_With_Message("mismatched report payload");
                if constexpr (std::is_same_v<Payload, s_report_steal> || std::is_same_v<Payload, s_report_sabotage>) {
                    planet = std::is_same_v<Payload, s_report_sabotage>;
                    write_header(1, planet);
                    writer->Write_Int8(static_cast<int8_t>(data.framed.id));
                    writer->Write_Uint8(static_cast<uint8_t>(data.victim.id));
                    if constexpr (std::is_same_v<Payload, s_report_sabotage>) {
                        Write_Notice_Planet<Version>(writer, data.planet_id);
                        writer->Write_Uint8(data.building_id);
                    } else {
                        writer->Write_Int16(data.tech_app_id);
                        Pad_Notice(writer, 1);
                    }
                } else if constexpr (std::is_same_v<Payload, s_report_enemy_steal> || std::is_same_v<Payload, s_report_enemy_sabotage>) {
                    planet = std::is_same_v<Payload, s_report_enemy_sabotage>;
                    write_header(2, planet);
                    writer->Write_Int16(static_cast<int16_t>(data.enemy.id));
                    if constexpr (std::is_same_v<Payload, s_report_enemy_sabotage>) {
                        Write_Notice_Planet<Version>(writer, data.planet_id);
                        writer->Write_Uint8(data.building_id);
                    } else {
                        writer->Write_Int16(data.tech_app_id);
                        Pad_Notice(writer, 1);
                    }
                } else if constexpr (std::is_same_v<Payload, s_report_artifacts>) {
                    planet = true;
                    write_header(3, 0);
                    Write_Notice_Planet<Version>(writer, data.planet_id);
                    writer->Write_Int16(data.tech_app_id);
                    Pad_Notice(writer, 1);
                } else {
                    write_header(data.wire_type, data.wire_action);
                    writer->Write_Bytes(data.wire_payload.data(), data.wire_payload.size());
                }
            }
        }, report->payload);
        if (Version == KEYED_STATE_VERSION && !planet) Pad_Notice(writer, 2);
        Pad_Notice(writer, REPORT_PADDING_BYTES);
    }

    inline void Write_Report(Writer_* writer, const s_report* report) {
        Write_Report_Fields<KEYED_STATE_VERSION>(writer, report);
    }

    inline void Write_Legacy_Report(Writer_* writer, const s_report* report) {
        Write_Report_Fields<7>(writer, report);
    }

    inline void Read_Report(Reader_* reader, s_report* report, uint16_t version = KEYED_STATE_VERSION) {
        const auto type = reader->Read_Uint8();
        const auto recipient = game::id_player{static_cast<uint32_t>(reader->Read_Int16())};
        const auto action = reader->Read_Uint8();
        if (type == 1 && action == 0) {
            *report = Make_Report(recipient, s_report_steal{
                game::id_player{static_cast<uint32_t>(reader->Read_Int8())},
                game::id_player{reader->Read_Uint8()}, reader->Read_Int16()});
            if (version != 0) reader->Skip(1);
        } else if (type == 1 && action == 1) {
            *report = Make_Report(recipient, s_report_sabotage{
                game::id_player{static_cast<uint32_t>(reader->Read_Int8())}, game::id_player{reader->Read_Uint8()},
                Read_Notice_Planet(reader, version, version == 0), reader->Read_Uint8()});
        } else if (type == 2 && action == 0) {
            *report = Make_Report(recipient, s_report_enemy_steal{
                game::id_player{static_cast<uint32_t>(reader->Read_Int16())}, reader->Read_Int16()});
            if (version != 0) reader->Skip(1);
        } else if (type == 2 && action == 1) {
            *report = Make_Report(recipient, s_report_enemy_sabotage{
                game::id_player{static_cast<uint32_t>(reader->Read_Int16())},
                Read_Notice_Planet(reader, version, version == 0), reader->Read_Uint8()});
        } else if (type == 3) {
            *report = Make_Report(recipient, s_report_artifacts{Read_Notice_Planet(reader, version, false), reader->Read_Int16()});
            if (version != 0) reader->Skip(1);
        } else {
            s_unrecognized_report opaque{type, action};
            reader->Read_Bytes(opaque.wire_payload.data(), version == 0 ? 4 : 5);
            if (opaque == s_unrecognized_report{}) *report = {.recipient = recipient};
            else *report = Make_Report(recipient, opaque);
        }
        if (version >= KEYED_STATE_VERSION && !Report_Targets_Planet(type, action)) reader->Skip(2);
        reader->Skip(REPORT_PADDING_BYTES);
    }

    template<uint16_t Version>
    inline void Write_Colony_Message(Writer_* writer, const s_MSG_colony* colony) {
        Write_Notice_Planet<Version>(writer, colony->planet_id.get());
        writer->Write_Int8(colony->subtype);
        switch (colony->subtype) {
            case MSG_COLONY_SUBTYPE_BUILDING_SCRAPPED:
                writer->Write_Int16(colony->c.scrap.building_id);
                writer->Write_Int16(colony->c.scrap.refund_bc);
                Pad_Notice(writer, 2);
                break;
            case MSG_COLONY_SUBTYPE_PRODUCTION_COMPLETED:
                writer->Write_Int16(Version == KEYED_STATE_VERSION ? colony->c.build.completed_product : game::Legacy_Production_Notice_Code(colony->c.build.completed_product));
                writer->Write_Int16(Version == KEYED_STATE_VERSION ? colony->c.build.next_product : game::Legacy_Production_Notice_Code(colony->c.build.next_product));
                writer->Write_Uint8(colony->c.build.is_refit ? 1 : 0);
                writer->Write_Int8(colony->c.build.auto_build_wording);
                break;
            case MSG_COLONY_SUBTYPE_GENOCIDE:
            case MSG_COLONY_SUBTYPE_ASSIMILATION:
                writer->Write_Uint8(colony->c.assimilation.population_group);
                Pad_Notice(writer, 5);
                break;
            case MSG_COLONY_SUBTYPE_STARVATION:
                writer->Write_Int8(colony->c.starvation.food_shortfall);
                writer->Write_Int8(colony->c.starvation.industry_shortfall);
                Pad_Notice(writer, 4);
                break;
            case MSG_COLONY_SUBTYPE_SETTLERS_ARRIVED:
                writer->Write_Int8(colony->c.settlers.settlers);
                writer->Write_Int8(colony->c.settlers.over_limit);
                writer->Write_Uint8(colony->c.settlers.blockaded ? 1 : 0);
                Pad_Notice(writer, 3);
                break;
            case MSG_COLONY_SUBTYPE_SETTLERS_ENROUTE:
                writer->Write_Uint16(colony->c.settlers_enroute.count);
                writer->Write_Uint8(colony->c.settlers_enroute.eta);
                Pad_Notice(writer, 3);
                break;
            case MSG_COLONY_SUBTYPE_REBELLION:
                writer->Write_Int8(static_cast<int8_t>(colony->c.rebels.owner_player.get().id));
                writer->Write_Int8(colony->c.rebels.rebels);
                writer->Write_Int8(colony->c.rebels.lost);
                Pad_Notice(writer, 3);
                break;
            case MSG_COLONY_SUBTYPE_ANDROID_KILLED_ORGANIC:
                writer->Write_Int8(colony->c.android_killed.race_idx);
                Pad_Notice(writer, 5);
                break;
            default:
                Pad_Notice(writer, 6);
                break;
        }
    }

    inline void Read_Colony_Message(Reader_* reader, s_MSG_colony* colony, uint16_t version) {
        colony->planet_id = Read_Notice_Planet(reader, version, version == 0);
        colony->subtype = static_cast<MSG_COLONY_SUBTYPE>(reader->Read_Int8());
        switch (colony->subtype) {
            case MSG_COLONY_SUBTYPE_BUILDING_SCRAPPED:
                colony->c.scrap.building_id = reader->Read_Int16();
                colony->c.scrap.refund_bc = reader->Read_Int16();
                reader->Skip(2);
                break;
            case MSG_COLONY_SUBTYPE_PRODUCTION_COMPLETED:
                colony->c.build.completed_product = reader->Read_Int16();
                colony->c.build.next_product = reader->Read_Int16();
                colony->c.build.is_refit = reader->Read_Uint8() != 0;
                colony->c.build.auto_build_wording = reader->Read_Int8();
                break;
            case MSG_COLONY_SUBTYPE_GENOCIDE:
            case MSG_COLONY_SUBTYPE_ASSIMILATION:
                colony->c.assimilation.population_group = reader->Read_Uint8();
                reader->Skip(5);
                break;
            case MSG_COLONY_SUBTYPE_STARVATION:
                colony->c.starvation.food_shortfall = reader->Read_Int8();
                colony->c.starvation.industry_shortfall = reader->Read_Int8();
                reader->Skip(4);
                break;
            case MSG_COLONY_SUBTYPE_SETTLERS_ARRIVED:
                colony->c.settlers.settlers = reader->Read_Int8();
                colony->c.settlers.over_limit = reader->Read_Int8();
                colony->c.settlers.blockaded = reader->Read_Uint8() != 0;
                reader->Skip(3);
                break;
            case MSG_COLONY_SUBTYPE_SETTLERS_ENROUTE:
                colony->c.settlers_enroute.count = reader->Read_Uint16();
                colony->c.settlers_enroute.eta = reader->Read_Uint8();
                reader->Skip(3);
                break;
            case MSG_COLONY_SUBTYPE_REBELLION:
                colony->c.rebels.owner_player = game::id_player{static_cast<uint32_t>(reader->Read_Int8())};
                colony->c.rebels.rebels = reader->Read_Int8();
                colony->c.rebels.lost = reader->Read_Int8();
                reader->Skip(3);
                break;
            case MSG_COLONY_SUBTYPE_ANDROID_KILLED_ORGANIC:
                colony->c.android_killed.race_idx = reader->Read_Int8();
                reader->Skip(5);
                break;
            default:
                reader->Skip(6);
                break;
        }
    }

    template<uint16_t Version>
    inline void Write_Message_Fields(Writer_* writer, const s_MSG* message,
        const game::s_game_state* roster = nullptr) {
        static_assert(Version == 7 || Version == KEYED_STATE_VERSION);
        const bool star_payload = Version == KEYED_STATE_VERSION && Message_Targets_Star(message->msg_type);
        const auto write_star = [&](const game::s_star_destination& destination, size_t padding) {
            if (star_payload) Write_Star_Destination(*writer, destination);
            else if (roster) writer->Write_Int16(game::Destination_Row(*roster, destination));
            else if (destination.kind == game::e_star_destination::antares) writer->Write_Int16(game::ANTARES_POSITION);
            else {
                assert(destination.kind != game::e_star_destination::star);
                writer->Write_Int16(-1);
            }
            return padding - star_payload;
        };
        writer->Write_Int8(message->msg_type);
        writer->Write_Uint8(message->priority);
        switch (message->msg_type) {
            case MSG_TYPE_COLONY:
                Write_Colony_Message<Version>(writer, &message->u.colony);
                break;
            case MSG_TYPE_DECLARE_ALLIANCE:
            case MSG_TYPE_DECLARE_WAR:
                writer->Write_Int16(static_cast<int16_t>(message->u.players.player_a.get().id));
                writer->Write_Int16(static_cast<int16_t>(message->u.players.player_b.get().id));
                Pad_Notice(writer, 5);
                break;
            case MSG_TYPE_FINANCIAL:
                writer->Write_Int16(message->u.financial.treasury_bc);
                writer->Write_Int16(message->u.financial.surplus_bc);
                Pad_Notice(writer, 5);
                break;
            case MSG_TYPE_LOST_SHIP:
                write_star(message->u.lost_ship.destination, 3);
                writer->Write_Int16(message->u.lost_ship.ship_idx);
                writer->Write_Int8(message->u.lost_ship.leader_idx);
                writer->Write_Int8(message->u.lost_ship.fate);
                Pad_Notice(writer, 3 - star_payload);
                break;
            case MSG_TYPE_SCRAP_SHIP:
                write_star(message->u.scrap_ship.destination, 3);
                writer->Write_Int16(message->u.scrap_ship.refund_bc);
                writer->Write_Int16(message->u.scrap_ship.ship_idx);
                Pad_Notice(writer, 3 - star_payload);
                break;
            case MSG_TYPE_LOST_COLONY:
                Write_Notice_Planet<Version>(writer, message->u.lost_colony.planet_id.get());
                writer->Write_Int16(message->u.lost_colony.reason);
                writer->Write_Int16(message->u.lost_colony.leader_idx);
                writer->Write_Int8(message->u.lost_colony.colony_or_outpost);
                Pad_Notice(writer, 2);
                break;
            case MSG_TYPE_HYPERSPACE_BEAST:
                writer->Write_Int16(message->u.hyperspace_beast.ship_idx);
                write_star(message->u.hyperspace_beast.destination, 1);
                writer->Write_Int8(message->u.hyperspace_beast.officer_idx);
                writer->Write_Int8(message->u.hyperspace_beast.leader_status);
                writer->Write_Int8(message->u.hyperspace_beast.victim_is_recipient);
                Pad_Notice(writer, 1);
                Pad_Notice(writer, 1 - star_payload);
                break;
            case MSG_TYPE_LOST_ATTACKING_SPY:
                writer->Write_Int16(static_cast<int16_t>(message->u.lost_attacking_spy.player.get().id));
                Pad_Notice(writer, 7);
                break;
            case MSG_TYPE_LOST_DEFENDING_SPY:
                writer->Write_Int16(message->u.lost_defending_spy.count);
                Pad_Notice(writer, 7);
                break;
            case MSG_TYPE_ARTEMIS:
                Pad_Notice(writer, write_star(message->u.artemis.destination, 7));
                break;
            case MSG_TYPE_ARTEMIS_LEADER:
                write_star(message->u.artemis_leader.destination, 5);
                writer->Write_Int8(message->u.artemis_leader.leader_idx);
                writer->Write_Int8(message->u.artemis_leader.fate);
                Pad_Notice(writer, 5 - star_payload);
                break;
            case MSG_TYPE_FAILED_RETREAT:
                write_star(message->u.retreat.destination, 3);
                writer->Write_Int8(message->u.retreat.reason);
                writer->Write_Int16(message->u.retreat.ships_lost);
                writer->Write_Int8(message->u.retreat.leader_count);
                Pad_Notice(writer, 3 - star_payload);
                break;
            case MSG_TYPE_SPY_ASSASSINATION:
                writer->Write_Int8(static_cast<int8_t>(message->u.spy_assassination.attacker.get().id));
                writer->Write_Int8(static_cast<int8_t>(message->u.spy_assassination.defender.get().id));
                writer->Write_Int8(message->u.spy_assassination.leader_slot);
                writer->Write_Int8(static_cast<int8_t>(message->u.spy_assassination.leader_owner.get().id));
                Pad_Notice(writer, 5);
                break;
            case MSG_TYPE_ANOMALY:
                Pad_Notice(writer, write_star(message->u.anomaly.destination, 7));
                break;
            case MSG_TYPE_DIPLOMACY:
                writer->Write_Int8(message->u.diplomacy.message_kind);
                writer->Write_Int8(static_cast<int8_t>(message->u.diplomacy.first_player.get().id));
                writer->Write_Int8(static_cast<int8_t>(message->u.diplomacy.second_player.get().id));
                Pad_Notice(writer, 6);
                break;
            case MSG_TYPE_EEL_SPAWNED:
            case MSG_TYPE_EEL_VANISHED:
                Pad_Notice(writer, write_star(message->u.eel.destination, 7));
                break;
            case MSG_TYPE_ARTIFACTS:
                write_star(message->u.artifacts.destination, 5);
                for (const auto app : message->u.artifacts.discovered_tech_apps) writer->Write_Uint8(app);
                Pad_Notice(writer, 5 - star_payload);
                break;
            case MSG_TYPE_SCRAP_LEADER:
                writer->Write_Int8(message->u.scrap_leader.leader_idx);
                Pad_Notice(writer, 8);
                break;
            default:
                Pad_Notice(writer, 9);
                break;
        }
        if (Version == KEYED_STATE_VERSION && !star_payload && !Message_Targets_Planet(message->msg_type)) Pad_Notice(writer, 2);
        uint32_t first_ship_word = 0;
        uint32_t second_ship_word = 0;
        if constexpr (Version == KEYED_STATE_VERSION) {
            const auto ship_word = [](int16_t code, game::id_ship ship) {
                return game::Is_Keyed_Ship_Notice(code) ? ship.id : 0;
            };
            switch (message->msg_type) {
                case MSG_TYPE_COLONY:
                    if (message->u.colony.subtype == MSG_COLONY_SUBTYPE_PRODUCTION_COMPLETED) {
                        const auto& build = message->u.colony.c.build;
                        first_ship_word = ship_word(build.completed_product, build.built_ship.get());
                        second_ship_word = ship_word(build.next_product, build.next_ship.get());
                    }
                    break;
                case MSG_TYPE_LOST_SHIP:
                    first_ship_word = ship_word(message->u.lost_ship.ship_idx, message->u.lost_ship.ship_id.get());
                    break;
                case MSG_TYPE_SCRAP_SHIP:
                    first_ship_word = ship_word(message->u.scrap_ship.ship_idx, message->u.scrap_ship.ship_id.get());
                    break;
                case MSG_TYPE_HYPERSPACE_BEAST:
                    first_ship_word = ship_word(message->u.hyperspace_beast.ship_idx, message->u.hyperspace_beast.ship_id.get());
                    break;
            }
        }
        writer->Write_Uint32(first_ship_word);
        writer->Write_Uint32(second_ship_word);
    }

    inline void Write_Message(Writer_* writer, const s_MSG* message) {
        Write_Message_Fields<KEYED_STATE_VERSION>(writer, message);
    }

    inline void Write_Legacy_Message(Writer_* writer, const s_MSG* message, const game::s_game_state* roster = nullptr) {
        Write_Message_Fields<7>(writer, message, roster);
    }

    inline void Read_Message(Reader_* reader, s_MSG* message, uint16_t version = KEYED_STATE_VERSION,
        const game::s_game_state* roster = nullptr, int16_t legacy_star_count = -1) {
        message->msg_type = reader->Read_Int8();
        message->priority = reader->Read_Uint8();
        message->u = {};
        const bool star_payload = version >= KEYED_STATE_VERSION && Message_Targets_Star(message->msg_type);
        const auto read_star = [&](bool classic_byte = false, bool unsigned_byte = false, bool allow_antares = false,
                                   bool scrap_location = false) -> game::s_star_destination {
            if (star_payload) return Read_Star_Destination(*reader);
            const auto position = version == 0 && classic_byte
                ? (unsigned_byte ? static_cast<int16_t>(reader->Read_Uint8()) : static_cast<int16_t>(reader->Read_Int8()))
                : reader->Read_Int16();
            if (position < 0) return {};
            const auto count = roster ? std::ssize(roster->stars) : legacy_star_count;
            if (scrap_location) {
                const auto location = legacy_world::Decode_Stored_Ship_Location(position, count < 0 ? game::ANTARES_POSITION : count, version == 0);
                if (location.kind != game::e_ship_location::at_star || location.target != game::e_ship_target::star ||
                    (count >= 0 && position >= count)) return {};
            }
            if (allow_antares && (position == count || position == game::ANTARES_POSITION))
                return {game::e_star_destination::antares, game::NO_STAR};
            if (roster && position < count) return game::Destination_At_Row(*roster, position);
            return {game::e_star_destination::star, game::id_star{static_cast<uint32_t>(position)}};
        };
        switch (message->msg_type) {
            case MSG_TYPE_COLONY:
                Read_Colony_Message(reader, &message->u.colony, version);
                break;
            case MSG_TYPE_DECLARE_ALLIANCE:
            case MSG_TYPE_DECLARE_WAR:
                message->u.players.player_a = game::id_player{static_cast<uint32_t>(reader->Read_Int16())};
                message->u.players.player_b = game::id_player{static_cast<uint32_t>(reader->Read_Int16())};
                reader->Skip(version == 0 ? 4 : 5);
                break;
            case MSG_TYPE_FINANCIAL:
                message->u.financial.treasury_bc = reader->Read_Int16();
                message->u.financial.surplus_bc = reader->Read_Int16();
                reader->Skip(version == 0 ? 4 : 5);
                break;
            case MSG_TYPE_LOST_SHIP:
                message->u.lost_ship.destination = read_star();
                message->u.lost_ship.ship_idx = reader->Read_Int16();
                message->u.lost_ship.leader_idx = reader->Read_Int8();
                message->u.lost_ship.fate = reader->Read_Int8();
                reader->Skip(version == 0 ? 2 : 3 - star_payload);
                break;
            case MSG_TYPE_SCRAP_SHIP:
                message->u.scrap_ship.destination = read_star(false, false, false, true);
                message->u.scrap_ship.refund_bc = reader->Read_Int16();
                message->u.scrap_ship.ship_idx = reader->Read_Int16();
                reader->Skip(version == 0 ? 2 : 3 - star_payload);
                break;
            case MSG_TYPE_LOST_COLONY:
                message->u.lost_colony.planet_id = Read_Notice_Planet(reader, version, false);
                message->u.lost_colony.reason = reader->Read_Int16();
                message->u.lost_colony.leader_idx = reader->Read_Int16();
                message->u.lost_colony.colony_or_outpost = reader->Read_Int8();
                reader->Skip(version == 0 ? 1 : 2);
                break;
            case MSG_TYPE_HYPERSPACE_BEAST:
                message->u.hyperspace_beast.ship_idx = reader->Read_Int16();
                message->u.hyperspace_beast.destination = read_star(true, false, true);
                message->u.hyperspace_beast.officer_idx = reader->Read_Int8();
                message->u.hyperspace_beast.leader_status = reader->Read_Int8();
                message->u.hyperspace_beast.victim_is_recipient = reader->Read_Int8();
                reader->Skip(1);
                reader->Skip(1 - star_payload);
                break;
            case MSG_TYPE_LOST_ATTACKING_SPY:
                message->u.lost_attacking_spy.player = game::id_player{static_cast<uint32_t>(reader->Read_Int16())};
                reader->Skip(version == 0 ? 6 : 7);
                break;
            case MSG_TYPE_LOST_DEFENDING_SPY:
                message->u.lost_defending_spy.count = reader->Read_Int16();
                reader->Skip(version == 0 ? 6 : 7);
                break;
            case MSG_TYPE_ARTEMIS:
                message->u.artemis.destination = read_star();
                reader->Skip(version == 0 ? 6 : 7 - star_payload);
                break;
            case MSG_TYPE_ARTEMIS_LEADER:
                message->u.artemis_leader.destination = read_star(true);
                message->u.artemis_leader.leader_idx = reader->Read_Int8();
                message->u.artemis_leader.fate = reader->Read_Int8();
                reader->Skip(5 - star_payload);
                break;
            case MSG_TYPE_FAILED_RETREAT:
                message->u.retreat.destination = read_star(true, false, true);
                message->u.retreat.reason = reader->Read_Int8();
                message->u.retreat.ships_lost = reader->Read_Int16();
                message->u.retreat.leader_count = reader->Read_Int8();
                reader->Skip(3 - star_payload);
                break;
            case MSG_TYPE_SPY_ASSASSINATION:
                message->u.spy_assassination.attacker = game::id_player{static_cast<uint32_t>(reader->Read_Int8())};
                message->u.spy_assassination.defender = game::id_player{static_cast<uint32_t>(reader->Read_Int8())};
                message->u.spy_assassination.leader_slot = reader->Read_Int8();
                message->u.spy_assassination.leader_owner = game::id_player{static_cast<uint32_t>(reader->Read_Int8())};
                reader->Skip(version == 0 ? 4 : 5);
                break;
            case MSG_TYPE_ANOMALY:
                message->u.anomaly.destination = read_star(true, true);
                reader->Skip(7 - star_payload);
                break;
            case MSG_TYPE_DIPLOMACY:
                message->u.diplomacy.message_kind = reader->Read_Int8();
                message->u.diplomacy.first_player = game::id_player{static_cast<uint32_t>(reader->Read_Int8())};
                message->u.diplomacy.second_player = game::id_player{static_cast<uint32_t>(reader->Read_Int8())};
                reader->Skip(version == 0 ? 5 : 6);
                break;
            case MSG_TYPE_EEL_SPAWNED:
            case MSG_TYPE_EEL_VANISHED:
                message->u.eel.destination = read_star(true, true);
                reader->Skip(7 - star_payload);
                break;
            case MSG_TYPE_ARTIFACTS:
                message->u.artifacts.destination = read_star(true, true);
                for (auto& app : message->u.artifacts.discovered_tech_apps) app = reader->Read_Uint8();
                reader->Skip(5 - star_payload);
                break;
            case MSG_TYPE_SCRAP_LEADER:
                message->u.scrap_leader.leader_idx = reader->Read_Int8();
                reader->Skip(version == 0 ? 7 : 8);
                break;
            default:
                reader->Skip(version == 0 ? 8 : 9);
                break;
        }
        if (version >= KEYED_STATE_VERSION && !star_payload && !Message_Targets_Planet(message->msg_type)) reader->Skip(2);
        const auto first_ship_word = reader->Read_Uint32();
        const auto second_ship_word = reader->Read_Uint32();
        if (reader->Failed()) return;
        if (version < KEYED_STATE_VERSION) {
            if (roster) Import_Legacy_Notice_Ships(*roster, *message, first_ship_word, second_ship_word);
            return;
        }
        const auto read_ship_key = [&](auto& notice) {
            if (game::Is_Keyed_Ship_Notice(notice.ship_idx)) {
                notice.ship_id = game::id_ship{first_ship_word};
            }
        };
        switch (message->msg_type) {
            case MSG_TYPE_COLONY:
                if (message->u.colony.subtype == MSG_COLONY_SUBTYPE_PRODUCTION_COMPLETED) {
                    auto& build = message->u.colony.c.build;
                    if (game::Is_Keyed_Ship_Notice(build.completed_product)) build.built_ship = game::id_ship{first_ship_word};
                    if (game::Is_Keyed_Ship_Notice(build.next_product)) build.next_ship = game::id_ship{second_ship_word};
                }
                break;
            case MSG_TYPE_LOST_SHIP: read_ship_key(message->u.lost_ship); break;
            case MSG_TYPE_SCRAP_SHIP: read_ship_key(message->u.scrap_ship); break;
            case MSG_TYPE_HYPERSPACE_BEAST: read_ship_key(message->u.hyperspace_beast); break;
        }
    }

    inline void Write_Message(Writer_* writer, const s_message* message) {
        const auto draft = message->View();
        Write_Message(writer, &draft);
    }

    inline void Read_Message(Reader_* reader, s_message* message, uint16_t version = KEYED_STATE_VERSION,
        const game::s_game_state* roster = nullptr, int16_t legacy_star_count = -1) {
        s_MSG draft{};
        Read_Message(reader, &draft, version, roster, legacy_star_count);
        if (!reader->Failed()) *message = s_message(draft);
    }

} // namespace SERIAL
