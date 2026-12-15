#include "pch.h"

#include "doctest/doctest.h"
#include "game/colony_reservations.h"
#include "game/creation_serialization.h"
#include "game/combat_ship_sync.h"

namespace {
    std::unique_ptr<game::s_game_state> World_() {
        auto state = std::make_unique<game::s_game_state>();
        state->player_count = 2;
        return state;
    }

    game::id_ship Create_Ship_(game::s_game_state& state, int owner, int status = 0) {
        const game::owner_slot faction{owner};
        const auto row = ship_slots::First_Available_Reservation(state, faction);
        if (row < 0) return game::NO_SHIP;
        const auto key = ship_slots::Allocate_Key(state, {});
        if (key == game::NO_SHIP) return key;
        ship_slots::Grow(state, row + 1);
        s_ship_data ship{};
        ship.id = key;
        ship.owner = faction;
        ship.status = static_cast<int8_t>(status);
        ship_slots::Put(state, row, ship);
        return key;
    }
}

DOCTEST_TEST_CASE("peer colony allocation interleaves sparse IDs without sharing reservation queues") {
    auto first = World_();
    first->next_colony_id = 70000;
    first->creation_budget.enabled = true;
    first->creation_budget.peer = game::id_player{0};
    first->creation_budget.colonies[0] = first->creation_budget.colonies[1] = 2;
    auto second = std::make_unique<game::s_game_state>(*first);
    second->creation_budget.peer = game::id_player{1};
    for (uint32_t i = 0; i < 2; ++i) {
        DOCTEST_CHECK(game::Create_Colony(*first, {.owner = game::id_player{0}}) == game::id_colony{70000 + i * MAX_PLAYERS});
        DOCTEST_CHECK(game::Create_Colony(*second, {.owner = game::id_player{1}}) == game::id_colony{70001 + i * MAX_PLAYERS});
    }
    const auto next = first->next_colony_id;
    DOCTEST_CHECK_FALSE(game::Create_Colony(*first, {.owner = game::id_player{0}}));
    DOCTEST_CHECK(first->next_colony_id == next);
    DOCTEST_CHECK(first->colonies.size() == 2);
    for (const auto& queue : first->colony_reservations) DOCTEST_CHECK(queue.empty());
}

DOCTEST_TEST_CASE("colony identity exhaustion and invalid peers do not consume an allowance") {
    auto state = World_();
    state->creation_budget.enabled = true;
    state->creation_budget.peer = game::id_player{1};
    state->creation_budget.colonies[0] = 2;
    state->next_colony_id = game::NO_COLONY.id - 1;
    DOCTEST_CHECK_FALSE(game::Create_Colony(*state, {.owner = game::id_player{0}}));
    DOCTEST_CHECK(state->creation_budget.colonies[0] == 2);
    DOCTEST_CHECK(state->next_colony_id == game::NO_COLONY.id - 1);
    state->creation_budget.peer = game::NO_PLAYER;
    DOCTEST_CHECK_FALSE(game::Create_Colony(*state, {.owner = game::id_player{0}}));
    state->creation_budget.peer = game::id_player{(game::NO_COLONY.id - 1) % MAX_PLAYERS};
    state->player_count = MAX_PLAYERS;
    DOCTEST_REQUIRE(game::Create_Colony(*state, {.owner = game::id_player{0}}) == game::id_colony{game::NO_COLONY.id - 1});
    DOCTEST_CHECK_FALSE(game::Create_Colony(*state, {.owner = game::id_player{0}}));
    DOCTEST_CHECK(state->creation_budget.colonies[0] == 1);
}

DOCTEST_TEST_CASE("multiplayer ship allowances count queued hulls but not retired records") {
    auto state = World_();
    for (int status : {0, 4, 6, 5}) {
        const auto row = static_cast<int>(state->ship_slots.size());
        ship_slots::Grow(*state, row + 1);
        s_ship_data ship{};
        ship.id = game::id_ship{static_cast<uint32_t>(row)};
        ship.status = static_cast<int8_t>(status);
        ship_slots::Put(*state, row, ship);
    }
    state->next_ship_id = 1000;
    state->spare_ship_owners.fill(game::owner_slot{6});
    const auto owners = state->spare_ship_owners;
    const auto rows = state->ship_slots;
    state->antarans.offensive_ships[0] = 3;
    ship_slots::Allocate_Reservations(*state, game::id_player{1}, 3, 35000);
    DOCTEST_CHECK(state->ships.size() == 4);
    DOCTEST_CHECK(entity_allocation::Ship_Count(*state) == 3);
    DOCTEST_CHECK(state->ship_slots == rows);
    DOCTEST_CHECK(state->spare_ship_owners == owners);
    DOCTEST_CHECK(state->creation_budget.nonplayer_ships == 5);
    DOCTEST_CHECK(entity_allocation::Valid(*state, state->creation_budget));
    DOCTEST_CHECK(3 + state->creation_budget.nonplayer_ships + state->creation_budget.ships[0] + state->creation_budget.ships[1] == MAX_SHIPS);
    const auto key = Create_Ship_(*state, 1, 6);
    DOCTEST_REQUIRE(key != game::NO_SHIP);
    DOCTEST_CHECK(key.id % MAX_PLAYERS == 1);
    DOCTEST_CHECK(state->ship_slots[3] == key);
    DOCTEST_CHECK_FALSE(state->ships.contains(game::id_ship{3}));
    DOCTEST_CHECK(state->ships.size() == 4);
    DOCTEST_CHECK(entity_allocation::Valid(*state, state->creation_budget));
}

DOCTEST_TEST_CASE("independent peers cannot both consume the last ship capacity unit") {
    auto host = World_();
    for (uint32_t i = 0; i < MAX_SHIPS - 1; ++i) {
        ship_slots::Grow(*host, i + 1);
        s_ship_data ship{};
        ship.id = game::id_ship{i};
        ship_slots::Put(*host, i, ship);
    }
    host->next_ship_id = MAX_SHIPS;
    entity_allocation::Refresh_Ships(*host, game::id_player{0}, 0, 0);
    auto guest = std::make_unique<game::s_game_state>(*host);
    guest->creation_budget.peer = game::id_player{1};
    DOCTEST_CHECK(host->creation_budget.ships[0] == 1);
    DOCTEST_CHECK(guest->creation_budget.ships[1] == 0);
    DOCTEST_REQUIRE(Create_Ship_(*host, 0) != game::NO_SHIP);
    DOCTEST_CHECK(Create_Ship_(*guest, 1) == game::NO_SHIP);
    DOCTEST_CHECK(Create_Ship_(*host, 0) == game::NO_SHIP);
    auto& retired = host->ships.at(game::id_ship{0});
    entity_allocation::Retire_Ship(*host, retired);
    entity_allocation::Retire_Ship(*host, retired);
    DOCTEST_CHECK(host->creation_budget.ships[0] == 1);
    DOCTEST_REQUIRE(Create_Ship_(*host, 0) != game::NO_SHIP);
    DOCTEST_CHECK(host->ships.size() == MAX_SHIPS);
    DOCTEST_CHECK_FALSE(host->ships.contains(game::id_ship{0}));
    DOCTEST_CHECK(entity_allocation::Valid(*host, host->creation_budget));
}

DOCTEST_TEST_CASE("nonplayer headroom is separate from player grants and retirement refunds its own pool") {
    auto state = World_();
    entity_allocation::Refresh_Ships(*state, game::id_player{1}, 0, 2);
    const auto player_credit = state->creation_budget.ships[1];
    const auto antaran = Create_Ship_(*state, NONPLAYER_SHIP_TYPE_ANTARAN);
    const auto guardian = Create_Ship_(*state, NONPLAYER_SHIP_TYPE_GUARDIAN);
    DOCTEST_REQUIRE(antaran != game::NO_SHIP);
    DOCTEST_REQUIRE(guardian != game::NO_SHIP);
    DOCTEST_CHECK(antaran.id % MAX_PLAYERS == 1);
    DOCTEST_CHECK(Create_Ship_(*state, NONPLAYER_SHIP_TYPE_ANTARAN) == game::NO_SHIP);
    DOCTEST_CHECK(state->creation_budget.ships[1] == player_credit);
    entity_allocation::Retire_Ship(*state, state->ships.at(antaran));
    entity_allocation::Retire_Ship(*state, state->ships.at(antaran));
    DOCTEST_CHECK(state->creation_budget.nonplayer_ships == 1);
    DOCTEST_REQUIRE(Create_Ship_(*state, NONPLAYER_SHIP_TYPE_ANTARAN) != game::NO_SHIP);
    DOCTEST_CHECK(state->ships.size() == 2);
    DOCTEST_CHECK_FALSE(state->ships.contains(antaran));
    DOCTEST_CHECK(entity_allocation::Valid(*state, state->creation_budget));
}

DOCTEST_TEST_CASE("ship identity exhaustion leaves the capacity allowance and projection unchanged") {
    auto state = World_();
    state->creation_budget.enabled = true;
    state->creation_budget.peer = game::id_player{1};
    state->creation_budget.ships[1] = 1;
    state->next_ship_id = game::NO_SHIP.id - 1;
    DOCTEST_CHECK(Create_Ship_(*state, 1) == game::NO_SHIP);
    DOCTEST_CHECK(state->creation_budget.ships[1] == 1);
    DOCTEST_CHECK(state->ship_slots.empty());
    DOCTEST_CHECK(state->ships.empty());
}

DOCTEST_TEST_CASE("duplicate retired keys do not retire the old ship or refund capacity on failed insertion") {
    auto state = World_();
    ship_slots::Grow(*state, 2);
    s_ship_data live{};
    live.id = game::id_ship{0};
    ship_slots::Put(*state, 0, live);
    auto retired = live;
    retired.id = game::id_ship{1};
    retired.status = 5;
    ship_slots::Put(*state, 1, retired);
    state->next_ship_id = 2;
    state->creation_budget.enabled = true;
    state->creation_budget.peer = game::id_player{0};
    const auto before = std::make_unique<game::s_game_state>(*state);
    DOCTEST_CHECK_THROWS_AS(ship_slots::Put(*state, 0, retired), std::logic_error);
    DOCTEST_CHECK(*state == *before);
}

DOCTEST_TEST_CASE("ownership transfer is not a creation and releases capacity only when the ship retires") {
    auto state = World_();
    s_ship_data ship{};
    ship.id = game::id_ship{10};
    ship_slots::Grow(*state, 1);
    ship_slots::Put(*state, 0, ship);
    state->next_ship_id = 11;
    state->creation_budget.enabled = true;
    state->creation_budget.peer = game::id_player{1};
    const auto credits = state->creation_budget;
    ship.owner = game::owner_slot{1};
    ship_slots::Put(*state, 0, ship);
    DOCTEST_CHECK(state->creation_budget == credits);
    entity_allocation::Retire_Ship(*state, state->ships.at(ship.id));
    DOCTEST_CHECK(state->creation_budget.ships[1] == 1);
    DOCTEST_CHECK(state->creation_budget.ships[0] == 0);
}

DOCTEST_TEST_CASE("colony deletion refunds once and never reuses the old identity") {
    auto state = World_();
    std::array<size_t, MAX_PLAYERS> demand{};
    entity_allocation::Refresh_Colonies(*state, game::id_player{1}, 1, demand);
    const auto credit = state->creation_budget.colonies[1];
    const auto old = game::Create_Colony(*state, {.owner = game::id_player{1}});
    DOCTEST_REQUIRE(old.has_value());
    DOCTEST_CHECK(state->creation_budget.colonies[1] == credit - 1);
    DOCTEST_CHECK(entity_allocation::Erase_Colony(*state, *old));
    DOCTEST_CHECK_FALSE(entity_allocation::Erase_Colony(*state, *old));
    DOCTEST_CHECK(state->creation_budget.colonies[1] == credit);
    const auto next = game::Create_Colony(*state, {.owner = game::id_player{1}});
    DOCTEST_REQUIRE(next.has_value());
    DOCTEST_CHECK(next->id == old->id + MAX_PLAYERS);
    DOCTEST_CHECK(entity_allocation::Valid(*state, state->creation_budget));
}

DOCTEST_TEST_CASE("colony allowance refresh rotates scarce capacity and discards legacy ID reservations") {
    auto state = World_();
    for (uint32_t i = 0; i < MAX_COLONIES - 1; ++i) DOCTEST_REQUIRE(game::Create_Colony(*state, {}).has_value());
    state->colony_reservations[0] = {game::id_colony{90000}};
    std::array<size_t, MAX_PLAYERS> demand{1, 1};
    entity_allocation::Refresh_Colonies(*state, game::id_player{0}, 1, demand);
    DOCTEST_CHECK(state->creation_budget.colonies[0] == 0);
    DOCTEST_CHECK(state->creation_budget.colonies[1] == 1);
    DOCTEST_CHECK(state->colony_reservations[0].empty());
    entity_allocation::Refresh_Colonies(*state, game::id_player{0}, 0, demand);
    DOCTEST_CHECK(state->creation_budget.colonies[0] == 1);
    DOCTEST_CHECK(state->creation_budget.colonies[1] == 0);
    DOCTEST_REQUIRE(game::Create_Colony(*state, {.owner = game::id_player{0}}).has_value());
    entity_allocation::Refresh_Colonies(*state, game::id_player{0}, 1, demand);
    DOCTEST_CHECK(state->creation_budget.colonies[0] == 0);
    DOCTEST_CHECK(state->creation_budget.colonies[1] == 0);
    DOCTEST_CHECK_FALSE(game::Create_Colony(*state, {.owner = game::id_player{1}}));
}

DOCTEST_TEST_CASE("allowance codecs bind the receiving peer and reject malformed or overcommitted grants") {
    auto state = World_();
    entity_allocation::Refresh_Ships(*state, game::id_player{0}, 35000, 2);
    std::array<size_t, MAX_PLAYERS> demand{};
    entity_allocation::Refresh_Colonies(*state, game::id_player{0}, 35000, demand);
    std::array<uint8_t, SERIAL::CREATION_ALLOWANCES_BYTES> bytes{};
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "allowances overflow");
    SERIAL::Write_Creation_Allowances(writer, state->creation_budget);
    DOCTEST_CHECK(writer.Length() == bytes.size());
    SERIAL::Reader_ reader(bytes.data(), bytes.size(), "allowances underflow", true);
    game::s_multiplayer_creation_budget decoded;
    DOCTEST_REQUIRE(SERIAL::Read_Creation_Allowances(reader, game::id_player{1}, decoded));
    DOCTEST_CHECK(decoded.peer == game::id_player{1});
    DOCTEST_CHECK(decoded.ships == state->creation_budget.ships);
    DOCTEST_CHECK(decoded.colonies == state->creation_budget.colonies);
    DOCTEST_CHECK(entity_allocation::Valid(*state, decoded));
    ++decoded.nonplayer_ships;
    DOCTEST_CHECK_FALSE(entity_allocation::Valid(*state, decoded));
    const auto before = decoded;
    for (size_t size = 0; size < bytes.size(); ++size) {
        SERIAL::Reader_ truncated(bytes.data(), size, "allowances underflow", true);
        DOCTEST_CHECK_FALSE(SERIAL::Read_Creation_Allowances(truncated, game::id_player{1}, decoded));
        DOCTEST_CHECK(decoded == before);
    }
    bytes[0] = 2;
    SERIAL::Reader_ invalid(bytes.data(), bytes.size(), "allowances underflow", true);
    DOCTEST_CHECK_FALSE(SERIAL::Read_Creation_Allowances(invalid, game::id_player{1}, decoded));
}

DOCTEST_TEST_CASE("host-authoritative captured ships do not consume the guest's creation grant") {
    auto state = World_();
    state->creation_budget.enabled = true;
    state->creation_budget.peer = game::id_player{1};
    state->creation_budget.ships[1] = 2;
    state->creation_budget.nonplayer_ships = 1;
    combat_ship_sync::s_batch batch;
    batch.extent = 1;
    batch.next_key = 90001;
    batch.updated_rows.resize(MAX_SHIPS);
    batch.updated_rows[0] = true;
    s_ship_data captured{};
    captured.id = game::id_ship{90000};
    captured.owner = game::owner_slot{0};
    batch.updates.push_back({.sender_row = 0, .local_row = 0, .ship = captured});
    combat_ship_sync::s_host_allocation host;
    host.next_ship_id = batch.next_key;
    host.ships.insert(captured.id);
    host.creation_budget = state->creation_budget;
    host.creation_budget.nonplayer_ships = 0;
    DOCTEST_SUBCASE("valid host updates preserve the guest's grant") {}
    DOCTEST_SUBCASE("guest results cannot borrow a host-authoritative allowance") {
        const auto before = std::make_unique<game::s_game_state>(*state);
        DOCTEST_CHECK_THROWS(combat_ship_sync::Apply_Batch(*state, batch));
        DOCTEST_CHECK(*state == *before);
        return;
    }
    DOCTEST_SUBCASE("a later participant missing from host liveness does not partially apply a batch") {
        batch.extent = 2;
        batch.updated_rows[1] = true;
        auto other = captured;
        other.id = game::id_ship{90008};
        batch.updates.push_back({.sender_row = 1, .local_row = 1, .ship = other});
        const auto before = std::make_unique<game::s_game_state>(*state);
        DOCTEST_CHECK_THROWS(combat_ship_sync::Apply_Host_Batch(*state, batch, host));
        DOCTEST_CHECK(*state == *before);
        return;
    }
    combat_ship_sync::Apply_Host_Batch(*state, batch, host);
    DOCTEST_CHECK(state->creation_budget.ships[1] == 2);
    DOCTEST_CHECK(state->creation_budget.nonplayer_ships == 0);
    DOCTEST_CHECK(state->creation_budget.ships[0] == 0);
    DOCTEST_CHECK(state->ships.contains(captured.id));
    DOCTEST_CHECK(entity_allocation::Valid(*state, state->creation_budget));
    combat_ship_sync::Apply_Host_Batch(*state, batch, host);
    DOCTEST_CHECK(state->creation_budget.ships[1] == 2);
    DOCTEST_CHECK(state->ships.size() == 1);
}

DOCTEST_TEST_CASE("host liveness permits a near-capacity replacement without spending guest capacity") {
    auto guest = World_();
    guest->stars.emplace(game::id_star{0}, s_star_data{});
    for (uint32_t i = 0; i < MAX_SHIPS; ++i) {
        s_ship_data ship{};
        ship.id = game::id_ship{i};
        ship.owner = game::owner_slot{0};
        guest->ships.emplace(ship.id, ship);
        guest->ship_slots.push_back(ship.id);
    }
    guest->next_ship_id = MAX_SHIPS;
    guest->creation_budget.enabled = true;
    guest->creation_budget.peer = game::id_player{1};
    guest->creation_budget.ship_id_floor = MAX_SHIPS;
    const auto host = std::make_unique<game::s_game_state>(*guest);
    host->creation_budget.peer = game::id_player{0};
    host->next_ship_id = 90001;
    auto replacement = host->ships.at(game::id_ship{0});
    replacement.id = game::id_ship{90000};
    replacement.position.Set({game::e_ship_location::at_star, game::id_star{0}});
    ship_slots::Put(*host, 0, replacement);
    std::vector<uint8_t> bytes(combat_ship_sync::HOST_ALLOCATION_MAX_BYTES + SERIAL::SHIP_PACKET_BYTES + 8);
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "host sync overflow");
    combat_ship_sync::Write_Host_Allocation(writer, *host);
    writer.Write_Int16(MAX_SHIPS);
    writer.Write_Int16(0);
    SERIAL::Write_Ship_Packet(writer, replacement);
    writer.Write_Int16(-1);
    SERIAL::Reader_ reader(bytes.data(), writer.Length(), "host sync underflow", true);
    combat_ship_sync::s_host_allocation incoming;
    DOCTEST_REQUIRE(combat_ship_sync::Read_Host_Allocation(reader, game::id_player{1}, incoming));
    combat_ship_sync::s_batch batch;
    DOCTEST_REQUIRE(combat_ship_sync::Read_Batch(reader, *guest, batch, {}, &incoming.ships));
    combat_ship_sync::Apply_Host_Batch(*guest, batch, incoming);
    DOCTEST_CHECK(guest->ship_slots[0] == replacement.id);
    DOCTEST_CHECK_FALSE(guest->ships.contains(game::id_ship{0}));
    DOCTEST_CHECK(guest->ships.size() == MAX_SHIPS);
    DOCTEST_CHECK(entity_allocation::Ship_Count(*guest) == MAX_SHIPS);
    DOCTEST_CHECK(guest->creation_budget.peer == game::id_player{1});
    DOCTEST_CHECK(guest->creation_budget.ships[1] == 0);
    DOCTEST_CHECK(entity_allocation::Valid(*guest, guest->creation_budget));
}

DOCTEST_TEST_CASE("combat slot reuse retires the old identity and accounts for each owner's capacity") {
    auto state = World_();
    state->stars.emplace(game::id_star{0}, s_star_data{});
    state->star_order.push_back(game::id_star{0});
    s_ship_data old{};
    old.id = game::id_ship{100};
    old.owner = game::owner_slot{0};
    old.position.Set({game::e_ship_location::at_star, game::id_star{0}});
    ship_slots::Grow(*state, 1);
    ship_slots::Put(*state, 0, old);
    state->next_ship_id = 90000;
    state->creation_budget.enabled = true;
    state->creation_budget.peer = game::id_player{0};
    state->creation_budget.ship_id_floor = 90000;
    state->creation_budget.ships[1] = 1;
    auto replacement = old;
    replacement.id = game::id_ship{90001};
    replacement.owner = game::owner_slot{1};
    std::array<uint8_t, SERIAL::SHIP_PACKET_BYTES + 6> bytes{};
    SERIAL::Writer_ writer(bytes.data(), bytes.size(), "combat replacement overflow");
    writer.Write_Int16(1);
    writer.Write_Int16(0);
    SERIAL::Write_Ship_Packet(writer, replacement);
    writer.Write_Int16(-1);
    const std::set<game::id_ship> replaceable{old.id};
    SERIAL::Reader_ reader(bytes.data(), writer.Length(), "combat replacement underflow", true);
    combat_ship_sync::s_batch batch;
    DOCTEST_REQUIRE(combat_ship_sync::Read_Batch(reader, *state, batch, game::id_player{1}, nullptr, &replaceable));
    const auto casualties = combat_ship_sync::Casualty_Keys(*state, batch, 0, game::owner_slot{0}, game::owner_slot{1});
    DOCTEST_REQUIRE(casualties == std::vector{old.id});
    entity_allocation::Retire_Ship(*state, state->ships.at(old.id));
    combat_ship_sync::Apply_Batch(*state, batch);
    DOCTEST_CHECK_FALSE(state->ships.contains(old.id));
    DOCTEST_CHECK(state->ship_slots[0] == replacement.id);
    DOCTEST_CHECK(state->creation_budget.ships[0] == 1);
    DOCTEST_CHECK(state->creation_budget.ships[1] == 0);
}
