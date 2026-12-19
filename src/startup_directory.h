#pragma once

#include <string>

namespace startup {
    bool Resolve_Game_Asset_Directory(const std::string& path, std::string* directory, std::string* error);
    // True when executable_path (already symlink-resolved) lies in
    // <X>.app/Contents/MacOS/ and <X>.app/Contents/Resources/data/base.zip is a
    // regular file. Pure path logic, so it is testable on every host.
    bool Find_Standalone_Resources(const std::string& executable_path, std::string* resources_directory);
    // Applies the above to the running executable; false off macOS.
    bool Get_Standalone_Resources(std::string* resources_directory);
    bool Set_Working_Directory(const std::string& path, std::string* error);
    bool Set_Game_Directory(std::string* directory, std::string* error);
    bool Resolve_Data_Directory(const std::string& game_directory, const char* installed_datadir, std::string* directory);
} // namespace startup
