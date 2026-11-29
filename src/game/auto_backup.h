#pragma once

#include <cstddef>
#include <string>

#include "game/game_origin.h"

namespace auto_backup {
    bool Write(const char* directory, game_origin::s_date today, const void* data, size_t size, bool player_names, std::string* error);
    void After_Autosave(const void* data, size_t size);
} // namespace auto_backup
