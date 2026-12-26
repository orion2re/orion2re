#include "pch.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>

#include "config/config_loader.h"
#include "game/game_state.h"
#include "game/savegame.h"
#include "game/sha256.h"
#include "lua/lua_game.h"
#include "lua/lua_mod_runtime.h"

namespace {
    using t_clock = std::chrono::steady_clock;

    bool Compute_AI_Data() {
        auto& world = game::current_state;
        return AIDATA::Compute_AI_Data(&AIDATA::state, world,
            world.rules.game_difficulty, world.rules.strategic_combat_flag, world.stardate);
    }

    template <typename Function>
    double Time_Ms(Function function) {
        const auto start = t_clock::now();
        function();
        return std::chrono::duration<double, std::milli>(t_clock::now() - start).count();
    }

    struct s_phase {
        const char* name;
        double ms;
    };

    struct s_phase_timer {
        std::vector<s_phase>& phases;
        t_clock::time_point last = t_clock::now();

        static void Complete(void* context, const char* name) {
            auto& timer = *static_cast<s_phase_timer*>(context);
            const auto now = t_clock::now();
            timer.phases.push_back({name, std::chrono::duration<double, std::milli>(now - timer.last).count()});
            timer.last = now;
        }
    };

    bool Load(const std::vector<uint8_t>& bytes) {
        SERIAL::Reader_ reader(bytes.data(), (uint32_t)bytes.size(), "benchmark save underflow");
        SAVEGAME::s_metadata metadata{};
        s_settings settings{};
        uint32_t seed = 0;
        std::string error;
        if (!SAVEGAME::Read_Game(&reader, &metadata, &settings, &seed, &error)) {
            std::fprintf(stderr, "load failed: %s\n", error.c_str());
            return false;
        }
        if (metadata.game_type != 0) {
            std::fprintf(stderr, "benchmark requires a single-player save\n");
            return false;
        }
        // Match FILEDEF::Load_Game without its presentation/resource refreshes.
        MOX::game_type = metadata.game_type;
        SHIPMOVE::Allocate_New_Ship_Slots();
        MOX2::Init_Map_Defaults();
        MOX::Apply_Save_Settings(&settings);
        MOX::settings.auto_saves = 0;
        MOX::debug_saves_on = 0;
        TECHINIT::Init_Tech();
        strings::Load_Strings();
        // Nebula artwork also supplies the collision mask used by movement.
        MAPGEN::Load_Nebula_Pictures();
        HAROLD::Confirm_Planet_And_Star_Index_Link("turn benchmark load");
        MAINSCR::Update_Star_Owners();
        HAROLD::Load_Leader_Titles();
        for (int i = 0; i < MAX_PLAYERS; ++i) {
            auto& player = game::current_state.players.at(i);
            if (player.dead_field != 0) {
                player.research_accumulated = (uint16_t)player.dead_field;
                player.dead_field = 0;
            }
            std::fill(std::begin(player.delayed_diplomacy_orders), std::end(player.delayed_diplomacy_orders), -1);
        }
        game_random::Set_Random_Seed(seed);
        std::printf("save=%.37s version=%u stardate=%d players=%d stars=%d colonies=%d ships=%d seed=%u trailing_bytes=%u\n",
            metadata.description,
            metadata.version,
            game::current_state.stardate,
            game::current_state.player_count,
            static_cast<int>(game::current_state.stars.size()),
            static_cast<int>(game::current_state.colonies.size()),
            static_cast<int16_t>(game::current_state.ship_slots.size()),
            seed,
            reader.Remaining());
        int living_players = 0;
        int living_ai = 0;
        for (int i = 0; i < game::current_state.player_count; ++i) {
            const auto& player = game::current_state.players.at(i);
            if (player.eliminated == 0) {
                ++living_players;
                if (player.objectives != PLAYER_OBJECTIVE_HUMAN) ++living_ai;
            }
        }
        std::printf("living_players=%d living_ai=%d\n", living_players, living_ai);
        return true;
    }
} // namespace

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    int repetitions = 0;
    if (argc < 3 || argc > 5) {
        std::fprintf(stderr, "usage: turn-benchmark GAME_ROOT SAVE_FILE [WARM_REPEATS] [precombat|turn|ai]\n");
        return 1;
    }
    if (argc >= 4) {
        const auto parsed = std::from_chars(argv[3], argv[3] + std::strlen(argv[3]), repetitions);
        if (parsed.ec != std::errc{} || *parsed.ptr != '\0' || repetitions < 0 || repetitions > 10000) return 1;
    }
    const bool ai_only = argc == 5 && std::strcmp(argv[4], "ai") == 0;
    const bool precombat = argc < 5 || std::strcmp(argv[4], "precombat") == 0;
    if (argc == 5 && !ai_only && !precombat && std::strcmp(argv[4], "turn") != 0) return 1;

    std::error_code error;
    const auto game_root = std::filesystem::absolute(argv[1], error);
    if (error) return 1;
    const auto save_path = std::filesystem::absolute(argv[2], error);
    if (error) return 1;
    std::ifstream input(save_path, std::ios::binary | std::ios::ate);
    if (!input || input.tellg() <= 0 || input.tellg() > SAVEGAME::BUFFER_CAPACITY) return 1;
    input.seekg(0);
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());

    // Legacy code writes relative paths. Never run it in the user's installation.
    auto scratch = std::filesystem::temp_directory_path(error);
    if (error) return 1;
    scratch /= "orion2re-turn-benchmark-" + std::to_string(t_clock::now().time_since_epoch().count());
    if (!std::filesystem::create_directory(scratch, error)) return 1;
    std::filesystem::current_path(scratch, error);
    if (error) return 1;
    const char* mode = "Next_Turn_Calc";
    if (ai_only) mode = "ai-data-only";
    if (precombat) mode = "precombat-only";
    std::printf("scratch=%s mode=%s build=%s\n", scratch.string().c_str(), mode,
#if defined(NDEBUG)
        "Release"
#else
        "Debug"
#endif
    );
    if (vfs::Init(game_root.string().c_str()) == 0) return 2;
    config::s_effective_config effective;
    config::s_cfg_diagnostic diagnostic;
    bool loaded = false;
    if (!config::Load_Startup_Config("orion2re.cfg", "base_game", &effective, &loaded, &diagnostic)) {
        std::fprintf(stderr, "config failed: %s\n", diagnostic.message.c_str());
        return 2;
    }
    allocate::Allocate_Data_Space();
    LOADER::Load_Pictures();

    std::vector<double> times;
    std::vector<uint8_t> expected;
    std::vector<double> phase_totals;
    // The first run is reported separately, not included in warm statistics.
    for (int sample = 0; sample <= repetitions; ++sample) {
        if (!Load(bytes)) return 3;
        const int32_t stardate = game::current_state.stardate;
        std::vector<s_phase> phases;
        phases.reserve(12);
        bool completed = false;
        const double ms = Time_Ms([&] {
            if (ai_only) {
                completed = Compute_AI_Data();
            } else {
                s_phase_timer timer{phases};
                completed = NEXTTURN::Profile_Live_Turn(precombat, s_phase_timer::Complete, &timer);
            }
        });
        if (!completed || game::current_state.stardate != stardate + (!ai_only && !precombat)) return 4;
        std::vector<uint8_t> result(SAVEGAME::BUFFER_CAPACITY);
        SERIAL::Writer_ writer(result.data(), (uint32_t)result.size(), "benchmark result overflow");
        std::string save_error;
        const char description[sizeof(SAVEGAME::s_metadata::description)] = "turn benchmark";
        if (!SAVEGAME::Write_Game(&writer, description, game_random::Get_Random_Seed(), &save_error)) {
            std::fprintf(stderr, "result serialization failed: %s\n", save_error.c_str());
            return 4;
        }
        result.resize(writer.Length());
        const std::string digest = orion2re::crypto::sha256_hex(std::string_view((const char*)result.data(), result.size()));
        if (sample == 0) {
            expected = result;
        } else if (result != expected) {
            std::fprintf(stderr, "repeated single-turn results differ at sample %d\n", sample);
            return 4;
        }
        std::printf("sample=%d %s_ms=%.3f end_stardate=%d end_seed=%u result_sha256=%s\n", sample, sample == 0 ? "first" : "warm", ms, game::current_state.stardate, game_random::Get_Random_Seed(), digest.c_str());
        phase_totals.resize(phases.size());
        for (size_t i = 0; i < phases.size(); ++i) {
            std::printf("sample=%d phase=%s ms=%.3f\n", sample, phases[i].name, phases[i].ms);
            if (sample != 0) phase_totals[i] += phases[i].ms;
            if (sample == repetitions && repetitions != 0) std::printf("phase_mean=%s ms=%.3f\n", phases[i].name, phase_totals[i] / repetitions);
        }
        if (sample != 0) times.push_back(ms);
    }
    if (!times.empty()) {
        std::sort(times.begin(), times.end());
        double total = 0;
        for (double ms : times) total += ms;
        const double median = (times[(times.size() - 1) / 2] + times[times.size() / 2]) / 2;
        std::printf("repeat_state_equal=1 warm_samples=%zu min_ms=%.3f median_ms=%.3f mean_ms=%.3f max_ms=%.3f\n",
            times.size(),
            times.front(),
            median,
            total / times.size(),
            times.back());
    }
    orion2re::lua::Shutdown_Lua();
    AIDATA::Reset(&AIDATA::state);
    config::Shutdown_Config_Loader();
    config::Shutdown_Runtime();
    vfs::Shutdown();
    return 0;
}
