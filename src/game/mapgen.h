#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>

struct s_planet_data;
struct s_star_data;
struct s_nebula;
namespace game { struct id_planet; struct id_star; struct s_game_state; }

namespace MAPGEN {
    struct s_generation_rolls {
        uint8_t marooned_heroes = 0;
        uint8_t wormholes = 0;
        uint8_t space_monsters = 0;
        bool companion_star = false;
    };

    struct s_map_generation {
        s_generation_rolls rolls;
        std::array<std::array<char, 15>, MAX_STARS> names{};
        bool names_ready = false;
    };

    struct s_layout_parameters {
        int16_t star_count;
        int16_t columns;
        int16_t rows;
        int16_t scale;
        int16_t star_width = 37;
        int16_t star_height = 37;
        int16_t name_width = 40;
        bool allow_monster_specials = true;
    };

    struct s_galaxy_preset {
        s_layout_parameters layout;
        int16_t width;
        int16_t height;
        int16_t maximum_display_scale;
        int16_t maximum_zoom;
        int16_t initial_zoom;
    };

    std::optional<s_galaxy_preset> Resolve_Galaxy_Preset(int16_t galaxy_size);

    // One native layout attempt using existing bounds, nebula records and prepared names.
    // If nebulas are present their shared mask assets must already be loaded.
    // On failure the draft may be partial; the caller can discard it or retry.
    bool Generate_Galaxy_Layout(game::s_game_state& state, s_map_generation& generation,
        const s_layout_parameters& parameters);

    // Bridge legacy live setup helpers and Lua callbacks to the new-game owner.
    class s_map_generation_scope {
        inline static s_map_generation* active = nullptr;
        s_map_generation* prior;

    public:
        explicit s_map_generation_scope(s_map_generation& generation) : prior(active) { active = &generation; }
        ~s_map_generation_scope() { active = prior; }
        s_map_generation_scope(const s_map_generation_scope&) = delete;
        s_map_generation_scope& operator=(const s_map_generation_scope&) = delete;
        static s_map_generation* Get() { return active; }
    };

    uint8_t Generate_Max_Farms(const s_planet_data& planet, const s_star_data& star);
    int8_t Generate_Orbit(const s_star_data& star);
    int8_t Generate_Mineral_Class(const s_star_data& star);
    int8_t Generate_Mineral_Class(game::s_game_state& state, const s_star_data& star);
    uint8_t Generate_Satellite_Type(const s_star_data& star, int8_t orbit, bool& companion_star);
    void Generate_Satellite(s_planet_data& planet, const s_star_data& star, bool food_planet, bool companion_star);
    void Set_Secondary_Planet_Data(s_planet_data& planet, const s_star_data& star);
    int16_t Get_Planet_Group(const s_planet_data& planet, const s_star_data& star, bool companion_star);
    int16_t Generate_Number_Of_Satellites(const s_star_data& star);
    int16_t Generate_Number_Of_Satellites(game::s_game_state& state, const s_star_data& star);
    void Black_Hole_Fix(game::s_game_state& state, int16_t galaxy_age, std::span<const s_nebula> nebulas);
    constexpr int32_t STAR_NAME_COUNT = 829;
    using s_star_vocabulary = std::array<std::array<char, 15>, STAR_NAME_COUNT>;

    struct s_nebula_extent { int16_t width; int16_t height; };

    // Prepare the bounds, shuffled names and optional nebulas before fitting a detached layout.
    // The extent is the type-zero base sprite size used by classic placement. The probe masks
    // must already be loaded when nebula generation is requested. Failure leaves the inputs intact.
    std::optional<s_galaxy_preset> Prepare_Native_Galaxy(game::s_game_state& state, s_map_generation& generation,
        const s_star_vocabulary& vocabulary, std::optional<s_nebula_extent> nebula_extent = std::nullopt);
    struct s_map_layout {
        uint8_t automatic;
        uint16_t width;
        uint16_t height;
        uint16_t star_spacing;
        uint16_t maximum_display_scale;
        uint16_t maximum_zoom_level;
        uint16_t initial_zoom_level;
    };

    struct s_planet_generation_config {
        uint8_t convert_toxic_to_radiated;
        uint8_t improve_ultra_poor_minerals;
        uint8_t normalize_low_gravity;
        uint8_t normalize_heavy_gravity;
        uint8_t upgrade_tiny_planets;
        uint8_t upgrade_small_planets;
    };

    struct s_home_system_config {
        uint8_t minimum_planets;
        uint8_t normalize_unoccupied_planets;
        uint8_t use_fixed_unoccupied_planets;
        uint8_t improve_fourth_unoccupied_planet;
        uint8_t improve_first_unoccupied_planet;
        uint8_t make_first_unoccupied_planet_huge;
        uint8_t make_first_unoccupied_planet_rich;
        uint8_t minimum_starting_planet_production;
        uint8_t huge_starting_planet;
        uint8_t rich_starting_planet;
        uint8_t ultra_rich_starting_planet;
    };

    struct s_special_generation_config {
        uint8_t generate_black_holes;
        uint8_t generate_wormholes;
        uint8_t generate_nebulas;
        uint8_t generate_splinter_colonies;
        uint8_t generate_orion;
        uint8_t artifacts_grant_technology;
        uint8_t replace_splinter_colonies_with_gems;
        uint8_t replace_natives_with_gold;
        uint8_t highlight_marooned_heroes;
        uint8_t remove_marooned_heroes;
    };

    struct s_monster_generation_config {
        uint8_t count;
        uint8_t terraform_guarded_natives;
        uint8_t recalculate_guarded_planet_gravity;
        uint8_t improve_guarded_planets;
        uint8_t natural_chance[GAME_DIFFICULTY_COUNT];
        uint8_t natural_count_cap;
    };

    struct s_nebula_count_config {
        uint8_t minimum;
        uint8_t maximum;
        uint8_t scale_with_star_count;
    };

    extern int16_t star_count_by_galaxy_size[GALAXY_SIZE_COUNT];
    extern int16_t& maximum_star_count;
    extern s_map_layout layout[GALAXY_SIZE_COUNT];
    extern s_planet_generation_config planet_generation_config;
    extern s_home_system_config home_system_config;
    extern s_special_generation_config special_generation_config;
    extern s_monster_generation_config monster_generation_config;
    extern int16_t planet_limit;
    extern uint8_t starting_reveal_radius;
    extern uint8_t star_visual_size_weight[3];
    extern s_nebula_count_config nebula_count[GALAXY_SIZE_COUNT];
    extern uint8_t satellite_orbit_weight[5][GALAXY_AGE_COUNT];
    extern int8_t environment_group[6][5];
    extern int8_t mineral_class[10][6];
    extern int8_t planet_gravity[MINERAL_RESOURCE_COUNT][PLANET_SIZE_COUNT];
    extern const char s_raceopt_lbx[12];
    extern const char s_starname_lbx[13];
    extern uint8_t MAPGEN_TRACE;

    void __cdecl Clear_Planets_In_Star_Structure();

    int16_t __cdecl Gas_Giants();

    int16_t __cdecl Home_Planet(game::id_planet planet_id);

    int8_t __cdecl Generate_Spectral_Class(int16_t star_type_index);
    int8_t Generate_Spectral_Class(game::s_game_state& state, int16_t galaxy_age);
    /** Generates an age-weighted spectral class that is not a black hole. */
    int8_t __cdecl Generate_Non_Black_Hole_Spectral_Class(int16_t star_type_index);
    int8_t Generate_Non_Black_Hole_Spectral_Class(game::s_game_state& state, int16_t galaxy_age);
    uint8_t __cdecl Generate_Food_Per_Farmer(const s_planet_data& planet, int16_t star_index);
    uint8_t Generate_Food_Per_Farmer(const s_planet_data& planet, const s_star_data& star);
    uint8_t __cdecl Generate_Max_Farms(const s_planet_data& planet, int16_t star_idx);
    int8_t __cdecl Generate_Orbit(int16_t star_id);
    uint8_t Generate_Satellite_Type(int16_t star_idx, int8_t orbit, bool& companion_star);
    void Generate_Satellite(s_planet_data& planet, int16_t star_idx, bool food_planet = false);
    void Generate_Satellite(game::s_game_state& state, s_planet_data& planet, game::id_star star, bool food_planet = false);
    uint8_t __cdecl Generate_Size();

    int8_t __cdecl Generate_Mineral_Class(int16_t star_index);

    int8_t __cdecl Get_Climate_Modifier(int8_t climate_index);

    int8_t __cdecl Generate_Gravity_Class(const s_planet_data& planet);

    int16_t __cdecl Get_Planet_Group(const s_planet_data& planet);

    void __cdecl Update_Planet_Group_Cache();

    int8_t Generate_Climate(int16_t planet_group, bool food_planet);

    /**
     * Generates a full galaxy map for the requested size, age, and nebula frequency.
     * @param gal_size Requested galaxy size preset.
     * @param gal_age Requested galaxy age preset.
     * @param nebula_freq Requested nebula frequency setting.
     */
    void Universe_Generation(s_map_generation& generation, uint8_t gal_size, uint8_t gal_age, int8_t nebula_freq);

    /** Shuffles the star-name index table in place. */
    void __cdecl Randomize_Star_Names(uint16_t* star_name_indices);
    void Randomize_Star_Names(game::s_game_state& state, uint16_t* star_name_indices);
    /** Saves the shuffled vocabulary before screen allocations are reused. */
    void Prepare_Generated_Star_Names(s_map_generation& generation, const void* name_table, const uint16_t* name_indices);

    /** Initializes map bounds and zoom settings for the current galaxy size. */
    void __cdecl Init_Main_Screen(uint8_t gal_size);

    void __cdecl Generate_Number_Of_Nebulas(int16_t galaxy_size, int16_t unused_nebula_freq);

    void __cdecl Generate_Nebulas();

    /** Copies a name from the current galaxy's shuffled vocabulary. */
    bool Copy_Generated_Star_Name(int16_t star_idx, char* name, size_t name_size);
    int16_t __cdecl Generate_Number_Of_Satellites(int16_t star_idx);
    void __cdecl Planet_Generation(int16_t star_idx);
    void Planet_Generation(game::s_game_state& state, game::id_star star);
    void Planet_Generation(game::s_game_state& state, game::id_star star, bool& companion_star);
    /** Assigns one generated special and updates the current generation's limits. */
    void Generate_Star_Special(game::s_game_state& state, int16_t star_idx, s_generation_rolls& rolls);
    // Populate one already laid-out, empty system. This does not assign homeworlds.
    void Populate_Planetary_System(game::s_game_state& state, int16_t row, s_generation_rolls& rolls,
        bool allow_monster_specials, void (*service)() = nullptr);
    /** Re-rolls black holes that overlap nebulae into habitable stars. */
    void Black_Hole_Fix(game::s_game_state& state, int16_t galaxy_age);

    /** Removes excess non-home, non-gas-giant planets until the map reaches the requested cap. */
    void Enforce_Planet_Max(int16_t max_planets, std::span<const int16_t> food_worlds);
    void Enforce_Planet_Max(game::s_game_state& state, int16_t max_planets, std::span<const int16_t> food_worlds);

    /** Applies the configured classic-galaxy threshold or the extended capacity. */
    void Enforce_Configured_Planet_Max(std::span<const int16_t> food_worlds);
    void Enforce_Configured_Planet_Max(game::s_game_state& state, std::span<const int16_t> food_worlds);

    void __cdecl Set_Black_Hole_Visited_Flags();
    void Set_Black_Hole_Visited_Flags(game::s_game_state& state);

    void Generate_Wormhole_Links(uint8_t wormholes);
    void Generate_Wormhole_Links(game::s_game_state& state, uint8_t wormholes);

    void __cdecl Assign_Marooned_Heroes();
    void Assign_Marooned_Heroes(game::s_game_state& state);

    /** Applies configured transformations that require a completed new-game galaxy. */
    bool __cdecl Finalize_Configured_New_Game(bool* succeeded = nullptr);
    // Apply native configured transformations and starting reveal without invoking Lua.
    bool Finalize_Native_Galaxy(game::s_game_state& state);

    /** Runs the selected galaxy generator over disposable construction state. */
    bool __cdecl Apply_Lua_Galaxy_Generator(
        std::string* diagnostic = nullptr);

    bool __cdecl Apply_Lua_New_Game_Postprocess(
        bool* invoked, std::string* diagnostic = nullptr);

    /** Recomputes dependent farm, food, and colony fields for a generated planet. */
    void __cdecl Set_Secondary_Planet_Data(s_planet_data& planet, int16_t star_idx);

    /**
     * Chooses an eligible planet or system special for a star.
     * @param star_idx Star to evaluate.
     * @param wormhole_out Set to non-zero when a wormhole special is chosen.
     * @param special_out Receives the chosen special id, or 0 on failure.
     * @param commit_changes Non-zero to write the special back into map state.
     * @param excluded_mask Bitmask of specials to skip during selection.
     */
    void __cdecl Get_A_Planet_Or_Star_Special(int16_t star_idx, int16_t* wormhole_out, int8_t* special_out, uint8_t commit_changes, int32_t excluded_mask);
    void Get_A_Planet_Or_Star_Special(game::s_game_state& state, int16_t star_idx, int16_t* wormhole_out,
        int8_t* special_out, uint8_t commit_changes, int32_t excluded_mask);
    void Get_A_Planet_Or_Star_Special(game::s_game_state& state, int16_t star_idx, int16_t* wormhole_out,
        int8_t* special_out, uint8_t commit_changes, int32_t excluded_mask, s_generation_rolls& rolls);
    void Get_A_Planet_Or_Star_Special(game::s_game_state& state, int16_t star_idx, int16_t* wormhole_out,
        int8_t* special_out, uint8_t commit_changes, int32_t excluded_mask, s_generation_rolls& rolls, bool allow_monsters);

    /** Loads animation frames for each generated nebula type. */
    void __cdecl Load_Nebula_Pictures();
} // namespace MAPGEN