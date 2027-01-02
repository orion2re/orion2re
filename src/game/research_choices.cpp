#include "pch.h"

#include "game/research_choices.h"
#include "game/serialization.h"
#include "lua/lua_mod_runtime.h"

namespace research {
    namespace {
        uint8_t pending_advance = 0;
        const s_player* granting = nullptr;
        const s_player* advancing = nullptr;
        constexpr int opened = 2;
        constexpr int completed = 3;
        constexpr uint32_t legacy_magic = 0x48435352; // RSCH

        bool Network_Game() { return MOX::game_type == 2 || MOX::game_type == 3; }
        bool Regular_Field(int field) { return field > 0 && field < TECH_FIELD_BIOLOGY; }
        bool Valid_Cost(int cost) { return cost > 0 && cost <= INT32_MAX / 2; }

        int Player_Id(const s_player* player) {
            if (MOX::player != nullptr && player != nullptr) {
                for (int i = 0; i < MOX::NUM_PLAYERS && i < MAX_PLAYERS; ++i) {
                    if (player == &MOX::player[i]) return i;
                }
            }
            return -1;
        }

        uint8_t Selected_Application(const s_player* player) {
            return static_cast<uint8_t>(player->current_research_application);
        }

        void Clear_Selection(s_player* player) {
            player->current_research_field = 0;
            player->current_research_application = 0;
            player->research_breakthrough = 0;
        }

        bool Is_Row_Valid(const choice& row) {
            switch (row.kind) {
                case choice_kind::native: return row.application > 0 && row.application < TECH_APP_BIOLOGY && row.cost == 0;
                case choice_kind::application: return row.application > 0 && row.application < TECH_APP_BIOLOGY && Valid_Cost(row.cost);
                case choice_kind::advance: return row.application == 0 && row.cost == 0;
            }
            return false;
        }

        std::optional<choice> Offered_Choice(const std::optional<field_choices>& choices,
            const s_player* player, int field, int application) {
            if (choices) {
                for (int i = 0; i < choices->count; ++i) {
                    const auto& row = choices->rows[i];
                    if (row.application == application && Is_Selectable(player, field, row)) return row;
                }
            }
            return std::nullopt;
        }

        std::optional<choice> Active_Choice(const s_player* player) {
            if (player == nullptr) return std::nullopt;
            const auto row = Find_Choice(player, player->current_research_field, Selected_Application(player));
            return row && row->kind == choice_kind::application ? row : std::nullopt;
        }
    }

    bool Uses_Choices() { return orion2re::lua::Has_Research_Choices(); }

    std::optional<field_choices> Choices(const s_player* player, int field) {
        if (!Regular_Field(field) || player == nullptr || player->eliminated ||
            player->objectives != PLAYER_OBJECTIVE_HUMAN || !Uses_Choices()) return std::nullopt;
        const int player_id = Player_Id(player);
        const int status = player->tech_fields[field];
        if (player_id < 0 || (status != opened && status != completed)) return std::nullopt;

        field_choices result;
        std::string diagnostic;
        if (!orion2re::lua::Read_Research_Choices(player_id, field, status == completed, &result, &diagnostic)) {
            exitm::Exit_With_Message(diagnostic.c_str());
        }
        if (!result.replaced) return std::nullopt;
        for (int i = 0; i < result.count; ++i) {
            auto& row = result.rows[i];
            if (row.kind == choice_kind::application && row.cost == 0) {
                row.cost = COLCALC::Player_Research_Cost(const_cast<s_player*>(player), static_cast<int16_t>(field));
            }
            if (!Is_Row_Valid(row) || !Is_Selectable(player, field, row) ||
                (row.kind == choice_kind::advance && !result.manual)) {
                exitm::Exit_With_Message("research_choices returned an unavailable or invalid choice");
            }
        }
        return result;
    }

    std::optional<choice> Find_Choice(const s_player* player, int field, int application) {
        return Offered_Choice(Choices(player, field), player, field, application);
    }

    bool Is_Selectable(const s_player* player, int field, const choice& option) {
        if (player == nullptr || field <= 0 || field >= TECH_FIELD_COUNT) return false;
        const int status = player->tech_fields[field];
        if (option.kind == choice_kind::advance) return Regular_Field(field) && status == opened;
        if (!Regular_Field(field)) {
            return option.kind == choice_kind::native && status == opened &&
                option.application == TECH_APP_BIOLOGY + field - TECH_FIELD_BIOLOGY;
        }
        if (option.kind == choice_kind::native ? status != opened :
            (option.kind != choice_kind::application || (status != opened && status != completed))) return false;
        if (option.application == 0 || option.application >= TECH_APP_BIOLOGY ||
            player->tech_applications[option.application] != TECH_RESEARCH_STATUS_AVAILABLE) return false;
        const auto& apps = TECHDATA::technology_fields[field].tech;
        return std::find(std::begin(apps), std::end(apps), option.application) != std::end(apps);
    }

    bool Is_Manual(const s_player* player, int field) {
        if (player == nullptr || player == advancing || !Regular_Field(field) ||
            player->tech_fields[field] != opened) return false;
        const auto choices = Choices(player, field);
        return choices && choices->manual;
    }

    bool Select(s_player* player, int field, const choice& option) {
        if (Player_Id(player) < 0 || !Is_Selectable(player, field, option)) return false;
        const auto choices = Choices(player, field);
        if (choices) {
            const auto offered = Offered_Choice(choices, player, field, option.application);
            if (!offered || offered->kind != option.kind) return false;
        } else if (option.kind != choice_kind::native) {
            return false;
        }
        pending_advance = 0;
        if (option.kind == choice_kind::advance) {
            if (Network_Game()) pending_advance = static_cast<uint8_t>(field);
            else Apply_Advance(player, field);
        } else {
            player->current_research_field = static_cast<int8_t>(field);
            player->current_research_application = static_cast<int8_t>(option.application);
            player->research_breakthrough = 0;
        }
        return true;
    }

    void Validate_Selection(const s_player* authoritative, s_player* incoming) {
        const int field = incoming->current_research_field;
        const auto application = Selected_Application(incoming);
        const bool unchanged = field == authoritative->current_research_field &&
            application == Selected_Application(authoritative);
        const bool acknowledged = authoritative->research_breakthrough != 0 &&
            incoming->research_breakthrough == 0 && field == 0;
        if (acknowledged) {
            Clear_Selection(incoming);
            return;
        }
        if (!unchanged) {
            const auto choices = Choices(authoritative, field);
            if (application != 0 &&
                (choices ? Offered_Choice(choices, authoritative, field, application).has_value()
                         : Is_Selectable(authoritative, field, {choice_kind::native, application}))) {
                incoming->research_breakthrough = 0;
                return;
            }
        }
        incoming->current_research_field = authoritative->current_research_field;
        incoming->current_research_application = authoritative->current_research_application;
        incoming->research_breakthrough = authoritative->research_breakthrough;
    }

    bool Can_Advance(const s_player* player, int field) {
        const auto row = Find_Choice(player, field, 0);
        return row && row->kind == choice_kind::advance;
    }

    void Apply_Advance(s_player* player, int field) {
        if (field == 0 || !Can_Advance(player, field)) return;
        if (player->current_research_field == field) Clear_Selection(player);
        advancing = player;
        COLCALC::Advance_Player_Field(player, field, false);
        advancing = nullptr;
    }

    void Apply_Local_Advance() {
        if (pending_advance != 0) Apply_Advance(&MOX::player[MOX::PLAYER_NUM], pending_advance);
        Reset_Pending_Advance();
    }

    void Reset_Pending_Advance() { pending_advance = 0; }

    void Write_Advance(SERIAL::Writer_* writer) {
        if (pending_advance != 0) writer->Write_Uint8(pending_advance);
    }

    bool Read_Advance(SERIAL::Reader_* reader, uint8_t* field) {
        *field = 0;
        if (reader->Remaining() == 0) return !reader->Failed();
        if (reader->Remaining() != 1 || !Uses_Choices()) return false;
        *field = reader->Read_Uint8();
        return !reader->Failed() && Regular_Field(*field);
    }

    bool Is_Granted_Without_Progression(const s_player* player) { return player == granting; }

    bool Cancel_If_Acquired(s_player* player, int application) {
        if (player == granting || player->research_breakthrough != 0 ||
            Selected_Application(player) != application || !Active_Choice(player)) return false;
        Clear_Selection(player);
        return true;
    }

    void Clear_Invalid_Selection(s_player* player) {
        const int field = player->current_research_field;
        if (!Regular_Field(field) || player->objectives != PLAYER_OBJECTIVE_HUMAN ||
            player->research_breakthrough != 0 || !Uses_Choices()) return;
        const auto choices = Choices(player, field);
        if (choices ? !Offered_Choice(choices, player, field, Selected_Application(player))
                    : player->tech_fields[field] != opened) {
            Clear_Selection(player);
        }
    }

    bool Complete_Application(s_player* player, int field) {
        if (player->current_research_field != field) return false;
        const auto active = Active_Choice(player);
        if (!active) return false;
        granting = player;
        COLCALC::Player_Gets_Tech_App(player, active->application);
        granting = nullptr;
        if (DESIGN::rebuild_ship_designs_after_field[field]) {
            INITSHIP::Init_Ship_Designs(static_cast<int16_t>(Player_Id(player)));
        }
        return true;
    }

    int Active_Application(const s_player* player) {
        const auto active = Active_Choice(player);
        return active ? active->application : -1;
    }

    int Active_Historical_Application(const s_player* player) {
        if (player == nullptr || player->research_breakthrough != 0 ||
            !Regular_Field(player->current_research_field) ||
            player->tech_fields[player->current_research_field] != completed) return -1;
        return Active_Application(player);
    }

    int32_t Active_Cost(s_player* player, int field) {
        if (player != nullptr && player->current_research_field == field) {
            if (const auto active = Active_Choice(player)) return active->cost;
        }
        return COLCALC::Player_Research_Cost(player, static_cast<int16_t>(field));
    }

    bool Validate_Legacy_Save(SERIAL::Reader_* reader) {
        if (reader->Read_Uint32() != legacy_magic) return false;
        for (int i = 0; i < MAX_PLAYERS; ++i) {
            const int field = reader->Read_Uint8();
            const auto application = reader->Read_Uint8();
            const int cost = reader->Read_Int32();
            if (field == 0 ? (application != 0 || cost != 0) :
                (!Regular_Field(field) || !Is_Row_Valid({choice_kind::application, application, cost}))) return false;
            int last = 0;
            while (const int entry = reader->Read_Uint8()) {
                if (!Regular_Field(entry) || entry <= last || reader->Failed()) return false;
                last = entry;
                const auto manual = reader->Read_Uint8();
                const auto count = reader->Read_Uint8();
                if (manual > 1 || count > field_choices{}.rows.size()) return false;
                std::array<bool, TECH_APP_BIOLOGY> seen{};
                for (int j = 0; j < count; ++j) {
                    choice row;
                    row.kind = static_cast<choice_kind>(reader->Read_Uint8());
                    row.application = reader->Read_Uint8();
                    row.cost = reader->Read_Int32();
                    if (!Is_Row_Valid(row) || (row.kind == choice_kind::advance && !manual) || seen[row.application]) return false;
                    seen[row.application] = true;
                }
            }
        }
        return !reader->Failed() && reader->Remaining() == 0;
    }
}
