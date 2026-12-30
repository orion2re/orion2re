#include "pch.h"

#include <doctest/doctest.h>

#include "game/netstart.h"

namespace TEST_NETSTART {
    void Reset_(game::s_game_state& world);
    int32_t Selected_Position_();
    int32_t State_When_Position_Sent_();
    int32_t State_When_Game_Data_Decoded_();
    void Cancel_Selection_();
    int32_t Messages_Sent_();
} // namespace TEST_NETSTART

TEST_CASE("loaded game client keeps its setup phase until game data arrives") {
    game::s_game owner;
    TEST_NETSTART::Reset_(owner.world);

    REQUIRE(NETSTART::Net_Pick_Position(owner) == 1);
    CHECK(TEST_NETSTART::Selected_Position_() == 0);
    CHECK(TEST_NETSTART::State_When_Position_Sent_() ==
        NET_SYNC_STATE_CLIENT_PICK_POSITION);
    CHECK(TEST_NETSTART::State_When_Game_Data_Decoded_() ==
        NET_SYNC_STATE_WAITING_FOR_GAME_DATA);
    CHECK(NETMOX::net.sync_state == NET_SYNC_STATE_READY);
    CHECK(TEST_NETSTART::Messages_Sent_() == 1);
}

TEST_CASE("cancelling loaded game position selection does not enter game data setup") {
    game::s_game owner;
    TEST_NETSTART::Reset_(owner.world);
    TEST_NETSTART::Cancel_Selection_();

    REQUIRE(NETSTART::Net_Pick_Position(owner) == 0);
    CHECK(TEST_NETSTART::Messages_Sent_() == 1);
    CHECK(TEST_NETSTART::Selected_Position_() == -1);
    CHECK(TEST_NETSTART::State_When_Position_Sent_() ==
        NET_SYNC_STATE_CLIENT_PICK_POSITION);
    CHECK(TEST_NETSTART::State_When_Game_Data_Decoded_() == -1);
    CHECK(NETMOX::net.sync_state == NET_SYNC_STATE_CLIENT_PICK_POSITION);
}

TEST_CASE("loaded game position selection rebinds the local creation lane") {
    game::s_game owner;
    auto& state = owner.world;
    TEST_NETSTART::Reset_(state);
    state.creation_budget.enabled = true;
    state.creation_budget.peer = game::NO_PLAYER;
    state.creation_budget.ships[0] = 1;
    REQUIRE(NETSTART::Net_Pick_Position(owner) == 1);
    CHECK(state.creation_budget.peer == MOX::local_player);
    CHECK(state.creation_budget.peer == game::id_player{0});
    CHECK(state.creation_budget.ships[0] == 1);
}