#pragma once

#include <cstddef>
#include <variant>

namespace game { struct s_game; struct s_game_state; }

namespace MOX2 {
    /** Seeds the game RNG from the command-line override or randomized startup state. */
    void Set_Game_Random_Seed(game::s_game_state& world);

    /** Resets map-related globals and screen state to their default values. */
    void __cdecl Init_Map_Defaults();
    /** Loads default nebula art, then resets the map state. */
    void Init_Map_Pictures_Default_(const game::s_game_state& world);
    extern uint8_t user_wants_n_space_monsters;
    extern uint8_t pan_main_menu_panel;
    extern uint8_t skip_intro;
    extern bool show_exit_message;
    extern uint8_t quick_start;
    extern bool use_explicit_game_directory;
    extern char leave_game_message[100];

    /** Reads and validates the language selected in language.ini, falling back to English. */
    void __cdecl Set_Mox_Language();

    /** Reads an optional CD fallback path from orioncd.ini and checks for DIPLOMAT.LBX. */
    void __cdecl Set_Mox_Alt_Path();

    /** Runs the main screen-dispatch loop until the exit screen is selected. */
    void Screen_Control(game::s_game& owner);

    extern const char s_language_ini[13];
    extern const char s_language_ini_write_mode[3];
    /** Performs startup, enters the main screen loop, and exits with a localized leave message. */
    void main2(game::s_game& owner);
    /**
     * Adapts main2 to a callback-style entry point.
     * @param data Game owner supplied by the platform loop.
     */
    int SDLCALL thunk_main2(void* data);
} // namespace MOX2

namespace MOX2 {
    using legacy_action_func_t = void(__cdecl*)();
    using owned_action_func_t = void(__cdecl*)(game::s_game&);
    using action_func_t = std::variant<std::nullptr_t, legacy_action_func_t, owned_action_func_t>;

    inline void Execute_Auto_Function(game::s_game& owner, const action_func_t& action) {
        if (const auto* draw = std::get_if<owned_action_func_t>(&action); draw && *draw) {
            (*draw)(owner);
        } else if (const auto* legacy_draw = std::get_if<legacy_action_func_t>(&action); legacy_draw && *legacy_draw) {
            (*legacy_draw)();
        }
    }

    /**
     * Stores the current auto-update callback in the caller-provided slot.
     * @param function_slot Receives the current callback pointer.
     */
    void __cdecl Get_Auto_Function(action_func_t* function_slot);

    /**
     * Invokes the callback stored in the caller-provided slot if one is present.
     * @param function_entry Points to the callback pointer to execute.
     */
    void __cdecl Execute_Auto_Function(action_func_t* function_entry);

    /**
     * Replaces the current auto-update callback with the caller-provided one.
     * @param function_slot Supplies the callback pointer to store.
     */
    void __cdecl Put_Auto_Function(action_func_t* function_slot);
} // namespace MOX2
