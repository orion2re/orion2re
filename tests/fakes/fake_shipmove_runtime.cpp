#include "pch.h"
#include "../fixtures/ship_rows.h"

#include <memory>
#include "game/legacy_ship_location_codec.h"
namespace COMBFIND {
    void Process_Retreating_Ships(game::s_game&) {}
}
#include "../fixtures/star_roster.h"
#include "../fixtures/colony_roster.h"
#include "../fixtures/planet_roster.h"

#include "lua/lua_game_ship_identity.h"

namespace {

    bool use_seeded_random;
    int16_t movement_speed;
    bool navigator_pointer_supplied;
    size_t movement_nebula_count;
} // namespace

namespace TEST_SHIPMOVE {
    int icon_refresh_count;
    int16_t pooled_officer, killed_officer;
    int16_t best_warp[MAX_PLAYERS], ftl_speed[MAX_PLAYERS];
    int drive_queries, speed_queries;
    void (*on_confirmation)(game::s_game&);
    std::vector<std::string> confirmation_messages;
    size_t decline_confirmation;
    std::vector<s_MSG> messages;
    std::vector<int16_t> message_players;

    void Reset_(game::s_game_state& world) {
        use_seeded_random = false;
        world = std::move(*std::make_unique<game::s_game_state>());
        memset(TECHDATA::fuel, 0, sizeof(TECHDATA::fuel));
        memset(best_warp, 0, sizeof(best_warp));
        memset(ftl_speed, 0, sizeof(ftl_speed));
        MOX::game_type = 0;
        icon_refresh_count = drive_queries = speed_queries = 0;
        pooled_officer = killed_officer = -1;
        on_confirmation = nullptr;
        confirmation_messages.clear();
        decline_confirmation = 0;
        messages.clear();
        message_players.clear();

        world.player_count = 1;
        ship_slots::Resize(world, 1);
        test_stars::Resize(2, world);
        MOX::local_player = game::id_player{0};
        world.stardate = 35000;
        movement_speed = 0;
        navigator_pointer_supplied = false;
        movement_nebula_count = 0;
        SHIPMOVE::phase_shifter_speed_multiplier = {1, 1};
        orion2re::lua::game::Reset_Ship_Generations(world);

        world.players[0].ship_range = 20;
        world.players[0].ship_speed = 4;
        auto& ship = test_ships::Rows(world)[0];
        ship.owner = game::owner_slot{0};
        ship.officer_id = game::NO_LEADER;
        ship.position = legacy_world::Location_From_Slot(game::e_ship_location::at_star, 0, std::ssize(world.stars));
        test_stars::Slots<2> stars{world};
        stars[0].x = 0;
        stars[0].y = 0;
        stars[0].has_colony = game::player_bitmap::From_Byte(1);
        stars[1].x = 120;
        stars[1].y = 0;
    }

    int16_t Movement_Speed_() {
        return movement_speed;
    }

    bool Navigator_Pointer_Supplied_() {
        return navigator_pointer_supplied;
    }

    size_t Movement_Nebula_Count_() { return movement_nebula_count; }
    void Use_Seeded_Random_() { use_seeded_random = true; }
} // namespace TEST_SHIPMOVE

namespace game_random {
    uint32_t Random(game::s_game_state& world, uint32_t max_val) {
        return use_seeded_random ? Random_From_Seed(world.random_seed, max_val) : 1;
    }
} // namespace game_random

namespace MOX {



} // namespace MOX

namespace EVENTS {
    game::s_planning_context Planning_Context_For(const game::s_game_state& world) {
        game::s_planning_context context;
        context.hyperspace_flux = Event_Check_Hyperspace_Flux(world) != 0;
        return context;
    }
    int16_t Event_Check_Hyperspace_Flux(const game::s_game_state& world) {
        const auto status = world.events.records[EVENT_HYPERSPACE_FLUX].status;
        return status == 2 || status == 4 || status == 6;
    }

    void Event_Orion_Discovered(game::s_game_state& state, game::id_player player) {
        auto& event = state.events.records[EVENT_ORION_VISITED];
        event.status = 1;
        event.player = player;
    }
} // namespace EVENTS

namespace REPORT {
}

namespace MAINSCR {
    void Update_Ship_Icons_In_Between_Turns(game::s_game_state&) {
        ++TEST_SHIPMOVE::icon_refresh_count;
    }
} // namespace MAINSCR

namespace GEO {
    int32_t __cdecl Parsecs_Between_Points(int16_t x1, int16_t y1, int16_t x2, int16_t y2) {
        int distance = abs(x2 - x1) + abs(y2 - y1);
        return (distance + 29) / 30;
    }

    void Move_Player_1_Turn_To_Star(game::owner_slot, int16_t source_x, int16_t source_y,
        const s_star_data& target, int16_t speed, int16_t* out_x, int16_t* out_y,
        int8_t* navigator_flag, int8_t* direction) {
        (void)source_y;
        movement_speed = speed;
        navigator_pointer_supplied = navigator_flag != nullptr;
        *out_x = (int16_t)(source_x + speed * 30);
        if (*out_x > target.x) {
            *out_x = target.x;
        }
        *out_y = target.y;
        *direction = 0;
    }

    std::span<const s_nebula> Session_Nebulas_For(const game::s_game_state& state) {
        return std::span(state.geometry.nebulas).first(state.geometry.nebula_count);
    }

    void Move_Player_1_Turn_To_Star(game::owner_slot owner, int16_t source_x, int16_t source_y,
        const s_star_data& target, int16_t speed, int16_t* out_x, int16_t* out_y,
        int8_t* navigator_flag, int8_t* direction, std::span<const s_nebula> nebulas, const s_nebula_index*) {
        movement_nebula_count = nebulas.size();
        Move_Player_1_Turn_To_Star(owner, source_x, source_y, target, speed, out_x, out_y, navigator_flag, direction);
    }

    bool Black_Hole_Blocks_Points(const game::s_game_state&, int32_t x1, int32_t y1, int32_t x2, int32_t y2) {
        (void)x1;
        (void)y1;
        (void)x2;
        (void)y2;
        return false;
    }
} // namespace GEO

namespace struct_ {
    int16_t __cdecl Test_Bit_Field(void* bit_field, uint16_t bit_index) {
        uint8_t* bytes = static_cast<uint8_t*>(bit_field);
        return (bytes[bit_index >> 3] >> (bit_index & 7)) & 1;
    }
} // namespace struct_

namespace COMBFIND {
    game::id_star Closest_Other_Colony_Star(const game::s_game_state&, game::id_player player_idx, game::id_star star_idx) {
        (void)player_idx;
        (void)star_idx;
        return game::NO_STAR;
    }
} // namespace COMBFIND

namespace OFFICER {
    void Move_Officer_To_Pool(game::s_game& owner, game::id_leader officer) {
        TEST_SHIPMOVE::pooled_officer = leader_slots::Encode(officer);
        auto& leader = owner.world.leaders.at(officer.id);
        leader.status = 4;
        leader.eta = 0;
    }
    void Kill_Officer(game::s_game& owner, game::id_leader officer) {
        TEST_SHIPMOVE::killed_officer = leader_slots::Encode(officer);
        auto& leader = owner.world.leaders.at(officer.id);
        leader.employer = game::NO_PLAYER;
        leader.status = -1;
    }
    int16_t Owned_Officer_Level(const game::s_game_state& state, game::id_leader leader) {
        return state.leaders.at(leader.id).xp;
    }
} // namespace OFFICER

namespace GENDRAW {
    int16_t Do_Confirmation_Box(game::s_game& owner, const char* message) {
        TEST_SHIPMOVE::confirmation_messages.emplace_back(message);
        if (TEST_SHIPMOVE::on_confirmation) TEST_SHIPMOVE::on_confirmation(owner);
        return TEST_SHIPMOVE::confirmation_messages.size() != TEST_SHIPMOVE::decline_confirmation;
    }
} // namespace GENDRAW

namespace TECHDATA {
    s_tech_drive_data drives[DRIVE_COUNT];
    s_tech_fuel_data fuel[FUEL_COUNT];
}

namespace INITSHIP {
    int16_t Best_Warp_Drive(game::owner_slot faction) {
        const auto player = faction.code;
        ++TEST_SHIPMOVE::drive_queries;
        return TEST_SHIPMOVE::best_warp[player];
    }
    int16_t __cdecl Calc_Player_FTL_Speed(game::id_player player) {
        ++TEST_SHIPMOVE::speed_queries;
        return TEST_SHIPMOVE::ftl_speed[player.id];
    }
    int16_t Best_Warp_Drive(const game::s_game_state&, game::owner_slot owner) { return Best_Warp_Drive(owner); }
    int16_t Calc_Player_FTL_Speed(const game::s_game_state&, game::id_player player) { return Calc_Player_FTL_Speed(player); }
    int16_t Get_FTL_Speed(const game::s_game_state&, game::owner_slot, int16_t drive) {
        return TECHDATA::drives[drive].warp_speed;
    }
}

namespace MSG_QUEUE {
    void Add(game::s_game_state&, game::id_player player, const s_MSG& message) {
        TEST_SHIPMOVE::messages.push_back(message);
        TEST_SHIPMOVE::message_players.push_back(legacy_world::Encode_Player_Slot(player));
    }
}
