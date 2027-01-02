#pragma once

#include <array>
#include <cstdint>

struct s_player;

namespace SERIAL { class Reader_; class Writer_; }

namespace research {
    enum class choice_kind : std::uint8_t { native = 1, application, advance };

    struct choice {
        choice_kind kind{};
        std::uint8_t application = 0;
        std::int32_t cost = 0;
    };

    struct field_choices {
        bool replaced = false;
        bool manual = false;
        std::uint8_t count = 0;
        std::array<choice, 5> rows{};
    };

    struct order {
        std::uint8_t field = 0;
        std::uint8_t application = 0;
        choice_kind kind{};
    };

    void Refresh_Choices(bool reset = false);
    const field_choices* Choices(const s_player* player, int field);
    const choice* Find_Choice(const s_player* player, int field, int application);
    bool Is_Selectable(const s_player* player, int field, const choice& option);
    bool Select(s_player* player, int field, const choice& option);
    bool Is_Manual(const s_player* player, int field);
    bool Uses_Choices();
    void Apply_Local_Order();
    bool Is_Granted_Without_Progression(const s_player* player);
    bool Cancel_If_Acquired(s_player* player, int application);
    bool Complete_Application(s_player* player, int field);
    int Active_Application(const s_player* player);
    int Active_Historical_Application(const s_player* player);
    std::int32_t Active_Cost(s_player* player, int field);
    std::uint32_t Serialized_Size();
    void Write(SERIAL::Writer_* writer);
    bool Read(SERIAL::Reader_* reader, bool install = true);
    void Write_Order(SERIAL::Writer_* writer);
    bool Read_Order(SERIAL::Reader_* reader, order* result);
    void Apply_Order(int player_id, const order& selection);
}
