#pragma once

#include <string>
#include <span>
#include <vector>
#include <optional>
#include "combfind.h"

namespace game { struct s_game; }
namespace game_origin { struct s_origin; }
namespace SERIAL { class Writer_; }

namespace NETMOX {
    /** Keeps an eligible established host, otherwise chooses the lowest eligible slot, excluding a departing peer. */
    int32_t Determine_Host_Player(const s_player* players, int32_t num_players, int16_t established_host_id, int32_t excluded_player = -1);

    /** Publishes gameplay authority for routing, snapshots, and Lua without changing this peer's own ID. */
    void Select_Gameplay_Host(s_network* network, const s_player* players, int32_t num_players);

    struct s_diagnostic_network_ids {
        int16_t own_net_id;
        int16_t turn_host_net_id;
        int16_t last_host_net_id;

        int16_t Display_Host_Id() const {
            return turn_host_net_id >= 0 ? turn_host_net_id : last_host_net_id;
        }

        bool Is_Local(int16_t id) const {
            return id >= 0 && id == own_net_id;
        }
        bool Is_Host(int16_t id) const {
            return id >= 0 && id == Display_Host_Id();
        }
    };

    s_diagnostic_network_ids Diagnostic_Network_Ids(const s_network& network);

    constexpr uint32_t NETMOX_MAX_GAME_DATA_PAYLOAD_BYTES = 8 * 1024 * 1024;

    struct s_network_session {
        s_network transport{};
        std::vector<uint8_t> snapshot_baseline;
        uint8_t sending_msg = 0;
        uint8_t in_receive_message = 0;
        uint8_t is_updating = 0;
        uint8_t next_update_player_counter = 0;
        // Owned by the network combat phase, including receive calls during UI polling.
        std::optional<COMBFIND::s_battle_search> combat_search;
        std::optional<s_combfind_target> combat_targets;
        std::optional<COMBFIND::s_star_presence> received_combat_presence;

        COMBFIND::s_star_presence* Combat_Presence(int16_t row) {
            if (row == -1) {
                if (combat_search && combat_search->current_row >= 0) return &combat_search->stars[combat_search->current_row];
                return received_combat_presence ? &*received_combat_presence : nullptr;
            }
            return combat_search && row >= 0 && row <= MAX_STARS ? &combat_search->stars[row] : nullptr;
        }
    };

    inline s_network_session network_session;
    inline constexpr auto& net = network_session.transport;
    inline constexpr auto& sending_msg = network_session.sending_msg;
    inline constexpr auto& in_receive_message = network_session.in_receive_message;
    inline constexpr auto& is_updating = network_session.is_updating;
    inline constexpr auto& next_update_player_counter = network_session.next_update_player_counter;

    extern char* lost_net_user_error;

    extern char* only_1_host_allowed_error;

    extern char* net_snapshot_diff_buffer_error;

    extern char* net_snapshot_cache_error;

    extern char* incompatible_versions_error;

    extern char* ambassador_left_before_you_arrived_fmt;

    extern char* net_send_error;

    game::id_player Human_Requesting_Diplomacy(game::s_game_state& world);

    void Accept_Diplomacy_Request(game::s_game& owner, game::id_player player);

    void Refuse_Diplomacy_Request(game::s_game& owner, game::id_player player);

    void Tell_Diplomacy_Requester_To_Wait(game::s_game& owner, game::id_player player);

    game::player_bitmap Humans_Requesting_Diplomacy();

    void Russ_Change_Relations(game::s_game_state& world, int16_t change, game::id_player attacker, game::id_player defender,
        int16_t reason, int16_t star_idx, int16_t incident_value);

    constexpr uint16_t NET_MSG_PLAYER_DISCONNECTED = 0x45;

    void Send_Drop_Out_Info(game::s_game& owner, game::id_player player, uint16_t msg_type);

    void Host_Send_Player_Disconnected_Info(game::s_game& owner, game::id_player player);

    void Handle_Network_Player_Disconnected(game::s_game& owner, game::id_player player);
    bool Is_Disconnect_Recovery_Host(const game::s_game_state& world, game::id_player dropped_player, int32_t sender_network_id);

    void Russ_Event_Monster_Update(game::s_game_state& world, game::owner_slot monster, game::id_planet target, game::owner_slot victor = game::NO_OWNER);

    game::id_player Net_Id_To_Player_Id(const game::s_game_state& world, int32_t network_id);

    void Send_Pick_Your_Position(game::s_game& owner, int16_t network_player_id);

    char* __cdecl Load_Netmox_Strings(char* strings);


    void Mox_Net_Update(game::s_game& owner);

    inline bool net_debug_enabled = false;

    bool __cdecl Net_Debug_Enabled();

    void __cdecl Net_Debug_Log(const char* format, ...);

    void Send_You_Are_Target_Info(game::s_game& owner,
        game::id_player target,
        game::owner_slot other,
        game::owner_slot defender,
        game::id_colony colony_id,
        game::s_star_destination destination,
        const COMBFIND::s_battle_search& search);

    void Send_Pick_Target_Info(game::s_game& owner, game::id_player player, game::s_star_destination destination,
        const s_combfind_target& target_info, const COMBFIND::s_star_presence& presence);

    void Ditch_Leader(game::s_game_state& state, game::id_leader key);

    void __cdecl Mark_Leader_Deassigned(int16_t leader_idx);

    void __cdecl Clear_Leader_Deassignments();

    int32_t __cdecl Mox_Send_Message(int16_t recipient_net_id, uint16_t msg_type, void* packet, uint32_t packet_len);
    int32_t Mox_Send_Message(game::s_game& owner, int16_t recipient_net_id, uint16_t msg_type, void* packet, uint32_t packet_len);

    bool Decode_Game_Orders(game::s_game_state& world, const void* data, uint32_t len, game::id_player expected_player);
    bool Validate_Game_Orders(const game::s_game_state& world, const void* data, uint32_t len, std::string* diagnostic);
    bool Try_Decode_Game_Orders(game::s_game_state& world, void* data, uint32_t len, std::string* diagnostic);

    // Encode the ordinary peer orders payload without touching the live session.
    bool Write_Game_Orders(const game::s_game_state& world, game::id_player sender, SERIAL::Writer_& writer,
        std::span<const uint8_t> leader_deassignments = {});
    bool Validate_Game_Orders(const game::s_game_state& world, game::id_player sender,
        const void* data, uint32_t len, std::string* diagnostic);
    bool Apply_Game_Orders(game::s_game_state& world, game::id_player sender,
        const void* data, uint32_t len, std::string* diagnostic);

    uint32_t Encode_Broadcast_Game_Data_Snapshot(const game::s_game& owner, void* buffer, uint32_t len);
    /** Captures the supplied owner without consuming the live session's queued Lua load state. */
    uint32_t Encode_Broadcast_Game_Data_Snapshot(const game::s_game& owner,
        int16_t host_id, const game_origin::s_origin& origin, bool lua_enabled, void* buffer, uint32_t len);

    void Broadcast_Game_Data_Differential(game::s_game& owner, uint8_t use_diff);

    int8_t Decode_Broadcast_Game_Data_Differential(game::s_game& owner, void* buffer, size_t size, uint8_t flag);

    int Decode_Difference_Buffer(std::span<const uint8_t> baseline, uint8_t* out_buffer, int max_out_len, const uint8_t* diff_buffer, int diff_len);

    int32_t Make_Difference_Buffer(std::span<const uint8_t> baseline, const uint8_t* buffer, int32_t buffer_size, uint8_t* diff_buffer, int32_t diff_buffer_max_size);

    void Store_Snapshot_Baseline(std::span<const uint8_t> snapshot);

    void Send_Game_Orders(game::s_game& owner);

    void __cdecl Receive_Message(game::s_game& owner, int16_t net_id, uint16_t packet_id, uint32_t len, uint8_t* packet);

    void Net_Request_AI_Diplomacy(game::s_game& owner, game::id_player player);

    int8_t __cdecl Net_May_Begin_AI_Diplomacy();

    bool __cdecl No_AI_Diplomacy_Allowed();

    void Net_Cancel_AI_Diplomacy_Request(game::s_game& owner);

    bool __cdecl Net_Cancel_AI_Diplomacy_Confirmed();

    void Net_End_AI_Diplomacy(game::s_game& owner);

    void Net_Request_Human_Diplomacy(game::s_game& owner, game::id_player player);

    int8_t __cdecl Net_May_Begin_Human_Diplomacy();

    int8_t __cdecl Human_Hit_Next_Turn(game::id_player player);

    bool __cdecl Allowed_To_Cancel_Human_Diplomacy();

    int8_t __cdecl Human_Diplomat_Says_Wait();

    bool __cdecl Net_Human_Rejected_Diplomacy();

    void __cdecl Net_End_Human_Diplomacy();

    void Net_Cancel_Human_Diplomacy_Request(game::s_game& owner);

    game::id_player __cdecl Net_Diplomacy_With();

    void Human_Abdicates(game::s_game& owner, game::id_player player);

    void Human_Surrenders(game::s_game& owner, game::id_player player);

    game::id_player Get_Next_AI_Talker(game::s_game_state& world, game::id_player target);

    void Decode_Pick_Target_Info(game::s_game& owner, void* packet_data, uint32_t len);

    void Decode_You_Are_Target_Info(game::s_game_state& world, void* packet_data, uint32_t len);

    void Decode_Battle_Results(game::s_game& owner, void* packet_data, uint32_t len);

    void Decode_Pick_Your_Position(game::s_game_state& world, s_net_pack_pick_your_position* packet, uint32_t len);

    void Decode_Dragon_Info(const game::s_game_state& world, const void* payload, uint32_t len);

    void Send_Dragon_Info(game::s_game& owner, game::id_colony colony_id);

    inline constexpr size_t TARGET_LIST_BYTES = 5 * sizeof(uint32_t) + 17 * sizeof(int16_t);
    inline constexpr size_t COMBAT_DESTINATION_BYTES = sizeof(uint8_t) + sizeof(uint32_t);
    inline constexpr size_t CHANGE_RELATIONS_BYTES = 5 * sizeof(int16_t) + COMBAT_DESTINATION_BYTES;

    void Decode_Drop_Out_Info(game::s_game_state& world, game::id_player player, s_net_pack_drop_out_info* drop_out_info);

    void Decode_Player_Disconnected_Info(game::s_game_state& world, void* data, uint32_t len);

    void Send_Battle_Results(game::s_game& owner, game::s_star_destination destination, game::owner_slot attacker, game::owner_slot target,
        game::owner_slot defender, game::id_planet combat_planet_id, int16_t combat_result,
        const COMBFIND::s_star_presence* presence);

#pragma pack(push, 1)
    struct s_packet_dragon_info {
        unaligned::field<game::id_colony> colony_id;
    };

    struct s_packet_0x12 {
        uint8_t destination_kind;
        unaligned::field<game::id_star> star_id;
        int16_t other_player_idx;
        int16_t defender_id;
        unaligned::field<game::id_colony> colony_id;
    };

    struct s_NET_MSG_RANK {
        int32_t rank;
        int8_t hit_next_turn;
    };

    struct s_NET_MSG_COLOR {
        int8_t color;
        int8_t player_idx;
    };

    struct s_NET_MSG_RACE {
        uint8_t race;
        int8_t player_idx;
    };
#pragma pack(pop)
} // namespace NETMOX
