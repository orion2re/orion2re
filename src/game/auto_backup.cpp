#include "pch.h"

#include "game/auto_backup.h"
#include "game/save_sections.h"
#include "game/savegame.h"
#include "game/user_paths.h"
#include "game/file_io.h"

#include <cerrno>
#include <filesystem>
#include <miniz.h>

#if defined(_WIN32)
#include <windows.h>
#elif defined(__linux__)
#include <fcntl.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace auto_backup {
    namespace {
        namespace fs = std::filesystem;

        void Publish_(const fs::path& temporary, const fs::path& destination, std::error_code* error) {
            // Rename without replacement keeps publication atomic, including on
            // portable installations using filesystems without hard links.
#if defined(_WIN32)
            if (MoveFileExW(temporary.c_str(), destination.c_str(), 0)) {
                error->clear();
            } else {
                *error = std::error_code(GetLastError(), std::system_category());
            }
#elif defined(__APPLE__)
            if (renamex_np(temporary.c_str(), destination.c_str(), RENAME_EXCL) == 0) {
                error->clear();
            } else {
                *error = std::error_code(errno, std::generic_category());
            }
#elif defined(__linux__)
            constexpr unsigned int rename_no_replace = 1;
            if (syscall(SYS_renameat2, AT_FDCWD, temporary.c_str(), AT_FDCWD, destination.c_str(), rename_no_replace) == 0) {
                error->clear();
            } else {
                *error = std::error_code(errno, std::generic_category());
            }
#else
            fs::create_hard_link(temporary, destination, *error);
#endif
            if (*error == std::errc::function_not_supported ||
                *error == std::errc::operation_not_supported || *error == std::errc::invalid_argument) {
                fs::create_hard_link(temporary, destination, *error);
            }
        }

        bool Read_Info_(const void* data, size_t size, game_origin::s_origin* origin, uint32_t* seed, int32_t* turn) {
            constexpr uint32_t header_size = 4 + sizeof(SAVEGAME::s_metadata::description) + 4 + 1 + 2;
            constexpr uint32_t tail_size = SAVEGAME::SECTION_HEADER_SIZE + game_origin::SERIALIZED_SIZE;
            if (data == nullptr || size < header_size + sizeof(s_settings) + tail_size ||
                size > SAVEGAME::BUFFER_CAPACITY) return false;
            SERIAL::Reader_ reader(data, static_cast<uint32_t>(size), "invalid auto-backup source", true);
            if (reader.Read_Uint32() != SAVEGAME::VERSIONED_HEADER) return false;
            reader.Skip(sizeof(SAVEGAME::s_metadata::description));
            const int32_t stardate = reader.Read_Int32();
            reader.Skip(1);
            const auto version = reader.Read_Uint16();
            if (version < SAVEGAME::GAME_ORIGIN_VERSION || version > SAVEGAME::CURRENT_VERSION || stardate < 35000) return false;
            *turn = stardate - 35000;
            reader.Skip(offsetof(s_settings, start_of_game_seed));
            *seed = reader.Read_Uint32();
            // The current writer appends origin last, so backing up a checkpoint needs no
            // deserialization of (or callbacks into) the current, possibly newer game.
            SERIAL::Reader_ tail(static_cast<const uint8_t*>(data) + size - tail_size,
                tail_size,
                "invalid auto-backup origin",
                true);
            return tail.Read_Uint32() == SAVEGAME::SECTION_TYPE_ORIGIN &&
                tail.Read_Uint16() == SAVEGAME::SECTION_FORMAT_VERSION &&
                tail.Read_Uint16() == SAVEGAME::SECTION_FLAG_REQUIRED &&
                tail.Read_Uint32() == game_origin::SERIALIZED_SIZE &&
                game_origin::Read(&tail, origin) && game_origin::Valid_Date(origin->date);
        }

        bool Identical_(const fs::path& path, const void* data, size_t size) {
            mz_zip_archive archive = {};
            FILE* file = file_io::Open(file_io::Text(path).c_str(), "rb");
            if (file == nullptr) return false;
            if (!mz_zip_reader_init_cfile(&archive, file, 0, 0)) { fclose(file); return false; }
            mz_zip_archive_file_stat entry = {};
            bool same = mz_zip_reader_get_num_files(&archive) == 1 &&
                mz_zip_reader_file_stat(&archive, 0, &entry) &&
                strcmp(entry.m_filename, "SAVE10.GAM") == 0 && entry.m_uncomp_size == size;
            if (same) {
                std::vector<uint8_t> bytes(size);
                same = mz_zip_reader_extract_to_mem(&archive, 0, bytes.data(), size, 0) &&
                    memcmp(bytes.data(), data, size) == 0;
            }
            mz_zip_reader_end(&archive);
            fclose(file);
            return same;
        }

        bool Write_Temporary_(const fs::path& directory, const void* data, size_t size, fs::path* path, std::string* error) {
            static uint64_t sequence = 0;
            FILE* file = nullptr;
            for (int attempt = 0; attempt < 100 && file == nullptr; ++attempt) {
                *path = directory / (".auto-backup-" + std::to_string(SDL_GetTicksNS()) + "-" + std::to_string(++sequence) + ".tmp");
                file = file_io::Open(file_io::Text(*path).c_str(), "wbx");
                if (file == nullptr && errno != EEXIST) break;
            }
            if (file == nullptr) {
                *error = "unable to create temporary archive: " + std::string(strerror(errno));
                path->clear();
                return false;
            }
            mz_zip_archive archive = {};
            const bool initialized = mz_zip_writer_init_cfile(&archive, file, 0);
            bool written = initialized &&
                mz_zip_writer_add_mem(&archive, "SAVE10.GAM", data, size, MZ_DEFAULT_COMPRESSION) &&
                mz_zip_writer_finalize_archive(&archive);
            if (initialized && !mz_zip_writer_end(&archive)) written = false;
            if (fclose(file) != 0) written = false;
            if (!written) *error = "unable to write or finalize ZIP archive";
            return written;
        }
    } // namespace

    bool Write(const char* directory, game_origin::s_date today, const void* data, size_t size, bool player_names, std::string* error) {
        error->clear();
        game_origin::s_origin origin;
        uint32_t seed = 0;
        int32_t turn = 0;
        if (directory == nullptr || !game_origin::Valid_Date(today) ||
            !Read_Info_(data, size, &origin, &seed, &turn)) {
            *error = "invalid autosave or calendar date";
            return false;
        }
        char name[32];
        snprintf(name, sizeof(name), "%04u_%02u_%02u_%08x", static_cast<unsigned>(origin.date.year), static_cast<unsigned>(origin.date.month), static_cast<unsigned>(origin.date.day), seed);
        auto backup_root = file_io::Path(directory);
        if (backup_root.filename().empty()) backup_root = backup_root.parent_path();
        const fs::path folder = backup_root /
            (std::string(name) + (player_names ? origin.player_names : ""));
        snprintf(name, sizeof(name), "%04u_%02u_%02u_%03d", static_cast<unsigned>(today.year), static_cast<unsigned>(today.month), static_cast<unsigned>(today.day), turn);
        const std::string stem = name;
        std::error_code io_error;
        if (!file_io::Plain_Output(backup_root, true) || !file_io::Plain_Output(folder, true)) {
            *error = "refusing aliased or invalid backup directory: " + file_io::Text(folder);
            return false;
        }
        fs::create_directories(folder, io_error);
        if (io_error) {
            *error = "unable to create backup directory: " + io_error.message();
            return false;
        }
        fs::path temporary;
        bool result = false;
        for (uint32_t copy = 1; copy <= 1000000; ++copy) {
            char suffix[24] = {};
            if (copy > 1) snprintf(suffix, sizeof(suffix), "_%03u", copy);
            const fs::path destination = folder / (stem + suffix + ".zip");
            const auto status = fs::symlink_status(destination, io_error);
            if (io_error && io_error != std::errc::no_such_file_or_directory) break;
            io_error.clear();
            const bool exists = fs::exists(status);
            if (exists) {
                if (fs::is_regular_file(status) && Identical_(destination, data, size)) {
                    result = true;
                    break;
                }
                continue;
            }
            if (temporary.empty() && !Write_Temporary_(folder, data, size, &temporary, error)) break;
            Publish_(temporary, destination, &io_error);
            if (!io_error) {
                result = true;
                break;
            }
            if (io_error != std::errc::file_exists) break;
            io_error.clear();
            --copy;
        }
        if (!result && error->empty()) {
            *error = io_error ? io_error.message() : "too many backups for the same turn";
        }
        if (!temporary.empty()) {
            std::error_code cleanup_error;
            fs::remove(temporary, cleanup_error);
        }
        return result;
    }

    void After_Autosave(const void* data, size_t size) {
        if (!SAVEGAME::auto_backup) return;
        std::string error;
        if (!Write(user_paths::Save_Backup_Directory().c_str(), game_origin::Local_Date(), data, size, SAVEGAME::auto_backup_player_names, &error)) {
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Auto-backup failed: %s", error.c_str());
        }
    }
} // namespace auto_backup
