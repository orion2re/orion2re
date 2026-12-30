#include "pch.h"
using game::ANTARES_POSITION;
using game::NO_STAR;
using game::NO_SHIP_LOCATION;

#include "lua/lua_game_internal.h"
#include "game/colony_slots.h"
#include "game/legacy_ids.h"

#include <climits>
#include <cstring>

#include "config/text_encoding.h"
#include "lua/lua_mod_runtime.h"
#include "lua/lua_game_ship_identity.h"

extern "C" {
#include <lauxlib.h>
#include <lua.h>
}

using game::id_star;

using game::Leader_Assignment_Row;
using game::Star_Key_At_Row;
using game::Star_Row;

using game::Create_Planet;
using game::Create_Star;
using game::Erase_Planet;
using game::Replace_Draft_Star;
using game::e_ship_location;
using game::e_ship_target;

namespace orion2re::lua::game::internal {
    namespace {

        constexpr char PLANET_METATABLE_[] = "orion2re.planet";
        constexpr char COLONY_METATABLE_[] = "orion2re.colony";
        constexpr char COLONY_COLLECTION_METATABLE_[] = "orion2re.colony_collection";
        constexpr char PLANET_COLLECTION_METATABLE_[] =
            "orion2re.planet_collection";
        constexpr char SYSTEM_METATABLE_[] = "orion2re.system";
        constexpr char SYSTEM_COLLECTION_METATABLE_[] =
            "orion2re.system_collection";
        constexpr char SYSTEM_PLANET_COLLECTION_METATABLE_[] =
            "orion2re.system_planet_collection";

        struct s_planet_proxy {
            id_planet planet_id{};
            id_star system_key = NO_STAR;
            std::int8_t orbit = -1;
            std::uint64_t topology_generation = 0;
            std::uint64_t slot_generation = 0;
        };

        struct s_system_proxy {
            id_star key = NO_STAR;
            std::uint64_t topology_generation = 0;
        };

        struct s_collection_proxy {
            id_star system_key = NO_STAR;
            std::uint64_t topology_generation = 0;
        };

        s_topology_identity live_topology;
        uint64_t last_topology_epoch = 1;

        std::uint64_t Planet_Generation_(lua_State* lua_state, id_planet planet_id) {
            const auto& planets = Invocation_Topology(lua_state).planets;
            const auto it = planets.find(planet_id);
            return it == planets.end() ? 1 : it->second;
        }

        void Advance_Planet_Generation_(lua_State* lua_state, id_planet planet_id) {
            auto it = Invocation_Topology(lua_state).planets.try_emplace(planet_id, 1).first;
            if (++it->second == 0) it->second = 1;
        }

        bool Valid_System_(const s_game_state& world, id_star key) {
            if (key == NO_STAR || world.stars.size() > MAX_STARS) return false;
            const auto star = world.stars.find(key);
            return star != world.stars.end() && star->second.spectral_class >= STAR_CLASS_B &&
                star->second.spectral_class <= STAR_CLASS_BLACK_HOLE;
        }

        template<class World>
        auto Resolve_Planet_Record_(World& world, id_planet id) -> decltype(&world.planets.begin()->second) {
            auto& planets = world.planets;
            if (planets.size() > MAX_PLANETS) return nullptr;
            const auto it = planets.find(id);
            return it == planets.end() ? nullptr : &it->second;
        }

        bool Valid_Planet_Identity_(const s_game_state& world, id_planet id, const s_planet_data& planet,
            id_star system_key,
            std::int8_t orbit) {
            return Valid_System_(world, system_key) && orbit >= 0 && orbit < 5 &&
                planet.star_id == system_key && planet.orbit == orbit &&
                world.stars.at(system_key).orbit_planet_ids[orbit] == id;
        }

        std::array<id_planet, 5> System_Orbits_(const s_game_state& world, id_star key) {
            std::array<id_planet, 5> orbits;
            for (size_t orbit = 0; orbit < orbits.size(); ++orbit) {
                orbits[orbit] = world.stars.at(key).orbit_planet_ids[orbit];
            }
            return orbits;
        }

        bool Valid_Planet_(lua_State* lua_state, const s_planet_proxy* proxy) {
            if (proxy == nullptr || proxy->topology_generation != Invocation_Topology(lua_state).epoch) return false;
            const auto& world = Map_Invocation_World(lua_state);
            const auto* planet = Resolve_Planet_Record_(world, proxy->planet_id);
            return planet &&
                proxy->slot_generation == Planet_Generation_(lua_state, proxy->planet_id) &&
                Valid_Planet_Identity_(world, proxy->planet_id, *planet,
                    proxy->system_key,
                    proxy->orbit);
        }

        s_planet_proxy* Check_Planet_(lua_State* lua_state, int index) {
            auto* proxy = static_cast<s_planet_proxy*>(
                luaL_checkudata(lua_state, index, PLANET_METATABLE_));
            if (!Valid_Planet_(lua_state, proxy) || !Game_State_Access_Allowed()) {
                luaL_error(lua_state, "expired planet reference");
            }
            return proxy;
        }

        bool Delete_Colony_(s_game_state& world, id_colony colony_id) {
            if (!world.colonies.contains(colony_id)) {
                return false;
            }
            auto& colony = world.colonies.at(colony_id);
            const auto planet_id = colony.planet_id;
            auto* planet = Resolve_Planet_Record_(world, planet_id);
            if (!planet || planet->colony_id != colony_id) {
                return false;
            }
            const auto owner = colony.owner;
            const auto star = world.stars.find(planet->star_id);
            if (owner.id < MAX_PLAYERS && star != world.stars.end()) {
                auto& officer = star->second.officer_id[owner.id];
                const bool has_other_colony = std::ranges::any_of(star->second.orbit_planet_ids, [&](id_planet neighbor) {
                    const auto p = world.planets.find(neighbor);
                    if (p == world.planets.end() || p->second.colony_id == colony_id) return false;
                    const auto c = world.colonies.find(p->second.colony_id);
                    return c != world.colonies.end() && c->second.owner == owner;
                });
                if (!has_other_colony && officer.id < MAX_LEADERS) {
                    auto& leader = world.leaders.at(officer.id);
                    if (leader.employer == owner && leader.type == LEADER_TYPE_COLONY && leader.star_location == star->first) {
                        leader.status = 0;
                        leader.Clear_Location();
                    }
                    officer = ::game::NO_LEADER;
                }
            }
            // Preserve the legacy swap-with-last traversal without moving any
            // surviving colony's identity or planet link.
            auto slots = ::game::Colony_Slots(world);
            const auto removed = std::ranges::find(slots, colony_id);
            const auto last = std::find_if(slots.rbegin(), slots.rend(), [](id_colony key) { return key != NO_COLONY; });
            planet->colony_id = NO_COLONY;
            entity_allocation::Erase_Colony(world, colony_id);
            *removed = *last;
            *last = NO_COLONY;
            if (last == slots.rbegin()) slots.pop_back();
            world.colony_slots = std::move(slots);
            return true;
        }

        bool Delete_Planet_(s_game_state& world, id_planet id) {
            auto* planet = Resolve_Planet_Record_(world, id);
            if (!planet) {
                return false;
            }
            for (std::int16_t player_id = 0;
                 player_id < world.player_count;
                 ++player_id) {
                if (world.players[player_id].home_planet_id == id) {
                    return false;
                }
            }
            if (planet->colony_id != NO_COLONY && !Delete_Colony_(world, planet->colony_id)) {
                return false;
            }
            world.stars.at(planet->star_id).orbit_planet_ids[planet->orbit] = NO_PLANET;
            Erase_Planet(world, id, true);
            return true;
        }

        int Planet_Delete_Method_(lua_State* lua_state) {
            const s_planet_proxy* proxy = Check_Planet_(lua_state, 1);
            if (!Galaxy_State_Mutation_Allowed()) {
                return luaL_error(lua_state,
                    "planet deletion is available only during galaxy generation");
            }
            if (!Delete_Planet_(Map_Invocation_World(lua_state), proxy->planet_id)) {
                return luaL_error(lua_state,
                    "planet cannot be deleted while referenced as a home");
            }
            return 0;
        }

        int Planet_Set_Orbit_Method_(lua_State* lua_state) {
            const s_planet_proxy* proxy = Check_Planet_(lua_state, 1);
            if (!Galaxy_State_Mutation_Allowed()) {
                return luaL_error(lua_state,
                    "planet topology mutation is available only during galaxy generation");
            }
            id_star system_id = NO_STAR;
            if (!Read_System(lua_state, 2, &system_id)) {
                return luaL_error(lua_state, "invalid destination system");
            }
            const lua_Integer orbit = luaL_checkinteger(lua_state, 3);
            if (orbit < 0 || orbit >= 5) {
                return luaL_error(lua_state, "planet orbit is outside its domain");
            }
            auto& world = Map_Invocation_World(lua_state);
            s_planet_data& planet = *Resolve_Planet_Record_(world, proxy->planet_id);
            const auto occupied = System_Orbits_(world, system_id)[orbit];
            if (occupied != NO_PLANET && occupied != proxy->planet_id) {
                return luaL_error(lua_state,
                    "destination system orbit is occupied");
            }
            world.stars.at(planet.star_id).orbit_planet_ids[planet.orbit] = NO_PLANET;
            world.stars.at(system_id).orbit_planet_ids[orbit] = proxy->planet_id;
            planet.star_id = system_id;
            planet.orbit = static_cast<std::int8_t>(orbit);
            Advance_Planet_Generation_(lua_state, proxy->planet_id);
            return 0;
        }

        s_system_proxy* Check_System_(lua_State* lua_state, int index) {
            auto* proxy = static_cast<s_system_proxy*>(
                luaL_checkudata(lua_state, index, SYSTEM_METATABLE_));
            if (proxy == nullptr ||
                proxy->topology_generation != Invocation_Topology(lua_state).epoch ||
                !Valid_System_(Map_Invocation_World(lua_state), proxy->key) ||
                !Game_State_Access_Allowed()) {
                luaL_error(lua_state, "expired system reference");
            }
            return proxy;
        }

        int Immutable_New_Index_(lua_State* lua_state) {
            return luaL_error(lua_state, "immutable Lua game object");
        }

        int Planet_Set_Special_(lua_State* lua_state) {
            const s_planet_proxy* proxy = Check_Planet_(lua_state, 1);
            if (!Planet_State_Mutation_Allowed() &&
                !Galaxy_State_Mutation_Allowed()) {
                return luaL_error(lua_state,
                    "planet mutation is not available in this callback");
            }
            const lua_Integer special = luaL_checkinteger(lua_state, 2);
            if (special < SYSTEM_SPECIAL_NO_SPECIAL ||
                special >= SYSTEM_SPECIAL_COUNT) {
                return luaL_error(lua_state,
                    "planet special is outside its domain");
            }
            if (special != SYSTEM_SPECIAL_NO_SPECIAL &&
                special != SYSTEM_SPECIAL_GOLD_DEPOSITS &&
                special != SYSTEM_SPECIAL_GEM_DEPOSITS &&
                special != SYSTEM_SPECIAL_ANCIENT_ARTIFACTS &&
                special != SYSTEM_SPECIAL_ORION_STAR) {
                return luaL_error(lua_state,
                    "special is not valid for a planet");
            }

            auto& world = Map_Invocation_World(lua_state);
            s_planet_data& planet = *Resolve_Planet_Record_(world, proxy->planet_id);
            s_star_data& system = world.stars.at(proxy->system_key);
            if (system.system_special != SYSTEM_SPECIAL_NO_SPECIAL &&
                system.system_special != planet.planet_special) {
                return luaL_error(lua_state,
                    "planet special conflicts with its system special");
            }
            const auto orbits = System_Orbits_(world, proxy->system_key);
            for (int8_t orbit = 0; orbit < 5; ++orbit) {
                const auto planet_id = orbits[orbit];
                if (planet_id == NO_PLANET || planet_id == proxy->planet_id) {
                    continue;
                }
                const auto* sibling = Resolve_Planet_Record_(world, planet_id);
                if (!sibling || sibling->star_id != proxy->system_key || sibling->orbit != orbit) {
                    return luaL_error(lua_state,
                        "planet system topology is invalid");
                }
                if (sibling->planet_special !=
                    SYSTEM_SPECIAL_NO_SPECIAL) {
                    return luaL_error(lua_state,
                        "planet special conflicts with another planet");
                }
            }
            planet.planet_special = static_cast<std::int8_t>(special);
            system.system_special = static_cast<std::int8_t>(special);
            return 0;
        }

        int Planet_New_Index_(lua_State* lua_state) {
            const s_planet_proxy* proxy = Check_Planet_(lua_state, 1);
            if (!Planet_State_Mutation_Allowed() &&
                !Galaxy_State_Mutation_Allowed()) {
                return luaL_error(lua_state,
                    "planet mutation is not available in this callback");
            }
            const char* key = luaL_checkstring(lua_state, 2);
            const lua_Integer value = luaL_checkinteger(lua_state, 3);
            s_planet_data& planet = *Resolve_Planet_Record_(Map_Invocation_World(lua_state), proxy->planet_id);
            if (strcmp(key, "size") == 0) {
                if (value < PLANET_SIZE_TINY || value >= PLANET_SIZE_COUNT) {
                    return luaL_error(lua_state,
                        "planet size is outside its domain");
                }
                planet.size = static_cast<std::int8_t>(value);
                return 0;
            }
            if (strcmp(key, "climate") == 0) {
                if (value < PLANET_CLIMATE_TOXIC ||
                    value >= PLANET_CLIMATE_COUNT) {
                    return luaL_error(lua_state,
                        "planet climate is outside its domain");
                }
                planet.climate = static_cast<std::int8_t>(value);
                planet.food_per_farmer = MOX::food_per_farmer_table[value];
                return 0;
            }
            if (strcmp(key, "minerals") == 0) {
                if (value < MINERAL_RESOURCE_ULTRA_POOR ||
                    value >= MINERAL_RESOURCE_COUNT) {
                    return luaL_error(lua_state,
                        "planet minerals are outside their domain");
                }
                planet.mineral_class = static_cast<std::int8_t>(value);
                return 0;
            }
            if (strcmp(key, "gravity") == 0) {
                if (value < PLANET_GRAVITY_LOW_G ||
                    value >= PLANET_GRAVITY_COUNT) {
                    return luaL_error(lua_state,
                        "planet gravity is outside its domain");
                }
                planet.gravity_class = static_cast<std::int8_t>(value);
                return 0;
            }
            return luaL_error(lua_state, "immutable Lua game object");
        }

        struct s_colony_proxy {
            id_colony colony_id;
            id_planet planet_id;
            std::uint64_t topology_generation;
            std::uint64_t planet_generation;
        };

        id_planet Colony_Planet_(const s_game_state& world, id_colony id) {
            const auto colony = world.colonies.find(id);
            if (colony == world.colonies.end()) return NO_PLANET;
            const auto planet = colony->second.planet_id;
            std::int16_t system;
            return Resolve_Planet_System(world, planet, &system) && Resolve_Planet_Record_(world, planet)->colony_id == id ? planet : NO_PLANET;
        }

        int Colony_Index_(lua_State* lua_state) {
            const auto* proxy = static_cast<s_colony_proxy*>(luaL_checkudata(lua_state, 1, COLONY_METATABLE_));
            const char* key = luaL_checkstring(lua_state, 2);
            const bool valid = proxy->topology_generation == Invocation_Topology(lua_state).epoch &&
                Colony_Planet_(Map_Invocation_World(lua_state), proxy->colony_id) == proxy->planet_id &&
                Planet_Generation_(lua_state, proxy->planet_id) == proxy->planet_generation;
            if (strcmp(key, "valid") == 0) {
                lua_pushboolean(lua_state, valid);
                return 1;
            }
            if (!valid || !Game_State_Access_Allowed()) return luaL_error(lua_state, "expired colony reference");
            const auto& colony = Map_Invocation_World(lua_state).colonies.at(proxy->colony_id);
            if (strcmp(key, "kind") == 0)
                lua_pushliteral(lua_state, "colony");
            else if (strcmp(key, "id") == 0)
                lua_pushinteger(lua_state, proxy->colony_id.id);
            else if (strcmp(key, "planet") == 0)
                Push_Planet(lua_state, proxy->planet_id);
            else if (strcmp(key, "owner") == 0)
                Push_Player(lua_state, colony.owner);
            else if (strcmp(key, "is_outpost") == 0)
                lua_pushboolean(lua_state, colony.outpost_flag);
            else if (strcmp(key, "population") == 0)
                lua_pushinteger(lua_state, colony.n_pops);
            else if (strcmp(key, "morale") == 0)
                lua_pushinteger(lua_state, colony.morale);
            else if (strcmp(key, "pollution") == 0)
                lua_pushinteger(lua_state, colony.pollution);
            else if (strcmp(key, "food2_per_farmer") == 0)
                lua_pushinteger(lua_state, colony.food2_per_farmer);
            else if (strcmp(key, "industry_per_worker") == 0)
                lua_pushinteger(lua_state, colony.industry_per_worker);
            else if (strcmp(key, "research_per_scientist") == 0)
                lua_pushinteger(lua_state, colony.research_per_scientist);
            else if (strcmp(key, "industry") == 0)
                lua_pushinteger(lua_state, colony.production[ECON_INDUSTRY]);
            else if (strcmp(key, "industry_upkeep") == 0)
                lua_pushinteger(lua_state, colony.maintenance[ECON_INDUSTRY]);
            else if (strcmp(key, "production_spent") == 0)
                lua_pushinteger(lua_state, colony.production_spent);
            else if (strcmp(key, "auto_building") == 0)
                lua_pushboolean(lua_state, colony.auto_building);
            else if (strcmp(key, "bought_outright") == 0)
                lua_pushinteger(lua_state, colony.bought_outright);
            else if (strcmp(key, "occupation_points") == 0)
                lua_pushinteger(lua_state, colony.occupation_points);
            else
                lua_pushnil(lua_state);
            return 1;
        }

        int Colony_Equal_(lua_State* lua_state) {
            const auto* left = static_cast<s_colony_proxy*>(luaL_testudata(lua_state, 1, COLONY_METATABLE_));
            const auto* right = static_cast<s_colony_proxy*>(luaL_testudata(lua_state, 2, COLONY_METATABLE_));
            lua_pushboolean(lua_state,
                left != nullptr && right != nullptr && left->colony_id == right->colony_id &&
                    left->planet_id == right->planet_id &&
                    left->topology_generation == right->topology_generation &&
                    left->planet_generation == right->planet_generation);
            return 1;
        }

        int Colony_Collection_Get_(lua_State* lua_state) {
            luaL_checkudata(lua_state, 1, COLONY_COLLECTION_METATABLE_);
            if (!Game_State_Access_Allowed()) return luaL_error(lua_state, "game state is unavailable outside a callback");
            const auto id = luaL_checkinteger(lua_state, 2);
            if (id < 0 || id >= UINT32_MAX)
                lua_pushnil(lua_state);
            else
                Push_Colony(lua_state, id_colony{static_cast<uint32_t>(id)});
            return 1;
        }

        int Colony_Collection_All_(lua_State* lua_state) {
            luaL_checkudata(lua_state, 1, COLONY_COLLECTION_METATABLE_);
            const auto& world = Map_Invocation_World(lua_state);
            if (!Game_State_Access_Allowed() || world.colonies.size() > MAX_COLONIES) {
                return luaL_error(lua_state, "native colony collection is unavailable");
            }
            lua_createtable(lua_state, static_cast<int>(world.colonies.size()), 0);
            int index = 1;
            for (const auto& [id, colony] : ::game::Colonies_In_Slot_Order(world)) {
                if (Push_Colony(lua_state, id))
                    lua_rawseti(lua_state, -2, index++);
                else
                    lua_pop(lua_state, 1);
            }
            return 1;
        }

        int Planet_Index_(lua_State* lua_state) {
            const auto* proxy = static_cast<s_planet_proxy*>(
                luaL_checkudata(lua_state, 1, PLANET_METATABLE_));
            const char* key = luaL_checkstring(lua_state, 2);
            if (strcmp(key, "kind") == 0) {
                lua_pushliteral(lua_state, "planet");
                return 1;
            }
            if (strcmp(key, "id") == 0) {
                lua_pushinteger(lua_state, proxy->planet_id.id);
                return 1;
            }
            if (strcmp(key, "valid") == 0) {
                lua_pushboolean(lua_state, Valid_Planet_(lua_state, proxy));
                return 1;
            }
            Check_Planet_(lua_state, 1);
            const s_planet_data& planet = *Resolve_Planet_Record_(Map_Invocation_World(lua_state), proxy->planet_id);
            if (strcmp(key, "system") == 0) {
                Push_System(lua_state, proxy->system_key);
            } else if (strcmp(key, "colony") == 0) {
                Push_Colony(lua_state, planet.colony_id);
            } else if (strcmp(key, "orbit") == 0) {
                lua_pushinteger(lua_state, planet.orbit);
            } else if (strcmp(key, "planet_type") == 0) {
                lua_pushinteger(lua_state, planet.planet_type);
            } else if (strcmp(key, "size") == 0) {
                lua_pushinteger(lua_state, planet.size);
            } else if (strcmp(key, "gravity") == 0) {
                lua_pushinteger(lua_state, planet.gravity_class);
            } else if (strcmp(key, "climate") == 0) {
                lua_pushinteger(lua_state, planet.climate);
            } else if (strcmp(key, "minerals") == 0) {
                lua_pushinteger(lua_state, planet.mineral_class);
            } else if (strcmp(key, "special") == 0) {
                lua_pushinteger(lua_state, planet.planet_special);
            } else if (strcmp(key, "set_special") == 0) {
                lua_pushcfunction(lua_state, Planet_Set_Special_);
            } else if (strcmp(key, "set_orbit") == 0) {
                lua_pushcfunction(lua_state, Planet_Set_Orbit_Method_);
            } else if (strcmp(key, "delete") == 0) {
                lua_pushcfunction(lua_state, Planet_Delete_Method_);
            } else {
                lua_pushnil(lua_state);
            }
            return 1;
        }

        int Planet_Equal_(lua_State* lua_state) {
            const auto* left = static_cast<s_planet_proxy*>(
                luaL_testudata(lua_state, 1, PLANET_METATABLE_));
            const auto* right = static_cast<s_planet_proxy*>(
                luaL_testudata(lua_state, 2, PLANET_METATABLE_));
            lua_pushboolean(lua_state,
                left != nullptr && right != nullptr &&
                    left->planet_id == right->planet_id &&
                    left->system_key == right->system_key &&
                    left->orbit == right->orbit &&
                    left->topology_generation ==
                        right->topology_generation &&
                    left->slot_generation == right->slot_generation);
            return 1;
        }

        bool Set_System_Name_(s_star_data* system, const char* text, std::size_t length) {
            std::string encoded;
            if (length == 0 || length > 3 * (sizeof(system->name) - 1) ||
                !config::Encode_Utf8_To_Cp850(text, length, &encoded) ||
                encoded.size() >= sizeof(system->name)) {
                return false;
            }
            for (unsigned char byte : encoded) {
                if (byte < 32 || byte == 127) return false;
            }
            memset(system->name, 0, sizeof(system->name));
            memcpy(system->name, encoded.data(), encoded.size());
            return true;
        }

        int System_Index_(lua_State* lua_state) {
            const auto* proxy = static_cast<s_system_proxy*>(
                luaL_checkudata(lua_state, 1, SYSTEM_METATABLE_));
            const char* key = luaL_checkstring(lua_state, 2);
            if (strcmp(key, "kind") == 0) {
                lua_pushliteral(lua_state, "system");
                return 1;
            }
            if (strcmp(key, "id") == 0) {
                lua_pushinteger(lua_state, proxy->key.id);
                return 1;
            }
            if (strcmp(key, "valid") == 0) {
                lua_pushboolean(lua_state,
                    proxy->topology_generation == Invocation_Topology(lua_state).epoch && Valid_System_(Map_Invocation_World(lua_state), proxy->key));
                return 1;
            }
            Check_System_(lua_state, 1);
            const s_star_data& system = Map_Invocation_World(lua_state).stars.at(proxy->key);
            if (strcmp(key, "name") == 0) {
                Push_Game_Text(lua_state, system.name, sizeof(system.name));
            } else if (strcmp(key, "sg_mask") == 0) {
                lua_pushinteger(lua_state, system.has_stargate.To_Byte());
            } else if (strcmp(key, "jg_mask") == 0) {
                lua_pushinteger(lua_state, system.has_jumpgate.To_Byte());
            } else if (strcmp(key, "in_nebula") == 0) {
                lua_pushboolean(lua_state, system.in_nebula != 0);
            } else if (strcmp(key, "x") == 0) {
                lua_pushinteger(lua_state, system.x);
            } else if (strcmp(key, "y") == 0) {
                lua_pushinteger(lua_state, system.y);
            } else if (strcmp(key, "spectral_class") == 0) {
                lua_pushinteger(lua_state, system.spectral_class);
            } else if (strcmp(key, "special") == 0) {
                lua_pushinteger(lua_state, system.system_special);
            } else if (strcmp(key, "size") == 0) {
                lua_pushinteger(lua_state, system.size);
            } else if (strcmp(key, "picture") == 0) {
                lua_pushinteger(lua_state, system.pict_type);
            } else if (strcmp(key, "visited") == 0) {
                lua_pushinteger(lua_state, system.visited.To_Byte());
            } else if (strcmp(key, "wormhole") == 0) {
                Push_System(lua_state, system.wormhole_star_id);
            } else if (strcmp(key, "planets") == 0) {
                auto* collection = static_cast<s_collection_proxy*>(
                    lua_newuserdatauv(
                        lua_state, sizeof(s_collection_proxy), 0));
                *collection = {
                    proxy->key,
                    proxy->topology_generation,
                };
                luaL_setmetatable(
                    lua_state, SYSTEM_PLANET_COLLECTION_METATABLE_);
            } else {
                lua_pushnil(lua_state);
            }
            return 1;
        }

        int System_New_Index_(lua_State* lua_state) {
            const s_system_proxy* proxy = Check_System_(lua_state, 1);
            if (!Galaxy_State_Mutation_Allowed()) {
                return luaL_error(lua_state,
                    "system mutation is available only during galaxy generation");
            }
            const char* key = luaL_checkstring(lua_state, 2);
            auto& world = Map_Invocation_World(lua_state);
            s_star_data& system = world.stars.at(proxy->key);
            if (strcmp(key, "name") == 0) {
                luaL_checktype(lua_state, 3, LUA_TSTRING);
                std::size_t length;
                const char* name = lua_tolstring(lua_state, 3, &length);
                if (!Set_System_Name_(&system, name, length)) {
                    return luaL_error(lua_state, "system name must be 1-14 printable CP850 characters");
                }
                return 0;
            }
            if (strcmp(key, "size") == 0 || strcmp(key, "picture") == 0) {
                const lua_Integer value = lua_tointeger(lua_state, 3);
                if (!lua_isinteger(lua_state, 3) || value < 0 || value > 2) {
                    return luaL_error(lua_state, "system %s must be an integer from 0 to 2", key);
                }
                if (strcmp(key, "size") == 0) {
                    system.size = static_cast<std::int8_t>(value);
                } else {
                    system.pict_type = static_cast<std::int8_t>(value);
                }
                return 0;
            }
            const lua_Integer value = luaL_checkinteger(lua_state, 3);
            if (strcmp(key, "x") == 0 || strcmp(key, "y") == 0) {
                const std::int16_t maximum = strcmp(key, "x") == 0
                    ? world.geometry.max_x
                    : world.geometry.max_y;
                if (value < 0 || value >= maximum) {
                    return luaL_error(lua_state,
                        "system coordinate is outside the map");
                }
                if (strcmp(key, "x") == 0) {
                    system.x = static_cast<std::int16_t>(value);
                } else {
                    system.y = static_cast<std::int16_t>(value);
                }
                return 0;
            }
            if (strcmp(key, "spectral_class") == 0) {
                if (value < STAR_CLASS_B || value > STAR_CLASS_BLACK_HOLE) {
                    return luaL_error(lua_state,
                        "system spectral class is outside its domain");
                }
                system.spectral_class = static_cast<std::int8_t>(value);
                return 0;
            }
            if (strcmp(key, "special") == 0) {
                if (value < SYSTEM_SPECIAL_NO_SPECIAL ||
                    value >= SYSTEM_SPECIAL_COUNT) {
                    return luaL_error(lua_state,
                        "system special is outside its domain");
                }
                for (const auto planet_id : System_Orbits_(world, proxy->key)) {
                    if (planet_id == NO_PLANET) continue;
                    const auto* planet = Resolve_Planet_Record_(world, planet_id);
                    if (!planet || (planet->planet_special != SYSTEM_SPECIAL_NO_SPECIAL &&
                        planet->planet_special != value)) {
                        return luaL_error(lua_state,
                            "system special conflicts with a planet special");
                    }
                }
                system.system_special = static_cast<std::int8_t>(value);
                return 0;
            }
            if (strcmp(key, "visited") == 0 || strcmp(key, "sg_mask") == 0 || strcmp(key, "jg_mask") == 0) {
                if (value < 0 || value > UINT8_MAX) {
                    return luaL_error(lua_state,
                        "system %s mask is outside its domain",
                        key);
                }
                if (strcmp(key, "sg_mask") == 0) {
                    system.has_stargate = ::game::player_bitmap::From_Byte(static_cast<std::uint8_t>(value));
                } else if (strcmp(key, "jg_mask") == 0) {
                    system.has_jumpgate = ::game::player_bitmap::From_Byte(static_cast<std::uint8_t>(value));
                } else {
                    system.visited = ::game::player_bitmap::From_Byte(static_cast<std::uint8_t>(value));
                }
                return 0;
            }
            return luaL_error(lua_state, "immutable Lua game object");
        }

        int System_Set_Wormhole_Method_(lua_State* lua_state) {
            const s_system_proxy* proxy = Check_System_(lua_state, 1);
            if (!Galaxy_State_Mutation_Allowed()) {
                return luaL_error(lua_state,
                    "wormhole mutation is available only during galaxy generation");
            }
            id_star destination_id = NO_STAR;
            if (!lua_isnoneornil(lua_state, 2) &&
                (!Read_System(lua_state, 2, &destination_id) ||
                    destination_id == proxy->key)) {
                return luaL_error(lua_state,
                    "invalid wormhole destination system");
            }
            auto& stars = Map_Invocation_World(lua_state).stars;
            s_star_data& source = stars.at(proxy->key);
            if (const auto exit = stars.find(source.wormhole_star_id); exit != stars.end()) {
                exit->second.wormhole_star_id = NO_STAR;
            }
            source.wormhole_star_id = destination_id;
            if (destination_id == NO_STAR) return 0;
            s_star_data& destination = stars.at(destination_id);
            if (const auto exit = stars.find(destination.wormhole_star_id); exit != stars.end()) {
                exit->second.wormhole_star_id = NO_STAR;
            }
            destination.wormhole_star_id = proxy->key;
            return 0;
        }

        int System_Delete_Method_(lua_State* lua_state) {
            const s_system_proxy* proxy = Check_System_(lua_state, 1);
            if (!Galaxy_State_Mutation_Allowed()) {
                return luaL_error(lua_state,
                    "system deletion is available only during galaxy generation");
            }
            auto& world = Map_Invocation_World(lua_state);
            const auto system_id = Star_Row(world, proxy->key);
            for (std::int16_t player_id = 0;
                 player_id < world.player_count;
                 ++player_id) {
                std::int16_t home_system = -1;
                if (!Resolve_Planet_System(world,
                        world.players[player_id].home_planet_id,
                        &home_system) ||
                    home_system == system_id) {
                    return luaL_error(lua_state,
                        "player home system cannot be deleted");
                }
            }
            const auto orbits = System_Orbits_(world, proxy->key);
            for (auto it = orbits.rbegin(); it != orbits.rend(); ++it) {
                if (*it != NO_PLANET && !Delete_Planet_(world, *it)) {
                    return luaL_error(lua_state,
                        "system with a colony cannot be deleted");
                }
            }
            s_star_data& removed = world.stars.at(proxy->key);
            if (const auto exit = world.stars.find(removed.wormhole_star_id); exit != world.stars.end()) {
                exit->second.wormhole_star_id = NO_STAR;
            }
            for (std::int16_t ship_id = 0;
                 ship_id < static_cast<int16_t>(world.ship_slots.size());
                 ++ship_id) {
                if (world.ship_slots[ship_id] == ::game::NO_SHIP) continue;
                const auto location = ship_slots::At(world, ship_id).position.Get();
                if (location.kind == e_ship_location::at_star && location.target == e_ship_target::star && location.star_id == proxy->key) {
                    const auto officer_id = ship_slots::At(world, ship_id).officer_id;
                    if (officer_id.id < MAX_LEADERS) {
                        auto& leader = world.leaders.at(officer_id.id);
                        leader.status = 0;
                        leader.Clear_Location();
                    }
                    entity_allocation::Retire_Ship(world, ship_slots::At(world, ship_id));
                    ship_slots::At(world, ship_id).position.Set(NO_SHIP_LOCATION);
                    ship_slots::At(world, ship_id).officer_id = ::game::NO_LEADER;
                    if (!Advance_Ship_Generation(world, ship_id)) {
                        return luaL_error(lua_state,
                            "unable to expire deleted ship identity");
                    }
                }
            }
            for (auto& leader : world.leaders) {
                if (leader.status == 5 && Leader_Assignment_Row(world, leader) == system_id) {
                    leader.status = -1;
                    leader.Clear_Location();
                } else if (leader.status == 1 && leader.type == LEADER_TYPE_COLONY && Leader_Assignment_Row(world, leader) == system_id) {
                    leader.status = 0;
                    leader.Clear_Location();
                }
            }
            removed = {.id = proxy->key};
            removed.spectral_class = -1;
            return 0;
        }

        int System_Method_Index_(lua_State* lua_state) {
            const auto* proxy = static_cast<s_system_proxy*>(
                luaL_checkudata(lua_state, 1, SYSTEM_METATABLE_));
            const char* key = luaL_checkstring(lua_state, 2);
            if (strcmp(key, "set_wormhole") == 0) {
                lua_pushcfunction(lua_state, System_Set_Wormhole_Method_);
                return 1;
            }
            if (strcmp(key, "delete") == 0) {
                lua_pushcfunction(lua_state, System_Delete_Method_);
                return 1;
            }
            return System_Index_(lua_state);
        }

        int System_Equal_(lua_State* lua_state) {
            const auto* left = static_cast<s_system_proxy*>(
                luaL_testudata(lua_state, 1, SYSTEM_METATABLE_));
            const auto* right = static_cast<s_system_proxy*>(
                luaL_testudata(lua_state, 2, SYSTEM_METATABLE_));
            lua_pushboolean(lua_state,
                left != nullptr && right != nullptr &&
                    left->key == right->key &&
                    left->topology_generation == right->topology_generation);
            return 1;
        }

        int Planet_Collection_Copy_(lua_State* lua_state) {
            luaL_checkudata(lua_state, 1, PLANET_COLLECTION_METATABLE_);
            if (!Galaxy_State_Mutation_Allowed()) {
                return luaL_error(lua_state,
                    "planet creation is available only during galaxy generation");
            }
            id_planet source_id{};
            id_star system_id = NO_STAR;
            const lua_Integer orbit = luaL_checkinteger(lua_state, 4);
            if (!Read_Planet(lua_state, 2, &source_id) ||
                !Read_System(lua_state, 3, &system_id) || orbit < 0 ||
                orbit >= 5) {
                return luaL_error(lua_state,
                    "invalid planet copy source or destination");
            }
            auto& world = Map_Invocation_World(lua_state);
            if (System_Orbits_(world, system_id)[orbit] != NO_PLANET) {
                return luaL_error(lua_state,
                    "planet capacity exceeded or destination orbit is occupied");
            }
            s_planet_data copy = *Resolve_Planet_Record_(world, source_id);
            copy.star_id = system_id;
            copy.orbit = static_cast<std::int8_t>(orbit);
            copy.colony_id = NO_COLONY;
            const auto id = Create_Planet(world, copy, true);
            if (!id) return luaL_error(lua_state, "planet capacity exceeded");
            world.stars.at(system_id).orbit_planet_ids[orbit] = *id;
            Push_Planet(lua_state, *id);
            return 1;
        }

        int Planet_Collection_Get_(lua_State* lua_state) {
            luaL_checkudata(lua_state, 1, PLANET_COLLECTION_METATABLE_);
            if (!Game_State_Access_Allowed()) {
                return luaL_error(lua_state,
                    "game state is unavailable outside a callback");
            }
            const lua_Integer planet_id = luaL_checkinteger(lua_state, 2);
            if (planet_id < 0 || planet_id > UINT32_MAX) {
                lua_pushnil(lua_state);
            } else {
                Push_Planet(
                    lua_state, id_planet{static_cast<uint32_t>(planet_id)});
            }
            return 1;
        }

        int System_Collection_Copy_(lua_State* lua_state) {
            luaL_checkudata(lua_state, 1, SYSTEM_COLLECTION_METATABLE_);
            if (!Galaxy_State_Mutation_Allowed()) {
                return luaL_error(lua_state,
                    "system creation is available only during galaxy generation");
            }
            id_star source_id = NO_STAR;
            if (!Read_System(lua_state, 2, &source_id)) {
                return luaL_error(lua_state,
                    "invalid system copy source or system capacity exceeded");
            }
            int16_t system_id = 0;
            auto& world = Map_Invocation_World(lua_state);
            while (system_id < std::ssize(world.stars) &&
                Valid_System_(world, Star_Key_At_Row(world, system_id))) ++system_id;
            std::optional<id_star> created;
            if (system_id < std::ssize(world.stars)) {
                created = Replace_Draft_Star(world, system_id);
            } else if (std::ssize(world.stars) < MAX_STARS) {
                created = Create_Star(world);
            }
            if (!created) return luaL_error(lua_state, "system capacity exceeded or identity allocation failed");
            s_star_data& system = world.stars.at(*created);
            const s_star_data source = world.stars.at(source_id);
            char name[sizeof(system.name)] = {};
            const auto* generation = Runtime_Galaxy_Generation(lua_state);
            if (!generation || !MAPGEN::Copy_Generated_Star_Name(*generation, system_id, name, sizeof(name))) {
                return luaL_error(lua_state,
                    "generated star names are unavailable for system copy");
            }
            system = {.id = *created};
            memcpy(system.name, name, sizeof(name));
            system.x = source.x;
            system.y = source.y;
            system.size = source.size;
            system.pict_type = source.pict_type;
            system.spectral_class = source.spectral_class;
            system.system_special = source.system_special;
            system.visited = source.visited;
            system.owner = factions::From_Legacy(-1);
            system.wormhole_star_id = NO_STAR;
            system.next_wfi_in_list = NO_STAR;
            memset(system.last_planet_selected,
                0xff,
                sizeof(system.last_planet_selected));
            for (auto& link : system.orbit_planet_ids) link = NO_PLANET;
            std::ranges::fill(system.officer_id, ::game::NO_LEADER);
            memset(system.relocate_ship_to,
                0xff,
                sizeof(system.relocate_ship_to));
            std::ranges::fill(system.surrender_to, ::game::star_surrender_order::None());
            Push_System(lua_state, *created);
            return 1;
        }

        int Planet_Collection_All_(lua_State* lua_state) {
            luaL_checkudata(lua_state, 1, PLANET_COLLECTION_METATABLE_);
            if (!Game_State_Access_Allowed()) {
                return luaL_error(lua_state,
                    "game state is unavailable outside a callback");
            }
            const auto& order = Map_Invocation_World(lua_state).planet_order;
            if (order.size() > MAX_PLANETS) return luaL_error(lua_state, "native planet collection is unavailable");
            lua_createtable(lua_state, static_cast<int>(order.size()), 0);
            lua_Integer position = 1;
            for (const auto id : order) {
                if (Push_Planet(lua_state, id)) lua_rawseti(lua_state, -2, position++);
                else lua_pop(lua_state, 1);
            }
            return 1;
        }

        int System_Collection_Get_(lua_State* lua_state) {
            luaL_checkudata(lua_state, 1, SYSTEM_COLLECTION_METATABLE_);
            if (!Game_State_Access_Allowed()) {
                return luaL_error(lua_state,
                    "game state is unavailable outside a callback");
            }
            const lua_Integer system_id = luaL_checkinteger(lua_state, 2);
            if (system_id < 0 || system_id >= UINT32_MAX) {
                lua_pushnil(lua_state);
            } else {
                Push_System(lua_state, id_star{static_cast<uint32_t>(system_id)});
            }
            return 1;
        }

        int System_Collection_All_(lua_State* lua_state) {
            luaL_checkudata(lua_state, 1, SYSTEM_COLLECTION_METATABLE_);
            if (!Game_State_Access_Allowed()) {
                return luaL_error(lua_state,
                    "game state is unavailable outside a callback");
            }
            const auto& world = Map_Invocation_World(lua_state);
            if (world.stars.size() > MAX_STARS) {
                return luaL_error(lua_state,
                    "native system collection is unavailable");
            }
            lua_createtable(lua_state, std::ssize(world.stars), 0);
            lua_Integer sequence_index = 1;
            for (const auto system : world.star_order) {
                Push_System(lua_state, system);
                if (!lua_isnil(lua_state, -1)) {
                    lua_rawseti(lua_state, -2, sequence_index++);
                } else {
                    lua_pop(lua_state, 1);
                }
            }
            return 1;
        }

        int System_Planet_Collection_All_(lua_State* lua_state) {
            const auto& world = Map_Invocation_World(lua_state);
            const auto* collection = static_cast<s_collection_proxy*>(
                luaL_checkudata(
                    lua_state, 1, SYSTEM_PLANET_COLLECTION_METATABLE_));
            if (!Game_State_Access_Allowed() ||
                collection->topology_generation != Invocation_Topology(lua_state).epoch ||
                !Valid_System_(world, collection->system_key)) {
                return luaL_error(lua_state,
                    "expired system planet collection");
            }
            lua_createtable(lua_state, 5, 0);
            lua_Integer sequence_index = 1;
            for (const auto planet_id : System_Orbits_(world, collection->system_key)) {
                if (planet_id == NO_PLANET) {
                    continue;
                }
                Push_Planet(lua_state, planet_id);
                if (!lua_isnil(lua_state, -1)) {
                    lua_rawseti(lua_state, -2, sequence_index++);
                } else {
                    lua_pop(lua_state, 1);
                }
            }
            return 1;
        }

        int Collection_Index_(lua_State* lua_state) {
            const char* key = luaL_checkstring(lua_state, 2);
            if (luaL_testudata(lua_state, 1, COLONY_COLLECTION_METATABLE_)) {
                if (strcmp(key, "get") == 0)
                    lua_pushcfunction(lua_state, Colony_Collection_Get_);
                else if (strcmp(key, "all") == 0)
                    lua_pushcfunction(lua_state, Colony_Collection_All_);
                else
                    lua_pushnil(lua_state);
                return 1;
            }
            if (luaL_testudata(
                    lua_state, 1, PLANET_COLLECTION_METATABLE_) != nullptr) {
                if (strcmp(key, "get") == 0) {
                    lua_pushcfunction(lua_state, Planet_Collection_Get_);
                    return 1;
                }
                if (strcmp(key, "all") == 0) {
                    lua_pushcfunction(lua_state, Planet_Collection_All_);
                    return 1;
                }
                if (strcmp(key, "copy") == 0) {
                    lua_pushcfunction(lua_state, Planet_Collection_Copy_);
                    return 1;
                }
            } else if (luaL_testudata(
                           lua_state,
                           1,
                           SYSTEM_COLLECTION_METATABLE_) != nullptr) {
                if (strcmp(key, "get") == 0) {
                    lua_pushcfunction(lua_state, System_Collection_Get_);
                    return 1;
                }
                if (strcmp(key, "all") == 0) {
                    lua_pushcfunction(lua_state, System_Collection_All_);
                    return 1;
                }
                if (strcmp(key, "copy") == 0) {
                    lua_pushcfunction(lua_state, System_Collection_Copy_);
                    return 1;
                }
            } else {
                luaL_checkudata(
                    lua_state, 1, SYSTEM_PLANET_COLLECTION_METATABLE_);
                if (strcmp(key, "all") == 0) {
                    lua_pushcfunction(
                        lua_state, System_Planet_Collection_All_);
                    return 1;
                }
            }
            lua_pushnil(lua_state);
            return 1;
        }

        void Create_Metatable_(lua_State* lua_state,
            const char* name,
            lua_CFunction index,
            lua_CFunction equal = nullptr,
            lua_CFunction new_index = Immutable_New_Index_) {
            if (luaL_newmetatable(lua_state, name) != 0) {
                lua_pushcfunction(lua_state, index);
                lua_setfield(lua_state, -2, "__index");
                lua_pushcfunction(lua_state, new_index);
                lua_setfield(lua_state, -2, "__newindex");
                if (equal != nullptr) {
                    lua_pushcfunction(lua_state, equal);
                    lua_setfield(lua_state, -2, "__eq");
                }
                lua_pushliteral(lua_state, "locked");
                lua_setfield(lua_state, -2, "__metatable");
            }
            lua_pop(lua_state, 1);
        }

    } // namespace

    void Create_Planet_System_Metatables(lua_State* lua_state) {
        Create_Metatable_(lua_state, COLONY_METATABLE_, Colony_Index_, Colony_Equal_);
        Create_Metatable_(lua_state, COLONY_COLLECTION_METATABLE_, Collection_Index_);
        Create_Metatable_(
            lua_state, PLANET_METATABLE_, Planet_Index_, Planet_Equal_, Planet_New_Index_);
        Create_Metatable_(
            lua_state,
            SYSTEM_METATABLE_,
            System_Method_Index_,
            System_Equal_,
            System_New_Index_);
        Create_Metatable_(
            lua_state, PLANET_COLLECTION_METATABLE_, Collection_Index_);
        Create_Metatable_(
            lua_state, SYSTEM_COLLECTION_METATABLE_, Collection_Index_);
        Create_Metatable_(lua_state,
            SYSTEM_PLANET_COLLECTION_METATABLE_,
            Collection_Index_);
    }

    uint64_t Reserve_Topology_Generation() {
        return ++last_topology_epoch;
    }

    s_topology_identity& Invocation_Topology(lua_State* lua_state) {
        auto* topology = Runtime_Topology(lua_state);
        return topology ? *topology : live_topology;
    }

    void Advance_Topology_Generation() {
        live_topology = {.epoch = Reserve_Topology_Generation()};
    }

    std::uint64_t Topology_Generation() {
        return live_topology.epoch;
    }

    void Restore_Topology_Generation(std::uint64_t generation) {
        live_topology = {.epoch = generation == 0 ? 1 : generation};
    }

    void Push_Colony_Collection(lua_State* lua_state) {
        lua_newuserdatauv(lua_state, 0, 0);
        luaL_setmetatable(lua_state, COLONY_COLLECTION_METATABLE_);
    }

    bool Push_Colony(lua_State* lua_state, id_colony colony_id) {
        const auto planet = Colony_Planet_(Map_Invocation_World(lua_state), colony_id);
        if (planet == NO_PLANET) {
            lua_pushnil(lua_state);
            return false;
        }
        auto* proxy = static_cast<s_colony_proxy*>(lua_newuserdatauv(lua_state, sizeof(s_colony_proxy), 0));
        *proxy = {colony_id, planet, Invocation_Topology(lua_state).epoch, Planet_Generation_(lua_state, planet)};
        luaL_setmetatable(lua_state, COLONY_METATABLE_);
        return true;
    }

    void Push_Planet_Collection(lua_State* lua_state) {
        auto* collection = static_cast<s_collection_proxy*>(
            lua_newuserdatauv(lua_state, sizeof(s_collection_proxy), 0));
        *collection = {};
        luaL_setmetatable(lua_state, PLANET_COLLECTION_METATABLE_);
    }

    void Push_System_Collection(lua_State* lua_state) {
        auto* collection = static_cast<s_collection_proxy*>(
            lua_newuserdatauv(lua_state, sizeof(s_collection_proxy), 0));
        *collection = {};
        luaL_setmetatable(lua_state, SYSTEM_COLLECTION_METATABLE_);
    }

    bool Push_Planet(lua_State* lua_state, id_planet planet_id) {
        const auto& world = Map_Invocation_World(lua_state);
        std::int16_t system_id = -1;
        if (!Resolve_Planet_System(world, planet_id, &system_id)) {
            lua_pushnil(lua_state);
            return false;
        }
        const s_planet_data& planet = *Resolve_Planet_Record_(world, planet_id);
        auto* proxy = static_cast<s_planet_proxy*>(
            lua_newuserdatauv(lua_state, sizeof(s_planet_proxy), 0));
        *proxy = {
            planet_id,
            planet.star_id,
            planet.orbit,
            Invocation_Topology(lua_state).epoch,
            Planet_Generation_(lua_state, planet_id),
        };
        luaL_setmetatable(lua_state, PLANET_METATABLE_);
        return true;
    }

    bool Read_Planet(lua_State* lua_state,
        int index,
        id_planet* planet_id, const s_planet_data** record) {
        const auto* proxy = static_cast<s_planet_proxy*>(
            luaL_testudata(lua_state, index, PLANET_METATABLE_));
        const auto& world = Map_Invocation_World(lua_state);
        if (!Valid_Planet_(lua_state, proxy) || planet_id == nullptr) {
            return false;
        }
        *planet_id = proxy->planet_id;
        if (record) *record = Resolve_Planet_Record_(world, *planet_id);
        return true;
    }

    bool Read_System(lua_State* lua_state, int index, id_star* system_id) {
        const auto* proxy = static_cast<s_system_proxy*>(
            luaL_testudata(lua_state, index, SYSTEM_METATABLE_));
        if (proxy == nullptr ||
            proxy->topology_generation != Invocation_Topology(lua_state).epoch ||
            !Valid_System_(Map_Invocation_World(lua_state), proxy->key) || system_id == nullptr) {
            return false;
        }
        *system_id = proxy->key;
        return true;
    }

    bool Read_System(lua_State* lua_state, int index, std::int16_t* system_id) {
        id_star key;
        if (!system_id || !Read_System(lua_state, index, &key)) return false;
        *system_id = Star_Row(Map_Invocation_World(lua_state), key);
        return *system_id >= 0;
    }

    bool Push_System(lua_State* lua_state, std::int16_t system_id) {
        return Push_System(lua_state, Star_Key_At_Row(Map_Invocation_World(lua_state), system_id));
    }

    bool Push_System(lua_State* lua_state, id_star system_id) {
        if (!Valid_System_(Map_Invocation_World(lua_state), system_id)) {
            lua_pushnil(lua_state);
            return false;
        }
        auto* proxy = static_cast<s_system_proxy*>(
            lua_newuserdatauv(lua_state, sizeof(s_system_proxy), 0));
        *proxy = {system_id, Invocation_Topology(lua_state).epoch};
        luaL_setmetatable(lua_state, SYSTEM_METATABLE_);
        return true;
    }

    s_game_state& Map_Invocation_World(lua_State* lua_state) {
        if (auto* world = Runtime_Map_World(lua_state)) return *world;
        luaL_error(lua_state, "game world is unavailable in this invocation");
        std::abort();
    }

    bool Resolve_Planet_System(const s_game_state& world, id_planet planet_id, std::int16_t* system_id) {
        const auto* planet = Resolve_Planet_Record_(world, planet_id);
        if (!system_id || !planet || !Valid_Planet_Identity_(world, planet_id, *planet, planet->star_id, planet->orbit)) {
            return false;
        }
        *system_id = Star_Row(world, planet->star_id);
        return true;
    }

} // namespace orion2re::lua::game::internal
