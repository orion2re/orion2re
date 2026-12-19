// Compiled without ARC (the project's default), so every object here is autoreleased
// and owned by the pool below; nothing is retained or allocated by hand.
#import <Cocoa/Cocoa.h>

#include <SDL3/SDL.h>

#include "mac_game_files_picker.h"

namespace mac_picker {
    namespace {
        constexpr int k_button_quit = 0;
        constexpr int k_button_choose = 1;
    } // namespace

    bool Ask_To_Choose_Game_Files(const std::string& message) {
        // First listed is the default (Return) button on Cocoa; Escape quits.
        const SDL_MessageBoxButtonData buttons[] = {
            {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, k_button_choose, "Choose"},
            {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, k_button_quit, "Quit"},
        };
        SDL_MessageBoxData data = {};
        data.flags = SDL_MESSAGEBOX_INFORMATION;
        data.title = "Orion2 Redone";
        data.message = message.c_str();
        data.numbuttons = SDL_arraysize(buttons);
        data.buttons = buttons;
        int button = k_button_choose;
        // SDL's Cocoa message box registers SDL's NSApplication and activates it before
        // the panel opens, so the panel must not create its own NSApp. If the box cannot be
        // shown, NSApp may not exist, so the flow stops instead of opening the panel.
        if (!SDL_ShowMessageBox(&data, &button)) {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "game files: unable to show message: %s", SDL_GetError());
            return false;
        }
        return button != k_button_quit;
    }

    bool Choose_Game_Files(std::string* selection) {
        @autoreleasepool {
            NSOpenPanel* panel = [NSOpenPanel openPanel];
            // An application bundle counts as a file to NSOpenPanel, so both must be allowed.
            [panel setCanChooseFiles:YES];
            [panel setCanChooseDirectories:YES];
            [panel setAllowsMultipleSelection:NO];
            [panel setTreatsFilePackagesAsDirectories:NO];
            [panel setMessage:@"Choose the Master of Orion 2 app or its game folder."];
            [panel setPrompt:@"Choose"];
            // No window exists yet, so bring the application forward before the panel.
            if (@available(macOS 14.0, *)) {
                [NSApp activate];
            } else {
                [[NSRunningApplication currentApplication] activateWithOptions:NSApplicationActivateAllWindows];
            }
            if ([panel runModal] != NSModalResponseOK) return false;
            const char* path = [[[panel URL] path] UTF8String];
            if (path == nullptr) return false;
            *selection = path;
            return true;
        }
    }
} // namespace mac_picker
