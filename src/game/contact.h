#pragma once

namespace game { struct s_game_state; }

namespace CONTACT {
    /** Recomputes inter-player contact and range state from current colony visibility. */
    void __cdecl Compute_Contacts();
    void Compute_Contacts(game::s_game_state& world);
} // namespace CONTACT