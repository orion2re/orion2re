#include "pch.h"

#include <SDL3/SDL.h>

#include "standalone_save_import.h"
#include "utf8_path.h"

#if defined(__APPLE__)
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <map>

#include <unistd.h>
#endif

namespace startup {
#if defined(__APPLE__)
    namespace {
        namespace fs = std::filesystem;

        constexpr const char* k_marker_name = "save-import-offered";
        constexpr const char* k_temp_prefix = ".orion2re-import-";
        constexpr int k_max_temp_attempts = 1000;

        std::string Upper_(const std::string& name) {
            std::string upper = name;
            for (char& c : upper) {
                if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
            }
            return upper;
        }

        // SAVE*.GAM, any case.
        bool Is_Save_Name_(const std::string& name) {
            const std::string upper = Upper_(name);
            return upper.size() >= 8 && upper.compare(0, 4, "SAVE") == 0 && upper.compare(upper.size() - 4, 4, ".GAM") == 0;
        }

        // Names of regular files (not links) in directory that match SAVE*.GAM, sorted.
        // False when the folder cannot be read.
        bool List_Saves_(const fs::path& directory, std::vector<std::string>* names, bool include_any_type) {
            std::error_code error;
            fs::directory_iterator it(directory, error);
            if (error) return false;
            const fs::directory_iterator end;
            while (it != end) {
                const std::string name = Path_To_Utf8(it->path().filename());
                if (Is_Save_Name_(name)) {
                    std::error_code status_error;
                    const fs::file_status status = it->symlink_status(status_error);
                    if (include_any_type || (!status_error && fs::is_regular_file(status))) names->push_back(name);
                }
                it.increment(error);
                if (error) return false;
            }
            std::sort(names->begin(), names->end());
            return true;
        }

        bool Has_Saves_(const fs::path& directory) {
            std::vector<std::string> names;
            return List_Saves_(directory, &names, false) && !names.empty();
        }

        bool Is_App_Name_(const std::string& name) {
            return name.size() > 4 && Upper_(name).compare(name.size() - 4, 4, ".APP") == 0;
        }

        void Add_Source_(const fs::path& directory, std::vector<fs::path>* sources) {
            if (!Has_Saves_(directory)) return;
            for (const fs::path& known : *sources) {
                std::error_code error;
                if (fs::equivalent(known, directory, error) && !error) return;
            }
            sources->push_back(directory);
        }

        // Fails, leaving to untouched, if to exists.
        bool Rename_No_Replace_(const fs::path& from, const fs::path& to, std::string* error) {
            if (renamex_np(from.c_str(), to.c_str(), RENAME_EXCL) == 0) return true;
            *error = std::generic_category().message(errno);
            return false;
        }

        // Creates a new file with a name no existing file has. Never opens an existing one.
        FILE* Create_Temp_(const fs::path& directory, fs::path* path, std::string* error) {
            for (int attempt = 0; attempt < k_max_temp_attempts; ++attempt) {
                const fs::path candidate = directory / (std::string(k_temp_prefix) + std::to_string(attempt) + ".tmp");
                FILE* file = fopen(candidate.c_str(), "wbx");
                if (file != nullptr) {
                    *path = candidate;
                    return file;
                }
                if (errno != EEXIST) {
                    *error = "unable to create " + Path_To_Utf8(candidate) + ": " + std::generic_category().message(errno);
                    return nullptr;
                }
            }
            *error = "unable to find a free temporary name in " + Path_To_Utf8(directory);
            return nullptr;
        }

        bool Finish_(FILE* file) {
            bool ok = fflush(file) == 0 && ferror(file) == 0;
            ok = ok && fsync(fileno(file)) == 0;
            return fclose(file) == 0 && ok;
        }

        // Source is opened read-only.
        bool Copy_To_Temp_(const fs::path& source, const fs::path& directory, fs::path* temp, std::string* error) {
            FILE* input = fopen(source.c_str(), "rb");
            if (input == nullptr) {
                *error = "unable to read " + Path_To_Utf8(source) + ": " + std::generic_category().message(errno);
                return false;
            }
            FILE* output = Create_Temp_(directory, temp, error);
            if (output == nullptr) {
                fclose(input);
                return false;
            }
            char buffer[65536];
            bool ok = true;
            for (;;) {
                const size_t count = fread(buffer, 1, sizeof(buffer), input);
                if (count > 0 && fwrite(buffer, 1, count, output) != count) {
                    ok = false;
                    break;
                }
                if (count < sizeof(buffer)) {
                    ok = ferror(input) == 0;
                    break;
                }
            }
            fclose(input);
            if (!Finish_(output)) ok = false;
            if (!ok) *error = "unable to copy " + Path_To_Utf8(source) + " to " + Path_To_Utf8(*temp);
            return ok;
        }

        // Files this import has created, so cleanup removes nothing else.
        struct s_created_files {
            std::vector<fs::path> temps;
            std::vector<fs::path> finals;
        };

        void Remove_Created_(const s_created_files& created) {
            std::error_code ignored;
            for (const fs::path& path : created.temps) fs::remove(path, ignored);
            for (const fs::path& path : created.finals) fs::remove(path, ignored);
        }

        // Two names that differ only in case would end up as the same file, so neither is
        // copied; they are returned in skipped.
        bool Import_Saves_(const fs::path& source, const fs::path& data, std::vector<std::string>* skipped,
                           std::string* error) {
            std::vector<std::string> names;
            if (!List_Saves_(source, &names, false)) {
                *error = "unable to read " + Path_To_Utf8(source);
                return false;
            }
            std::map<std::string, std::vector<std::string>> by_final_name;
            for (const std::string& name : names) by_final_name[Upper_(name)].push_back(name);

            s_created_files created;
            std::vector<std::pair<fs::path, fs::path>> pending; // temp, final
            for (const auto& [final_name, variants] : by_final_name) {
                if (variants.size() > 1) {
                    skipped->insert(skipped->end(), variants.begin(), variants.end());
                    continue;
                }
                fs::path temp;
                const bool copied = Copy_To_Temp_(source / Utf8_To_Path(variants[0]), data, &temp, error);
                if (!temp.empty()) created.temps.push_back(temp);
                if (!copied) {
                    Remove_Created_(created);
                    return false;
                }
                pending.emplace_back(temp, data / Utf8_To_Path(final_name));
            }
            for (const auto& [temp, final_path] : pending) {
                std::string rename_error;
                if (!Rename_No_Replace_(temp, final_path, &rename_error)) {
                    *error = "unable to create " + Path_To_Utf8(final_path) + ": " + rename_error;
                    Remove_Created_(created);
                    return false;
                }
                created.finals.push_back(final_path);
                created.temps.erase(std::find(created.temps.begin(), created.temps.end(), temp));
            }
            return true;
        }

        bool Write_Marker_(const fs::path& marker, std::string* error) {
            fs::path temp;
            FILE* file = Create_Temp_(marker.parent_path(), &temp, error);
            if (file == nullptr) return false;
            fputs("offered\n", file);
            bool ok = Finish_(file);
            std::string rename_error;
            if (ok) ok = Rename_No_Replace_(temp, marker, &rename_error);
            if (!ok) {
                std::error_code ignored;
                fs::remove(temp, ignored);
                if (error->empty()) *error = "unable to write " + Path_To_Utf8(marker) + ": " + rename_error;
            }
            return ok;
        }

        void Remember_(const fs::path& marker) {
            std::string error;
            if (!Write_Marker_(marker, &error)) {
                SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "save import: unable to remember the answer: %s", error.c_str());
            }
        }

        // The exact names Create_Temp_ makes: a decimal number without leading zeros.
        bool Is_Temp_Name_(const std::string& name) {
            const std::string prefix = k_temp_prefix;
            const std::string suffix = ".tmp";
            if (name.size() <= prefix.size() + suffix.size() || name.compare(0, prefix.size(), prefix) != 0 ||
                name.compare(name.size() - suffix.size(), suffix.size(), suffix) != 0) {
                return false;
            }
            const std::string number = name.substr(prefix.size(), name.size() - prefix.size() - suffix.size());
            if (number.size() > 1 && number[0] == '0') return false;
            return std::all_of(number.begin(), number.end(), [](char c) { return c >= '0' && c <= '9'; });
        }

        // A killed import can leave temporary files behind. Only files older than a day go: another
        // running copy may be writing a newer one, and reusing its name could publish half a save.
        // Links and anything that is not a regular file stay. Failures are ignored.
        void Remove_Stale_Temps_(const fs::path& data) {
            std::error_code error;
            fs::directory_iterator it(data, error);
            if (error) return;
            const fs::directory_iterator end;
            const auto cutoff = fs::file_time_type::clock::now() - std::chrono::hours(24);
            while (!error && it != end) {
                if (Is_Temp_Name_(Path_To_Utf8(it->path().filename()))) {
                    std::error_code status_error;
                    const fs::file_status status = it->symlink_status(status_error);
                    if (!status_error && fs::is_regular_file(status)) {
                        const fs::file_time_type modified = fs::last_write_time(it->path(), status_error);
                        if (!status_error && modified < cutoff) {
                            std::error_code ignored;
                            fs::remove(it->path(), ignored);
                        }
                    }
                }
                it.increment(error);
            }
        }

        std::string Join_(const std::vector<std::string>& names) {
            std::string text;
            for (const std::string& name : names) text += (text.empty() ? "" : ", ") + name;
            return text;
        }
    } // namespace

    std::vector<std::string> Find_Save_Import_Sources(const std::string& game_directory) {
        std::vector<fs::path> sources;
        const fs::path game = Utf8_To_Path(game_directory);
        Add_Source_(game, &sources);
        fs::path prefix;
        for (const fs::path& part : game) {
            prefix /= part;
            if (Is_App_Name_(Path_To_Utf8(part))) {
                Add_Source_(prefix, &sources);
                Add_Source_(prefix.parent_path(), &sources);
                break;
            }
        }
        std::vector<std::string> result;
        for (const fs::path& source : sources) result.push_back(Path_To_Utf8(source));
        return result;
    }

    e_save_import_result Offer_Save_Import(const std::string& config_directory, const std::string& data_directory,
                                           const std::string& game_directory, const s_save_import_prompts* prompts) {
        const fs::path data = Utf8_To_Path(data_directory);
        Remove_Stale_Temps_(data);

        const fs::path marker = Utf8_To_Path(config_directory) / k_marker_name;
        std::error_code error;
        const fs::file_status marker_status = fs::symlink_status(marker, error);
        // A missing marker may or may not be reported as an error, depending on the library.
        if (marker_status.type() != fs::file_type::not_found) return SAVE_IMPORT_NOT_OFFERED;

        std::vector<std::string> existing;
        // An unreadable folder may hold saves, so it is not touched either.
        if (!List_Saves_(data, &existing, true) || !existing.empty()) return SAVE_IMPORT_NOT_OFFERED;

        std::vector<std::string> sources = Find_Save_Import_Sources(game_directory);
        if (sources.empty()) return SAVE_IMPORT_NOT_OFFERED;

        int choice = -1;
        if (!prompts->offer(prompts->userdata, sources, &choice)) {
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "save import: the offer could not be shown");
            return SAVE_IMPORT_UNAVAILABLE;
        }
        if (choice < 0 || choice >= static_cast<int>(sources.size())) {
            Remember_(marker);
            return SAVE_IMPORT_DECLINED;
        }

        std::vector<std::string> skipped;
        std::string import_error;
        if (!Import_Saves_(Utf8_To_Path(sources[choice]), data, &skipped, &import_error)) {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "save import: %s", import_error.c_str());
            prompts->report(prompts->userdata,
                            "Your saved games could not be copied: " + import_error +
                                "\n\nNothing was added and your original saves were not changed. "
                                "The game will start now, and you will be asked again next time.",
                            true);
            return SAVE_IMPORT_FAILED;
        }
        Remember_(marker);
        if (!skipped.empty()) {
            prompts->report(prompts->userdata,
                            "These saves were not copied because their names differ only in upper and lower case: " +
                                Join_(skipped) + ". Your original saves were not changed.",
                            false);
        }
        return SAVE_IMPORT_IMPORTED;
    }
#else
    // Only the macOS standalone app imports saves; elsewhere nothing is ever offered.
    std::vector<std::string> Find_Save_Import_Sources(const std::string&) {
        return {};
    }

    e_save_import_result Offer_Save_Import(const std::string&, const std::string&, const std::string&,
                                           const s_save_import_prompts*) {
        return SAVE_IMPORT_NOT_OFFERED;
    }
#endif

    namespace {
        constexpr int k_dont_copy_button = 1000;

        bool Show_Offer_(void*, const std::vector<std::string>& sources, int* choice) {
            std::string message;
            std::vector<std::string> labels;
            if (sources.size() == 1) {
                message = "Orion2 Redone found saved games from Master of Orion 2 in:\n\n" + sources[0] +
                          "\n\nCopy them into Orion2 Redone?";
                labels.push_back("Copy");
            } else {
                message = "Orion2 Redone found saved games from Master of Orion 2 in these folders:\n\n";
                for (size_t i = 0; i < sources.size(); ++i) {
                    message += std::to_string(i + 1) + ". " + sources[i] + "\n";
                    labels.push_back("Copy from " + std::to_string(i + 1));
                }
                message += "\nChoose the folder to copy from.";
            }
            message += "\n\nThe originals stay where they are and are not changed.";

            std::vector<SDL_MessageBoxButtonData> buttons;
            for (size_t i = 0; i < labels.size(); ++i) {
                buttons.push_back({i == 0 ? SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT : 0, static_cast<int>(i), labels[i].c_str()});
            }
            buttons.push_back({SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, k_dont_copy_button, "Don't Copy"});
            SDL_MessageBoxData data = {};
            data.flags = SDL_MESSAGEBOX_INFORMATION;
            data.title = "Orion2 Redone";
            data.message = message.c_str();
            data.numbuttons = static_cast<int>(buttons.size());
            data.buttons = buttons.data();
            int button = k_dont_copy_button;
            if (!SDL_ShowMessageBox(&data, &button)) {
                SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "save import: unable to show message: %s", SDL_GetError());
                return false;
            }
            // A closed box reports -1, which is Don't Copy like any other unknown id.
            *choice = button >= 0 && button < static_cast<int>(sources.size()) ? button : -1;
            return true;
        }

        void Show_Report_(void*, const std::string& message, bool is_error) {
            if (!SDL_ShowSimpleMessageBox(is_error ? SDL_MESSAGEBOX_ERROR : SDL_MESSAGEBOX_WARNING, "Orion2 Redone",
                                          message.c_str(), nullptr)) {
                SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "save import: unable to show message: %s", SDL_GetError());
            }
        }
    } // namespace

    const s_save_import_prompts g_sdl_save_import_prompts = {nullptr, Show_Offer_, Show_Report_};
} // namespace startup
