#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "object_ids.h"

namespace game {
    struct s_game_state;

    // Rebuilt presentation data. Indices are valid only until the next rebuild.
    struct s_ship_stack_state {
        struct s_range {
            int16_t first;
            int16_t end;
            bool operator==(const s_range&) const = default;
        };

        struct s_member {
            id_ship ship;
            int16_t row_hint;
            int16_t end;
            bool selected = false;
            bool operator==(const s_member&) const = default;
        };

        std::vector<s_range> stacks;
        std::vector<s_member> members;

        int16_t Count() const { return static_cast<int16_t>(stacks.size()); }
        bool Has_Member(int index) const { return index >= 0 && static_cast<std::size_t>(index) < members.size(); }
        int16_t Head(int stack) const { return stack >= 0 && stack < Count() ? stacks[stack].first : -1; }
        int16_t Next(int member) const {
            return Has_Member(member) && member + 1 < members[member].end ? static_cast<int16_t>(member + 1) : -1;
        }
        id_ship Ship(int member) const { return Has_Member(member) ? members[member].ship : NO_SHIP; }
        int16_t Row(const s_game_state& world, int member) const;
        bool Selected(int member) const { return Has_Member(member) && members[member].selected; }
        void Select(int member, bool selected) { if (Has_Member(member)) members[member].selected = selected; }

        bool operator==(const s_ship_stack_state&) const = default;
    };
}
