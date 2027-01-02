#pragma once

#include <array>
#include <cstdint>
#include <optional>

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

    std::optional<field_choices> Choices(const s_player* player, int field);
    std::optional<choice> Find_Choice(const s_player* player, int field, int application);
    bool Is_Selectable(const s_player* player, int field, const choice& option);
    bool Select(s_player* player, int field, const choice& option);
    bool Is_Manual(const s_player* player, int field);
    bool Uses_Choices();
    void Apply_Local_Advance();
    bool Is_Granted_Without_Progression(const s_player* player);
    bool Cancel_If_Acquired(s_player* player, int application);
    void Clear_Invalid_Selection(s_player* player);
    bool Complete_Application(s_player* player, int field);
    int Active_Application(const s_player* player);
    int Active_Historical_Application(const s_player* player);
    std::int32_t Active_Cost(s_player* player, int field);
    void Reset_Pending_Advance();
    bool Validate_Legacy_Save(SERIAL::Reader_* reader);
    void Write_Advance(SERIAL::Writer_* writer);
    bool Read_Advance(SERIAL::Reader_* reader, std::uint8_t* field);
    bool Can_Advance(const s_player* player, int field);
    void Apply_Advance(s_player* player, int field);
    void Validate_Selection(const s_player* authoritative, s_player* incoming);
}
