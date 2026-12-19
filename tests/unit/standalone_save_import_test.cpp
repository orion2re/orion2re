#include "pch.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <vector>

#include "doctest/doctest.h"
#include "standalone_save_import.h"

namespace {
    namespace fs = std::filesystem;

    std::string Utf8_(const fs::path& path) {
        const auto text = path.u8string();
        return std::string(text.begin(), text.end());
    }

    struct s_import_fixture {
        fs::path root;

        s_import_fixture() {
            root = fs::temp_directory_path() / ("orion2re-save-import-" +
                std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
            std::error_code error;
            fs::create_directories(root / "data", error);
            DOCTEST_REQUIRE(!error);
            root = fs::canonical(root, error);
            DOCTEST_REQUIRE(!error);
        }

        ~s_import_fixture() {
            std::error_code error;
            fs::permissions(root / "orion", fs::perms::all, fs::perm_options::add, error);
            fs::remove_all(root, error);
        }

        fs::path Path(const char* relative) const { return root / relative; }
        std::string Data() const { return Utf8_(root / "data") + "/"; }
    };

    void Write_File_(const fs::path& path, const std::string& contents) {
        std::error_code error;
        fs::create_directories(path.parent_path(), error);
        std::ofstream output(path, std::ios::binary);
        DOCTEST_REQUIRE(output.good());
        output << contents;
    }

    std::string Read_File_(const fs::path& path) {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
    }

    // name -> contents of every file in a folder.
    std::map<std::string, std::string> Snapshot_(const fs::path& directory) {
        std::map<std::string, std::string> files;
        for (const fs::directory_entry& entry : fs::directory_iterator(directory)) {
            if (entry.is_regular_file()) files[Utf8_(entry.path().filename())] = Read_File_(entry.path());
        }
        return files;
    }

    struct s_fake_prompts {
        bool can_show = true;
        int choice = 0;
        int offers = 0;
        int reports = 0;
        bool last_report_was_error = false;
        std::vector<std::string> sources;
        std::string last_report;
        void (*during_offer)(const fs::path&) = nullptr;
        fs::path during_offer_argument;

        startup::s_save_import_prompts Prompts() {
            return {this,
                [](void* userdata, const std::vector<std::string>& sources, int* choice) {
                    s_fake_prompts* self = static_cast<s_fake_prompts*>(userdata);
                    ++self->offers;
                    self->sources = sources;
                    if (self->during_offer != nullptr) self->during_offer(self->during_offer_argument);
                    if (!self->can_show) return false;
                    *choice = self->choice;
                    return true;
                },
                [](void* userdata, const std::string& message, bool is_error) {
                    s_fake_prompts* self = static_cast<s_fake_prompts*>(userdata);
                    ++self->reports;
                    self->last_report = message;
                    self->last_report_was_error = is_error;
                }};
        }
    };

    startup::e_save_import_result Offer_(const s_import_fixture& fixture, s_fake_prompts* fake, const char* game) {
        const startup::s_save_import_prompts prompts = fake->Prompts();
        return startup::Offer_Save_Import(fixture.Data(), fixture.Data(), Utf8_(fixture.Path(game)), &prompts);
    }

    bool Has_Marker_(const s_import_fixture& fixture) { return fs::exists(fixture.Path("data/save-import-offered")); }

    // Nothing but the player's files and the marker may be left in the data folder.
    bool Has_No_Leftovers_(const s_import_fixture& fixture) {
        for (const fs::directory_entry& entry : fs::directory_iterator(fixture.Path("data"))) {
            if (Utf8_(entry.path().filename()).rfind(".orion2re-import-", 0) == 0) return false;
        }
        return true;
    }
} // namespace

TEST_CASE_FIXTURE(s_import_fixture, "One source is offered and copied under the game's upper-case names") {
    Write_File_(Path("orion/SAVE1.GAM"), "one");
    Write_File_(Path("orion/save3.gam"), "three");
    Write_File_(Path("orion/SAVE10.GAM"), std::string(200000, 'x'));
    Write_File_(Path("orion/HOF.M2"), "hof");
    Write_File_(Path("orion/MOO2.EXE"), "exe");
    const auto before = Snapshot_(Path("orion"));

    s_fake_prompts fake;
    CHECK(Offer_(*this, &fake, "orion") == startup::SAVE_IMPORT_IMPORTED);
    CHECK(fake.offers == 1);
    REQUIRE(fake.sources.size() == 1);
    CHECK(fake.sources[0] == Utf8_(Path("orion")));
    CHECK(fake.reports == 0);

    const auto after = Snapshot_(Path("data"));
    CHECK(after.at("SAVE1.GAM") == "one");
    CHECK(after.at("SAVE3.GAM") == "three");
    CHECK(after.at("SAVE10.GAM") == std::string(200000, 'x'));
    CHECK(after.count("HOF.M2") == 0);
    CHECK(after.count("MOO2.EXE") == 0);
    CHECK(after.size() == 4); // three saves and the marker
    CHECK(Has_Marker_(*this));
    CHECK(Has_No_Leftovers_(*this));
    CHECK(Snapshot_(Path("orion")) == before);
}

TEST_CASE_FIXTURE(s_import_fixture, "An original game and an older Orion2 Redone ask which one to copy") {
    Write_File_(Path("Apps/Orion.app/Contents/Resources/game/SAVE1.GAM"), "inside");
    Write_File_(Path("Apps/Orion.app/SAVE2.GAM"), "top");
    Write_File_(Path("Apps/SAVE3.GAM"), "beside");
    Write_File_(Path("Apps/Orion.app/Contents/Resources/game/note.txt"), "n");

    s_fake_prompts fake;
    fake.choice = 2;
    CHECK(Offer_(*this, &fake, "Apps/Orion.app/Contents/Resources/game") == startup::SAVE_IMPORT_IMPORTED);
    REQUIRE(fake.sources.size() == 3);
    CHECK(fake.sources[0] == Utf8_(Path("Apps/Orion.app/Contents/Resources/game")));
    CHECK(fake.sources[1] == Utf8_(Path("Apps/Orion.app")));
    CHECK(fake.sources[2] == Utf8_(Path("Apps")));
    const auto after = Snapshot_(Path("data"));
    CHECK(after.size() == 2);
    CHECK(after.at("SAVE3.GAM") == "beside");
}

TEST_CASE_FIXTURE(s_import_fixture, "Sources that are the same folder are listed once, and folders without saves are left out") {
    Write_File_(Path("Apps/Orion.app/SAVE1.GAM"), "x");
    CHECK(startup::Find_Save_Import_Sources(Utf8_(Path("Apps/Orion.app"))) ==
          std::vector<std::string>{Utf8_(Path("Apps/Orion.app"))});
    CHECK(startup::Find_Save_Import_Sources(Utf8_(Path("Apps/Orion.app/Contents/Resources/game"))) ==
          std::vector<std::string>{Utf8_(Path("Apps/Orion.app"))});
    CHECK(startup::Find_Save_Import_Sources(Utf8_(Path("Apps/Missing"))).empty());
    CHECK(startup::Find_Save_Import_Sources(Utf8_(Path("Apps/Orion.app/../Orion.app"))).size() == 1);
}

TEST_CASE_FIXTURE(s_import_fixture, "The outermost app is the one that counts") {
    Write_File_(Path("Outer.app/Contents/Inner.app/SAVE1.GAM"), "x");
    Write_File_(Path("Outer.app/SAVE2.GAM"), "y");
    const auto sources = startup::Find_Save_Import_Sources(Utf8_(Path("Outer.app/Contents/Inner.app")));
    REQUIRE(sources.size() == 2);
    CHECK(sources[0] == Utf8_(Path("Outer.app/Contents/Inner.app")));
    CHECK(sources[1] == Utf8_(Path("Outer.app")));
}

TEST_CASE_FIXTURE(s_import_fixture, "Declining is remembered and never asks again") {
    Write_File_(Path("orion/SAVE1.GAM"), "one");
    s_fake_prompts fake;
    fake.choice = -1;
    CHECK(Offer_(*this, &fake, "orion") == startup::SAVE_IMPORT_DECLINED);
    CHECK(Has_Marker_(*this));
    CHECK(Snapshot_(Path("data")).size() == 1);

    fake.choice = 0;
    CHECK(Offer_(*this, &fake, "orion") == startup::SAVE_IMPORT_NOT_OFFERED);
    CHECK(fake.offers == 1);
    CHECK(Snapshot_(Path("data")).size() == 1);
}

TEST_CASE_FIXTURE(s_import_fixture, "A choice outside the sources counts as Don't Copy") {
    Write_File_(Path("orion/SAVE1.GAM"), "one");
    s_fake_prompts fake;
    fake.choice = 5;
    CHECK(Offer_(*this, &fake, "orion") == startup::SAVE_IMPORT_DECLINED);
    CHECK(Has_Marker_(*this));
    CHECK(Snapshot_(Path("data")).size() == 1);
}

TEST_CASE_FIXTURE(s_import_fixture, "Saves already present suppress the offer, whatever their case") {
    Write_File_(Path("orion/SAVE1.GAM"), "one");
    Write_File_(Path("data/save4.gam"), "mine");
    s_fake_prompts fake;
    CHECK(Offer_(*this, &fake, "orion") == startup::SAVE_IMPORT_NOT_OFFERED);
    CHECK(fake.offers == 0);
    CHECK_FALSE(Has_Marker_(*this));
    CHECK(Read_File_(Path("data/save4.gam")) == "mine");
}

TEST_CASE_FIXTURE(s_import_fixture, "An existing marker suppresses the offer") {
    Write_File_(Path("orion/SAVE1.GAM"), "one");
    Write_File_(Path("data/save-import-offered"), "old");
    s_fake_prompts fake;
    CHECK(Offer_(*this, &fake, "orion") == startup::SAVE_IMPORT_NOT_OFFERED);
    CHECK(fake.offers == 0);
    CHECK(Read_File_(Path("data/save-import-offered")) == "old");
}

TEST_CASE_FIXTURE(s_import_fixture, "No source means no offer and no marker") {
    Write_File_(Path("orion/HOF.M2"), "x");
    s_fake_prompts fake;
    CHECK(Offer_(*this, &fake, "orion") == startup::SAVE_IMPORT_NOT_OFFERED);
    CHECK(fake.offers == 0);
    CHECK_FALSE(Has_Marker_(*this));
    CHECK(Offer_(*this, &fake, "missing") == startup::SAVE_IMPORT_NOT_OFFERED);
}

TEST_CASE_FIXTURE(s_import_fixture, "An offer that cannot be shown writes no marker and copies nothing") {
    Write_File_(Path("orion/SAVE1.GAM"), "one");
    s_fake_prompts fake;
    fake.can_show = false;
    CHECK(Offer_(*this, &fake, "orion") == startup::SAVE_IMPORT_UNAVAILABLE);
    CHECK(Snapshot_(Path("data")).empty());
    fake.can_show = true;
    CHECK(Offer_(*this, &fake, "orion") == startup::SAVE_IMPORT_IMPORTED);
}

TEST_CASE_FIXTURE(s_import_fixture, "Links named like saves are not copied") {
    Write_File_(Path("elsewhere/real.txt"), "secret");
    std::error_code error;
    fs::create_symlink(Path("elsewhere/real.txt"), Path("orion/SAVE1.GAM"), error);
    if (error) return;
    s_fake_prompts fake;
    CHECK(Offer_(*this, &fake, "orion") == startup::SAVE_IMPORT_NOT_OFFERED);
    CHECK(fake.offers == 0);
}

TEST_CASE_FIXTURE(s_import_fixture, "A failed copy leaves no partial files, reports, and asks again next time") {
    Write_File_(Path("orion/SAVE1.GAM"), "one");
    Write_File_(Path("orion/SAVE2.GAM"), "two");
    Write_File_(Path("orion/SAVE3.GAM"), "three");
    // The last file sorted is unreadable, so the first two are already copied when it fails.
    std::error_code error;
    fs::permissions(Path("orion/SAVE3.GAM"), fs::perms::none, error);
    REQUIRE(!error);
    if (std::ifstream(Path("orion/SAVE3.GAM")).good()) return; // running with privileges that ignore modes

    s_fake_prompts fake;
    CHECK(Offer_(*this, &fake, "orion") == startup::SAVE_IMPORT_FAILED);
    CHECK(fake.reports == 1);
    CHECK(fake.last_report_was_error);
    CHECK(fake.last_report.find("SAVE3.GAM") != std::string::npos);
    CHECK(fake.last_report.find("original saves were not changed") != std::string::npos);
    CHECK(Snapshot_(Path("data")).empty());
    CHECK_FALSE(Has_Marker_(*this));

    fs::permissions(Path("orion/SAVE3.GAM"), fs::perms::owner_read | fs::perms::owner_write, error);
    CHECK(Offer_(*this, &fake, "orion") == startup::SAVE_IMPORT_IMPORTED);
    CHECK(fake.offers == 2);
    CHECK(Snapshot_(Path("data")).size() == 4);
}

TEST_CASE_FIXTURE(s_import_fixture, "A save that appears during the import is never replaced and the rest is undone") {
    Write_File_(Path("orion/SAVE1.GAM"), "one");
    Write_File_(Path("orion/SAVE2.GAM"), "two");
    s_fake_prompts fake;
    fake.during_offer_argument = Path("data/SAVE2.GAM");
    fake.during_offer = [](const fs::path& path) { Write_File_(path, "the player's own save"); };
    CHECK(Offer_(*this, &fake, "orion") == startup::SAVE_IMPORT_FAILED);
    const auto after = Snapshot_(Path("data"));
    CHECK(after.size() == 1);
    CHECK(after.at("SAVE2.GAM") == "the player's own save");
    CHECK_FALSE(Has_Marker_(*this));
    CHECK(fake.reports == 1);
}

TEST_CASE_FIXTURE(s_import_fixture, "A temporary-looking file already in the data folder is left alone") {
    Write_File_(Path("orion/SAVE1.GAM"), "one");
    Write_File_(Path("data/.orion2re-import-0.tmp"), "not ours");
    s_fake_prompts fake;
    CHECK(Offer_(*this, &fake, "orion") == startup::SAVE_IMPORT_IMPORTED);
    const auto after = Snapshot_(Path("data"));
    CHECK(after.at(".orion2re-import-0.tmp") == "not ours");
    CHECK(after.at("SAVE1.GAM") == "one");
    CHECK(Has_Marker_(*this));
    CHECK(after.size() == 3); // the stranger, the save and the marker
}

TEST_CASE_FIXTURE(s_import_fixture, "Names that differ only in case are never copied over each other") {
    Write_File_(Path("orion/SAVE1.GAM"), "upper");
    Write_File_(Path("orion/Save1.Gam"), "mixed");
    Write_File_(Path("orion/SAVE2.GAM"), "two");
    const auto source = Snapshot_(Path("orion"));
    // A case-insensitive volume keeps only one of the two names; then there is no clash to test.
    const bool clash = source.size() == 3;

    s_fake_prompts fake;
    CHECK(Offer_(*this, &fake, "orion") == startup::SAVE_IMPORT_IMPORTED);
    const auto after = Snapshot_(Path("data"));
    CHECK(after.at("SAVE2.GAM") == "two");
    if (clash) {
        CHECK(after.count("SAVE1.GAM") == 0);
        CHECK(fake.reports == 1);
        CHECK_FALSE(fake.last_report_was_error);
        CHECK(fake.last_report.find("SAVE1.GAM") != std::string::npos);
        CHECK(fake.last_report.find("Save1.Gam") != std::string::npos);
        CHECK(after.size() == 2);
    } else {
        CHECK(after.size() == 3);
    }
    CHECK(Snapshot_(Path("orion")) == source);
    CHECK(Has_No_Leftovers_(*this));
}

TEST_CASE_FIXTURE(s_import_fixture, "A game folder that is the data folder offers nothing") {
    // Its saves count as saves already present, which ends the flow before any source is considered.
    Write_File_(Path("data/SAVE1.GAM"), "x");
    CHECK(startup::Find_Save_Import_Sources(Utf8_(Path("data"))).size() == 1);
    s_fake_prompts fake;
    CHECK(Offer_(*this, &fake, "data") == startup::SAVE_IMPORT_NOT_OFFERED);
    CHECK(fake.offers == 0);
    CHECK(fake.reports == 0);
    CHECK_FALSE(Has_Marker_(*this));
    const auto after = Snapshot_(Path("data"));
    CHECK(after.size() == 1);
    CHECK(after.at("SAVE1.GAM") == "x");
}

namespace {
    void Age_(const fs::path& path, int hours) {
        std::error_code error;
        fs::last_write_time(path, fs::file_time_type::clock::now() - std::chrono::hours(hours), error);
        DOCTEST_REQUIRE(!error);
    }
} // namespace

TEST_CASE_FIXTURE(s_import_fixture, "Old temporary files from a killed import are removed, others are not") {
    Write_File_(Path("orion/SAVE1.GAM"), "one");
    const char* const stale[] = {".orion2re-import-0.tmp", ".orion2re-import-7.tmp", ".orion2re-import-123456.tmp"};
    for (const char* name : stale) {
        Write_File_(Path("data") / name, "half");
        Age_(Path("data") / name, 25);
    }
    Write_File_(Path("data/.orion2re-import-1.tmp"), "recent");
    Age_(Path("data/.orion2re-import-1.tmp"), 23);
    Write_File_(Path("data/.orion2re-import-2.tmp"), "fresh");
    const char* const near_misses[] = {".orion2re-import-x.tmp", ".orion2re-import-.tmp", ".orion2re-import-1a.tmp",
                                       ".orion2re-import-01.tmp", ".orion2re-import-1.tmp.old", ".orion2re-import-9.TMP",
                                       "orion2re-import-1.tmp", ".orion2re-import-1", "SAVE9.tmp"};
    for (const char* name : near_misses) {
        Write_File_(Path("data") / name, "mine");
        Age_(Path("data") / name, 100);
    }
    fs::create_directories(Path("data/.orion2re-import-3.tmp"));
    Age_(Path("data/.orion2re-import-3.tmp"), 100);

    s_fake_prompts fake;
    CHECK(Offer_(*this, &fake, "orion") == startup::SAVE_IMPORT_IMPORTED);
    for (const char* name : stale) CHECK_FALSE(fs::exists(Path("data") / name));
    CHECK(Read_File_(Path("data/.orion2re-import-1.tmp")) == "recent");
    CHECK(Read_File_(Path("data/.orion2re-import-2.tmp")) == "fresh");
    for (const char* name : near_misses) {
        INFO(name);
        CHECK(Read_File_(Path("data") / name) == "mine");
    }
    CHECK(fs::is_directory(Path("data/.orion2re-import-3.tmp")));
    CHECK(Read_File_(Path("data/SAVE1.GAM")) == "one");
}

TEST_CASE_FIXTURE(s_import_fixture, "A linked file with a temporary name is never followed or removed") {
    Write_File_(Path("elsewhere/target.txt"), "precious");
    Age_(Path("elsewhere/target.txt"), 100);
    std::error_code error;
    fs::create_symlink(Path("elsewhere/target.txt"), Path("data/.orion2re-import-5.tmp"), error);
    if (error) return;
    fs::create_symlink(Path("elsewhere/missing.txt"), Path("data/.orion2re-import-6.tmp"), error);
    REQUIRE(!error);
    const auto stamp = fs::last_write_time(Path("elsewhere/target.txt"));

    s_fake_prompts fake;
    CHECK(Offer_(*this, &fake, "orion") == startup::SAVE_IMPORT_NOT_OFFERED);
    CHECK(fs::is_symlink(fs::symlink_status(Path("data/.orion2re-import-5.tmp"))));
    CHECK(fs::is_symlink(fs::symlink_status(Path("data/.orion2re-import-6.tmp"))));
    CHECK(Read_File_(Path("elsewhere/target.txt")) == "precious");
    CHECK(fs::last_write_time(Path("elsewhere/target.txt")) == stamp);
}

TEST_CASE_FIXTURE(s_import_fixture, "Old temporary files are removed even when no offer is made") {
    s_fake_prompts fake;
    SUBCASE("already answered") {
        Write_File_(Path("data/save-import-offered"), "offered\n");
        Write_File_(Path("orion/SAVE1.GAM"), "one");
    }
    SUBCASE("saves already present") {
        Write_File_(Path("data/SAVE4.GAM"), "mine");
        Write_File_(Path("orion/SAVE1.GAM"), "one");
    }
    SUBCASE("nothing to copy") {}
    Write_File_(Path("data/.orion2re-import-0.tmp"), "half");
    Age_(Path("data/.orion2re-import-0.tmp"), 30);
    Write_File_(Path("data/.orion2re-import-1.tmp"), "fresh");
    CHECK(Offer_(*this, &fake, "orion") == startup::SAVE_IMPORT_NOT_OFFERED);
    CHECK(fake.offers == 0);
    CHECK_FALSE(fs::exists(Path("data/.orion2re-import-0.tmp")));
    CHECK(Read_File_(Path("data/.orion2re-import-1.tmp")) == "fresh");
}

TEST_CASE_FIXTURE(s_import_fixture, "Config and data folders can differ") {
    Write_File_(Path("orion/SAVE1.GAM"), "one");
    fs::create_directories(Path("config"));
    s_fake_prompts fake;
    const startup::s_save_import_prompts prompts = fake.Prompts();
    CHECK(startup::Offer_Save_Import(Utf8_(Path("config")) + "/", Data(), Utf8_(Path("orion")), &prompts) ==
          startup::SAVE_IMPORT_IMPORTED);
    CHECK(fs::exists(Path("config/save-import-offered")));
    CHECK_FALSE(Has_Marker_(*this));
}
