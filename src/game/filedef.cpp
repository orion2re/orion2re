#include "pch.h"

#include "legacy_ids.h"
#include "ship_ids.h"
#include "colony_reservations.h"

#include "game/savegame.h"
#include "game/auto_backup.h"
#include "game/config_refresh.h"
#include "game/build_queue.h"
#include "game/game_origin.h"

namespace FILEDEF {
    const char s_Auto_Save_00556938[12] = "(Auto Save)";
    static std::string pending_load_warning;

    void __cdecl Load_Game_Settings() {
        RUSS::Assert_Settings();

        FILE* file = fopen_case(GAME_SETTINGS_FILENAME, "rb");
        if (file != nullptr) {
            SAVEGAME::t_settings_bytes bytes;
            const bool loaded = fread(bytes.data(), bytes.size(), 1, file) == 1;
            fclose(file);
            if (loaded) {
                s_settings loaded_settings{};
                SAVEGAME::Decode_Settings(bytes, loaded_settings);
                loaded_settings.number_of_players = (int8_t)INITGAME::Normalize_New_Game_Player_Count(
                    loaded_settings.number_of_players, NEW_GAME_DEFAULT_PLAYER_COUNT);
                MOX::settings = loaded_settings;
                RUSS::Assert_Settings();
            }
        }

        HAROLD::Set_Sound_Volume_To_Settings();
    }

    bool Save_Game_Settings(void) {
        RUSS::Assert_Settings();

        FILE* file = fopen_case(GAME_SETTINGS_FILENAME, "wb");
        if (file == nullptr) {
            return false;
        }

        const auto bytes = SAVEGAME::Encode_Settings(MOX::settings);
        const bool written = fwrite(bytes.data(), bytes.size(), 1, file) == 1;
        const bool closed = fclose(file) == 0;

        RUSS::Assert_Settings();

        return written && closed;
    }

    bool Write_Autosave(const void* data, size_t size) {
        FILE* file = fopen_case("SAVE10.GAM", "wb");
        if (file == nullptr) {
            return false;
        }
        const bool written = fwrite(data, size, 1, file) == 1;
        const bool closed = fclose(file) == 0;
        if (written && closed) auto_backup::After_Autosave(data, size);
        return written && closed;
    }

    bool Save_Game(game::s_game& owner, int16_t slot_index) {
        uint32_t random_seed = owner.world.random_seed;

        HAROLD::Save_Mouse_List();

        char slot_str[20];
        snprintf(slot_str, sizeof(slot_str), "%i", slot_index + 1);

        char filename[260];
        strlcpy(filename, "SAVE", sizeof(filename));
        strlcat(filename, slot_str, sizeof(filename));
        strlcat(filename, ".GAM", sizeof(filename));

        RUSS::Assert_Settings();

        uint8_t* save_buffer = static_cast<uint8_t*>(malloc(SAVEGAME::BUFFER_CAPACITY));
        if (save_buffer == nullptr) {
            char error_message[] = "Error saving game.\n";
            GENDRAW::Message_Box(owner, error_message);
            HAROLD::Restore_Mouse_List();
            return false;
        }

        int16_t description_slot_index = (slot_index > 8) ? 9 : slot_index;
        SERIAL::Writer_ writer(save_buffer, SAVEGAME::BUFFER_CAPACITY, "Save game buffer overflow");
        std::string save_error;
        if (!SAVEGAME::Write_Game(owner, game::current_session, MOX::settings, game_origin::state, &writer,
                MOX::save_game_description[description_slot_index].description,
                random_seed,
                &save_error)) {
            GENDRAW::Warning_Box(owner, save_error.c_str());
            free(save_buffer);
            HAROLD::Restore_Mouse_List();
            return false;
        }

        FILE* fp = fopen_case(filename, "wb");

        if (fp == nullptr) {
            char error_message[] = "Error saving game.\n";
            GENDRAW::Message_Box(owner, error_message);
            free(save_buffer);
            HAROLD::Restore_Mouse_List();
            return false;
        }

        MISC::Increment_Mouse_Clock_Image();
        const bool written = fwrite(save_buffer, writer.Length(), 1, fp) == 1;
        const bool closed = fclose(fp) == 0;
        if (written && closed && slot_index == 9) {
            auto_backup::After_Autosave(save_buffer, writer.Length());
        }
        free(save_buffer);

        HAROLD::Restore_Mouse_List();
        if (!written || !closed) {
            GENDRAW::Message_Box(owner, "Error saving game.");
            return false;
        }
        RUSS::Assert_Settings();
        FILEDEF::Save_Game_Settings();
        return true;
    }

    std::string Consume_Load_Warning() {
        return std::exchange(pending_load_warning, {});
    }

    bool Read_Game_For_Play(game::s_game& owner, SERIAL::Reader_* reader, SAVEGAME::s_metadata* metadata,
        s_settings* settings, uint32_t* random_seed, std::string* error) {
        if (!SAVEGAME::Read_Game(owner, reader, metadata, settings, random_seed, error)) return false;
        if (metadata->version < SERIAL::KEYED_STATE_VERSION) {
            auto& state = owner.world;
            const int players = state.player_count;
            const int first = (metadata->stardate % players + players) % players;
            game::Fill_Colony_Reservations(state, players, first, state.colony_slots.size());
        }
        return true;
    }

    uint32_t Load_Game(game::s_game& owner, int16_t slot_index, std::string* warning) {
        auto& world = owner.world;
        pending_load_warning.clear();
        if (warning != nullptr) warning->clear();
        char filename[256];
        char error_message[128] = {};
        uint32_t random_seed;
        s_settings saved_settings;

        snprintf(filename, sizeof(filename), "SAVE%d.GAM", slot_index + 1);

        RUSS::Mox_Update(owner);
        RUSS::Assert_Settings();

        FILE* file = fopen_case(filename, "rb");
        if (file == nullptr) {
            return 0;
        }

        HAROLD::Save_Mouse_List();
        if (fseek(file, 0, SEEK_END) != 0) {
            fclose(file);
            return 0;
        }
        long file_size_long = ftell(file);
        if (file_size_long <= 0 || file_size_long > static_cast<long>(SAVEGAME::BUFFER_CAPACITY) ||
            fseek(file, 0, SEEK_SET) != 0) {
            fclose(file);
            return 0;
        }

        uint32_t file_size = static_cast<uint32_t>(file_size_long);
        uint8_t* save_buffer = static_cast<uint8_t*>(malloc(file_size));
        if (save_buffer == nullptr || fread(save_buffer, file_size, 1, file) != 1) {
            free(save_buffer);
            fclose(file);
            return 0;
        }
        fclose(file);

        SERIAL::Reader_ reader(save_buffer, file_size, "Invalid or truncated save game", true);
        SAVEGAME::s_metadata metadata = {};
        std::string load_error;
        if (!Read_Game_For_Play(
                owner, &reader, &metadata, &saved_settings, &random_seed, &load_error)) {
            if (!load_error.empty()) {
                GENDRAW::Warning_Box(owner, load_error.c_str());
            } else {
                const char* fmt = nullptr;
                switch (MOX::settings.language) {
                    case 0: fmt = "SAVE%d.GAM is invalid! Try another save slot or start a NEW game"; break;
                    case 1: fmt = "SAVE%d.GAM ist ung\x9Fltig! W\x8Ahlen Sie ein anderes Spiel, oder starten Sie ein NEUES Spiel."; break;
                    case 2: fmt = "SAUVEGARDER%d.GAM n'est pas valide! Essayez un autre emplacement de sauvegarde ou commencez une NOUVELLE partie"; break;
                    case 3: fmt = "#SAVE%d.GAM no es v<lido! Prueba otro hueco para guardar or comienza una partida NUEVA"; break;
                    case 4: fmt = "Il file SAVE%d.GAM non > valido! Provate a caricarne un altro o iniziate una nuova partita"; break;
                }
                if (fmt) {
                    snprintf(error_message, sizeof(error_message), fmt, slot_index + 1);
                }
                GENDRAW::Warning_Box(owner, error_message);
            }
            video::Set_Page_Off();
            graphics::Fill(0, 0, 639, 479, 0);
            free(save_buffer);
            return 0;
        }
        free(save_buffer);

        AIDATA::Reset(&AIDATA::state);
        MISC::Increment_Mouse_Clock_Image();

        int16_t description_slot_index = (slot_index >= 9) ? 9 : slot_index;
        memcpy(MOX::save_game_description[description_slot_index].description, metadata.description, sizeof(metadata.description));
        game::current_session.game_type = metadata.game_type;
        std::string queue_problem;
        const bool queues_valid = BUILD_QUEUE::Validate_Queued_Ships(&world, &queue_problem);
        // Disk loads are authoritative; clients receive these reservations in the host snapshot.
        if (!metadata.has_ship_slot_reservations && !world.creation_budget.enabled) {
            SHIPMOVE::Allocate_New_Ship_Slots(owner.world);
        }

        if (MOX::nebula_screen_seg == 0) {
            world.geometry.nebula_count = 0;
        }

        MOX2::Init_Map_Defaults(owner.world);
        world.random_seed = random_seed;
        RUSS::Mox_Update(owner);
        BILL::Cache_Player_Scientist_Anim(owner.world);
        RUSS::Mox_Update(owner);

        if (world.geometry.nebula_count != 0) {
            MAPGEN::Load_Nebula_Pictures(owner);
        }

        MAINSCR::Update_Ship_Icons_In_Between_Turns(world);
        if (MOVEBOX::Fleet_Box_Selected()) {
            FLEETPOP::Reload_Fleet_Box_Data(world);
        }

        COLCALC::No_Op1();
        MOX::Apply_Save_Settings(world, &saved_settings);
        HAROLD::Confirm_Planet_And_Star_Index_Link(world, "loading a game");
        RUSS::Assert_Settings();
        MAINSCR::Update_Star_Owners(world);
        RUSS::Assert_Settings();
        HAROLD::Load_Leader_Titles(owner.world);

        for (int i = 0; i < MAX_PLAYERS; ++i) {
            if (world.players[i].dead_field != 0) {
                world.players[i].research_accumulated = (uint16_t)world.players[i].dead_field;
                world.players[i].dead_field = 0;
            }
        }

        for (int i = 0; i < world.player_count; ++i) {
            for (int j = 0; j < world.player_count; ++j) {
                world.players[i].delayed_diplomacy_orders[j] = -1;
            }
        }

        HAROLD::Restore_Mouse_List();
        RUSS::Release_All_Blocks(MOX::screen_seg);
        CONFIG_REFRESH::Request_Resource_Reload();

        if (!queues_valid) {
            const std::string message = "Warning: this save has damaged or overlapping ship builds.\n\n" +
                queue_problem + "\n\nLoad an earlier clean save and requeue the intended ship there, "
                "or start a new game. Cancelling or requeuing in this damaged save may affect another "
                "player's ship and cannot restore earlier losses.\n\nNo build queues or production were changed.";
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "%s", message.c_str());
            if (warning != nullptr) {
                *warning = message;
            } else {
                // Warning_Box redraws the current popup, whose screen blocks were just released.
                pending_load_warning = message;
            }
        }

        return 1;
    }

    void __cdecl Save_Moo_Custom_Player_Data(s_player* player) {
    }

    bool __cdecl Read_Moo_Custom_Player_Data(s_player* player) {
        return false;
    }

    void __cdecl Get_Saved_Game_Descriptions(int32_t* save_times) {
        for (int16_t i = 0; i < 10; ++i) {
            char num_str[8];
            char filename[16];

            snprintf(num_str, sizeof(num_str), "%i", i + 1);

            strlcpy(filename, "SAVE", sizeof(filename));
            strlcat(filename, num_str, sizeof(filename));
            strlcat(filename, ".GAM", sizeof(filename));

            if (File_Exists(filename)) {
                FILE* fp = fopen_case(filename, "rb");
                if (fp != nullptr) {
                    int32_t type = -1;
                    char description[sizeof(MOX::save_game_description[i].description)] = {};
                    int32_t save_time = -1;
                    const bool loaded =
                        fread(&type, sizeof(type), 1, fp) == 1 &&
                        fread(description, sizeof(description), 1, fp) == 1 &&
                        fread(&save_time, sizeof(save_time), 1, fp) == 1;
                    fclose(fp);

                    if (loaded && LOADSAVE::Is_Valid_Game_Type(type)) {
                        description[sizeof(description) - 1] = '\0';
                        strlcpy(MOX::save_game_description[i].description, description, sizeof(MOX::save_game_description[i].description));
                        save_times[i] = save_time;
                        if (i == 9) {
                            strlcpy(MOX::save_game_description[i].description, "(Auto Save)", sizeof(MOX::save_game_description[i].description));
                        } else if (MOX::save_game_description[i].description[0] == '\0') {
                            strlcpy(MOX::save_game_description[i].description, "<< no description >>", sizeof(MOX::save_game_description[i].description));
                        }
                    } else {
                        save_times[i] = -1;
                        strlcpy(MOX::save_game_description[i].description, HAROLD::H_Message(0x184), sizeof(MOX::save_game_description[i].description));
                    }
                } else {
                    strlcpy(MOX::save_game_description[i].description, HAROLD::H_Message(0x184), sizeof(MOX::save_game_description[i].description));
                    save_times[i] = -1;
                }
            } else {
                strlcpy(MOX::save_game_description[i].description, HAROLD::H_Message(0x184), sizeof(MOX::save_game_description[i].description));
                save_times[i] = -1;
            }
        }
    }

    int8_t __cdecl Get_Game_Type_From_Saved_Game(int16_t save_slot) {
        int8_t game_type = -1;
        char filename[16];

        snprintf(filename, sizeof(filename), "SAVE%d.GAM", save_slot + 1);
        FILE* file = fopen_case(filename, "rb");
        if (file != nullptr) {
            if (fseek(file, 0x2D, SEEK_SET) == 0) {
                if (fread(&game_type, sizeof(game_type), 1, file) != 1) {
                    game_type = -1;
                }
            }
            fclose(file);
        }
        return game_type;
    }

    void Update_Game_Settings_Version_Number() {
        bool needs_reset = false;
        FILE* file = fopen_case(GAME_SETTINGS_FILENAME, "rb");

        if (file != nullptr) {
            fclose(file);

            Load_Game_Settings();

            // Set version to 0x82 (130)
            MOX::settings.version = 0x82;

            // If saving fails, we reset settings
            if (!Save_Game_Settings()) {
                needs_reset = true;
            }
        } else {
            // If settings file doesn't exist, we must reset
            needs_reset = true;
        }

        if (needs_reset) {
            INITGAME::Set_Default_Game_Settings();
        }
    }
} // namespace FILEDEF
