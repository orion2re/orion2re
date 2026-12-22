#import <AppKit/AppKit.h>
#include <SDL3/SDL.h>
#include <mach-o/dyld.h>

#include "startup/platform_services.h"
#include "game/file_io.h"

namespace startup {
    namespace {
        namespace fs = std::filesystem;

        fs::path User_Directory_(NSSearchPathDirectory directory) {
            NSURL* url = [[[NSFileManager defaultManager] URLsForDirectory:directory inDomains:NSUserDomainMask] firstObject];
            const char* text = [[url path] UTF8String];
            return text != nullptr ? file_io::Path(text) : fs::path();
        }

        bool Get_Context_(s_platform_context* context, std::string* error) {
            *context = {};
            uint32_t size = 0;
            _NSGetExecutablePath(nullptr, &size);
            std::vector<char> buffer(size);
            if (size == 0 || _NSGetExecutablePath(buffer.data(), &size) != 0) {
                *error = "Cannot resolve executable path.";
                return false;
            }
            std::error_code code;
            const auto executable = fs::canonical(file_io::Path(buffer.data()), code);
            if (code) {
                *error = "Cannot resolve executable: " + code.message();
                return false;
            }
            context->executable_directory = executable.parent_path();
            const auto contents = executable.parent_path().parent_path();
            if (executable.parent_path().filename() == "MacOS" && contents.filename() == "Contents" && contents.parent_path().extension() == ".app") {
                context->bundle_directory = contents.parent_path();
            }
            @autoreleasepool {
                const char* home = [NSHomeDirectory() UTF8String];
                if (home != nullptr) context->home = file_io::Path(home);
                const auto support = User_Directory_(NSApplicationSupportDirectory);
                if (!support.empty()) {
                    context->user_directory = support / "orion2re";
                    context->steam_roots.push_back(support / "Steam");
                }
                for (NSURL* url in [[NSFileManager defaultManager] URLsForDirectory:NSApplicationDirectory inDomains:NSUserDomainMask | NSLocalDomainMask]) {
                    context->game_roots.push_back({file_io::Path([[url path] UTF8String]), "GOG application"});
                }
            }
            if (!context->user_directory.empty()) context->game_roots.insert(context->game_roots.begin(), {context->user_directory / "game", "user game directory"});
            if (!context->bundle_directory.empty()) context->game_roots.push_back({context->bundle_directory.parent_path(), "beside application"});
            return true;
        }

        e_picker_result Pick_Game_(const std::string& message, fs::path* selection, std::string* error) {
            // Let SDL register its NSApplication before an AppKit panel creates NSApp.
            if ((SDL_WasInit(SDL_INIT_VIDEO) & SDL_INIT_VIDEO) == 0 && !SDL_InitSubSystem(SDL_INIT_VIDEO)) {
                *error = SDL_GetError();
                return PICKER_ERROR;
            }
            @autoreleasepool {
                [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
                [NSApp activateIgnoringOtherApps:YES];
                NSOpenPanel* panel = [NSOpenPanel openPanel];
                [panel setCanChooseFiles:YES];
                [panel setCanChooseDirectories:YES];
                [panel setAllowsMultipleSelection:NO];
                [panel setTreatsFilePackagesAsDirectories:NO];
                [panel setTitle:@"Orion2 Redone — Original Game Files"];
                [panel setMessage:[NSString stringWithUTF8String:message.c_str()]];
                if ([panel runModal] != NSModalResponseOK) return PICKER_CANCELLED;
                const char* path = [[[panel URL] path] UTF8String];
                if (path == nullptr) {
                    *error = "The selected path cannot be represented as UTF-8.";
                    return PICKER_ERROR;
                }
                *selection = file_io::Path(path);
                return PICKER_SELECTED;
            }
        }
    } // namespace

    const s_platform_services* Native_Platform_Services() {
        static const s_platform_services services = {Get_Context_, Pick_Game_, Confirm_Unrecognized_Game};
        return &services;
    }
} // namespace startup
