#include "pch.h"

#include <chrono>
#include <filesystem>
#include <fstream>

#include "doctest/doctest.h"
#include "game/vfs.h"
#include "startup_directory.h"

namespace {
    namespace fs = std::filesystem;

    struct s_startup_directory_fixture {
        fs::path original_directory = fs::current_path();
        fs::path executable_directory;
        fs::path game_files;
        fs::path launch_directory;
        std::string relative_directory;

        s_startup_directory_fixture() {
            const char* base_path = SDL_GetBasePath();
            DOCTEST_REQUIRE(base_path != nullptr);
            executable_directory = fs::path(std::u8string(base_path, base_path + strlen(base_path)));
            relative_directory = "orion2re-startup-" +
                std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
            game_files = executable_directory / relative_directory;
            launch_directory = fs::temp_directory_path() / (relative_directory + "-launcher");
            fs::create_directories(game_files);
            fs::create_directories(launch_directory / relative_directory);
        }

        ~s_startup_directory_fixture() {
            vfs::Shutdown();
            std::error_code error;
            fs::current_path(original_directory, error);
            fs::remove_all(game_files, error);
            fs::remove_all(launch_directory, error);
        }
    };

    void Write_File_(const fs::path& path, const char* contents) {
        std::ofstream output(path, std::ios::binary);
        DOCTEST_REQUIRE(output.good());
        output << contents;
        DOCTEST_REQUIRE(output.good());
    }

    std::string Read_Vfs_File_(const std::string& path) {
        s_vfs_file* file = vfs::fopen(path.c_str(), "rb");
        if (file == nullptr) return {};
        const int32_t size = vfs::fsize(file);
        std::string contents(size > 0 ? static_cast<size_t>(size) : 0, '\0');
        if (!contents.empty()) {
            vfs::fread(contents.data(), 1, contents.size(), file);
        }
        vfs::fclose(file);
        return contents;
    }
} // namespace

DOCTEST_TEST_CASE("startup uses the executable directory instead of the launcher's working directory") {
    s_startup_directory_fixture fixture;
    Write_File_(fixture.game_files / "asset.dat", "executable data");
    Write_File_(fixture.game_files / "config.cfg", "executable config");
    Write_File_(fixture.launch_directory / fixture.relative_directory / "asset.dat", "launcher data");
    Write_File_(fixture.launch_directory / fixture.relative_directory / "config.cfg", "launcher config");
    fs::current_path(fixture.launch_directory);

    std::string directory;
    std::string error = "previous error";
    DOCTEST_REQUIRE(startup::Set_Game_Directory(&directory, &error));
    DOCTEST_CHECK(error.empty());
    DOCTEST_CHECK(fs::equivalent(fs::path(std::u8string(directory.begin(), directory.end())), fixture.executable_directory));
    DOCTEST_CHECK(fs::equivalent(fs::current_path(), fixture.executable_directory));

    DOCTEST_REQUIRE(vfs::Init(directory.c_str()) == 1);
    DOCTEST_CHECK(Read_Vfs_File_(fixture.relative_directory + "/asset.dat") == "executable data");
    DOCTEST_CHECK(Read_Vfs_File_(fixture.relative_directory + "/config.cfg") == "executable config");

    // Legacy relative file I/O must use the same directory as the VFS.
    std::ifstream input(fs::path(fixture.relative_directory) / "asset.dat");
    std::string contents;
    std::getline(input, contents);
    DOCTEST_CHECK(contents == "executable data");
    Write_File_(fs::path(fixture.relative_directory) / "settings.ini", "saved settings");
    DOCTEST_CHECK(fs::exists(fixture.game_files / "settings.ini"));
    DOCTEST_CHECK_FALSE(fs::exists(fixture.launch_directory / fixture.relative_directory / "settings.ini"));
}

DOCTEST_TEST_CASE("runtime data prefers executable assets then installed assets without changing cwd") {
    s_startup_directory_fixture fixture;
    const fs::path portable = fixture.game_files / "portable";
    const fs::path installed = fixture.game_files / "installed";
    fs::create_directories(portable / "data");
    fs::create_directories(installed / "data");
    Write_File_(installed / "data" / "base.zip", "installed marker");
    fs::current_path(fixture.launch_directory);
    std::string directory;
    const std::string installed_path = installed.string();
    DOCTEST_REQUIRE(startup::Resolve_Data_Directory(portable.string(), installed_path.c_str(), &directory));
    DOCTEST_CHECK(directory == installed_path);
    DOCTEST_CHECK(fs::equivalent(fs::current_path(), fixture.launch_directory));

    Write_File_(portable / "data" / "base.zip", "portable marker");
    DOCTEST_REQUIRE(startup::Resolve_Data_Directory(portable.string(), installed_path.c_str(), &directory));
    DOCTEST_CHECK(directory == portable.string());
    fs::remove(portable / "data" / "base.zip");
    fs::remove(installed / "data" / "base.zip");
    DOCTEST_REQUIRE(startup::Resolve_Data_Directory(portable.string(), installed_path.c_str(), &directory));
    DOCTEST_CHECK(directory == portable.string());
    DOCTEST_REQUIRE(startup::Resolve_Data_Directory(portable.string(), nullptr, &directory));
    DOCTEST_CHECK(directory == portable.string());
    DOCTEST_CHECK_FALSE(startup::Resolve_Data_Directory(portable.string(), nullptr, nullptr));
}

DOCTEST_TEST_CASE("explicit original game directory resolves at launch and leaves runtime data separate") {
    s_startup_directory_fixture fixture;
    fs::current_path(fixture.launch_directory);
    std::string assets;
    std::string error;
    DOCTEST_REQUIRE(startup::Resolve_Game_Asset_Directory(fixture.relative_directory, &assets, &error));
    DOCTEST_CHECK(fs::equivalent(fs::path(assets), fixture.launch_directory / fixture.relative_directory));
    DOCTEST_CHECK(fs::equivalent(fs::current_path(), fixture.launch_directory));
    Write_File_(fs::path(assets) / "DIPLOMAT.LBX", "original asset");
    Write_File_(fixture.game_files / "config.cfg", "build configuration");
    DOCTEST_REQUIRE(vfs::Init(fixture.game_files.string().c_str()) == 1);
    DOCTEST_REQUIRE(vfs::Add_Raw_Search_Path(assets.c_str()) == 1);
    DOCTEST_CHECK(Read_Vfs_File_("diplomat.lbx") == "original asset");
    DOCTEST_CHECK(Read_Vfs_File_("config.cfg") == "build configuration");

    DOCTEST_CHECK_FALSE(startup::Resolve_Game_Asset_Directory("missing", &assets, &error));
    DOCTEST_CHECK_FALSE(error.empty());
    DOCTEST_CHECK_FALSE(startup::Resolve_Game_Asset_Directory((fixture.game_files / "config.cfg").string(), &assets, &error));
    DOCTEST_REQUIRE(startup::Resolve_Game_Asset_Directory("", &assets, &error));
    DOCTEST_CHECK(assets.empty());
    DOCTEST_CHECK(error.empty());
}

namespace {
    // Fake .app trees under a temp directory; only paths matter, not contents.
    struct s_bundle_fixture {
        fs::path root = fs::temp_directory_path() /
            ("orion2re-bundle-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        s_bundle_fixture() { fs::create_directories(root); }
        ~s_bundle_fixture() {
            std::error_code error;
            fs::remove_all(root, error);
        }
    };

    void Make_Bundle_(const fs::path& app, bool with_data) {
        fs::create_directories(app / "Contents" / "MacOS");
        Write_File_(app / "Contents" / "MacOS" / "orion2re", "exe");
        if (with_data) {
            fs::create_directories(app / "Contents" / "Resources" / "data");
            Write_File_(app / "Contents" / "Resources" / "data" / "base.zip", "zip");
        }
    }
} // namespace

DOCTEST_TEST_CASE("standalone resources are found for a real bundle") {
    s_bundle_fixture fixture;
    const fs::path app = fixture.root / "Orion2 Redone.app";
    Make_Bundle_(app, true);
    std::string resources = "stale";
    DOCTEST_REQUIRE(startup::Find_Standalone_Resources((app / "Contents" / "MacOS" / "orion2re").string(), &resources));
    DOCTEST_CHECK(resources == (app / "Contents" / "Resources").string() + "/");
    DOCTEST_CHECK_FALSE(startup::Find_Standalone_Resources("x", nullptr));
}

DOCTEST_TEST_CASE("standalone resources are not found without bundled data") {
    s_bundle_fixture fixture;
    const fs::path app = fixture.root / "Empty.app";
    Make_Bundle_(app, false);
    std::string resources;
    DOCTEST_CHECK_FALSE(startup::Find_Standalone_Resources((app / "Contents" / "MacOS" / "orion2re").string(), &resources));
    DOCTEST_CHECK(resources.empty());
    // A base.zip that is not a regular file does not count.
    fs::create_directories(app / "Contents" / "Resources" / "data" / "base.zip");
    DOCTEST_CHECK_FALSE(startup::Find_Standalone_Resources((app / "Contents" / "MacOS" / "orion2re").string(), &resources));
}

DOCTEST_TEST_CASE("the existing symlink app layout is not standalone") {
    s_bundle_fixture fixture;
    // The symlink app's executable resolves into the build tree, beside its data.
    const fs::path build = fixture.root / "build";
    fs::create_directories(build / "data");
    Write_File_(build / "data" / "base.zip", "zip");
    Write_File_(build / "orion2re", "exe");
    const fs::path app = fixture.root / "Link.app";
    fs::create_directories(app / "Contents" / "MacOS");
    std::error_code error;
    fs::create_symlink(build / "orion2re", app / "Contents" / "MacOS" / "orion2re", error);
    if (error) return; // This system cannot create symlinks.
    std::string resources;
    // Callers pass the resolved path.
    DOCTEST_CHECK_FALSE(startup::Find_Standalone_Resources(fs::canonical(app / "Contents" / "MacOS" / "orion2re").string(), &resources));
    DOCTEST_CHECK_FALSE(startup::Find_Standalone_Resources((build / "orion2re").string(), &resources));
}

DOCTEST_TEST_CASE("plain directories and misplaced executables are not standalone") {
    s_bundle_fixture fixture;
    std::string resources;
    fs::create_directories(fixture.root / "MacOS");
    Write_File_(fixture.root / "MacOS" / "orion2re", "exe");
    DOCTEST_CHECK_FALSE(startup::Find_Standalone_Resources((fixture.root / "MacOS" / "orion2re").string(), &resources));
    // Right shape, but not inside a .app directory.
    const fs::path fake = fixture.root / "NotApp";
    Make_Bundle_(fake, true);
    DOCTEST_CHECK_FALSE(startup::Find_Standalone_Resources((fake / "Contents" / "MacOS" / "orion2re").string(), &resources));
    // Data present but executable not in Contents/MacOS.
    const fs::path app = fixture.root / "Odd.app";
    Make_Bundle_(app, true);
    DOCTEST_CHECK_FALSE(startup::Find_Standalone_Resources((app / "Contents" / "orion2re").string(), &resources));
    DOCTEST_CHECK_FALSE(startup::Find_Standalone_Resources("orion2re", &resources));
    DOCTEST_CHECK_FALSE(startup::Find_Standalone_Resources("", &resources));
}

DOCTEST_TEST_CASE("Set_Working_Directory changes the directory and reports failure") {
    s_startup_directory_fixture fixture;
    std::string error;
    DOCTEST_REQUIRE(startup::Set_Working_Directory(fixture.launch_directory.string(), &error));
    DOCTEST_CHECK(fs::equivalent(fs::current_path(), fixture.launch_directory));
    DOCTEST_CHECK_FALSE(startup::Set_Working_Directory((fixture.launch_directory / "missing").string(), &error));
    DOCTEST_CHECK_FALSE(error.empty());
    DOCTEST_CHECK(fs::equivalent(fs::current_path(), fixture.launch_directory));
    DOCTEST_CHECK_FALSE(startup::Set_Working_Directory("x", nullptr));
}
