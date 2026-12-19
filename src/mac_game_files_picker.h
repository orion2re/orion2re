#pragma once

#include <string>

namespace mac_picker {
    // Shows message with Choose and Quit buttons. Returns false only when the player quits.
    bool Ask_To_Choose_Game_Files(const std::string& message);
    // Opens a modal panel for one app or folder. Returns false when the player cancels.
    // Main thread only; safe before SDL video starts.
    bool Choose_Game_Files(std::string* selection);
} // namespace mac_picker
