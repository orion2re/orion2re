#pragma once

#if defined(ORION2RE_DEBUG_BUILD)
#include "startup_options.h"

namespace game { struct s_game; }

namespace save_load_smoke {
    bool Prepare(const startup::s_startup_options* options, std::string* error);
    bool Is_Enabled();
    const char* Workspace();
    bool Enter_Workspace(std::string* error);
    void Run(game::s_game& owner);
    int Exit_Status();
} // namespace save_load_smoke
#endif
