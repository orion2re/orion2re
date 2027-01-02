#pragma once
#include <stddef.h>
#include <stdint.h>

#pragma pack(push, 1)
// Message 0x2A shares the tail layout of s_net_pack_start_game; the first 6 bytes
// are repurposed locally while waiting for the host to begin the loaded game.
struct s_load_net_screen_packet {
    int16_t begin_state;
    uint16_t ignored_net_host_id_upper16;
    int16_t ignored_num_connected_players;
    int32_t network_ids[MAX_PLAYERS];
    uint8_t random_events;
    uint8_t game_difficulty;
    int8_t number_of_players;
    uint8_t galaxy_size;
    uint8_t galaxy_age;
    uint8_t strategic_combat_flag;
    uint8_t starting_civilization_level;
    uint8_t xenons_exist;
    char version_string[50];
};
#pragma pack(pop)

namespace NETSTART {
    uint8_t Start_Net_Screen(game::s_game& owner);
    uint8_t Join_Net_Screen(game::s_game& owner);
    uint8_t Load_Net_Screen(game::s_game& owner);

    extern char* dialing_failed_error;
    extern char* really_begin_game_with_unused_slots_msg;
    extern char* really_start_with_only_1_msg;
    extern char* no_more_player_slots_error;
    extern char* game_full_string;
    extern char* answering_failed_error;
    extern char* windows_string;

    extern char s_myname_005597dc[7];

    int32_t Russ_Net_Create_Game(game::s_game& owner, const char* game_name, int32_t max_players, const char* str1, const char* str2);

    char* __cdecl Load_Netstart_Strings(char* buffer);
    int8_t Request_Race(game::s_game& owner, uint8_t race_idx);
    int8_t Request_Banner_Color(game::s_game& owner, uint8_t requested_color);

    void Mox_Net_Uninit(game::s_game_state& world);

    int Dump_Users(game::s_game& owner);

    int8_t Net_Select_Race(game::s_game& owner);

    int8_t Net_Pick_Position(game::s_game& owner);

} // namespace NETSTART