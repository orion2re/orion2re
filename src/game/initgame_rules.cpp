#include "pch.h"

#include "string_overrides.h"
#include "lua/lua_game.h"

namespace INITGAME {

    static uint32_t Starting_Money(const game::s_game_state& state) {
        const int civilization_level = state.rules.starting_civilization_level;
        if (civilization_level >= STARTING_CIVILIZATION_LEVEL_PRE_WARP &&
            civilization_level < STARTING_CIVILIZATION_LEVEL_COUNT) {
            const int32_t configured_money =
                tech_start[civilization_level].money;
            if (configured_money >= 0) {
                return (uint32_t)configured_money;
            }
        }
        return start.money;
    }

    template<size_t N>
    static void Copy_Name(char (&destination)[N], std::string_view name) {
        const auto count = std::min(N - 1, name.size());
        if (count != 0) memcpy(destination, name.data(), count);
        destination[count] = '\0';
    }

    static void Initialize_Player_Roster(game::s_game_state& state, const s_starting_player_names* names) {
        const bool live = names == nullptr;
        const auto service = [&] { if (live) RUSS::Mox_Update(); };
        for (int16_t player_idx = 0; player_idx < state.player_count; ++player_idx) {
            auto& player = state.players[player_idx];

            if (player.objectives == PLAYER_OBJECTIVE_HUMAN) {
                struct_::Copy_Structure(
                    player.evolutionary_upgrade_traits,
                    player.traits,
                    sizeof(player.traits));
                continue;
            }

            int16_t race_idx = 0;
            while (true) {
                bool unique_race = true;
                race_idx = (int16_t)(game_random::Random(state, STOCK_RACE_COUNT) - 1);

                for (int16_t prev_player_idx = 0; prev_player_idx < player_idx; ++prev_player_idx) {
                    if (!unique_race) {
                        break;
                    }

                    if ((uint8_t)state.players[prev_player_idx].race ==
                        (uint8_t)race_idx) {
                        unique_race = false;
                    }
                }

                if (unique_race) {
                    break;
                }
            }

            player.race = (uint8_t)race_idx;
            if (live) strlcpy(player.race_name, MOX::race_names[race_idx], sizeof(player.race_name));
            else Copy_Name(player.race_name, names->races[race_idx]);

            struct_::Copy_Structure(player.traits, RACESEL::race_specials[race_idx], sizeof(player.traits));
            struct_::Copy_Structure(player.evolutionary_upgrade_traits, RACESEL::race_specials[race_idx], sizeof(player.evolutionary_upgrade_traits));
            service();

            RACECUST::Race_Customization(state, player, live ? MOX::settings.game_difficulty : state.rules.game_difficulty);
            service();

            for (int16_t trait_idx = 1; trait_idx < 10; ++trait_idx) {
                uint8_t trait_value = (uint8_t)player.traits[trait_idx];
                player.traits[trait_idx] =
                    trait_value ? raceopt::pick_rules.primary[trait_idx - 1][trait_value - 1].value : 0;

                trait_value = (uint8_t)player.evolutionary_upgrade_traits[trait_idx];
                player.evolutionary_upgrade_traits[trait_idx] =
                    trait_value ? raceopt::pick_rules.primary[trait_idx - 1][trait_value - 1].value : 0;
            }

            service();

            int16_t color_idx = (int16_t)(game_random::Random(state, 8) - 1);
            while (true) {
                bool duplicate_color = false;

                for (int16_t prev_player_idx = 0; prev_player_idx < player_idx; ++prev_player_idx) {
                    if (state.players[prev_player_idx].color == (uint8_t)color_idx) {
                        duplicate_color = true;
                    }
                }

                if (!duplicate_color) {
                    break;
                }

                int32_t next_color_idx = (int16_t)color_idx + 1;
                int32_t sign_bits = next_color_idx >> 31;
                color_idx = (int16_t)((((next_color_idx ^ sign_bits) - sign_bits) & 7 ^ sign_bits) - sign_bits);
            }

            player.color = (uint8_t)color_idx;
            service();

            if (live) allocate::Push_Block(MOX::screen_seg);
            const uint32_t name_index = race_idx * 8 + game_random::Random(state, 8) - 1;
            if (live) {
                auto* player_name = static_cast<char*>(farload::Far_Reload_Next_Data(
                    "RACENAME.LBX", 0, MOX::screen_seg, name_index, 1, 20));
                string_overrides::Apply_String("RACENAME.LBX", name_index + 1, player_name, 20);
                service();
                allocate::Pop_Block(MOX::screen_seg);
                strlcpy(player.name, player_name, sizeof(player.name));
            } else {
                Copy_Name(player.name, names->rulers[name_index]);
            }
        }

        service();
        KEN::Init_NPC_Personalities_Objectives_Themes(state);
        service();

        const int32_t starting_money = (int32_t)Starting_Money(state);
        for (int16_t player_idx = 0; player_idx < state.player_count; ++player_idx) {
            auto& player = state.players[player_idx];

            player.officer_for_hire = game::NO_LEADER;
            player.offensive_stagepoint = game::NO_STAR;
            player.contact[player_idx] = 1;
            player.player_done_flags = 0;
            player.bc = starting_money;
            service();

            player.spies[player_idx] = 0;
            player.history_btns = 0x4F; // Reference tab with all four history graphs selected.
            player.ignoring.reset();
            player.n_freighters = 0;

            for (int16_t other_player_idx = 0; other_player_idx < state.player_count; ++other_player_idx) {
                player.last_tech_report_date[other_player_idx] = state.stardate;
            }

            service();
            TECHINIT::Init_Player_Tech(state, player.id);
            service();
            if (live) {
                const orion2re::lua::game::s_player_setup_event setup_event{player.id};
                orion2re::lua::game::Player_Setup(&setup_event);
            }
            INITSHIP::Init_Ship_Designs(state, player.id);

            const int16_t best_fuel_idx = INITSHIP::Best_Ship_Fuel(state, factions::From_Player(player.id));
            player.ship_range = TECHDATA::fuel[best_fuel_idx].ship_range;
        }

        if (live) {
            state.players.at(MOX::local_player.id).contact[MOX::Legacy_Local_Player_Slot()] = 1;
            service();
            HOMEGEN::Assign_Home_Star_Names();
            service();
        }
        diplomac::Init_Diplomatic_Relations(state);
        service();
    }

    void __cdecl Init_Players() {
        std::string diagnostic;
        if (!TECHINIT::Finalize_Configured_New_Game_Technology(&diagnostic)) {
            const std::string message = "Lua new_game.technology_setup failed: " + diagnostic;
            exitm::Exit_With_Message(message.c_str());
        }
        Initialize_Player_Roster(game::current_state, nullptr);
    }

    bool Init_Players(game::s_game_state& state, const s_starting_player_names& names) {
        if (&state == &game::current_state || state.player_count <= 0 || state.player_count > MAX_PLAYERS ||
            state.rules.game_difficulty < 0 || state.rules.game_difficulty >= GAME_DIFFICULTY_COUNT ||
            names.races.size() < STOCK_RACE_COUNT ||
            names.rulers.size() < STOCK_RACE_COUNT * 8) return false;
        for (int16_t i = 0; i < state.player_count; ++i) {
            const auto& player = state.players[i];
            if (player.id != game::id_player{static_cast<uint32_t>(i)} ||
                (player.objectives == PLAYER_OBJECTIVE_HUMAN && player.race >= STOCK_RACE_COUNT)) return false;
        }
        Initialize_Player_Roster(state, &names);
        return true;
    }

    int16_t Normalize_New_Game_Player_Count(
        int16_t requested_player_count,
        int16_t fallback_player_count) {
        if ((requested_player_count >= 2 && requested_player_count <= MAX_PLAYERS) ||
            requested_player_count == NEW_GAME_RANDOM_PLAYER_COUNT) {
            return requested_player_count;
        }
        if (fallback_player_count >= 2 && fallback_player_count <= MAX_PLAYERS) {
            return fallback_player_count;
        }
        return NEW_GAME_DEFAULT_PLAYER_COUNT;
    }

    int16_t Resolve_New_Game_Player_Count(
        int16_t requested_player_count,
        const s_player* players) {
        if (requested_player_count != NEW_GAME_RANDOM_PLAYER_COUNT) {
            return requested_player_count;
        }

        int16_t minimum_player_count = MAX_PLAYERS;
        for (int16_t player_idx = 1; player_idx < MAX_PLAYERS - 1; ++player_idx) {
            if (players[player_idx].objectives != PLAYER_OBJECTIVE_HUMAN) {
                minimum_player_count = player_idx == 1 ? 2 : player_idx;
                break;
            }
        }

        return minimum_player_count +
            (int16_t)game_random::Random(MAX_PLAYERS - minimum_player_count + 1) - 1;
    }

} // namespace INITGAME
