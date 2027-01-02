#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>

#include "startup/platform_services.h"

namespace startup {
    namespace {
        namespace fs = std::filesystem;

        fs::path Known_Folder_(REFKNOWNFOLDERID id) {
            PWSTR text = nullptr;
            if (FAILED(SHGetKnownFolderPath(id, 0, nullptr, &text))) return {};
            fs::path path(text);
            CoTaskMemFree(text);
            return path;
        }

        fs::path Registry_Path_(HKEY root, const wchar_t* key, const wchar_t* value, DWORD view) {
            DWORD size = 0;
            const DWORD flags = RRF_RT_REG_SZ | view;
            if (RegGetValueW(root, key, value, flags, nullptr, nullptr, &size) != ERROR_SUCCESS || size > 65536 || size < sizeof(wchar_t)) return {};
            std::vector<wchar_t> text(size / sizeof(wchar_t) + 1, L'\0');
            if (RegGetValueW(root, key, value, flags, nullptr, text.data(), &size) != ERROR_SUCCESS) return {};
            return fs::path(text.data());
        }

        bool Get_Context_(s_platform_context* context, std::string* error) {
            *context = {};
            std::vector<wchar_t> text(32768, L'\0');
            const DWORD size = GetModuleFileNameW(nullptr, text.data(), static_cast<DWORD>(text.size()));
            if (size == 0 || size >= text.size()) {
                *error = "Cannot resolve executable path.";
                return false;
            }
            std::error_code code;
            context->executable_directory = fs::canonical(fs::path(text.data()), code).parent_path();
            if (code) {
                *error = "Cannot resolve executable: " + code.message();
                return false;
            }
            context->home = Known_Folder_(FOLDERID_Profile);
            const auto local = Known_Folder_(FOLDERID_LocalAppData);
            if (!local.empty()) context->user_directory = local / L"orion2re";
            return true;
        }

        void Collect_Install_Roots_(s_platform_context* context) {
            for (HKEY hive : {HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE}) {
                for (DWORD view : {DWORD(RRF_SUBKEY_WOW6432KEY), DWORD(RRF_SUBKEY_WOW6464KEY)}) {
                    const auto gog = Registry_Path_(hive, L"SOFTWARE\\GOG.com\\Games\\1207661633", L"path", view);
                    if (!gog.empty()) context->game_roots.push_back({gog, "GOG registry"});
                    for (const wchar_t* value : {L"SteamPath", L"InstallPath"}) {
                        const auto steam = Registry_Path_(hive, L"SOFTWARE\\Valve\\Steam", value, view);
                        if (!steam.empty()) context->steam_roots.push_back(steam);
                    }
                }
            }
            for (const auto& files : {Known_Folder_(FOLDERID_ProgramFiles), Known_Folder_(FOLDERID_ProgramFilesX86)}) {
                if (files.empty()) continue;
                context->steam_roots.push_back(files / L"Steam");
                context->game_roots.push_back({files / L"GOG Galaxy/Games", "GOG Galaxy"});
            }
            context->game_roots.push_back({L"C:/GOG Games", "GOG"});
            if (!context->user_directory.empty()) context->game_roots.insert(context->game_roots.begin(), {context->user_directory / L"game", "user game directory"});
        }

        e_picker_result Pick_Game_(const std::string& message, fs::path* selection, std::string* error) {
            const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
            if (FAILED(initialized)) {
                *error = "Cannot initialize the Windows folder picker.";
                return PICKER_ERROR;
            }
            IFileOpenDialog* dialog = nullptr;
            HRESULT result = CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog));
            e_picker_result status = PICKER_ERROR;
            if (SUCCEEDED(result)) {
                DWORD options = 0;
                result = dialog->GetOptions(&options);
                if (SUCCEEDED(result)) result = dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
                const int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, message.c_str(), -1, nullptr, 0);
                std::vector<wchar_t> title(count > 0 ? count : 1, L'\0');
                if (count > 0) MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, message.c_str(), -1, title.data(), count);
                dialog->SetTitle(title.data());
                if (SUCCEEDED(result)) result = dialog->Show(nullptr);
                if (result == HRESULT_FROM_WIN32(ERROR_CANCELLED))
                    status = PICKER_CANCELLED;
                else if (SUCCEEDED(result)) {
                    IShellItem* item = nullptr;
                    result = dialog->GetResult(&item);
                    if (SUCCEEDED(result)) {
                        PWSTR path = nullptr;
                        result = item->GetDisplayName(SIGDN_FILESYSPATH, &path);
                        if (SUCCEEDED(result)) {
                            *selection = fs::path(path);
                            CoTaskMemFree(path);
                            status = PICKER_SELECTED;
                        }
                        item->Release();
                    }
                }
                dialog->Release();
            }
            CoUninitialize();
            if (status == PICKER_ERROR) *error = "Unable to show the Windows folder picker; supply game-dir.";
            return status;
        }
    } // namespace

    const s_platform_services* Native_Platform_Services() {
        static const s_platform_services services = {Get_Context_, Pick_Game_, Confirm_Unrecognized_Game, Collect_Install_Roots_};
        return &services;
    }
} // namespace startup
