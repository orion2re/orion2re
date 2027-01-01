#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>
#include "consts.h"
#include "object_ids.h"
#include "types.h"

struct s_wormhole_data;
struct s_nebula;
namespace game { struct s_game_state; }
namespace GEO { class s_nebula_index; }

namespace SHIPMOVE {
    inline constexpr uint8_t JUMP_GATE_ROUTE_MASK = 1;

    int16_t Player_N_Turns_From_Star_To_Star(const game::s_game_state& state, game::id_player player,
        game::id_star source, game::id_star destination, std::span<const s_nebula> nebulas,
        const GEO::s_nebula_index* nebula_index = nullptr);
    extern uint8_t jump_gate_speed_bonus;
    extern uint16_t warp_interdictor_range;
    extern bool jump_gate_pass_nebula;
    extern s_ratio16 phase_shifter_speed_multiplier;

    struct s_ship_communication_range {
        uint8_t tachyon;
        uint8_t sub_space;
    };

    extern s_ship_communication_range ship_communication_range;

    void Allocate_New_Ship_Slots(game::s_game_state& world);
    void Move_All_Ships_Toward_Stars(game::s_game_state& state, bool reset_just_visited);
    void Reset_Needless_Ignore_Combat_Ships_Flags(game::s_game_state& state);

    void Update_All_Ship_Ranges(game::s_game_state& state);

    bool Star_In_Normal_Range_Of_Player(const game::s_game_state& state, const s_star_data& star, game::id_player player);

    bool Star_In_Extended_Range_Of_Player(const game::s_game_state& state, const s_star_data& star, game::id_player player);

    bool Star_In_Range_Of_Player(const game::s_game_state& state, const s_star_data& star, game::id_player player, int16_t dist);

    enum class e_fuel_reach : uint8_t { outside, extended, normal };
    using t_supply_stars = std::array<std::vector<const s_star_data*>, MAX_PLAYERS>;

    // One pass only: star ownership, visits, treaties, geometry, and fuel ranges must remain stable.
    class s_fuel_range_queries {
    public:
        explicit s_fuel_range_queries(const game::s_game_state& world);
        e_fuel_reach Reach(const s_star_data& star, game::id_player player);

    private:
        const game::s_game_state& world_;
        t_supply_stars sources_;
        std::array<std::unordered_map<game::id_star, e_fuel_reach>, MAX_PLAYERS> results_;
    };

    void __cdecl Update_Player_Ship_Range(s_player* player);

    // Individual ship speed before fleet, leader, or route effects.
    int32_t Effective_FTL_Speed(const game::s_game_state& world, game::owner_slot owner, int16_t drive, bool has_phase_shifter);



    bool Confirm_Officer_Change(game::s_game& owner, game::id_leader leader, s_ship_data* target, int8_t target_eta);
    void Recalculate_Moving_Fleet(game::s_game_state& world, const s_ship_data* ship);
    void Recalculate_All_Moving_Fleets(game::s_game_state& state);

    game::id_ship Create_Nonplayer_Ship(game::s_game_state& state, game::owner_slot owner,
        const s_ship_design* design, int16_t x, int16_t y, std::optional<game::id_player> allocation_peer = std::nullopt);

    bool Player_Has_Ships_Pestering_Other_Player(const game::s_game_state& world, game::id_player player, game::id_player other);

    void Unmark_Just_Built_AI_Ships(game::s_game_state& state);

    int16_t Player_N_Turns_From_Star_To_Star(const game::s_game_state& state, game::id_player player, game::id_star source, game::id_star destination);

    int16_t Ship_Destination_Star(const game::s_game_state& world, const s_ship_data* ship);

    int16_t Ship_Range(const game::s_game_state& state, const s_ship_data* ship);

    bool Can_Order_Ship(const game::s_game_state& state, const s_ship_data& ship);

    bool __cdecl Ship_Is_Moving(const s_ship_data* ship);

    // Stop at the current position, without arrival/visibility/mission effects.
    bool Stop_Ship_Transit(const game::s_game_state& state, s_ship_data* ship, game::s_star_destination destination);
    void Update_Ship_ETAs(game::s_game_state& world, game::id_player player_id);
    void Update_Ship_ETAs(game::s_game_state& world, game::id_player player_id, std::span<const s_nebula> nebulas);

    void Do_Hyperspace_Beast(game::s_game& owner, game::id_player player);

    void Do_Wormhole_Event(game::s_game_state& state, game::id_player player, s_wormhole_data* wormhole);
} // namespace SHIPMOVE
