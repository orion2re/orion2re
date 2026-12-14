#pragma once

#include <cstdint>
#include <variant>

#include "orion2_consts.h"
#include "star_destination.h"
#include "unaligned.h"

struct s_MSG_colony {
    unaligned::field<game::id_planet> planet_id;
    MSG_COLONY_SUBTYPE subtype;
    struct s_payloads {
        struct s_scrap { int16_t building_id; int16_t refund_bc; bool operator==(const s_scrap&) const = default; } scrap;
        struct s_build {
            int16_t completed_product;
            int16_t next_product;
            bool is_refit;
            int8_t auto_build_wording;
            unaligned::field<game::id_ship> built_ship;
            unaligned::field<game::id_ship> next_ship;
            bool operator==(const s_build&) const = default;
        } build;
        struct s_assimilation { uint8_t population_group; bool operator==(const s_assimilation&) const = default; } assimilation;
        struct s_starvation { int8_t food_shortfall; int8_t industry_shortfall; bool operator==(const s_starvation&) const = default; } starvation;
        struct s_settlers { int8_t settlers; int8_t over_limit; bool blockaded; bool operator==(const s_settlers&) const = default; } settlers;
        struct s_settlers_enroute { uint16_t count; uint8_t eta; bool operator==(const s_settlers_enroute&) const = default; } settlers_enroute;
        struct s_rebels { unaligned::field<game::id_player> owner_player; int8_t rebels; int8_t lost; bool operator==(const s_rebels&) const = default; } rebels;
        struct s_android_killed { int8_t race_idx; bool operator==(const s_android_killed&) const = default; } android_killed;
        bool operator==(const s_payloads&) const = default;
    } c;
    bool operator==(const s_MSG_colony&) const = default;
};

struct s_MSG {
    int8_t msg_type = 0;
    uint8_t priority = 0;
    struct s_payloads {
        s_MSG_colony colony;
        struct s_players { unaligned::field<game::id_player> player_a, player_b; bool operator==(const s_players&) const = default; } players;
        struct s_financial { int16_t treasury_bc; int16_t surplus_bc; bool operator==(const s_financial&) const = default; } financial;
        struct s_lost_ship {
            game::s_star_destination destination;
            int16_t ship_idx;
            int8_t leader_idx, fate;
            unaligned::field<game::id_ship> ship_id;
            bool operator==(const s_lost_ship&) const = default;
        } lost_ship;
        struct s_scrap_ship {
            game::s_star_destination destination;
            int16_t refund_bc, ship_idx;
            unaligned::field<game::id_ship> ship_id;
            bool operator==(const s_scrap_ship&) const = default;
        } scrap_ship;
        struct s_lost_colony {
            unaligned::field<game::id_planet> planet_id;
            int16_t reason, leader_idx;
            int8_t colony_or_outpost;
            bool operator==(const s_lost_colony&) const = default;
        } lost_colony;
        struct s_hyperspace_beast {
            int16_t ship_idx;
            game::s_star_destination destination;
            int8_t officer_idx, leader_status, victim_is_recipient;
            unaligned::field<game::id_ship> ship_id;
            bool operator==(const s_hyperspace_beast&) const = default;
        } hyperspace_beast;
        struct s_lost_attacking_spy { unaligned::field<game::id_player> player; bool operator==(const s_lost_attacking_spy&) const = default; } lost_attacking_spy;
        struct s_lost_defending_spy { int16_t count; bool operator==(const s_lost_defending_spy&) const = default; } lost_defending_spy;
        struct s_artemis { game::s_star_destination destination; bool operator==(const s_artemis&) const = default; } artemis;
        struct s_artemis_leader { game::s_star_destination destination; int8_t leader_idx, fate; bool operator==(const s_artemis_leader&) const = default; } artemis_leader;
        struct s_retreat { game::s_star_destination destination; int8_t reason; int16_t ships_lost; int8_t leader_count; bool operator==(const s_retreat&) const = default; } retreat;
        struct s_spy_assassination {
            unaligned::field<game::id_player> attacker, defender;
            int8_t leader_slot;
            unaligned::field<game::id_player> leader_owner;
            bool operator==(const s_spy_assassination&) const = default;
        } spy_assassination;
        struct s_anomaly { game::s_star_destination destination; bool operator==(const s_anomaly&) const = default; } anomaly;
        struct s_diplomacy { int8_t message_kind; unaligned::field<game::id_player> first_player, second_player; bool operator==(const s_diplomacy&) const = default; } diplomacy;
        struct s_eel { game::s_star_destination destination; bool operator==(const s_eel&) const = default; } eel;
        struct s_artifacts { game::s_star_destination destination; uint8_t discovered_tech_apps[2]; bool operator==(const s_artifacts&) const = default; } artifacts;
        struct s_scrap_leader { int8_t leader_idx; bool operator==(const s_scrap_leader&) const = default; } scrap_leader;
        bool operator==(const s_payloads&) const = default;
    } u{};
    bool operator==(const s_MSG&) const = default;
};

template<class Detail>
struct s_colony_notice {
    game::id_planet planet_id;
    MSG_COLONY_SUBTYPE subtype;
    Detail detail;

    bool operator==(const s_colony_notice&) const = default;
};

// The draft above is used by legacy producers, formatters, and the wire codec.
// The world stores only the active payload, never the full draft.
struct s_message {
    using M = s_MSG::s_payloads;
    using C = s_MSG_colony::s_payloads;
    using t_payload = std::variant<
        std::monostate, s_colony_notice<std::monostate>, s_colony_notice<C::s_scrap>,
        s_colony_notice<C::s_build>, s_colony_notice<C::s_assimilation>,
        s_colony_notice<C::s_starvation>, s_colony_notice<C::s_settlers>,
        s_colony_notice<C::s_rebels>, s_colony_notice<C::s_android_killed>, s_colony_notice<C::s_settlers_enroute>,
        M::s_players, M::s_financial, M::s_lost_ship, M::s_scrap_ship, M::s_lost_colony,
        M::s_hyperspace_beast, M::s_lost_attacking_spy, M::s_lost_defending_spy,
        M::s_artemis, M::s_artemis_leader, M::s_retreat, M::s_spy_assassination,
        M::s_anomaly, M::s_diplomacy, M::s_eel, M::s_artifacts, M::s_scrap_leader>;

    uint8_t priority = 0;
    s_message() = default;
    explicit s_message(const s_MSG& draft)
        : priority(draft.priority), wire_type(draft.msg_type), payload(Capture(draft)) {}

    s_MSG View() const;
    bool operator==(const s_message&) const = default;

private:
    int8_t wire_type = MSG_TYPE_COLONY;
    t_payload payload = s_colony_notice<C::s_scrap>{game::id_planet{0}, MSG_COLONY_SUBTYPE_BUILDING_SCRAPPED, {}};

    static t_payload Capture(const s_MSG& draft);
};

#define MESSAGE_PAYLOAD_FIELDS(X) \
    X(MSG_TYPE_DECLARE_ALLIANCE, players) \
    X(MSG_TYPE_DECLARE_WAR, players) \
    X(MSG_TYPE_FINANCIAL, financial) \
    X(MSG_TYPE_LOST_SHIP, lost_ship) \
    X(MSG_TYPE_SCRAP_SHIP, scrap_ship) \
    X(MSG_TYPE_LOST_COLONY, lost_colony) \
    X(MSG_TYPE_HYPERSPACE_BEAST, hyperspace_beast) \
    X(MSG_TYPE_LOST_ATTACKING_SPY, lost_attacking_spy) \
    X(MSG_TYPE_LOST_DEFENDING_SPY, lost_defending_spy) \
    X(MSG_TYPE_ARTEMIS, artemis) \
    X(MSG_TYPE_ARTEMIS_LEADER, artemis_leader) \
    X(MSG_TYPE_FAILED_RETREAT, retreat) \
    X(MSG_TYPE_SPY_ASSASSINATION, spy_assassination) \
    X(MSG_TYPE_ANOMALY, anomaly) \
    X(MSG_TYPE_DIPLOMACY, diplomacy) \
    X(MSG_TYPE_EEL_SPAWNED, eel) \
    X(MSG_TYPE_EEL_VANISHED, eel) \
    X(MSG_TYPE_ARTIFACTS, artifacts) \
    X(MSG_TYPE_SCRAP_LEADER, scrap_leader)

#define COLONY_NOTICE_FIELDS(X) \
    X(MSG_COLONY_SUBTYPE_BUILDING_SCRAPPED, scrap) \
    X(MSG_COLONY_SUBTYPE_PRODUCTION_COMPLETED, build) \
    X(MSG_COLONY_SUBTYPE_GENOCIDE, assimilation) \
    X(MSG_COLONY_SUBTYPE_ASSIMILATION, assimilation) \
    X(MSG_COLONY_SUBTYPE_STARVATION, starvation) \
    X(MSG_COLONY_SUBTYPE_SETTLERS_ARRIVED, settlers) \
    X(MSG_COLONY_SUBTYPE_SETTLERS_ENROUTE, settlers_enroute) \
    X(MSG_COLONY_SUBTYPE_REBELLION, rebels) \
    X(MSG_COLONY_SUBTYPE_ANDROID_KILLED_ORGANIC, android_killed)

inline s_message::t_payload s_message::Capture(const s_MSG& draft) {
    switch (draft.msg_type) {
#define CAPTURE_MESSAGE(kind, field) case kind: return draft.u.field;
        MESSAGE_PAYLOAD_FIELDS(CAPTURE_MESSAGE)
#undef CAPTURE_MESSAGE
        case MSG_TYPE_COLONY: {
            const auto& colony = draft.u.colony;
            switch (colony.subtype) {
#define CAPTURE_COLONY(kind, field) \
    case kind: return s_colony_notice<decltype(colony.c.field)>{colony.planet_id.get(), colony.subtype, colony.c.field};
                COLONY_NOTICE_FIELDS(CAPTURE_COLONY)
#undef CAPTURE_COLONY
                default: return s_colony_notice<std::monostate>{colony.planet_id.get(), colony.subtype, {}};
            }
        }
        default: return std::monostate{};
    }
}

inline s_MSG s_message::View() const {
    s_MSG draft{.msg_type = wire_type, .priority = priority};
    switch (wire_type) {
#define RESTORE_MESSAGE(kind, field) case kind: draft.u.field = std::get<decltype(draft.u.field)>(payload); break;
        MESSAGE_PAYLOAD_FIELDS(RESTORE_MESSAGE)
#undef RESTORE_MESSAGE
        case MSG_TYPE_COLONY:
            std::visit([&](const auto& data) {
                if constexpr (requires { data.subtype; }) {
                    auto& colony = draft.u.colony;
                    colony.planet_id = data.planet_id;
                    colony.subtype = data.subtype;
                    switch (data.subtype) {
#define RESTORE_COLONY(kind, field) \
                        case kind: \
                            if constexpr (requires { colony.c.field = data.detail; }) colony.c.field = data.detail; \
                            break;
                        COLONY_NOTICE_FIELDS(RESTORE_COLONY)
#undef RESTORE_COLONY
                        default: break;
                    }
                }
            }, payload);
            break;
        default: break;
    }
    return draft;
}

#undef MESSAGE_PAYLOAD_FIELDS
#undef COLONY_NOTICE_FIELDS
