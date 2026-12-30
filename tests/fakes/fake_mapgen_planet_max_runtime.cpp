#include "pch.h"
#include "../fixtures/ship_rows.h"

#include <memory>
#include "../fixtures/star_roster.h"
#include "../fixtures/colony_roster.h"
#include "../fixtures/planet_roster.h"

using game::current_state;

#include <stdexcept>

#include "lua/lua_game.h"
#include "lua/lua_game_internal.h"
#include "lua/lua_game_ship_identity.h"
#include "lua/lua_mod_runtime.h"

namespace {
    alignas(std::max_align_t) uint8_t allocation_pool[512 * 1024];

    test_stars::Slots<MAX_STARS> stars;
    auto& players = game::current_state.players;
    test_colonies::Slots<MAX_COLONIES> colonies;
    auto ships = []() {
        auto rows = test_ships::Rows(game::current_state);
        return rows;
    }();
    uint32_t allocation_offset;
    int16_t weighted_choices[8];
    int16_t weighted_choice_count;
    int16_t weighted_choice_index;
    uint16_t last_short_weights[SYSTEM_SPECIAL_COUNT];
    uint32_t random_result;
    int random_calls;
    bool use_seeded_random;
    bool deposit_rules_enabled;
    bool home_system_edits_enabled;
    int fail_generated_planet;
    int home_system_event_calls;
    int generated_planet_event_calls;
    int generated_event_sequence;
    int first_generated_planet_event_order;
    bool generated_event_observed_home_system;
    int16_t home_system_player_order[MAX_PLAYERS];
    int16_t generated_planet_order[MAX_PLANETS];
    bool galaxy_provider_active;
    bool postprocess_active;
    bool postprocess_observed_finalization;
    bool home_system_observed_staged_hero_removal;
    bool galaxy_provider_fails;
    bool galaxy_provider_invalid;
    bool throw_in_galaxy_provider;
    bool throw_in_galaxy_refresh;
    int galaxy_provider_calls;
    uint64_t galaxy_provider_topology_generation;
    uint64_t galaxy_provider_ship_generation;

    void* Allocate_(uint32_t size) {
        uint32_t alignment = (uint32_t)alignof(std::max_align_t);
        allocation_offset = (allocation_offset + alignment - 1) & ~(alignment - 1);
        if (allocation_offset + size > sizeof(allocation_pool)) return nullptr;

        void* result = &allocation_pool[allocation_offset];
        allocation_offset += size;
        return result;
    }
}

namespace TEST_MAPGEN {
    void Reset_() {
        memset(allocation_pool, 0, sizeof(allocation_pool));
        test_planets::Reset(0);
        stars.Reset();
        players = ::player_roster::Make_Roster();
        colonies.Reset();
        game::current_state = std::move(*std::make_unique<game::s_game_state>());
        memset(MOX::food_per_farmer_table, 0, sizeof(MOX::food_per_farmer_table));
        memset(MOX::planet_size_table, 0, sizeof(MOX::planet_size_table));
        memset(MOX::climate_modifier_table, 0, sizeof(MOX::climate_modifier_table));
        memset(MOX::class_to_num_satellites, 0, sizeof(MOX::class_to_num_satellites));
        memset(MOX::orbit_to_satellite_type, MAPGEN_SATELLITE_ASTEROID, sizeof(MOX::orbit_to_satellite_type));
        COLCALC::food_farmer_bonus.soil_enrichment = 2;
        memset(MOX::normal_gal_climate_roll_table, 0,
               sizeof(MOX::normal_gal_climate_roll_table));
        memset(MOX::old_gal_climate_roll_table, 0,
               sizeof(MOX::old_gal_climate_roll_table));

        for (int16_t planet_idx = 0; planet_idx < MAX_PLANETS; ++planet_idx) {
            test_planets::Record(planet_idx).colony_id = game::NO_COLONY;
        }

        test_stars::Resize(0);
        game::current_state.player_count = 0;
        test_planets::Resize_Dense(0);
        ship_slots::Resize(game::current_state, 0);
        MOX::game_type = 0;
        current_state.geometry.max_x = 506;
        current_state.geometry.max_y = 400;
        const uint64_t empty_ship_generations[MAX_SHIPS] = {};
        orion2re::lua::game::Restore_Ship_Generation_State(
            game::current_state, empty_ship_generations, MAX_SHIPS);
        allocation_offset = 0;
        memset(weighted_choices, 0, sizeof(weighted_choices));
        weighted_choice_count = 0;
        weighted_choice_index = 0;
        memset(last_short_weights, 0, sizeof(last_short_weights));
        random_result = 1;
        random_calls = 0;
        use_seeded_random = false;
        deposit_rules_enabled = false;
        home_system_edits_enabled = false;
        fail_generated_planet = -1;
        home_system_event_calls = 0;
        generated_planet_event_calls = 0;
        generated_event_sequence = 0;
        first_generated_planet_event_order = 0;
        generated_event_observed_home_system = false;
        memset(home_system_player_order,
            -1,
            sizeof(home_system_player_order));
        memset(generated_planet_order, -1, sizeof(generated_planet_order));
        galaxy_provider_active = false;
        postprocess_active = false;
        postprocess_observed_finalization = false;
        home_system_observed_staged_hero_removal = false;
        galaxy_provider_fails = false;
        galaxy_provider_invalid = false;
        throw_in_galaxy_provider = false;
        throw_in_galaxy_refresh = false;
        galaxy_provider_calls = 0;
        galaxy_provider_topology_generation = 0;
        galaxy_provider_ship_generation = 0;
        orion2re::lua::game::internal::Restore_Topology_Generation(1);
    }

    void Set_Planet_(int16_t planet_idx, int16_t star_idx, int8_t orbit,
                     int8_t planet_type, game::id_colony colony_idx) {
        test_planets::Record(planet_idx).star_id = game::id_star{static_cast<uint32_t>(star_idx)};
        test_planets::Record(planet_idx).orbit = orbit;
        test_planets::Record(planet_idx).planet_type = planet_type;
        test_planets::Record(planet_idx).colony_id = colony_idx;
        stars[star_idx].orbit_planet_ids[(uint8_t)orbit] = game::id_planet{static_cast<uint32_t>(planet_idx)};
    }


    void Set_Weighted_Choices_(const int16_t* choices, int16_t count) {
        memcpy(weighted_choices, choices, (size_t)count * sizeof(*choices));
        weighted_choice_count = count;
        weighted_choice_index = 0;
    }

    int16_t Weighted_Choice_Count_() {
        return weighted_choice_index;
    }

    const uint16_t* Last_Short_Weights_() {
        return last_short_weights;
    }

    void Set_Random_Result_(uint32_t result) {
        random_result = result;
    }

    int Random_Calls_() {
        return random_calls;
    }

    void Use_Seeded_Random_() { use_seeded_random = true; }

    void Enable_Deposit_Rules_() {
        deposit_rules_enabled = true;
    }

    void Enable_Home_System_Edits_() {
        home_system_edits_enabled = true;
    }

    void Fail_Generated_Event_For_Planet_(int planet_id) {
        fail_generated_planet = planet_id;
    }

    int Generated_Planet_Event_Calls_() {
        return generated_planet_event_calls;
    }

    int Home_System_Event_Calls_() {
        return home_system_event_calls;
    }

    int16_t Home_System_Event_Player_(int index) {
        return home_system_player_order[index];
    }

    int First_Generated_Planet_Event_Order_() {
        return first_generated_planet_event_order;
    }

    bool Generated_Event_Observed_Home_System_() {
        return generated_event_observed_home_system;
    }

    int16_t Generated_Planet_Event_Planet_(int index) {
        return generated_planet_order[index];
    }

    void Enable_Galaxy_Provider_(bool fails, bool invalid) {
        galaxy_provider_active = true;
        galaxy_provider_fails = fails;
        galaxy_provider_invalid = invalid;
    }

    void Enable_Postprocess_(bool fails, bool invalid) {
        Enable_Galaxy_Provider_(fails, invalid);
        galaxy_provider_active = false;
        postprocess_active = true;
    }

    void Set_Galaxy_Exceptions_(bool provider, bool refresh) {
        throw_in_galaxy_provider = provider;
        throw_in_galaxy_refresh = refresh;
    }

    bool Postprocess_Observed_Finalization_() {
        return postprocess_observed_finalization;
    }

    bool Home_System_Observed_Staged_Hero_Removal_() {
        return home_system_observed_staged_hero_removal;
    }

    int Galaxy_Provider_Calls_() {
        return galaxy_provider_calls;
    }


    uint64_t Galaxy_Provider_Topology_Generation_() {
        return galaxy_provider_topology_generation;
    }

    uint64_t Galaxy_Provider_Ship_Generation_() {
        return galaxy_provider_ship_generation;
    }
}

namespace orion2re::lua {
    bool Has_Active_New_Game_Postprocess(const ::game::s_game&) {
        return postprocess_active;
    }

    bool Dispatch_Active_New_Game_Postprocess(::game::s_game& owner,
        bool* invoked, std::string* diagnostic, const MAPGEN::s_map_generation* generation,
        ::game::s_game_state* world, game::internal::s_topology_identity* topology) {
        postprocess_observed_finalization =
            world->leaders[0].status == -1 &&
            world->leaders[0].star_location == ::game::NO_STAR &&
            world->stars.at(::game::id_star{0}).system_special == SYSTEM_SPECIAL_PIRATE_CACHE &&
            home_system_event_calls == world->player_count &&
            generated_planet_event_calls == world->planets.size();
        galaxy_provider_active = postprocess_active;
        const bool succeeded =
            Dispatch_Active_Galaxy_Generator(owner, invoked, diagnostic, generation, world, topology);
        galaxy_provider_active = false;
        return succeeded;
    }

    bool Has_Active_Galaxy_Generator(const ::game::s_game&) {
        return galaxy_provider_active;
    }

    bool Dispatch_Active_Galaxy_Generator(::game::s_game&,
        bool* invoked, std::string* diagnostic, const MAPGEN::s_map_generation*,
        ::game::s_game_state* world, game::internal::s_topology_identity* topology) {
        ++galaxy_provider_calls;
        *invoked = galaxy_provider_active;
        if (!galaxy_provider_active) return true;
        galaxy_provider_topology_generation = topology->epoch;
        galaxy_provider_ship_generation = world->ship_generations[0];
        world->stars.at(::game::id_star{0}).x = galaxy_provider_invalid ? world->geometry.max_x : 77;
        world->geometry.nebulas[0] = {31, 42, 1};
        world->geometry.nebula_count = 1;
        world->planets.at(orion2re::id_planet{0}).climate = PLANET_CLIMATE_GAIA;
        ++world->leaders[0].xp;
        game_random::Random(100);
        if (throw_in_galaxy_provider) throw std::out_of_range("galaxy provider missing key");
        if (galaxy_provider_fails) {
            *diagnostic = "provider failed";
            return false;
        }
        return true;
    }
} // namespace orion2re::lua

namespace orion2re::lua::game::internal {
    namespace {
        uint64_t topology_generation = 1;
        uint64_t last_topology_generation = 1;
    }

    uint64_t Reserve_Topology_Generation() { return ++last_topology_generation; }

    void Advance_Topology_Generation() {
        topology_generation = Reserve_Topology_Generation();
    }

    uint64_t Topology_Generation() {
        return topology_generation;
    }

    void Restore_Topology_Generation(uint64_t generation) {
        topology_generation = generation;
        last_topology_generation = generation;
    }

} // namespace orion2re::lua::game::internal

namespace orion2re::lua::game {
    void Advance_Ship_World() {}

    bool Capture_Ship_Generation_State(const ::game::s_game_state& world, uint64_t* generations, size_t count) {
        if (generations == nullptr || count != MAX_SHIPS) return false;
        std::ranges::copy(world.ship_generations, generations);
        return true;
    }

    bool Restore_Ship_Generation_State(::game::s_game_state& world,
        const uint64_t* generations, size_t count) {
        if (generations == nullptr || count != MAX_SHIPS) return false;
        std::copy_n(generations, count, world.ship_generations.begin());
        return true;
    }

    uint64_t Ship_Generation(const ::game::s_game_state& world, int16_t ship_id) {
        return ship_id < 0 || ship_id >= MAX_SHIPS
            ? 0
            : world.ship_generations[ship_id];
    }
} // namespace orion2re::lua::game

namespace orion2re::lua::game {
    void Home_System_Generated(const ::game::s_game&, ::game::s_game_state& world, const s_home_system_generated_event* event) {
        home_system_player_order[home_system_event_calls++] = static_cast<int16_t>(event->player_id.id);
        home_system_observed_staged_hero_removal |= world.leaders[0].status == -1 &&
            ::game::current_state.leaders[0].status == 5;
        if (!home_system_edits_enabled) return;
        auto& homeworld = world.planets.at(world.players.at(event->player_id.id).home_planet_id);
        homeworld.size = PLANET_SIZE_HUGE;
        homeworld.climate = PLANET_CLIMATE_GAIA;
        homeworld.planet_special = SYSTEM_SPECIAL_GOLD_DEPOSITS;
        world.stars.at(::game::Star_Key_At_Row(world, event->system_id)).system_special =
            SYSTEM_SPECIAL_GOLD_DEPOSITS;
    }

    void Planet_Generated(const ::game::s_game&, ::game::s_game_state& world, const s_planet_generated_event* event) {
        const auto planet_idx = event->planet_id.id;
        if (first_generated_planet_event_order == 0) {
            first_generated_planet_event_order = ++generated_event_sequence;
        }
        generated_planet_order[generated_planet_event_calls++] =
            planet_idx;
        if (planet_idx == fail_generated_planet) {
            throw std::runtime_error("generated planet event failed");
        }
        auto& planet = world.planets.at(event->planet_id);
        if (planet_idx == 0 &&
            planet.size == PLANET_SIZE_HUGE &&
            planet.climate == PLANET_CLIMATE_GAIA &&
            planet.planet_special == SYSTEM_SPECIAL_GOLD_DEPOSITS) {
            generated_event_observed_home_system = true;
        }
        if (!deposit_rules_enabled ||
            (planet.planet_special != SYSTEM_SPECIAL_GOLD_DEPOSITS &&
                planet.planet_special != SYSTEM_SPECIAL_GEM_DEPOSITS) ||
            planet.mineral_class > MINERAL_RESOURCE_POOR) {
            return;
        }
        planet.gravity_class = PLANET_GRAVITY_NORMAL_G;
        if (planet.size == PLANET_SIZE_HUGE) {
            planet.mineral_class = MINERAL_RESOURCE_POOR;
        } else if (planet.size >= PLANET_SIZE_SMALL) {
            planet.mineral_class = MINERAL_RESOURCE_ABUNDANT;
        } else {
            planet.mineral_class = MINERAL_RESOURCE_RICH;
        }
    }
} // namespace orion2re::lua::game

namespace MOX {


    s_animation_header* screen_seg = nullptr;
    uint8_t g_galaxy_age;
    int16_t zoom_count;
    s_settings settings;
    uint8_t planet_special = 64;
    uint8_t planet_special_weighted_chance[SYSTEM_SPECIAL_COUNT] = {
        64, 5, 3, 2, 3, 2, 9, 4, 3, 0, 5, 0,
    };
    uint8_t planet_max_farms[PLANET_SIZE_COUNT];
    uint8_t planet_size_table[PLANET_SIZE_COUNT];
    int8_t climate_modifier_table[MINERAL_RESOURCE_COUNT];
    int8_t class_to_num_satellites[10][6];
    uint8_t orbit_to_satellite_type[10][5];
    uint8_t food_per_farmer_table[PLANET_CLIMATE_COUNT];
    uint8_t normal_gal_climate_roll_table[PLANET_CLIMATE_COUNT][PLANET_GROUP_COUNT];
    uint8_t old_gal_climate_roll_table[PLANET_CLIMATE_COUNT][PLANET_GROUP_COUNT];
}

namespace allocate {
    void* __cdecl Allocate_First_Block(void*, uint32_t size) {
        allocation_offset = 0;
        return Allocate_(size);
    }

    void* __cdecl Allocate_Next_Block(void*, uint32_t size) {
        return Allocate_(size);
    }
}

namespace capture {
    uint16_t __cdecl Check_Release_Version() {
        return 1;
    }
}

namespace game_random {
    uint32_t Random(game::s_game_state& world, uint32_t max_val) {
        return use_seeded_random ? Random_From_Seed(world.random_seed, max_val) : Random(max_val);
    }

    uint32_t __cdecl Random(uint32_t) {
        ++random_calls;
        return random_result;
    }
}

namespace GEO {
    void Initialize_Black_Hole_Blocks(game::s_game_state&, int16_t) {}

    void Initialize_Star_In_Nebula_Info(game::s_game_state&) {
        if (throw_in_galaxy_refresh) throw std::out_of_range("galaxy refresh missing key");
    }

    bool __cdecl Map_Is_Connected() {
        return true;
    }

    int32_t Parsecs_Between_Stars(const game::s_game_state& world, int16_t star_idx_1, int16_t star_idx_2) {
        const auto& first = world.stars.at(game::Star_Key_At_Row(world, star_idx_1));
        const auto& second = world.stars.at(game::Star_Key_At_Row(world, star_idx_2));
        const int32_t dx = first.x - second.x;
        const int32_t dy = first.y - second.y;
        return dx * dx + dy * dy <= 8 * 8 * 30 * 30 ? 8 : 9;
    }
} // namespace GEO

namespace struct_ {
    int16_t __cdecl Test_Bit_Field(void*, uint16_t) {
        return 0;
    }
} // namespace struct_

namespace RUSS {
    void __cdecl Mox_Update() {}

    int16_t __cdecl Get_Weighted_Choice_Char(uint8_t*, int16_t) {
        if (weighted_choice_index >= weighted_choice_count) return -1;
        return weighted_choices[weighted_choice_index++];
    }

    int16_t Get_Weighted_Choice_Char(game::s_game_state&, const uint8_t*, int16_t count) {
        return Get_Weighted_Choice_Char(nullptr, count);
    }

    int16_t Get_Weighted_Choice_Short(game::s_game_state&, const uint16_t* weights, int16_t count) {
        if (count == SYSTEM_SPECIAL_COUNT) {
            memcpy(last_short_weights, weights, sizeof(last_short_weights));
        }
        if (weighted_choice_index >= weighted_choice_count) return -1;
        return weighted_choices[weighted_choice_index++];
    }

    std::optional<uint32_t> Choose_Weighted_Index_U16(game::s_game_state& world, const uint16_t* weights, uint32_t count) {
        const auto choice = Get_Weighted_Choice_Short(world, weights, static_cast<int16_t>(count));
        if (choice < 0) return std::nullopt;
        return static_cast<uint32_t>(choice);
    }
}

namespace COLCALC {
    s_food_farmer_bonus food_farmer_bonus = {2};
}

namespace MOX2 {
    uint8_t user_wants_n_space_monsters;
}

namespace HAROLD {
    bool __cdecl Habitable_Spectral_Class(int16_t) {
        return true;
    }

    int16_t __cdecl Planet_Type(int16_t star_idx, int16_t orbit) {
        const auto planet_id = test_stars::Record(star_idx).orbit_planet_ids[orbit];
        return planet_id == game::NO_PLANET ? -1 : game::current_state.planets.at(planet_id).planet_type;
    }
}

namespace key {
    int32_t Wait_For_Key() {
        return 0;
    }
}

namespace RUSS {
    void __cdecl PFMT(int32_t, int32_t, const char*, ...) {}
}
