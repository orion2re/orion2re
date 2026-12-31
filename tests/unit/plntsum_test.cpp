#include "pch.h"
#include "../fixtures/ship_rows.h"
#include "game/legacy_ship_location_codec.h"
#include "../fixtures/star_roster.h"
#include "../fixtures/colony_roster.h"
#include "../fixtures/planet_roster.h"

#include <algorithm>
#include <vector>

#include "doctest/doctest.h"
#include "../fakes/fake_plntsum_runtime.h"

struct s_planet_summary_fixture {
    game::s_game owner;
    game::s_game_state& world = owner.world;

    void Reset() { TEST_PLNTSUM::Reset_(world); }

    void Add_System(int16_t star_idx, int16_t first_planet, int rotation = 0) {
        test_stars::Resize(std::max<int16_t>(std::ssize(world.stars), star_idx + 1), world);
        auto& star = test_stars::Record(star_idx, world);
        star.visited = game::player_bitmap::Only(MOX::local_player);
        std::ranges::fill(star.officer_id, game::NO_LEADER);
        for (int orbit = 0; orbit < 5; ++orbit) {
            int16_t planet_idx = first_planet + orbit;
            auto& planet = test_planets::Record(planet_idx, world);
            planet.colony_id = game::NO_COLONY;
            planet.star_id = game::id_star{static_cast<uint32_t>(star_idx)};
            planet.orbit = static_cast<int8_t>(orbit);
            planet.planet_type = PLANET_TYPE_PLANET;
            planet.mineral_class = (orbit + rotation) % 5;
            planet.gravity_class = PLANET_GRAVITY_NORMAL_G;
            planet.food_per_farmer = 2;
            star.orbit_planet_ids[orbit] = game::id_planet{static_cast<uint32_t>(planet_idx)};
        }
        test_planets::Resize_Dense(first_planet + 5, world);
    }

    void Set_Filters(int mask) {
        PLNTSUM::filter_out_enemy_controlled_planets = (mask & 1) != 0;
        PLNTSUM::filter_out_planets_out_of_range = (mask & 2) != 0;
        PLNTSUM::filter_out_mineral_scarcity_planets = (mask & 4) != 0;
    }

    void Check_List(std::vector<int16_t> expected) {
        PLNTSUM::Filter_Explored_Planets(owner, &MOX::scroll_bar->total_rows);
        std::vector<int16_t> actual;
        for (int i = 0; i < MOX::scroll_bar->total_rows; ++i) {
            actual.push_back(PLNTSUM::planet_summary[i].planet_id.get().id);
        }
        std::sort(actual.begin(), actual.end());
        std::sort(expected.begin(), expected.end());
        DOCTEST_CHECK(actual == expected);
    }

    void Add_Ship(int16_t side, int16_t location) {
        ship_slots::Resize(world, std::max<int16_t>(1, static_cast<int16_t>(world.ship_slots.size())));
        test_ships::Rows(world).Set_Key_At_Row(0, game::id_ship{90000});
        world.next_ship_id = 90001;
        auto& ship = test_ships::Rows(world)[0];
        ship.owner = game::owner_slot{static_cast<int>(side)};
        ship.position = legacy_world::Decode_Stored_Ship_Location(location, std::ssize(world.stars));
        ship.status = 0;
        MOX::ship_stack_count = 1;
        MOX::ship_stack_start[0] = 0;
        MOX::ship_node[0].ship_idx = 0;
        MOX::ship_node[0].next_node = -1;
    }

    int16_t Add_Orderable_Ship(int16_t type, int16_t planet_idx = -1, bool moving = false) {
        test_stars::Record(0, world);
        const auto ship_idx = static_cast<int16_t>(world.ship_slots.size());
        ship_slots::Resize(world, ship_idx + 1);
        world.next_ship_id = 90001u + static_cast<uint32_t>(ship_idx);
        test_ships::Rows(world).Set_Key_At_Row(ship_idx, game::id_ship{world.next_ship_id - 1});
        s_ship_data* ship = &test_ships::Rows(world)[ship_idx];
        ship->owner = game::owner_slot{legacy_world::Encode_Player_Slot(MOX::local_player)};
        ship->d.ship_type = type;
        ship->position = {moving ? game::e_ship_location::in_flight : game::e_ship_location::at_star, game::id_star{0}};
        ship->x = moving ? 42 : 0;
        ship->y = moving ? 24 : 0;
        ship->colonization_target = SERIAL::Decode_Legacy_Planet_Reference(planet_idx);
        MOX::ship_stack_start[MOX::ship_stack_count++] = ship_idx;
        MOX::ship_node[ship_idx].ship_idx = ship_idx;
        MOX::ship_node[ship_idx].next_node = -1;
        return ship_idx;
    }

    void Build_Planet_List() {
        PLNTSUM::Set_Planet_Explored_Flags(world);
        PLNTSUM::Filter_Explored_Planets(owner, &MOX::scroll_bar->total_rows);
    }

    void Check_Field(int16_t field_id, int16_t x, int16_t y, int16_t x_end, int16_t y_end, char hotkey = '\0') {
        DOCTEST_REQUIRE(field_id >= 0);
        DOCTEST_REQUIRE(field_id < TEST_PLNTSUM::field_count);
        const auto* field = &TEST_PLNTSUM::fields[field_id];
        DOCTEST_CHECK(field->x == x);
        DOCTEST_CHECK(field->y == y);
        DOCTEST_CHECK(field->x_end == x_end);
        DOCTEST_CHECK(field->y_end == y_end);
        DOCTEST_CHECK(field->hotkey == hotkey);
    }
};

DOCTEST_TEST_SUITE_BEGIN("planet summary filters");

DOCTEST_TEST_CASE_FIXTURE(s_planet_summary_fixture, "mixed minerals remain planet-local across filter permutations") {
    // Exercise each toggle order in both directions without resetting the displayed list.
    const int orders[][3] = {{1, 2, 4}, {1, 4, 2}, {2, 1, 4}, {2, 4, 1}, {4, 1, 2}, {4, 2, 1}};
    for (int rotation = 0; rotation < 5; ++rotation) {
        for (int sort = 0; sort < 3; ++sort) {
            for (int knowledge = 0; knowledge < 4; ++knowledge) {
                for (bool reachable : {false, true}) {
                    for (int presence = 0; presence < 7; ++presence) {
                        Reset();
                        Add_System(0, 0, rotation);
                        PLNTSUM::sort_choice = sort;
                        TEST_PLNTSUM::in_range[0] = reachable;
                        // Visited, racial omniscience, Galactic Lore only, or unknown.
                        test_stars::Record(0, world).visited.set(game::id_player{0}, knowledge == 0);
                        world.players[0].traits[TRAIT_OMNISCIENCE] = knowledge == 1;
                        world.players[0].has_galactic_lore = knowledge == 2;
                        // Empty, enemy colony, own colony, enemy outpost, own ship,
                        // enemy ship in orbit, or enemy ship en route.
                        if (presence >= 1 && presence <= 3) {
                            test_planets::Record(0, world).colony_id = game::id_colony{0};
                            test_colonies::Record(0, world).planet_id = game::id_planet{0};
                            test_colonies::Record(0, world).owner = legacy_world::Decode_Player_Slot(presence == 2 ? 0 : 1);
                            test_colonies::Record(0, world).outpost_flag = presence == 3;
                        } else if (presence >= 4) {
                            Add_Ship(presence == 4 ? 0 : 1,
                                presence == 6 ? SHIP_LOCATION_MOVING_OFFSET : 0);
                        }
                        PLNTSUM::Set_Planet_Explored_Flags(world);
                        for (const auto& order : orders) {
                            int mask = 0;
                            for (int step = 0; step < 7; ++step) {
                                if (step > 0) mask ^= order[(step - 1) % 3];
                                DOCTEST_CAPTURE(rotation);
                                DOCTEST_CAPTURE(sort);
                                DOCTEST_CAPTURE(knowledge);
                                DOCTEST_CAPTURE(reachable);
                                DOCTEST_CAPTURE(presence);
                                DOCTEST_CAPTURE(mask);
                                Set_Filters(mask);
                                std::vector<int16_t> expected;
                                bool enemy = presence == 1 || presence == 3 || presence == 5;
                                bool system_visible = knowledge != 3 &&
                                    (!(mask & 1) || (knowledge != 2 && !enemy)) &&
                                    (!(mask & 2) || reachable);
                                if (system_visible) {
                                    for (int16_t i = 0; i < 5; ++i) {
                                        if (i == 0 && (presence == 2 || presence == 3)) continue;
                                        int minerals = (i + rotation) % 5;
                                        if ((mask & 4) && (minerals == MINERAL_RESOURCE_POOR || minerals == MINERAL_RESOURCE_ULTRA_POOR)) continue;
                                        expected.push_back(i);
                                    }
                                }
                                Check_List(expected);
                            }
                        }
                    }
                }
            }
        }
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_planet_summary_fixture, "destroyed occupants no longer hide mixed-mineral systems") {
    Reset();
    Add_System(0, 0);
    constexpr game::id_colony colony_id{70000};
    test_planets::Record(0, world).colony_id = colony_id;
    test_colonies::Record(colony_id.id, world).owner = legacy_world::Decode_Player_Slot(1);
    test_colonies::Record(colony_id.id, world).planet_id = game::id_planet{0};
    world.players[1].home_planet_id = game::NO_PLANET;
    Add_Ship(1, 0);
    PLNTSUM::Set_Planet_Explored_Flags(world);
    Set_Filters(7);
    Check_List({});

    BOMB::Destroy_Colony(owner, colony_id, -1);
    DOCTEST_CHECK(test_planets::Record(0, world).colony_id == game::NO_COLONY);
    DOCTEST_CHECK_FALSE(world.colonies.contains(colony_id));
    DOCTEST_CHECK(world.next_colony_id == colony_id.id + 1);
    DOCTEST_CHECK(test_stars::Record(0, world).visited == game::player_bitmap::From_Byte(1));
    Check_List({});
    // Model Kill_Ship's retirement, including a stack that has not yet been rebuilt.
    test_ships::Rows(world)[0].status = 5;
    test_ships::Rows(world)[0].position = game::NO_SHIP_LOCATION;
    Check_List({2, 3, 4});
    MOX::ship_stack_count = 0;
    Check_List({2, 3, 4});
    // Reopening the screen rebuilds exploration flags after the destruction.
    PLNTSUM::Set_Planet_Explored_Flags(world);
    MOX::scroll_bar->total_rows = 0;
    Check_List({2, 3, 4});
}

DOCTEST_TEST_CASE_FIXTURE(s_planet_summary_fixture, "high planet indices and nonzero player visitation bits remain independent") {
    for (int16_t first : {int16_t{0}, int16_t{254}, int16_t{510}, int16_t{MAX_PLANETS - 5}}) {
        for (int16_t player : {int16_t{0}, int16_t{7}}) {
            Reset();
            MOX::local_player = legacy_world::Decode_Player_Slot(player);
            Add_System(MAX_STARS - 1, first);
            PLNTSUM::Set_Planet_Explored_Flags(world);
            Set_Filters(7);
            DOCTEST_CAPTURE(first);
            DOCTEST_CAPTURE(player);
            Check_List({int16_t(first + 2), int16_t(first + 3), int16_t(first + 4)});
        }
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_planet_summary_fixture, "presence and range exclusions do not leak between systems") {
    Reset();
    Add_System(0, 0);
    Add_System(1, 5);
    Add_System(2, 10);
    test_planets::Record(0, world).colony_id = game::id_colony{0};
    test_colonies::Record(0, world).owner = legacy_world::Decode_Player_Slot(1);
    TEST_PLNTSUM::in_range[1] = false;
    PLNTSUM::Set_Planet_Explored_Flags(world);
    Set_Filters(7);
    Check_List({12, 13, 14});
    Set_Filters(6);
    Check_List({2, 3, 4, 12, 13, 14});
    Set_Filters(7);
    Check_List({12, 13, 14});
    Set_Filters(5);
    Check_List({7, 8, 9, 12, 13, 14});
    Set_Filters(7);
    Check_List({12, 13, 14});
    Set_Filters(3);
    Check_List({10, 11, 12, 13, 14});
    Set_Filters(7);
    Check_List({12, 13, 14});
}

DOCTEST_TEST_CASE_FIXTURE(s_planet_summary_fixture, "Galactic Lore alone reproduces the whole-system exclusion regardless of minerals") {
    Reset();
    Add_System(0, 0);
    test_stars::Record(0, world).visited.reset();
    world.players[0].has_galactic_lore = 1;
    PLNTSUM::Set_Planet_Explored_Flags(world);
    Set_Filters(6);
    Check_List({2, 3, 4});
    Set_Filters(7);
    Check_List({});
    Set_Filters(3);
    Check_List({});

    test_stars::Record(0, world).visited = game::player_bitmap::From_Byte(1);
    PLNTSUM::Set_Planet_Explored_Flags(world);
    Set_Filters(7);
    Check_List({2, 3, 4});
}

DOCTEST_TEST_SUITE_END();

DOCTEST_TEST_SUITE_BEGIN("planet summary ship orders");

DOCTEST_TEST_CASE_FIXTURE(s_planet_summary_fixture, "ship discovery resets stale flags and distinguishes colony from outpost ships") {
    for (int mask = 0; mask < 4; ++mask) {
        Reset();
        if (mask & 1) Add_Orderable_Ship(SHIP_TYPE_COLONY);
        if (mask & 2) Add_Orderable_Ship(SHIP_TYPE_OUTPOST);
        PLNTSUM::found_colony_ship = 1;
        PLNTSUM::found_outpost_ship = 1;
        PLNTSUM::Check_For_Colony_And_Outpost_Ships(world);
        DOCTEST_CAPTURE(mask);
        DOCTEST_CHECK(PLNTSUM::found_colony_ship == ((mask & 1) != 0));
        DOCTEST_CHECK(PLNTSUM::found_outpost_ship == ((mask & 2) != 0));
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_planet_summary_fixture, "button status preserves only an explicit and still available send choice") {
    for (int mask = 0; mask < 4; ++mask) {
        for (int16_t choice = -1; choice < 2; ++choice) {
            Reset();
            Add_System(0, 0);
            if (mask & 1) Add_Orderable_Ship(SHIP_TYPE_COLONY);
            if (mask & 2) Add_Orderable_Ship(SHIP_TYPE_OUTPOST);
            Build_Planet_List();
            PLNTSUM::send_choice = choice;
            PLNTSUM::Determine_Button_Status(world);
            DOCTEST_CAPTURE(mask);
            DOCTEST_CAPTURE(choice);
            bool selected = choice >= 0 && (mask & (1 << choice));
            DOCTEST_CHECK(PLNTSUM::send_choice == (selected ? choice : -1));
            DOCTEST_CHECK(PLNTSUM::draw_colony_button_status == ((mask & 1) ? (choice == 0 ? 2 : 1) : 0));
            DOCTEST_CHECK(PLNTSUM::draw_outpost_button_status == ((mask & 2) ? (choice == 1 ? 2 : 1) : 0));
        }
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_planet_summary_fixture, "send controls switch and toggle without enabling an unavailable ship type") {
    for (int mask = 1; mask < 4; ++mask) {
        Reset();
        Add_System(0, 0);
        if (mask & 1) Add_Orderable_Ship(SHIP_TYPE_COLONY);
        if (mask & 2) Add_Orderable_Ship(SHIP_TYPE_OUTPOST);
        Build_Planet_List();
        PLNTSUM::Determine_Button_Status(world);
        PLNTSUM::Add_Plntsum_Fields(world);
        for (int16_t choice : {int16_t{0}, int16_t{1}, int16_t{0}}) {
            if (!(mask & (1 << choice))) continue;
            int16_t input_id = PLNTSUM::screen->buttons[8 + choice];
            if (PLNTSUM::send_choice == choice) {
                PLNTSUM::Handle_Send_Button(owner, input_id);
            }
            PLNTSUM::Handle_Send_Button(owner, input_id);
            DOCTEST_CHECK(PLNTSUM::send_choice == choice);
            DOCTEST_CHECK(PLNTSUM::draw_colony_button_status == ((mask & 1) ? (choice == 0 ? 2 : 1) : 0));
            DOCTEST_CHECK(PLNTSUM::draw_outpost_button_status == ((mask & 2) ? (choice == 1 ? 2 : 1) : 0));
            PLNTSUM::Handle_Send_Button(owner, input_id);
            DOCTEST_CHECK(PLNTSUM::send_choice == -1);
            DOCTEST_CHECK(PLNTSUM::draw_colony_button_status == ((mask & 1) != 0));
            DOCTEST_CHECK(PLNTSUM::draw_outpost_button_status == ((mask & 2) != 0));
            PLNTSUM::Handle_Send_Button(owner, input_id);
        }
        if (mask != 3) {
            int16_t selected = PLNTSUM::send_choice;
            PLNTSUM::Handle_Send_Button(owner, PLNTSUM::screen->buttons[mask == 1 ? 9 : 8]);
            DOCTEST_CHECK(PLNTSUM::send_choice == selected);
        }
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_planet_summary_fixture, "sending the last selected ship disarms rather than switching to the other type") {
    for (int16_t choice = 0; choice < 2; ++choice) {
        Reset();
        Add_System(0, 0);
        Add_Orderable_Ship(SHIP_TYPE_COLONY);
        Add_Orderable_Ship(SHIP_TYPE_OUTPOST);
        Build_Planet_List();
        PLNTSUM::send_choice = choice;
        PLNTSUM::Determine_Button_Status(world);
        test_ships::Rows(world)[choice].position = {game::e_ship_location::in_flight, game::id_star{0}};
        test_ships::Rows(world)[choice].colonization_target = game::id_planet{0};
        PLNTSUM::Determine_Button_Status(world);
        DOCTEST_CHECK(PLNTSUM::send_choice == -1);
        DOCTEST_CHECK(PLNTSUM::draw_colony_button_status == (choice == 0 ? 0 : 1));
        DOCTEST_CHECK(PLNTSUM::draw_outpost_button_status == (choice == 1 ? 0 : 1));
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_planet_summary_fixture, "no target rows or hyperspace flux disables and disarms both send modes") {
    for (bool flux : {false, true}) {
        Reset();
        Add_System(0, 0);
        Add_Orderable_Ship(SHIP_TYPE_COLONY);
        Add_Orderable_Ship(SHIP_TYPE_OUTPOST);
        Build_Planet_List();
        PLNTSUM::send_choice = 0;
        TEST_PLNTSUM::hyperspace_flux = flux;
        if (!flux) MOX::scroll_bar->total_rows = 0;
        PLNTSUM::Determine_Button_Status(world);
        DOCTEST_CHECK(PLNTSUM::send_choice == -1);
        DOCTEST_CHECK(PLNTSUM::draw_colony_button_status == 0);
        DOCTEST_CHECK(PLNTSUM::draw_outpost_button_status == 0);
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_planet_summary_fixture, "send hitboxes cover the drawn buttons and retain their keyboard shortcuts") {
    Reset();
    Add_Orderable_Ship(SHIP_TYPE_COLONY);
    Add_Orderable_Ship(SHIP_TYPE_OUTPOST);
    PLNTSUM::Check_For_Colony_And_Outpost_Ships(world);
    PLNTSUM::Add_Plntsum_Fields(world);
    Check_Field(PLNTSUM::screen->buttons[8], 454, 386, 609, 408, 'C');
    Check_Field(PLNTSUM::screen->buttons[9], 454, 413, 610, 437, 'O');
}

DOCTEST_TEST_CASE_FIXTURE(s_planet_summary_fixture, "a hyperspace flux warning clears the previous selection when switching modes") {
    for (int16_t choice = 0; choice < 2; ++choice) {
        Reset();
        Add_System(0, 0);
        Add_Orderable_Ship(SHIP_TYPE_COLONY);
        Add_Orderable_Ship(SHIP_TYPE_OUTPOST);
        Build_Planet_List();
        PLNTSUM::Determine_Button_Status(world);
        PLNTSUM::Add_Plntsum_Fields(world);
        PLNTSUM::Handle_Send_Button(owner, PLNTSUM::screen->buttons[8 + choice]);
        TEST_PLNTSUM::hyperspace_flux = 1;
        PLNTSUM::Handle_Send_Button(owner, PLNTSUM::screen->buttons[9 - choice]);
        DOCTEST_CHECK(TEST_PLNTSUM::warning_count == 1);
        DOCTEST_CHECK(PLNTSUM::send_choice == -1);
        DOCTEST_CHECK(PLNTSUM::draw_colony_button_status == 1);
        DOCTEST_CHECK(PLNTSUM::draw_outpost_button_status == 1);
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_planet_summary_fixture, "ship icon hitboxes match their draw coordinates on every visible row") {
    Reset();
    auto* icon = PLNTSUM::screen->pics[13];
    for (int16_t row = 0; row < 8; ++row) {
        int16_t field_id;
        PLNTSUM::Draw_Colony_ETA(row, row);
        PLNTSUM::Add_Colony_Ship_Icon_Field(&field_id, row);
        Check_Field(field_id, TEST_PLNTSUM::draw_x, TEST_PLNTSUM::draw_y, TEST_PLNTSUM::draw_x + icon->width - 1, TEST_PLNTSUM::draw_y + icon->height - 1);
        PLNTSUM::Draw_Outpost_ETA(row, row);
        PLNTSUM::Add_Outpost_Ship_Icon_Field(&field_id, row);
        Check_Field(field_id, TEST_PLNTSUM::draw_x, TEST_PLNTSUM::draw_y, TEST_PLNTSUM::draw_x + icon->width - 1, TEST_PLNTSUM::draw_y + icon->height - 1);
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_planet_summary_fixture, "recall targets the dispatched ship with or without an idle alternative") {
    for (int16_t type : {SHIP_TYPE_COLONY, SHIP_TYPE_OUTPOST}) {
        for (bool idle : {false, true}) {
            for (bool moving : {false, true}) {
                Reset();
                Add_System(0, 0);
                int16_t sent = Add_Orderable_Ship(type, 0, moving);
                int16_t free_ship = idle ? Add_Orderable_Ship(type) : -1;
                Build_Planet_List();
                PLNTSUM::Determine_Button_Status(world);
                PLNTSUM::Add_Plntsum_Fields(world);
                int16_t row = PLNTSUM::Planet_Summary_List_Id(game::id_planet{0});
                DOCTEST_REQUIRE(row >= 0);
                // These are deliberately not the dispatched ship.
                const auto free_key = game::Ship_Key_At_Slot(world, free_ship);
                PLNTSUM::planet_summary[row].best_colony_ship = free_key;
                PLNTSUM::planet_summary[row].best_outpost_ship = free_key;
                PLNTSUM::send_choice = idle ? (type == SHIP_TYPE_COLONY ? 0 : 1) : -1;
                PLNTSUM::Undo_Send_Order(owner, game::id_planet{0}, type);
                DOCTEST_CAPTURE(type);
                DOCTEST_CAPTURE(idle);
                DOCTEST_CAPTURE(moving);
                DOCTEST_CHECK(TEST_PLNTSUM::confirmation_count == 1);
                DOCTEST_CHECK(TEST_PLNTSUM::moved_ship == sent);
                DOCTEST_CHECK(TEST_PLNTSUM::moved_to_star == 0);
                DOCTEST_CHECK(PLNTSUM::Colony_Ship_Auto_Colonization(&test_ships::Rows(world)[sent]) == game::NO_PLANET);
                DOCTEST_CHECK(PLNTSUM::planet_summary[row].colony_eta == -1);
                DOCTEST_CHECK(PLNTSUM::planet_summary[row].outpost_eta == -1);
                DOCTEST_CHECK(PLNTSUM::screen->refresh_fields);
                DOCTEST_CHECK(PLNTSUM::Ship_Is_Not_Colonizing(world, &test_ships::Rows(world)[sent]) == !moving);
                PLNTSUM::Determine_Button_Status(world);
                DOCTEST_CHECK(PLNTSUM::send_choice == (idle ? (type == SHIP_TYPE_COLONY ? 0 : 1) : -1));
            }
        }
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_planet_summary_fixture, "recall matches the displayed ship and ignores foreign retired or invalid ships") {
    Reset();
    Add_System(0, 0);
    Add_Orderable_Ship(SHIP_TYPE_COLONY, 0, true);
    int16_t displayed = Add_Orderable_Ship(SHIP_TYPE_COLONY, 0, true);
    test_ships::Rows(world)[Add_Orderable_Ship(SHIP_TYPE_COLONY, 0, true)].owner = game::owner_slot{1};
    test_ships::Rows(world)[Add_Orderable_Ship(SHIP_TYPE_COLONY, 0, true)].status = 5;
    test_ships::Rows(world)[Add_Orderable_Ship(SHIP_TYPE_COLONY, 0, true)].position = game::NO_SHIP_LOCATION;
    Add_Orderable_Ship(SHIP_TYPE_OUTPOST, 0, true);
    Add_Orderable_Ship(SHIP_TYPE_COLONY, 1, true);
    Build_Planet_List();
    PLNTSUM::Determine_Button_Status(world);
    PLNTSUM::Undo_Send_Order(owner, game::id_planet{0}, SHIP_TYPE_COLONY);
    DOCTEST_CHECK(TEST_PLNTSUM::moved_ship == displayed);
    DOCTEST_CHECK(PLNTSUM::Colony_Ship_Auto_Colonization(&test_ships::Rows(world)[0]) == game::id_planet{0});
}

DOCTEST_TEST_CASE_FIXTURE(s_planet_summary_fixture, "summary ETA and recall use the wide planet key rather than its row") {
    Reset();
    Add_System(0, 0);
    constexpr game::id_planet target{70000};
    test_planets::Set(target.id, test_planets::Record(4, world), world);
    DOCTEST_REQUIRE(game::Erase_Planet(world, game::id_planet{4}));
    test_stars::Record(0, world).orbit_planet_ids[4] = target;
    const auto sent = Add_Orderable_Ship(SHIP_TYPE_COLONY, -1, true);
    test_ships::Rows(world)[sent].colonization_target = target;

    Build_Planet_List();
    const auto row = PLNTSUM::Planet_Summary_List_Id(target);
    DOCTEST_REQUIRE(row >= 0);
    DOCTEST_CHECK(PLNTSUM::planet_summary[row].planet_id.get() == target);
    PLNTSUM::Update_Ship_Etas(world);
    DOCTEST_CHECK(PLNTSUM::planet_summary[row].colony_eta >= 0);

    PLNTSUM::Undo_Send_Order(owner, target, SHIP_TYPE_COLONY);
    DOCTEST_CHECK(TEST_PLNTSUM::moved_ship == sent);
    DOCTEST_CHECK(test_ships::Rows(world)[sent].colonization_target == game::NO_PLANET);
    DOCTEST_CHECK(PLNTSUM::planet_summary[row].colony_eta == -1);
}

DOCTEST_TEST_CASE_FIXTURE(s_planet_summary_fixture, "recall confirms a ship key even when its row changes") {
    Reset();
    Add_System(0, 0);
    const auto sent = Add_Orderable_Ship(SHIP_TYPE_COLONY, 0, true);
    const auto other = Add_Orderable_Ship(SHIP_TYPE_COLONY);
    const auto key = test_ships::Rows(world)[sent].id;
    Build_Planet_List();

    DOCTEST_SUBCASE("reordered ship") {
        TEST_PLNTSUM::on_confirmation = [](game::s_game_state& state) { test_ships::Rows(state).Swap_Rows(0, 1); };
        PLNTSUM::Undo_Send_Order(owner, game::id_planet{0}, SHIP_TYPE_COLONY);
        DOCTEST_CHECK(TEST_PLNTSUM::moved_ship == other);
        const auto ship_entry = world.ships.find(key);
        const auto* ship = ship_entry == world.ships.end() ? nullptr : &ship_entry->second;
        DOCTEST_REQUIRE(ship);
        DOCTEST_CHECK(ship->colonization_target == game::NO_PLANET);
    }
    DOCTEST_SUBCASE("replaced ship") {
        TEST_PLNTSUM::on_confirmation = [](game::s_game_state& state) { test_ships::Rows(state).Set_Key_At_Row(0, game::id_ship{90002}); };
        PLNTSUM::Undo_Send_Order(owner, game::id_planet{0}, SHIP_TYPE_COLONY);
        DOCTEST_CHECK(TEST_PLNTSUM::moved_ship == -1);
        DOCTEST_CHECK(test_ships::Rows(world)[sent].colonization_target == game::id_planet{0});
    }
    DOCTEST_CHECK(TEST_PLNTSUM::confirmation_count == 1);
    TEST_PLNTSUM::on_confirmation = nullptr;
}

DOCTEST_TEST_CASE_FIXTURE(s_planet_summary_fixture, "declined unavailable or missing recall orders do not move a ship") {
    for (int scenario = 0; scenario < 3; ++scenario) {
        Reset();
        Add_System(0, 0);
        int16_t sent = Add_Orderable_Ship(SHIP_TYPE_COLONY, scenario == 2 ? 1 : 0, true);
        Build_Planet_List();
        TEST_PLNTSUM::confirm_recall = false;
        TEST_PLNTSUM::can_select_ship = scenario != 1;
        PLNTSUM::Undo_Send_Order(owner, game::id_planet{0}, SHIP_TYPE_COLONY);
        DOCTEST_CHECK(TEST_PLNTSUM::moved_ship == -1);
        DOCTEST_CHECK(TEST_PLNTSUM::confirmation_count == (scenario == 0 ? 1 : 0));
        DOCTEST_CHECK(TEST_PLNTSUM::warning_count == (scenario == 1 ? 1 : 0));
        DOCTEST_CHECK(PLNTSUM::Colony_Ship_Auto_Colonization(&test_ships::Rows(world)[sent]) == game::id_planet{scenario == 2 ? 1u : 0u});
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_planet_summary_fixture, "in flight ship icons survive entry filtering scrolling and sorting without free ships") {
    Reset();
    Add_System(0, 0);
    Add_System(1, 5);
    Add_Orderable_Ship(SHIP_TYPE_COLONY, 0, true);
    Add_Orderable_Ship(SHIP_TYPE_OUTPOST, 9, true);
    Build_Planet_List();
    PLNTSUM::Determine_Button_Status(world);
    PLNTSUM::Add_Plntsum_Fields(world);
    DOCTEST_CHECK_FALSE(PLNTSUM::Send_Colony_Button_Selectable());
    DOCTEST_CHECK_FALSE(PLNTSUM::Send_Outpost_Button_Selectable());
    for (int mask : {0, 4, 0}) {
        Set_Filters(mask);
        Build_Planet_List();
        PLNTSUM::Determine_Button_Status(world);
        PLNTSUM::screen->refresh_fields = true;
        PLNTSUM::Refresh_Plntsum_Fields(world);
        for (int sort = 0; sort < 3; ++sort) {
            if (PLNTSUM::sort_choice != sort) {
                PLNTSUM::sort_choice = sort;
                PLNTSUM::Sort_Planet_Summary();
            }
            for (int row = 0; row < MOX::scroll_bar->total_rows; ++row) {
                MOX::scroll_bar->first_visible_row = row;
                PLNTSUM::Refresh_Plntsum_Fields(world);
                const auto planet = PLNTSUM::planet_summary[row].planet_id.get().id;
                DOCTEST_CAPTURE(mask);
                DOCTEST_CAPTURE(sort);
                DOCTEST_CAPTURE(row);
                DOCTEST_CAPTURE(planet);
                DOCTEST_CAPTURE(PLNTSUM::planet_summary[row].colony_eta);
                DOCTEST_CHECK((PLNTSUM::screen->colony_icons[0] >= 0) == (planet == 0));
                DOCTEST_CHECK((PLNTSUM::screen->output_icons[0] >= 0) == (planet == 9));
                for (int i = MOX::scroll_bar->total_rows - row; i < 8; ++i) {
                    DOCTEST_CHECK(PLNTSUM::screen->colony_icons[i] == -1000);
                    DOCTEST_CHECK(PLNTSUM::screen->output_icons[i] == -1000);
                }
            }
        }
        MOX::scroll_bar->first_visible_row = 0;
    }
}

DOCTEST_TEST_CASE_FIXTURE(s_planet_summary_fixture, "field refresh tracks list changes and waits for scroll bar drag release") {
    Reset();
    Add_System(0, 0);
    Add_System(1, 5);
    Build_Planet_List();
    PLNTSUM::Add_Plntsum_Fields(world);
    PLNTSUM::Refresh_Plntsum_Fields(world);
    DOCTEST_CHECK(TEST_PLNTSUM::clear_count == 0);
    TEST_PLNTSUM::mouse_button = 1;
    MOX::scroll_bar->first_visible_row = 2;
    PLNTSUM::Refresh_Plntsum_Fields(world);
    DOCTEST_CHECK(TEST_PLNTSUM::clear_count == 0);
    DOCTEST_CHECK(PLNTSUM::screen->refresh_fields);
    TEST_PLNTSUM::mouse_button = 0;
    PLNTSUM::Refresh_Plntsum_Fields(world);
    DOCTEST_CHECK(TEST_PLNTSUM::clear_count == 1);
    DOCTEST_CHECK_FALSE(PLNTSUM::screen->refresh_fields);
    PLNTSUM::sort_choice = 1;
    PLNTSUM::Refresh_Plntsum_Fields(world);
    DOCTEST_CHECK(TEST_PLNTSUM::clear_count == 2);
    --MOX::scroll_bar->total_rows;
    PLNTSUM::Refresh_Plntsum_Fields(world);
    DOCTEST_CHECK(TEST_PLNTSUM::clear_count == 3);
    PLNTSUM::screen->refresh_fields = true;
    PLNTSUM::Refresh_Plntsum_Fields(world);
    DOCTEST_CHECK(TEST_PLNTSUM::clear_count == 4);
    PLNTSUM::Refresh_Plntsum_Fields(world);
    DOCTEST_CHECK(TEST_PLNTSUM::clear_count == 4);
}

DOCTEST_TEST_SUITE_END();
