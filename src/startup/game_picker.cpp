#include <SDL3/SDL.h>

#include "startup/platform_services.h"

namespace startup {
    bool Confirm_Unrecognized_Game(const std::string& message) {
        const SDL_MessageBoxButtonData buttons[] = {
            {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Use these files"},
            {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Choose another folder"},
        };
        SDL_MessageBoxData box = {};
        box.flags = SDL_MESSAGEBOX_WARNING;
        box.title = "Orion2 Redone — Unrecognized Assets";
        box.message = message.c_str();
        box.numbuttons = SDL_arraysize(buttons);
        box.buttons = buttons;
        int choice = 0;
        return SDL_ShowMessageBox(&box, &choice) && choice == 1;
    }
} // namespace startup
