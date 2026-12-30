#include "pch.h"

#include <ostream>
#include <stdexcept>

#include "doctest/doctest.h"
#include "game/battle_results_serialization.h"

#include "../fixtures/game_state.h"

namespace {
    struct s_popup_capture {
        int count = 0;
        std::string_view message;
        uint16_t duration = 0;
    };

    s_popup_capture popup;
}

namespace COMBFIND {
    char* colony_seized_by_mind_control_msg;
    char* outpost_destroyed_msg;
    uint8_t messed_up_fleet_palette;
}

namespace TEXTBOX {
    void Timed_Text_Box(game::s_game&, const char*, const char* message, uint16_t duration) {
        ++popup.count;
        popup.message = message != nullptr ? message : "";
        popup.duration = duration;
    }
}

namespace ERIC {
    void Play_Amoeba_Flic(game::s_game&) { DOCTEST_FAIL_CHECK("unexpected amoeba cinematic"); }
    void Play_Planetary_Destruction_Flic(game::s_game&) { DOCTEST_FAIL_CHECK("unexpected planetary destruction"); }
}

namespace COLBOMB {
    void Colony_Bombing_Screen(game::s_game&, s_combat_bomb_result*) { DOCTEST_FAIL_CHECK("unexpected bombardment"); }
}

namespace COLGCBT {
    void Colony_Combat_Screen(game::s_game&, s_invasion_side_info*, s_invasion_side_info*, uint32_t, game::id_colony) {
        DOCTEST_FAIL_CHECK("unexpected ground combat");
    }
}

DOCTEST_TEST_CASE("multiplayer battle results preserve retreat and mind-control notifications") {
    auto owner = std::make_unique<game::s_game>();
    constexpr game::id_player attacker{1};
    constexpr game::owner_slot defender{0};
    constexpr int16_t attacker_net_id = 101;
    constexpr int8_t unexpected_flag = 0x5A;
    constexpr uint16_t vdc_gm3_timeout = 75;

    test::s_saved_value network(NETMOX::net);
    test::s_saved_value message(COMBFIND::colony_seized_by_mind_control_msg);
    test::s_saved_value timeout(COMBFIND::confirm_battle_message_timeout);
    char message_text[] = "Colony seized by mind control!";
    COMBFIND::colony_seized_by_mind_control_msg = message_text;
    COMBFIND::confirm_battle_message_timeout = vdc_gm3_timeout;
    popup = {};

    s_battle_results outgoing{};
    outgoing.player_info.combat_attacker_id = factions::From_Player(attacker);
    outgoing.player_info.combat_defender_id = defender;
    outgoing.player_info.combat_target_player_id = defender;
    outgoing.player_info.combat_destination = {game::e_star_destination::star, game::id_star{32}};
    outgoing.player_info.combat_planet_id = game::id_planet{98};
    outgoing.player_info.combat_result = -1; // The attacking scout retreated.
    outgoing.planet_id = outgoing.player_info.combat_planet_id;

    // Seed the defender's buffer with stale data, not an undefined read.
    s_battle_results received{};
    received.info.is_mind_controlled = unexpected_flag;
    NETMOX::net.combat_results_data = &received;
    NETMOX::net.sync_state = NET_SYNC_STATE_COMBAT_READY;

    auto receive_and_show = [&] {
        std::array<uint8_t, SERIAL::BATTLE_RESULTS_BYTES> bytes{};
        SERIAL::Writer_ writer(bytes.data(), bytes.size(), "test battle results overflow");
        SERIAL::Write_Battle_Results(writer, outgoing);
        DOCTEST_REQUIRE(writer.Length() == bytes.size());
        MAINSCR::Main_Receive_Message(*owner,
            attacker, attacker_net_id, NET_PACKET_STRATEGIC_RESULTS_READY, writer.Length(), bytes.data());
        DOCTEST_REQUIRE(NETMOX::net.sync_state == NET_SYNC_STATE_STRATEGIC_RESULTS_RECEIVED);
        DOCTEST_CHECK(received.player_info.combat_result == outgoing.player_info.combat_result);
        COMBFIND::Bomb_Results_Popups(*owner, &received);
    };

    DOCTEST_SUBCASE("clean result overwrites a stale byte and shows nothing") {
        receive_and_show();
        DOCTEST_CHECK(received.info.is_mind_controlled == 0);
        DOCTEST_CHECK(popup.count == 0);
    }

    DOCTEST_SUBCASE("a mind-control capture still shows the notification") {
        outgoing.player_info.combat_result = 1;
        outgoing.info.is_mind_controlled = 1;
        receive_and_show();
        DOCTEST_CHECK(received.info.is_mind_controlled == 1);
        DOCTEST_CHECK(popup.count == 1);
        DOCTEST_CHECK(popup.message == "Colony seized by mind control!");
        DOCTEST_CHECK(popup.duration == vdc_gm3_timeout);
    }
    popup = {};
}

DOCTEST_TEST_CASE("multiplayer battle results reject invalid sizes before publishing the result") {
    auto owner = std::make_unique<game::s_game>();
    test::s_saved_value network(NETMOX::net);
    s_battle_results received{};
    received.info.is_mind_controlled = 1;
    const s_battle_results before = received;
    NETMOX::net.combat_results_data = &received;
    NETMOX::net.sync_state = NET_SYNC_STATE_COMBAT_READY;

    constexpr uint32_t packet_size = SERIAL::BATTLE_RESULTS_BYTES;
    std::array<uint8_t, packet_size + 1> bytes{};
    SERIAL::Writer_ writer(bytes.data(), packet_size, "test battle results overflow");
    SERIAL::Write_Battle_Results(writer, s_battle_results{});
    DOCTEST_REQUIRE(writer.Length() == packet_size);
    for (uint16_t packet_type : {NET_PACKET_STRATEGIC_RESULTS_READY, NET_PACKET_STRATEGIC_BATTLE_RESULTS}) {
        DOCTEST_CAPTURE(packet_type);
        // Reject short and long payloads as well as both old native layouts.
        for (uint32_t length : {packet_size - 1, packet_size + 1, 1750u, 1758u}) {
            DOCTEST_CAPTURE(length);
            DOCTEST_CHECK_THROWS_WITH_AS(
                MAINSCR::Main_Receive_Message(*owner, game::id_player{1}, 101, packet_type, length, bytes.data()),
                "Invalid network battle results packet size", std::runtime_error);
            DOCTEST_CHECK(NETMOX::net.sync_state == NET_SYNC_STATE_COMBAT_READY);
            DOCTEST_CHECK(memcmp(&received, &before, sizeof(received)) == 0);
        }
        DOCTEST_CHECK_THROWS_WITH_AS(
            MAINSCR::Main_Receive_Message(*owner, game::id_player{1}, 101, packet_type, packet_size, nullptr),
            "Invalid network battle results packet size", std::runtime_error);
        DOCTEST_CHECK(NETMOX::net.sync_state == NET_SYNC_STATE_COMBAT_READY);
        DOCTEST_CHECK(memcmp(&received, &before, sizeof(received)) == 0);

        NETMOX::net.combat_results_data = nullptr;
        DOCTEST_CHECK_THROWS_WITH_AS(
            MAINSCR::Main_Receive_Message(*owner, game::id_player{1}, 101, packet_type, packet_size, bytes.data()),
            "Unexpected network battle results outside combat", std::runtime_error);
        DOCTEST_CHECK(NETMOX::net.sync_state == NET_SYNC_STATE_COMBAT_READY);

        NETMOX::net.combat_results_data = &received;
        MAINSCR::Main_Receive_Message(*owner, game::id_player{1}, 101, packet_type, packet_size, bytes.data());
        DOCTEST_CHECK(NETMOX::net.sync_state == (packet_type == NET_PACKET_STRATEGIC_RESULTS_READY
                ? NET_SYNC_STATE_STRATEGIC_RESULTS_RECEIVED
                : NET_SYNC_STATE_COMBAT_RESULTS_DISPLAY));
        DOCTEST_CHECK(received.info.is_mind_controlled == 0);
        received = before;
        NETMOX::net.sync_state = NET_SYNC_STATE_COMBAT_READY;
    }
}

DOCTEST_TEST_CASE("lobby sync status accepts only a four-byte availability flag") {
    auto owner = std::make_unique<game::s_game>();
    test::s_saved_value network(NETMOX::net);
    NETMOX::net.network_sync_complete_flag = 1;

    alignas(uint32_t) uint8_t bytes[9]{};
    uint8_t* payload = bytes + 1; // Packet storage need not be aligned to uint32_t.
    auto receive = [&](uint32_t length, void* data) {
        MAINSCR::Main_Receive_Message(*owner, game::id_player{1}, 101, NET_PACKET_NETWORK_SYNC_STATUS, length, data);
    };
    for (uint32_t length : {3u, 8u}) {
        DOCTEST_CAPTURE(length);
        DOCTEST_CHECK_THROWS_WITH_AS(receive(length, payload),
            "Invalid network sync status packet size", std::runtime_error);
        DOCTEST_CHECK(NETMOX::net.network_sync_complete_flag == 1);
    }
    DOCTEST_CHECK_THROWS_WITH_AS(receive(4, nullptr),
        "Invalid network sync status packet size", std::runtime_error);
    payload[0] = 2;
    DOCTEST_CHECK_THROWS_WITH_AS(receive(4, payload),
        "Invalid network sync status value", std::runtime_error);
    DOCTEST_CHECK(NETMOX::net.network_sync_complete_flag == 1);

    payload[0] = 1;
    receive(4, payload);
    DOCTEST_CHECK(NETMOX::net.network_sync_complete_flag == 1);
    payload[0] = 0;
    receive(4, payload);
    DOCTEST_CHECK(NETMOX::net.network_sync_complete_flag == 0);
    payload[0] = 1;
    receive(4, payload);
    DOCTEST_CHECK(NETMOX::net.network_sync_complete_flag == 0);
}
