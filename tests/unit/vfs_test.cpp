#include "pch.h"

#include "doctest/doctest.h"

#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include "game/vfs.h"

#include "miniz.h"

namespace test_vfs_detail {
    namespace fs = std::filesystem;

    class Scoped_Vfs_Log_Capture {
      public:
        Scoped_Vfs_Log_Capture() {
            SDL_GetLogOutputFunction(&previous_output_, &previous_userdata_);
            previous_priority_ = SDL_GetLogPriority(SDL_LOG_CATEGORY_APPLICATION);
            SDL_SetLogPriority(SDL_LOG_CATEGORY_APPLICATION, SDL_LOG_PRIORITY_INFO);
            SDL_SetLogOutputFunction([](void* userdata, int category, SDL_LogPriority priority, const char* message) {
                if (category != SDL_LOG_CATEGORY_APPLICATION) return;
                auto* capture = static_cast<Scoped_Vfs_Log_Capture*>(userdata);
                if (priority == SDL_LOG_PRIORITY_WARN) capture->warnings += std::string(message) + "\n";
                if (priority == SDL_LOG_PRIORITY_INFO) capture->info += std::string(message) + "\n";
            },
                this);
        }

        ~Scoped_Vfs_Log_Capture() {
            SDL_SetLogOutputFunction(previous_output_, previous_userdata_);
            SDL_SetLogPriority(SDL_LOG_CATEGORY_APPLICATION, previous_priority_);
        }

        std::string warnings;
        std::string info;

      private:
        SDL_LogOutputFunction previous_output_ = nullptr;
        void* previous_userdata_ = nullptr;
        SDL_LogPriority previous_priority_;
    };

    std::string Read_Vfs_File_(const char* path) {
        s_vfs_file* file = vfs::fopen(path, "rb");
        if (file == nullptr) return {};
        const int32_t size = vfs::fsize(file);
        std::string result(size > 0 ? static_cast<size_t>(size) : 0, '\0');
        if (!result.empty()) {
            vfs::fread(result.data(), 1, result.size(), file);
        }
        vfs::fclose(file);
        return result;
    }

    class Scoped_Vfs_Test_Directory {
      public:
        Scoped_Vfs_Test_Directory() {
            const auto unique_id = std::chrono::steady_clock::now().time_since_epoch().count();
            root_path_ = fs::temp_directory_path() / ("orion2re-vfs-" + std::to_string(unique_id));
            fs::create_directories(root_path_);
        }

        ~Scoped_Vfs_Test_Directory() {
            vfs::Shutdown();
            std::error_code error;
            fs::remove_all(root_path_, error);
        }

        [[nodiscard]] const fs::path& root_path() const {
            return root_path_;
        }

        void Write_File(const fs::path& relative_path, const std::string& contents) const {
            const fs::path full_path = root_path_ / relative_path;
            fs::create_directories(full_path.parent_path());

            std::ofstream output(full_path, std::ios::binary);
            DOCTEST_REQUIRE(output.good());
            output.write(contents.data(), (std::streamsize)contents.size());
            DOCTEST_REQUIRE(output.good());
        }

        void Write_Zip_File(const fs::path& relative_path, const std::vector<std::pair<std::string, std::string>>& entries) const {
            const fs::path full_path = root_path_ / relative_path;
            mz_zip_archive archive{};

            fs::create_directories(full_path.parent_path());

            mz_zip_zero_struct(&archive);
            DOCTEST_REQUIRE(mz_zip_writer_init_file(&archive, full_path.string().c_str(), 0) == MZ_TRUE);

            for (const auto& entry : entries) {
                DOCTEST_REQUIRE(mz_zip_writer_add_mem(
                                    &archive,
                                    entry.first.c_str(),
                                    entry.second.data(),
                                    entry.second.size(),
                                    MZ_BEST_COMPRESSION) == MZ_TRUE);
            }

            DOCTEST_REQUIRE(mz_zip_writer_finalize_archive(&archive) == MZ_TRUE);
            DOCTEST_REQUIRE(mz_zip_writer_end(&archive) == MZ_TRUE);
        }

        void Write_Lbx_File(const fs::path& relative_path, const std::vector<std::string>& entries) const {
            const fs::path full_path = root_path_ / relative_path;
            s_lbx_disk_header header{};
            uint32_t offsets[510] = {};
            uint32_t next_offset = sizeof(header) + sizeof(offsets);

            fs::create_directories(full_path.parent_path());

            header.entry_count = (uint16_t)entries.size();
            header.magic = 0xFEAD;
            header.header_data = 0;
            offsets[0] = next_offset;

            for (size_t i = 0; i < entries.size(); ++i) {
                next_offset += (uint32_t)entries[i].size();
                offsets[i + 1] = next_offset;
            }

            little_endian::Convert_Array<uint32_t>(offsets, std::size(offsets));

            std::ofstream output(full_path, std::ios::binary);
            DOCTEST_REQUIRE(output.good());
            output.write((const char*)&header, sizeof(header));
            output.write((const char*)offsets, sizeof(offsets));
            for (const std::string& entry : entries) {
                output.write(entry.data(), (std::streamsize)entry.size());
            }
            DOCTEST_REQUIRE(output.good());
        }

      private:
        fs::path root_path_;
    };
} // namespace test_vfs_detail

DOCTEST_TEST_SUITE("vfs cpp") {
    DOCTEST_TEST_CASE("direct roots isolate resources assets and writable configuration") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_Zip_File("resources/base.zip", {{"base.dat", "distributed"}});
        test_dir.Write_File("resources/orion2re.cfg", "editable distributed config");
        test_dir.Write_File("original/orion2re.cfg", "must not load original config");
        test_dir.Write_File("original/unwanted.cfg", "must not load");
        test_dir.Write_File("original/DIPLOMAT.LBX", "original asset");
        test_dir.Write_File("user/orion2re.cfg", "user config");
        test_dir.Write_Zip_File("user/data/base.zip", {{"base.dat", "must not replace"}});
        test_dir.Write_File("resources/mods/sample/data/priority.dat", "shipped");
        test_dir.Write_File("user/mods/sample/data/priority.dat", "personal");
        test_dir.Write_File("resources/mods/other/data/other.dat", "shipped other");
        const auto resources = (test_dir.root_path() / "resources").string();
        const auto game = (test_dir.root_path() / "original").string();
        const auto user = (test_dir.root_path() / "user").string();
        DOCTEST_CHECK(vfs::Check_Resources(resources.c_str()));
        test_dir.Write_File("broken/base.zip", "broken archive");
        DOCTEST_CHECK_FALSE(vfs::Check_Resources((test_dir.root_path() / "broken").string().c_str()));
        DOCTEST_REQUIRE(vfs::Init_Directories(resources.c_str(), game.c_str(), user.c_str()));
        DOCTEST_CHECK(test_vfs_detail::Read_Vfs_File_("orion2re.cfg") == "editable distributed config");
        DOCTEST_CHECK(test_vfs_detail::Read_Vfs_File_("base.dat") == "distributed");
        DOCTEST_CHECK(test_vfs_detail::Read_Vfs_File_("diplomat.lbx") == "original asset");
        DOCTEST_CHECK_FALSE(vfs::File_Exists("unwanted.cfg"));
        auto* transaction = vfs::Begin_Mount_Transaction();
        std::string diagnostic;
        DOCTEST_REQUIRE(vfs::Stage_Package_Mount(transaction, "sample", &diagnostic));
        DOCTEST_REQUIRE(vfs::Stage_Package_Mount(transaction, "other", &diagnostic));
        DOCTEST_REQUIRE(vfs::Commit_Mount_Transaction(transaction));
        DOCTEST_CHECK(test_vfs_detail::Read_Vfs_File_("priority.dat") == "personal");
        DOCTEST_CHECK(test_vfs_detail::Read_Vfs_File_("other.dat") == "shipped other");
        test_dir.Write_File("resources/orion2re.cfg", "updated distributed config");
        DOCTEST_REQUIRE(vfs::Init_Directories(resources.c_str(), game.c_str(), user.c_str()));
        DOCTEST_CHECK(test_vfs_detail::Read_Vfs_File_("orion2re.cfg") == "updated distributed config");
    }

    DOCTEST_TEST_CASE("user configuration wins without overriding non-config or private package assets") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_File("install/data/orion2re.cfg", "installed");
        test_dir.Write_File("install/data/shared.cfg", "installed include");
        test_dir.Write_File("install/data/theme.dat", "installed theme");
        test_dir.Write_File("config/orion2re.cfg", "user");
        test_dir.Write_File("config/shared.cfg", "user include");
        test_dir.Write_File("config/theme.dat", "not a config");
        test_dir.Write_File("config/mods/sample/private.cfg", "not a package");
        const std::string base = (test_dir.root_path() / "install").string();
        const std::string config = (test_dir.root_path() / "config").string();
        DOCTEST_REQUIRE(vfs::Init(base.c_str()) == 1);
        DOCTEST_CHECK(test_vfs_detail::Read_Vfs_File_("orion2re.cfg") == "installed");
        DOCTEST_REQUIRE(vfs::Set_User_Config_Path(config.c_str()) == 1);
        DOCTEST_CHECK(test_vfs_detail::Read_Vfs_File_("orion2re.cfg") == "installed");
        DOCTEST_CHECK(test_vfs_detail::Read_Vfs_File_("shared.cfg") == "user include");
        DOCTEST_CHECK(test_vfs_detail::Read_Vfs_File_("theme.dat") == "installed theme");
        DOCTEST_CHECK(vfs::File_Exists("mods/sample/private.cfg") == 0);
        DOCTEST_CHECK(vfs::File_Exists("orion2re.cfg") == 1);
        char resolved[1024] = {};
        DOCTEST_REQUIRE(vfs::Resolve_Read_Path_No_Zip("shared.cfg", resolved, sizeof(resolved)) == 1);
        DOCTEST_CHECK(std::string(resolved).find(config) == 0);
        DOCTEST_REQUIRE(vfs::Init(base.c_str()) == 1);
        DOCTEST_CHECK(test_vfs_detail::Read_Vfs_File_("orion2re.cfg") == "installed");
    }

    DOCTEST_TEST_CASE("user packages replace installed IDs with installed fallback for other IDs") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_File("install/data/mods/sample/data/priority.dat", "installed");
        test_dir.Write_File("install/data/mods/other/data/other.dat", "other");
        test_dir.Write_Zip_File("user/mods/sample.zip", {{"data/priority.dat", "user"}});
        const std::string base = (test_dir.root_path() / "install").string();
        const std::string mods = (test_dir.root_path() / "user/mods").string();
        DOCTEST_REQUIRE(vfs::Init(base.c_str()) == 1);
        DOCTEST_REQUIRE(vfs::Set_User_Mods_Path(mods.c_str()) == 1);
        s_vfs_mount_transaction* transaction = vfs::Begin_Mount_Transaction();
        DOCTEST_REQUIRE(transaction != nullptr);
        std::string diagnostic;
        DOCTEST_REQUIRE(vfs::Stage_Package_Mount(transaction, "sample", &diagnostic) == 1);
        DOCTEST_REQUIRE(vfs::Stage_Package_Mount(transaction, "other", &diagnostic) == 1);
        DOCTEST_REQUIRE(vfs::Commit_Mount_Transaction(transaction) == 1);
        DOCTEST_CHECK(test_vfs_detail::Read_Vfs_File_("priority.dat") == "user");
        DOCTEST_CHECK(test_vfs_detail::Read_Vfs_File_("other.dat") == "other");
        test_dir.Write_File("user/mods/sample/data/priority.dat", "ambiguous");
        transaction = vfs::Begin_Mount_Transaction();
        DOCTEST_REQUIRE(transaction != nullptr);
        DOCTEST_CHECK(vfs::Stage_Package_Mount(transaction, "sample", &diagnostic) == 0);
        DOCTEST_CHECK(diagnostic.find("both directory and ZIP") != std::string::npos);
        vfs::Discard_Mount_Transaction(transaction);
    }

    DOCTEST_TEST_CASE("user config and raw search layers participate in priority iteration") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_File("config/sample.cfg", "user");
        test_dir.Write_File("install/data/overrides/sample.cfg", "override");
        test_dir.Write_File("install/data/sample.cfg", "data");
        test_dir.Write_File("install/sample.cfg", "raw");
        test_dir.Write_File("game/sample.cfg", "game");
        test_dir.Write_File("cd/sample.cfg", "cd");
        const std::string base = (test_dir.root_path() / "install").string();
        const std::string config = (test_dir.root_path() / "config").string();
        const std::string game = (test_dir.root_path() / "game").string();
        const std::string cd = (test_dir.root_path() / "cd").string();
        DOCTEST_REQUIRE(vfs::Init(base.c_str()) == 1);
        DOCTEST_REQUIRE(vfs::Set_User_Config_Path(config.c_str()) == 1);
        DOCTEST_REQUIRE(vfs::Add_Raw_Search_Path(game.c_str()) == 1);
        DOCTEST_REQUIRE(vfs::Set_Raw_Fallback_Path(cd.c_str()) == 1);
        size_t cursor = 0;
        const char* expected[] = {"user", "override", "data", "raw", "game", "cd"};
        std::vector<s_vfs_file*> files;
        for (const char* contents : expected) {
            s_vfs_file* file = vfs::fopen_next_read("sample.cfg", &cursor);
            DOCTEST_REQUIRE(file != nullptr);
            char buffer[32] = {};
            vfs::fread(buffer, 1, sizeof(buffer) - 1, file);
            DOCTEST_CHECK(std::string(buffer) == contents);
            if (!files.empty()) DOCTEST_CHECK(vfs::File_Has_Higher_Priority(files.back(), file));
            files.push_back(file);
        }
        DOCTEST_CHECK(vfs::fopen_next_read("sample.cfg", &cursor) == nullptr);
        for (s_vfs_file* file : files) vfs::fclose(file);
    }

    DOCTEST_TEST_CASE("raw search order is base then ordered extra paths then CD and resets on init") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_File("install/local.lbx", "installed");
        test_dir.Write_File("game/local.lbx", "game local");
        test_dir.Write_File("game/diplomat.lbx", "game");
        test_dir.Write_File("root/diplomat.lbx", "root");
        test_dir.Write_File("root/root-only.lbx", "root only");
        test_dir.Write_File("cd/diplomat.lbx", "cd");
        test_dir.Write_File("cd/cd-only.lbx", "cd only");
        const std::string base = (test_dir.root_path() / "install").string();
        const std::string game = (test_dir.root_path() / "game").string();
        const std::string root = (test_dir.root_path() / "root").string();
        const std::string cd = (test_dir.root_path() / "cd").string();
        DOCTEST_REQUIRE(vfs::Init(base.c_str()) == 1);
        DOCTEST_CHECK(vfs::Add_Raw_Search_Path("") == 0);
        DOCTEST_REQUIRE(vfs::Add_Raw_Search_Path(game.c_str()) == 1);
        DOCTEST_REQUIRE(vfs::Add_Raw_Search_Path(root.c_str()) == 1);
        DOCTEST_REQUIRE(vfs::Add_Raw_Search_Path(game.c_str()) == 1);
        DOCTEST_REQUIRE(vfs::Set_Raw_Fallback_Path(cd.c_str()) == 1);
        DOCTEST_CHECK(vfs::Get_Data_Search_Paths().size() == 4);
        DOCTEST_CHECK(test_vfs_detail::Read_Vfs_File_("local.lbx") == "installed");
        DOCTEST_CHECK(test_vfs_detail::Read_Vfs_File_("DIPLOMAT.LBX") == "game");
        DOCTEST_CHECK(test_vfs_detail::Read_Vfs_File_("root-only.lbx") == "root only");
        DOCTEST_CHECK(test_vfs_detail::Read_Vfs_File_("cd-only.lbx") == "cd only");
        DOCTEST_REQUIRE(vfs::Init(base.c_str()) == 1);
        DOCTEST_CHECK(vfs::Get_Data_Search_Paths().size() == 1);
        DOCTEST_CHECK(vfs::File_Exists("diplomat.lbx") == 0);
    }

    DOCTEST_TEST_CASE("missing files log once case insensitively and include search paths only on first miss") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        const std::string base = test_dir.root_path().string();
        const std::string game = (test_dir.root_path() / "game").string();
        const std::string cd = (test_dir.root_path() / "cd").string();
        DOCTEST_REQUIRE(vfs::Init(base.c_str()) == 1);
        DOCTEST_REQUIRE(vfs::Add_Raw_Search_Path(game.c_str()) == 1);
        DOCTEST_REQUIRE(vfs::Set_Raw_Fallback_Path(cd.c_str()) == 1);
        SDL_LogOutputFunction previous = nullptr;
        void* previous_userdata = nullptr;
        SDL_GetLogOutputFunction(&previous, &previous_userdata);
        std::string captured;
        SDL_SetLogOutputFunction([](void* userdata, int, SDL_LogPriority, const char* message) {
            static_cast<std::string*>(userdata)->append(std::string(message) + "\n");
        },
            &captured);
        vfs::fopen("missing.lbx", "rb");
        vfs::fopen("MISSING.LBX", "rb");
        vfs::fopen("other.lbx", "rb");
        vfs::fopen("other.lbx", "rb");
        SDL_SetLogOutputFunction(previous, previous_userdata);
        DOCTEST_CHECK(std::count(captured.begin(), captured.end(), '\n') == 2);
        const size_t newline = captured.find('\n');
        DOCTEST_REQUIRE(newline != std::string::npos);
        const std::string first = captured.substr(0, newline);
        const std::string second = captured.substr(newline + 1);
        DOCTEST_CHECK(first.find("missing.lbx") != std::string::npos);
        DOCTEST_CHECK(first.find(base) != std::string::npos);
        DOCTEST_CHECK(first.find(game) != std::string::npos);
        DOCTEST_CHECK(first.find(cd) != std::string::npos);
        DOCTEST_CHECK(second.find("other.lbx") != std::string::npos);
        DOCTEST_CHECK(second.find(base) == std::string::npos);
    }

    DOCTEST_TEST_CASE("optional opens preserve required-file warnings and search path diagnostics") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_File("present.dat", "payload");
        const std::string base = test_dir.root_path().string();
        DOCTEST_REQUIRE(vfs::Init(base.c_str()) == 1);
        test_vfs_detail::Scoped_Vfs_Log_Capture log;

        DOCTEST_CHECK(vfs::fopen("missing.dat", "rb", vfs::VFS_ALLOW_MISSING) == nullptr);
        DOCTEST_CHECK(vfs::fopen("another.dat", "rb", vfs::VFS_ALLOW_MISSING) == nullptr);
        DOCTEST_CHECK(log.warnings.empty());
        s_vfs_file* file = vfs::fopen("PRESENT.DAT", "rb", vfs::VFS_ALLOW_MISSING);
        DOCTEST_REQUIRE(file != nullptr);
        char contents[8] = {};
        DOCTEST_CHECK(vfs::fread(contents, 1, 7, file) == 7);
        DOCTEST_CHECK(std::string(contents) == "payload");
        DOCTEST_CHECK(vfs::fclose(file) == 0);

        DOCTEST_CHECK(vfs::fopen("MISSING.DAT", "rb") == nullptr);
        DOCTEST_CHECK(vfs::fopen("missing.dat", "rb") == nullptr);
        DOCTEST_CHECK(std::count(log.warnings.begin(), log.warnings.end(), '\n') == 1);
        DOCTEST_CHECK(log.warnings.find("MISSING.DAT") != std::string::npos);
        DOCTEST_CHECK(log.warnings.find(base) != std::string::npos);
        DOCTEST_CHECK(log.info.empty());
    }

    DOCTEST_TEST_CASE("vfs requires initialization before assets can be opened") {
        vfs::Shutdown();

        DOCTEST_CHECK(vfs::File_Exists("sample.dat") == 0);
        DOCTEST_CHECK(vfs::fopen("sample.dat", "rb") == nullptr);
    }

    DOCTEST_TEST_CASE("vfs raw filesystem backend opens and reads files from the configured base path") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_File("assets.bin", "abcdef");

        const std::string base_path = test_dir.root_path().string();
        DOCTEST_REQUIRE(vfs::Init(base_path.c_str()) == 1);
        DOCTEST_CHECK(vfs::File_Exists("assets.bin") == 1);

        s_vfs_file* file = vfs::fopen("assets.bin", "rb");
        DOCTEST_REQUIRE(file != nullptr);

        std::array<char, 8> buffer{};
        DOCTEST_CHECK(vfs::fread(buffer.data(), 1, 3, file) == 3);
        DOCTEST_CHECK(std::string(buffer.data(), 3) == "abc");
        DOCTEST_CHECK(vfs::ftell(file) == 3);

        DOCTEST_CHECK(vfs::fseek(file, -2, SEEK_END) == 0);
        DOCTEST_CHECK(vfs::ftell(file) == 4);
        DOCTEST_CHECK(vfs::fread(buffer.data(), 1, 2, file) == 2);
        DOCTEST_CHECK(std::string(buffer.data(), 2) == "ef");

        DOCTEST_CHECK(vfs::fclose(file) == 0);
    }

    DOCTEST_TEST_CASE("vfs reads loose shared data ahead of original raw assets") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_File("shared.dat", "original");
        test_dir.Write_File(test_vfs_detail::fs::path("data") / "shared.dat", "shared");

        const std::string base_path = test_dir.root_path().string();
        DOCTEST_REQUIRE(vfs::Init(base_path.c_str()) == 1);

        s_vfs_file* file = vfs::fopen("shared.dat", "rb");
        DOCTEST_REQUIRE(file != nullptr);
        std::array<char, 16> buffer{};
        DOCTEST_CHECK(vfs::fread(buffer.data(), 1, 6, file) == 6);
        DOCTEST_CHECK(std::string(buffer.data(), 6) == "shared");
        DOCTEST_CHECK(vfs::fclose(file) == 0);
    }

    DOCTEST_TEST_CASE("staged directory package projects data and keeps private files namespaced") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_File(test_vfs_detail::fs::path("data") / "mods" / "sample" /
                "mod.json5",
            "manifest");
        test_dir.Write_File(test_vfs_detail::fs::path("data") / "mods" / "sample" /
                "data" / "music" / "theme.dat",
            "package-theme");

        const std::string base_path = test_dir.root_path().string();
        DOCTEST_REQUIRE(vfs::Init(base_path.c_str()) == 1);
        s_vfs_mount_transaction* transaction = vfs::Begin_Mount_Transaction();
        DOCTEST_REQUIRE(transaction != nullptr);
        std::string diagnostic;
        DOCTEST_REQUIRE(vfs::Stage_Package_Mount(transaction, "sample", &diagnostic) == 1);
        DOCTEST_CHECK(vfs::File_Exists("mods/sample/mod.json5") == 1);
        DOCTEST_CHECK(vfs::File_Exists("mod.json5") == 0);
        DOCTEST_CHECK(vfs::File_Exists("music/theme.dat") == 1);

        vfs::Discard_Mount_Transaction(transaction);
        DOCTEST_CHECK(vfs::File_Exists("mods/sample/mod.json5") == 0);
        DOCTEST_CHECK(vfs::File_Exists("music/theme.dat") == 0);
    }

    DOCTEST_TEST_CASE("private package paths cannot be supplied by non-package VFS sources") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_File(test_vfs_detail::fs::path("data") / "overrides" / "mods" /
                "sample" / "mod.json5",
            "override");
        test_dir.Write_File(test_vfs_detail::fs::path("mods") / "sample" / "mod.json5",
            "raw");
        test_dir.Write_Zip_File(test_vfs_detail::fs::path("data") / "base.zip", {
                                                                                    {"mods/sample/mod.json5", "shared-zip"},
                                                                                });

        const std::string base_path = test_dir.root_path().string();
        DOCTEST_REQUIRE(vfs::Init(base_path.c_str()) == 1);
        DOCTEST_CHECK(vfs::File_Exists("mods/sample/mod.json5") == 0);
        DOCTEST_CHECK(vfs::fopen("mods/sample/mod.json5", "rb") == nullptr);
    }

    DOCTEST_TEST_CASE("committed directory package order gives the first mount precedence") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_File(test_vfs_detail::fs::path("data") / "mods" / "first" /
                "data" / "priority.dat",
            "first");
        test_dir.Write_File(test_vfs_detail::fs::path("data") / "mods" / "second" /
                "data" / "priority.dat",
            "second");

        const std::string base_path = test_dir.root_path().string();
        DOCTEST_REQUIRE(vfs::Init(base_path.c_str()) == 1);
        s_vfs_mount_transaction* transaction = vfs::Begin_Mount_Transaction();
        DOCTEST_REQUIRE(transaction != nullptr);
        std::string diagnostic;
        DOCTEST_REQUIRE(vfs::Stage_Package_Mount(transaction, "first", &diagnostic) == 1);
        DOCTEST_REQUIRE(vfs::Stage_Package_Mount(transaction, "second", &diagnostic) == 1);
        DOCTEST_REQUIRE(vfs::Commit_Mount_Transaction(transaction) == 1);

        s_vfs_file* file = vfs::fopen("priority.dat", "rb");
        DOCTEST_REQUIRE(file != nullptr);
        std::array<char, 16> buffer{};
        DOCTEST_CHECK(vfs::fread(buffer.data(), 1, 5, file) == 5);
        DOCTEST_CHECK(std::string(buffer.data(), 5) == "first");
        DOCTEST_CHECK(vfs::fclose(file) == 0);
    }

    DOCTEST_TEST_CASE("mount transaction commit can be rolled back before finalization") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_File(test_vfs_detail::fs::path("data") / "mods" / "first" /
                "data" / "active.dat",
            "first");
        test_dir.Write_File(test_vfs_detail::fs::path("data") / "mods" / "second" /
                "data" / "active.dat",
            "second");

        const std::string base_path = test_dir.root_path().string();
        DOCTEST_REQUIRE(vfs::Init(base_path.c_str()) == 1);
        std::string diagnostic;
        s_vfs_mount_transaction* first = vfs::Begin_Mount_Transaction();
        DOCTEST_REQUIRE(first != nullptr);
        DOCTEST_REQUIRE(vfs::Stage_Package_Mount(first, "first", &diagnostic) == 1);
        DOCTEST_REQUIRE(vfs::Commit_Mount_Transaction(first) == 1);

        s_vfs_mount_transaction* second = vfs::Begin_Mount_Transaction();
        DOCTEST_REQUIRE(second != nullptr);
        DOCTEST_REQUIRE(vfs::Stage_Package_Mount(second, "second", &diagnostic) == 1);
        DOCTEST_REQUIRE(vfs::Begin_Mount_Transaction_Commit(second));
        DOCTEST_CHECK(test_vfs_detail::Read_Vfs_File_("active.dat") == "second");
        vfs::Rollback_Mount_Transaction_Commit(second);
        vfs::Discard_Mount_Transaction(second);
        DOCTEST_CHECK(test_vfs_detail::Read_Vfs_File_("active.dat") == "first");
    }

    DOCTEST_TEST_CASE("staged ZIP package exposes private root and public data projection") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_Zip_File(test_vfs_detail::fs::path("data") / "mods" / "archive.zip", {
                                                                                                {"mod.json5", "manifest"},
                                                                                                {"config/main.cfg", "audio music_volume = 60;"},
                                                                                                {"data/voices/alert.dat", "archive-alert"},
                                                                                            });

        const std::string base_path = test_dir.root_path().string();
        DOCTEST_REQUIRE(vfs::Init(base_path.c_str()) == 1);
        s_vfs_mount_transaction* transaction = vfs::Begin_Mount_Transaction();
        DOCTEST_REQUIRE(transaction != nullptr);
        std::string diagnostic;
        DOCTEST_REQUIRE(vfs::Stage_Package_Mount(transaction, "archive", &diagnostic) == 1);
        DOCTEST_CHECK(vfs::File_Exists("mods/archive/mod.json5") == 1);
        DOCTEST_CHECK(vfs::File_Exists("mods/archive/config/main.cfg") == 1);
        DOCTEST_CHECK(vfs::File_Exists("voices/alert.dat") == 1);
        DOCTEST_CHECK(vfs::File_Exists("config/main.cfg") == 0);
        vfs::Discard_Mount_Transaction(transaction);
    }

    DOCTEST_TEST_CASE("package mount rejects ambiguous directory and ZIP forms without changing lookup") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_File(test_vfs_detail::fs::path("data") / "mods" / "duplicate" /
                "mod.json5",
            "directory");
        test_dir.Write_Zip_File(test_vfs_detail::fs::path("data") / "mods" /
                "duplicate.zip",
            {{"mod.json5", "archive"}});

        const std::string base_path = test_dir.root_path().string();
        DOCTEST_REQUIRE(vfs::Init(base_path.c_str()) == 1);
        s_vfs_mount_transaction* transaction = vfs::Begin_Mount_Transaction();
        DOCTEST_REQUIRE(transaction != nullptr);
        std::string diagnostic;
        DOCTEST_CHECK(vfs::Stage_Package_Mount(transaction, "duplicate", &diagnostic) == 0);
        DOCTEST_CHECK(diagnostic == "package 'duplicate' has both directory and ZIP forms");
        vfs::Discard_Mount_Transaction(transaction);
        DOCTEST_CHECK(vfs::File_Exists("mods/duplicate/mod.json5") == 0);
    }

    DOCTEST_TEST_CASE("vfs gives data overrides precedence over raw files") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_File("voices.dat", "raw");
        test_dir.Write_File(test_vfs_detail::fs::path("data") / "overrides" / "voices.dat", "override");

        const std::string base_path = test_dir.root_path().string();
        DOCTEST_REQUIRE(vfs::Init(base_path.c_str()) == 1);

        s_vfs_file* file = vfs::fopen("voices.dat", "rb");
        DOCTEST_REQUIRE(file != nullptr);

        std::array<char, 16> buffer{};
        DOCTEST_CHECK(vfs::fread(buffer.data(), 1, 8, file) == 8);
        DOCTEST_CHECK(std::string(buffer.data(), 8) == "override");
        DOCTEST_CHECK(vfs::fclose(file) == 0);
    }

    DOCTEST_TEST_CASE("vfs normalizes relative asset paths across nested directories") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_File(test_vfs_detail::fs::path("nested") / "sample.bin", "12345");

        const std::string base_path = test_dir.root_path().string();
        DOCTEST_REQUIRE(vfs::Init(base_path.c_str()) == 1);
        DOCTEST_CHECK(vfs::File_Exists("nested\\sample.bin") == 1);

        s_vfs_file* file = vfs::fopen("./nested/sample.bin", "rb");
        DOCTEST_REQUIRE(file != nullptr);

        std::array<char, 8> buffer{};
        DOCTEST_CHECK(vfs::fread(buffer.data(), 2, 3, file) == 2);
        DOCTEST_CHECK(std::string(buffer.data(), 4) == "1234");
        DOCTEST_CHECK(vfs::fclose(file) == 0);
    }

    DOCTEST_TEST_CASE("vfs resolves raw file names case-insensitively") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_File("FONTS.LBX", "font-data");

        const std::string base_path = test_dir.root_path().string();
        DOCTEST_REQUIRE(vfs::Init(base_path.c_str()) == 1);
        DOCTEST_CHECK(vfs::File_Exists("fonts.lbx") == 1);

        s_vfs_file* file = vfs::fopen("fonts.lbx", "rb");
        DOCTEST_REQUIRE(file != nullptr);

        std::array<char, 16> buffer{};
        DOCTEST_CHECK(vfs::fread(buffer.data(), 1, 8, file) == 8);
        DOCTEST_CHECK(std::string(buffer.data(), 8) == "font-dat");
        DOCTEST_CHECK(vfs::fclose(file) == 0);
    }

    DOCTEST_TEST_CASE("vfs can fall back to a secondary raw asset path without affecting local override lookup") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_File(test_vfs_detail::fs::path("cdroot") / "diplomat.lbx", "cd-asset");
        test_dir.Write_File(test_vfs_detail::fs::path("data") / "overrides" / "diplomat.lbx", "override");

        const std::string base_path = test_dir.root_path().string();
        const std::string fallback_path = (test_dir.root_path() / "cdroot").string();
        DOCTEST_REQUIRE(vfs::Init(base_path.c_str()) == 1);
        DOCTEST_REQUIRE(vfs::Set_Raw_Fallback_Path(fallback_path.c_str()) == 1);

        char resolved_path[1024] = {};
        DOCTEST_CHECK(vfs::Resolve_Read_Path_No_Zip("diplomat.lbx", resolved_path, sizeof(resolved_path)) == 1);

        s_vfs_file* file = vfs::fopen("diplomat.lbx", "rb");
        DOCTEST_REQUIRE(file != nullptr);

        std::array<char, 16> buffer{};
        DOCTEST_CHECK(vfs::fread(buffer.data(), 1, 8, file) == 8);
        DOCTEST_CHECK(std::string(buffer.data(), 8) == "override");
        DOCTEST_CHECK(vfs::fclose(file) == 0);

        test_dir.Write_File("raw-only.dat", "local-raw");
        DOCTEST_CHECK(vfs::File_Exists("raw-only.dat") == 1);
    }

    DOCTEST_TEST_CASE("vfs resolves raw assets from the secondary fallback path when no local asset exists") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_File(test_vfs_detail::fs::path("cdroot") / "simtex.lbx", "cinematic");

        const std::string base_path = test_dir.root_path().string();
        const std::string fallback_path = (test_dir.root_path() / "cdroot").string();
        DOCTEST_REQUIRE(vfs::Init(base_path.c_str()) == 1);
        DOCTEST_REQUIRE(vfs::Set_Raw_Fallback_Path(fallback_path.c_str()) == 1);

        char resolved_path[1024] = {};
        DOCTEST_CHECK(vfs::Resolve_Read_Path_No_Zip("simtex.lbx", resolved_path, sizeof(resolved_path)) == 1);
        DOCTEST_CHECK(vfs::File_Exists("simtex.lbx") == 1);

        s_vfs_file* file = vfs::fopen("simtex.lbx", "rb");
        DOCTEST_REQUIRE(file != nullptr);

        std::array<char, 16> buffer{};
        DOCTEST_CHECK(vfs::fread(buffer.data(), 1, 9, file) == 9);
        DOCTEST_CHECK(std::string(buffer.data(), 9) == "cinematic");
        DOCTEST_CHECK(vfs::fclose(file) == 0);
    }

    DOCTEST_TEST_CASE("vfs rejects write capable modes and out of range seeks") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_File("sample.dat", "hello");

        const std::string base_path = test_dir.root_path().string();
        DOCTEST_REQUIRE(vfs::Init(base_path.c_str()) == 1);

        DOCTEST_CHECK(vfs::fopen("sample.dat", "wb") == nullptr);
        DOCTEST_CHECK(vfs::fopen("sample.dat", "ab") == nullptr);
        DOCTEST_CHECK(vfs::fopen("sample.dat", "r+") == nullptr);
        DOCTEST_CHECK(vfs::fopen("sample.dat", "rb+") == nullptr);

        s_vfs_file* file = vfs::fopen("sample.dat", "rb");
        DOCTEST_REQUIRE(file != nullptr);
        DOCTEST_CHECK(vfs::fseek(file, -1, SEEK_SET) == -1);
        DOCTEST_CHECK(vfs::fseek(file, 6, SEEK_SET) == -1);
        DOCTEST_CHECK(vfs::ftell(file) == 0);
        DOCTEST_CHECK(vfs::fclose(file) == 0);
    }

    DOCTEST_TEST_CASE("vfs opens zip-backed assets and supports backward seek by recreating the stream") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_Zip_File(test_vfs_detail::fs::path("data") / "base.zip", {
                                                                                    {"music/theme.dat", "zip-theme"},
                                                                                });

        const std::string base_path = test_dir.root_path().string();
        DOCTEST_REQUIRE(vfs::Init(base_path.c_str()) == 1);
        DOCTEST_CHECK(vfs::File_Exists("music/theme.dat") == 1);

        s_vfs_file* file = vfs::fopen("music/theme.dat", "rb");
        DOCTEST_REQUIRE(file != nullptr);

        std::array<char, 16> buffer{};
        DOCTEST_CHECK(vfs::fread(buffer.data(), 1, 4, file) == 4);
        DOCTEST_CHECK(std::string(buffer.data(), 4) == "zip-");
        DOCTEST_CHECK(vfs::fseek(file, 0, SEEK_SET) == 0);
        DOCTEST_CHECK(vfs::fread(buffer.data(), 1, 9, file) == 9);
        DOCTEST_CHECK(std::string(buffer.data(), 9) == "zip-theme");
        DOCTEST_CHECK(vfs::fclose(file) == 0);
    }

    DOCTEST_TEST_CASE("vfs loads only data base zip and ignores other shared zip files") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_File("intro.dat", "raw-intro");
        test_dir.Write_Zip_File(test_vfs_detail::fs::path("data") / "ignored.zip", {
                                                                                       {"intro.dat", "ignored"},
                                                                                       {"ignored-only.dat", "ignored"},
                                                                                   });
        test_dir.Write_Zip_File(test_vfs_detail::fs::path("data") / "base.zip", {
                                                                                    {"intro.dat", "base"},
                                                                                });

        const std::string base_path = test_dir.root_path().string();
        DOCTEST_REQUIRE(vfs::Init(base_path.c_str()) == 1);
        DOCTEST_CHECK(vfs::File_Exists("ignored-only.dat") == 0);

        s_vfs_file* file = vfs::fopen("intro.dat", "rb");
        DOCTEST_REQUIRE(file != nullptr);

        std::array<char, 16> buffer{};
        DOCTEST_CHECK(vfs::fread(buffer.data(), 1, 4, file) == 4);
        DOCTEST_CHECK(std::string(buffer.data(), 4) == "base");
        DOCTEST_CHECK(vfs::fclose(file) == 0);
    }

    DOCTEST_TEST_CASE("vfs loose overrides still win over zip-backed assets") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_Zip_File(test_vfs_detail::fs::path("data") / "base.zip", {
                                                                                    {"voices/alert.dat", "zip-alert"},
                                                                                });
        test_dir.Write_File(test_vfs_detail::fs::path("data") / "overrides" / "voices" / "alert.dat", "loose-alert");

        const std::string base_path = test_dir.root_path().string();
        DOCTEST_REQUIRE(vfs::Init(base_path.c_str()) == 1);

        s_vfs_file* file = vfs::fopen("voices/alert.dat", "rb");
        DOCTEST_REQUIRE(file != nullptr);

        std::array<char, 16> buffer{};
        DOCTEST_CHECK(vfs::fread(buffer.data(), 1, 11, file) == 11);
        DOCTEST_CHECK(std::string(buffer.data(), 11) == "loose-alert");
        DOCTEST_CHECK(vfs::fclose(file) == 0);
    }

    DOCTEST_TEST_CASE("vfs resolves zip entry paths case-insensitively") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_Zip_File(test_vfs_detail::fs::path("data") / "base.zip", {
                                                                                    {"MUSIC/THEME.DAT", "zip-theme"},
                                                                                });

        const std::string base_path = test_dir.root_path().string();
        DOCTEST_REQUIRE(vfs::Init(base_path.c_str()) == 1);
        DOCTEST_CHECK(vfs::File_Exists("music/theme.dat") == 1);

        s_vfs_file* file = vfs::fopen("music/theme.dat", "rb");
        DOCTEST_REQUIRE(file != nullptr);

        std::array<char, 16> buffer{};
        DOCTEST_CHECK(vfs::fread(buffer.data(), 1, 9, file) == 9);
        DOCTEST_CHECK(std::string(buffer.data(), 9) == "zip-theme");
        DOCTEST_CHECK(vfs::fclose(file) == 0);
    }

    DOCTEST_TEST_CASE("LBX fallback reads do not report absent optional entry overrides") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_Lbx_File("TEST.LBX", {"payload"});
        DOCTEST_SUBCASE("raw LBX") {}
        DOCTEST_SUBCASE("ZIP LBX") {
            std::ifstream input(test_dir.root_path() / "TEST.LBX", std::ios::binary);
            const std::string contents((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
            test_dir.Write_Zip_File("data/base.zip", {{"TEST.LBX", contents}});
        }
        const std::string base = test_dir.root_path().string();
        DOCTEST_REQUIRE(vfs::Init(base.c_str()) == 1);
        test_vfs_detail::Scoped_Vfs_Log_Capture log;
        for (const char* name : {"test.lbx", "TEST.LBX"}) {
            s_vfs_file* file = vfs::fopen_lbx(name, 0);
            DOCTEST_REQUIRE(file != nullptr);
            char contents[8] = {};
            DOCTEST_CHECK(vfs::fread(contents, 1, 7, file) == 7);
            DOCTEST_CHECK(std::string(contents) == "payload");
            DOCTEST_CHECK(vfs::fclose(file) == 0);
        }
        DOCTEST_CHECK(log.warnings.empty());
        DOCTEST_CHECK(log.info.empty());

        DOCTEST_CHECK(vfs::fopen_lbx("missing.lbx", 0) == nullptr);
        DOCTEST_CHECK(vfs::fopen_lbx("MISSING.LBX", 0) == nullptr);
        DOCTEST_CHECK(std::count(log.warnings.begin(), log.warnings.end(), '\n') == 1);
        DOCTEST_CHECK(log.warnings.find("'missing.lbx' not found") != std::string::npos);
        DOCTEST_CHECK(log.warnings.find("/000") == std::string::npos);
        DOCTEST_CHECK(log.warnings.find(base) != std::string::npos);
    }

    DOCTEST_TEST_CASE("LBX entry overrides log each canonical entry and source once at info priority") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        const std::string base = test_dir.root_path().string();
        bool package = false;
        std::string expected_source;
        DOCTEST_SUBCASE("development override") {
            test_dir.Write_File("data/overrides/TEST.LBX/000", "payload");
            expected_source = "'data/overrides'";
        }
        DOCTEST_SUBCASE("directory package") {
            test_dir.Write_File("data/mods/sample/data/TEST.LBX/000", "payload");
            package = true;
            expected_source = "package 'sample'";
        }
        DOCTEST_SUBCASE("ZIP package") {
            test_dir.Write_Zip_File("data/mods/sample.zip", {{"data/TEST.LBX/000", "payload"}});
            package = true;
            expected_source = "package 'sample'";
        }
        DOCTEST_SUBCASE("base archive") {
            test_dir.Write_Zip_File("data/base.zip", {{"TEST.LBX/000", "payload"}});
            expected_source = "archive '" + (test_dir.root_path() / "data" / "base.zip").make_preferred().string() + "'";
        }
        DOCTEST_SUBCASE("shared data") {
            test_dir.Write_File("data/TEST.LBX/000", "payload");
            expected_source = "resource folder '" + (test_dir.root_path() / "data" / "").make_preferred().string() + "'";
        }
        DOCTEST_SUBCASE("base game folder") {
            test_dir.Write_File("TEST.LBX/000", "payload");
            expected_source = "game folder '" + (test_dir.root_path() / "").make_preferred().string() + "'";
        }
        DOCTEST_SUBCASE("extra game folder") {
            test_dir.Write_File("game/TEST.LBX/000", "payload");
            expected_source = "game folder '" + (test_dir.root_path() / "game" / "").make_preferred().string() + "'";
        }
        DOCTEST_SUBCASE("fallback game folder") {
            test_dir.Write_File("cd/TEST.LBX/000", "payload");
            expected_source = "fallback game folder '" + (test_dir.root_path() / "cd" / "").make_preferred().string() + "'";
        }
        DOCTEST_REQUIRE(vfs::Init(base.c_str()) == 1);
        DOCTEST_REQUIRE(vfs::Add_Raw_Search_Path((base + "/game").c_str()) == 1);
        DOCTEST_REQUIRE(vfs::Set_Raw_Fallback_Path((base + "/cd").c_str()) == 1);
        if (package) {
            auto* transaction = vfs::Begin_Mount_Transaction();
            DOCTEST_REQUIRE(transaction != nullptr);
            std::string diagnostic;
            DOCTEST_REQUIRE(vfs::Stage_Package_Mount(transaction, "sample", &diagnostic) == 1);
            DOCTEST_REQUIRE(vfs::Commit_Mount_Transaction(transaction) == 1);
        }
        test_vfs_detail::Scoped_Vfs_Log_Capture log;
        for (const char* name : {"test.lbx", "TEST.LBX", "TeSt.LbX"}) {
            s_vfs_file* file = vfs::fopen_lbx(name, 0);
            DOCTEST_REQUIRE(file != nullptr);
            char contents[8] = {};
            DOCTEST_CHECK(vfs::fread(contents, 1, 7, file) == 7);
            DOCTEST_CHECK(std::string(contents) == "payload");
            DOCTEST_CHECK(vfs::fclose(file) == 0);
        }
        DOCTEST_CHECK(log.warnings.empty());
        DOCTEST_CHECK(log.info == "vfs: 'test.lbx/000' replaced by a single-entry override from " + expected_source + "\n");
    }

    DOCTEST_TEST_CASE("LBX override diagnostics distinguish entries and reset on initialization") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_File("data/overrides/TEST.LBX/000", "zero");
        test_dir.Write_File("data/overrides/TEST.LBX/001", "one");
        const std::string base = test_dir.root_path().string();
        test_vfs_detail::Scoped_Vfs_Log_Capture log;
        for (int session = 0; session < 2; ++session) {
            DOCTEST_REQUIRE(vfs::Init(base.c_str()) == 1);
            for (int entry : {0, 1, 0, 1}) {
                s_vfs_file* file = vfs::fopen_lbx("test.lbx", entry);
                DOCTEST_REQUIRE(file != nullptr);
                DOCTEST_CHECK(vfs::fclose(file) == 0);
            }
            DOCTEST_CHECK(std::count(log.info.begin(), log.info.end(), '\n') == (session + 1) * 2);
        }
        DOCTEST_CHECK(log.info.find("test.lbx/000") != std::string::npos);
        DOCTEST_CHECK(log.info.find("test.lbx/001") != std::string::npos);
        DOCTEST_CHECK(log.warnings.empty());
    }

    DOCTEST_TEST_CASE("LBX override diagnostics use the current staged or committed package identity") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_File("data/mods/active/data/TEST.LBX/000", "active");
        DOCTEST_SUBCASE("staged directory") {
            test_dir.Write_File("data/mods/staged/data/TEST.LBX/000", "staged");
        }
        DOCTEST_SUBCASE("staged ZIP") {
            test_dir.Write_Zip_File("data/mods/staged.zip", {{"data/TEST.LBX/000", "staged"}});
        }
        const std::string base = test_dir.root_path().string();
        DOCTEST_REQUIRE(vfs::Init(base.c_str()) == 1);
        std::string diagnostic;
        auto* transaction = vfs::Begin_Mount_Transaction();
        DOCTEST_REQUIRE(transaction != nullptr);
        DOCTEST_REQUIRE(vfs::Stage_Package_Mount(transaction, "active", &diagnostic) == 1);
        DOCTEST_REQUIRE(vfs::Commit_Mount_Transaction(transaction) == 1);
        transaction = vfs::Begin_Mount_Transaction();
        DOCTEST_REQUIRE(transaction != nullptr);
        DOCTEST_REQUIRE(vfs::Stage_Package_Mount(transaction, "staged", &diagnostic) == 1);
        test_vfs_detail::Scoped_Vfs_Log_Capture log;
        s_vfs_file* file = vfs::fopen_lbx("test.lbx", 0);
        DOCTEST_REQUIRE(file != nullptr);
        DOCTEST_CHECK(vfs::fclose(file) == 0);
        DOCTEST_CHECK(log.info.find("package 'staged'") != std::string::npos);
        DOCTEST_CHECK(log.info.find("package 'active'") == std::string::npos);

        DOCTEST_REQUIRE(vfs::Begin_Mount_Transaction_Commit(transaction));
        file = vfs::fopen_lbx("TEST.LBX", 0);
        DOCTEST_REQUIRE(file != nullptr);
        DOCTEST_CHECK(vfs::fclose(file) == 0);
        DOCTEST_CHECK(std::count(log.info.begin(), log.info.end(), '\n') == 1);
        vfs::Rollback_Mount_Transaction_Commit(transaction);
        vfs::Discard_Mount_Transaction(transaction);
        file = vfs::fopen_lbx("test.lbx", 0);
        DOCTEST_REQUIRE(file != nullptr);
        DOCTEST_CHECK(vfs::fclose(file) == 0);
        DOCTEST_CHECK(log.info.find("package 'active'") != std::string::npos);
        DOCTEST_CHECK(std::count(log.info.begin(), log.info.end(), '\n') == 2);
        DOCTEST_CHECK(log.warnings.empty());
    }

    DOCTEST_TEST_CASE("vfs fopen_lbx returns an entry-relative stream from a raw lbx") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_Lbx_File("TEST.LBX", {"zero", "entry-one"});

        const std::string base_path = test_dir.root_path().string();
        DOCTEST_REQUIRE(vfs::Init(base_path.c_str()) == 1);

        s_vfs_file* file = vfs::fopen_lbx("test.lbx", 1);
        DOCTEST_REQUIRE(file != nullptr);

        std::array<char, 16> buffer{};
        DOCTEST_CHECK(vfs::fread(buffer.data(), 1, 5, file) == 5);
        DOCTEST_CHECK(std::string(buffer.data(), 5) == "entry");
        DOCTEST_CHECK(vfs::ftell(file) == 5);
        DOCTEST_CHECK(vfs::fseek(file, 0, SEEK_SET) == 0);
        DOCTEST_CHECK(vfs::fread(buffer.data(), 1, 9, file) == 9);
        DOCTEST_CHECK(std::string(buffer.data(), 9) == "entry-one");
        DOCTEST_CHECK(vfs::fclose(file) == 0);
    }

    DOCTEST_TEST_CASE("vfs fopen_lbx rejects entries outside the raw archive directory") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_Lbx_File("TEST.LBX", {"zero", "one"});

        const std::string base_path = test_dir.root_path().string();
        DOCTEST_REQUIRE(vfs::Init(base_path.c_str()) == 1);

        DOCTEST_CHECK(vfs::fopen_lbx("TEST.LBX", -1) == nullptr);
        DOCTEST_CHECK(vfs::fopen_lbx("TEST.LBX", 2) == nullptr);
    }

    DOCTEST_TEST_CASE("vfs fopen_lbx loads the documented COLBLDG0 loose entry override") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_Lbx_File("COLBLDG0.LBX", {"raw-entry"});
        test_dir.Write_File(test_vfs_detail::fs::path("data") / "overrides" /
                "COLBLDG0.LBX" / "000",
            "entry-override");

        const std::string base_path = test_dir.root_path().string();
        DOCTEST_REQUIRE(vfs::Init(base_path.c_str()) == 1);

        s_vfs_file* file = vfs::fopen_lbx("colbldg0.lbx", 0);
        DOCTEST_REQUIRE(file != nullptr);

        std::array<char, 16> buffer{};
        DOCTEST_CHECK(vfs::fread(buffer.data(), 1, 14, file) == 14);
        DOCTEST_CHECK(std::string(buffer.data(), 14) == "entry-override");
        DOCTEST_CHECK(vfs::fclose(file) == 0);
    }

    DOCTEST_TEST_CASE("vfs fopen_lbx passes through entries without a loose override") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        std::vector<std::string> entries(71, "unused");
        entries[57] = "raw-entry-57";
        entries[70] = "raw-entry-70";
        test_dir.Write_Lbx_File("MAINPUPS.LBX", entries);
        test_dir.Write_File(test_vfs_detail::fs::path("data") / "overrides" /
                "MAINPUPS.LBX" / "070",
            "override-entry-70");

        const std::string base_path = test_dir.root_path().string();
        DOCTEST_REQUIRE(vfs::Init(base_path.c_str()) == 1);

        s_vfs_file* file = vfs::fopen_lbx("MAINPUPS.LBX", 57);
        DOCTEST_REQUIRE(file != nullptr);

        std::array<char, 16> buffer{};
        DOCTEST_CHECK(vfs::fread(buffer.data(), 1, 12, file) == 12);
        DOCTEST_CHECK(std::string(buffer.data(), 12) == "raw-entry-57");
        DOCTEST_CHECK(vfs::fclose(file) == 0);
    }

    DOCTEST_TEST_CASE("vfs fopen_lbx prefers per-entry loose override over whole lbx replacement from zip") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_Lbx_File("TEST.LBX", {"raw-zero", "raw-one"});

        test_dir.Write_Lbx_File("WHOLEZIP.LBX", {"whole-zero", "whole-one"});
        const test_vfs_detail::fs::path whole_zip_lbx_path = test_dir.root_path() / "WHOLEZIP.LBX";
        std::ifstream whole_zip_lbx(whole_zip_lbx_path, std::ios::binary);
        std::string whole_zip_lbx_contents((std::istreambuf_iterator<char>(whole_zip_lbx)), std::istreambuf_iterator<char>());
        DOCTEST_REQUIRE(!whole_zip_lbx_contents.empty());

        test_dir.Write_Zip_File(test_vfs_detail::fs::path("data") / "base.zip", {
                                                                                    {"TEST.LBX", whole_zip_lbx_contents},
                                                                                });
        test_dir.Write_File(test_vfs_detail::fs::path("data") / "overrides" / "TEST.LBX" / "001", "entry-override");

        const std::string base_path = test_dir.root_path().string();
        DOCTEST_REQUIRE(vfs::Init(base_path.c_str()) == 1);

        s_vfs_file* file = vfs::fopen_lbx("TEST.LBX", 1);
        DOCTEST_REQUIRE(file != nullptr);

        std::array<char, 16> buffer{};
        DOCTEST_CHECK(vfs::fread(buffer.data(), 1, 14, file) == 14);
        DOCTEST_CHECK(std::string(buffer.data(), 14) == "entry-override");
        DOCTEST_CHECK(vfs::fclose(file) == 0);
    }

    DOCTEST_TEST_CASE("vfs fopen_lbx falls back to whole lbx replacement from zip") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_Lbx_File("TEST.LBX", {"raw-zero", "raw-one"});
        test_dir.Write_Lbx_File("ZIPTEST.LBX", {"zip-zero", "zip-one"});

        const test_vfs_detail::fs::path zip_lbx_path = test_dir.root_path() / "ZIPTEST.LBX";
        std::ifstream zip_lbx(zip_lbx_path, std::ios::binary);
        std::string zip_lbx_contents((std::istreambuf_iterator<char>(zip_lbx)), std::istreambuf_iterator<char>());
        DOCTEST_REQUIRE(!zip_lbx_contents.empty());

        test_dir.Write_Zip_File(test_vfs_detail::fs::path("data") / "base.zip", {
                                                                                    {"TEST.LBX", zip_lbx_contents},
                                                                                });

        const std::string base_path = test_dir.root_path().string();
        DOCTEST_REQUIRE(vfs::Init(base_path.c_str()) == 1);

        s_vfs_file* file = vfs::fopen_lbx("TEST.LBX", 0);
        DOCTEST_REQUIRE(file != nullptr);

        std::array<char, 16> buffer{};
        DOCTEST_CHECK(vfs::fread(buffer.data(), 1, 8, file) == 8);
        DOCTEST_CHECK(std::string(buffer.data(), 8) == "zip-zero");
        DOCTEST_CHECK(vfs::fclose(file) == 0);
    }

    DOCTEST_TEST_CASE("vfs fopen_lbx prefers zip per-entry override over whole lbx zip entry") {
        test_vfs_detail::Scoped_Vfs_Test_Directory test_dir;
        test_dir.Write_Lbx_File("ZIPTEST2.LBX", {"whole-zero", "whole-one"});

        const test_vfs_detail::fs::path zip_lbx_path = test_dir.root_path() / "ZIPTEST2.LBX";
        std::ifstream zip_lbx(zip_lbx_path, std::ios::binary);
        std::string zip_lbx_contents((std::istreambuf_iterator<char>(zip_lbx)), std::istreambuf_iterator<char>());
        DOCTEST_REQUIRE(!zip_lbx_contents.empty());

        test_dir.Write_Zip_File(test_vfs_detail::fs::path("data") / "base.zip", {
                                                                                    {"TEST2.LBX", zip_lbx_contents},
                                                                                    {"TEST2.LBX/001", "zip-entry-override"},
                                                                                });

        const std::string base_path = test_dir.root_path().string();
        DOCTEST_REQUIRE(vfs::Init(base_path.c_str()) == 1);

        s_vfs_file* file = vfs::fopen_lbx("TEST2.LBX", 1);
        DOCTEST_REQUIRE(file != nullptr);

        std::array<char, 32> buffer{};
        DOCTEST_CHECK(vfs::fread(buffer.data(), 1, 18, file) == 18);
        DOCTEST_CHECK(std::string(buffer.data(), 18) == "zip-entry-override");
        DOCTEST_CHECK(vfs::fclose(file) == 0);
    }
}