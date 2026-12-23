#include <SDL3/SDL.h>
#include <yyjson.h>

#include <array>
#include <cstdlib>
#include <fstream>

#include "game/file_io.h"
#include "startup/game_location.h"

namespace startup {
    namespace {
        namespace fs = std::filesystem;
        constexpr size_t LOCATION_LIMIT = 16384;
        constexpr const char* LOCATION_NAME = "paths.json";
    } // namespace

    bool Load_Game_Location(const fs::path& writable_directory, fs::path* game) {
        const auto location = writable_directory / LOCATION_NAME;
        std::error_code error;
        if (!fs::is_regular_file(location, error)) return false;
        std::ifstream file(location, std::ios::binary);
        std::array<char, LOCATION_LIMIT + 1> text;
        file.read(text.data(), static_cast<std::streamsize>(text.size()));
        if (!file.eof() || file.bad() || file.gcount() <= 0) return false;
        yyjson_doc* doc = yyjson_read(text.data(), static_cast<size_t>(file.gcount()), 0);
        if (doc == nullptr) return false;
        const auto root = yyjson_doc_get_root(doc);
        const auto value = yyjson_obj_get(root, "original_game_directory");
        bool valid = yyjson_get_uint(yyjson_obj_get(root, "version")) == 1 && yyjson_is_str(value);
        if (valid) {
            const std::string path(yyjson_get_str(value), yyjson_get_len(value));
            valid = path.find('\0') == std::string::npos && file_io::Path(path).is_absolute();
            if (valid) *game = file_io::Path(path);
        }
        yyjson_doc_free(doc);
        return valid;
    }

    bool Save_Game_Location(const fs::path& writable_directory, const fs::path& game, std::string* error) {
        const auto location = writable_directory / LOCATION_NAME;
        if (!game.is_absolute() || !file_io::Plain_Output(location, false)) {
            *error = "Cannot remember game location: expected an absolute game path and a regular path configuration.";
            return false;
        }
        yyjson_mut_doc* doc = yyjson_mut_doc_new(nullptr);
        if (doc == nullptr) {
            *error = "Unable to allocate path configuration.";
            return false;
        }
        auto root = yyjson_mut_obj(doc);
        yyjson_mut_doc_set_root(doc, root);
        const std::string path = file_io::Text(game);
        size_t size = 0;
        const bool built = yyjson_mut_obj_add_uint(doc, root, "version", 1) &&
            yyjson_mut_obj_add_strcpy(doc, root, "original_game_directory", path.c_str());
        char* json = built ? yyjson_mut_write(doc, YYJSON_WRITE_PRETTY, &size) : nullptr;
        yyjson_mut_doc_free(doc);
        if (json == nullptr || size > LOCATION_LIMIT) {
            free(json);
            *error = "Unable to encode path configuration.";
            return false;
        }
        fs::path temporary;
        FILE* file = nullptr;
        for (int attempt = 0; attempt < 16; ++attempt) {
            temporary = writable_directory / (".paths-" + std::to_string(SDL_GetTicksNS()) + "-" + std::to_string(attempt) + ".tmp");
            file = file_io::Open(file_io::Text(temporary).c_str(), "wbx");
            if (file != nullptr || errno != EEXIST) break;
        }
        const bool created = file != nullptr;
        bool ok = created;
        if (created) {
            ok = fwrite(json, 1, size, file) == size;
            if (fclose(file) != 0) ok = false;
        }
        free(json);
        std::error_code code;
        if (ok) {
#if defined(_WIN32)
            ok = MoveFileExW(temporary.c_str(), location.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
            fs::rename(temporary, location, code);
            ok = !code;
#endif
        }
        if (!ok) {
            if (created) fs::remove(temporary, code);
            *error = "Unable to remember game location in " + file_io::Text(location);
        }
        return ok;
    }
} // namespace startup
