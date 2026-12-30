#pragma once
#include <span>
#include <string_view>
#include "consts.h"
#include "mapgen.h"
#include "ships.h"

namespace MAPGEN { struct s_generation_rolls; struct s_layout_parameters; struct s_map_generation; }
namespace SHIPS { struct s_nonplayer_placement; }

namespace INITGAME {
    struct s_start {
        uint8_t population;
        uint8_t marines;
        uint32_t money;
    };

    struct s_tech_start {
        int32_t money;
    };

    extern s_start start;
    extern s_tech_start tech_start[4];

    /** Sets baseline game, audio, and UI settings, then writes them to disk. */
    void Set_Default_Game_Settings();

    /** Clears the global ship array and restores per-slot sentinel defaults. */
    void Init_Ships_Array(game::s_game_state& world);

    /** Clears the global colony array and restores per-slot sentinel defaults. */
    void Init_Colonies_Array(game::s_game_state& world);

    /** Loads leader data and refreshes randomized and derived leader fields. */
    void __cdecl Init_Leaders(game::s_game_state& state);

    /** Initializes player records, including race traits, colors, names, and starting tech state. */
    void Init_Players(game::s_game& owner);

    /** Repairs setup preferences without rolling Random; fallback counts must be fixed. */
    int16_t Normalize_New_Game_Player_Count(
        int16_t requested_player_count,
        int16_t fallback_player_count);

    /** Resolves the Random setup marker after human player slots are known. */
    int16_t Resolve_New_Game_Player_Count(
        int16_t requested_player_count,
        const s_player* players);

    /** Converts generated system-monster markers into ship instances on the map. */
    void Make_System_Monsters_Into_Ships(game::s_game_state& state, MAPGEN::s_generation_rolls& rolls,
        bool allow_monsters, const SHIPS::s_nonplayer_placement& placement);

    // Seed encounters and leaders after native home/start placement, before Lua galaxy publication.
    void Seed_Galaxy_Encounters(game::s_game_state& state, std::span<const int16_t> food_worlds,
        MAPGEN::s_generation_rolls& rolls);

    // Initialize the native opening economy and fleets in a generated world with founded homeworlds.
    // Existing nebulas require their shared masks to be loaded.
    void Bootstrap_Generated_World(game::s_game_state& state);

    /**
     * Initializes a colony record and links it to the given planet and owner.
     * @param colony_idx Colony slot to populate.
     * @param planet_idx Planet that will host the colony.
     * @param player_num Owning player ID.
     */
    game::id_colony __cdecl Init_Colony(game::s_game_state& state, game::id_colony colony_id, game::id_planet planet_id, game::id_player owner);
    game::id_colony Init_Colony(game::s_game_state& state, game::id_colony colony_id, game::id_planet planet_id, game::id_player owner, bool reuse_first_hole);

    /** Resets colony auto-select history and computes the initial per-star selection state. */
    void Set_Initial_Colony_Auto_Selects(game::s_game_state& world);

    /**
     * Builds a new game state from the requested setup values.
     * @param game_difficulty Difficulty used during generation.
     * @param galaxy_size Requested galaxy size.
     * @param galaxy_age Requested galaxy age.
     * @param num_players Number of active players or the Random setup marker. Invalid requests fail before state changes.
     * @param strategic_combat_flag Strategic-combat setting for the new game.
     * @param starting_civilization_level Starting civilization level for the new game.
     */
    bool Init_New_Game(game::s_game& owner, int16_t game_difficulty, int16_t galaxy_size, int16_t galaxy_age, int16_t num_players, int16_t strategic_combat_flag, int16_t starting_civilization_level);

    /** Writes the current settings block to ORION2RE.SET. */
    void Write_Game_Settings();
} // namespace INITGAME
