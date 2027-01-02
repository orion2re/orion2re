#include "pch.h"

#include "game/research_choices.h"
#include "game/serialization.h"
#include "lua/lua_mod_runtime.h"

namespace research {
    namespace {
        struct project {
            std::uint8_t field = 0;
            std::uint8_t application = 0;
            std::int32_t cost = 0;
        };
        struct catalog {
            bool enabled = false;
            std::array<std::array<field_choices, TECH_FIELD_BIOLOGY>, MAX_PLAYERS> fields{};
            std::array<project, MAX_PLAYERS> projects{};
        };
        catalog state;
        order pending;
        const s_player* granting = nullptr;
        const s_player* advancing = nullptr;
        constexpr int opened = 2;
        constexpr int completed = 3;
        constexpr uint32_t magic = 0x48435352; // RSCH

        bool Network_Game() { return MOX::game_type == 2 || MOX::game_type == 3; }

        int Player_Id(const s_player* player) {
            if (MOX::player != nullptr && player != nullptr) {
                for (int i = 0; i < MOX::NUM_PLAYERS && i < MAX_PLAYERS; ++i) {
                    if (player == &MOX::player[i]) return i;
                }
            }
            return -1;
        }

        bool Regular_Field(int field) { return field > 0 && field < TECH_FIELD_BIOLOGY; }

        bool Valid_Cost(int cost) { return cost > 0 && cost <= INT32_MAX / 2; }

        const project* Active_Project(const s_player* player) {
            if (!state.enabled) return nullptr;
            const int id = Player_Id(player);
            if (id < 0) return nullptr;
            const auto& active = state.projects[id];
            return active.field != 0 && active.field == player->current_research_field &&
                active.application == static_cast<uint8_t>(player->current_research_application)
                ? &active : nullptr;
        }

        bool Apply(s_player* player, int id, int field, const choice& option) {
            if (!Is_Selectable(player, field, option)) return false;
            if (option.kind == choice_kind::advance) {
                if (player->current_research_field == field) {
                    player->current_research_field = 0;
                    player->current_research_application = 0;
                    player->research_breakthrough = 0;
                    state.projects[id] = {};
                }
                advancing = player;
                COLCALC::Advance_Player_Field(player, field, false);
                advancing = nullptr;
            } else {
                state.projects[id] = option.kind == choice_kind::application
                    ? project{static_cast<uint8_t>(field), option.application, option.cost} : project{};
                player->current_research_field = static_cast<int8_t>(field);
                player->current_research_application = static_cast<int8_t>(option.application);
                player->research_breakthrough = 0;
            }
            return true;
        }

        bool Is_Row_Valid(const choice& row) {
            switch (row.kind) {
                case choice_kind::native: return row.application > 0 && row.application < TECH_APP_BIOLOGY && row.cost == 0;
                case choice_kind::application: return row.application > 0 && row.application < TECH_APP_BIOLOGY && Valid_Cost(row.cost);
                case choice_kind::advance: return row.application == 0 && row.cost == 0;
            }
            return false;
        }
    }

    void Refresh_Choices(bool reset) {
        if (reset || !orion2re::lua::Has_Research_Choices()) {
            state = {};
            pending = {};
        }
        if (!orion2re::lua::Has_Research_Choices()) return;
        state.enabled = true;
        for (int i = 0; i < MAX_PLAYERS; ++i) {
            state.fields[i] = {};
            if (i >= MOX::NUM_PLAYERS || MOX::player[i].eliminated ||
                MOX::player[i].objectives != PLAYER_OBJECTIVE_HUMAN) {
                state.projects[i] = {};
                continue;
            }
            auto* player = &MOX::player[i];
            for (int field = 1; field < TECH_FIELD_BIOLOGY; ++field) {
                const auto status = player->tech_fields[field];
                if (status != opened && status != completed) continue;
                auto& result = state.fields[i][field];
                std::string diagnostic;
                if (!orion2re::lua::Read_Research_Choices(i, field, status == completed, &result, &diagnostic)) {
                    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", diagnostic.c_str());
                    exitm::Exit_With_Message(diagnostic.c_str());
                }
                for (int j = 0; j < result.count; ++j) {
                    auto& row = result.rows[j];
                    if (row.kind == choice_kind::application && row.cost == 0) {
                        row.cost = COLCALC::Player_Research_Cost(player, field);
                    }
                    if (!Is_Row_Valid(row) || !Is_Selectable(player, field, row)) {
                        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
                            "research_choices returned invalid choice for player %d field %d application %u",
                            i, field, static_cast<unsigned>(row.application));
                        exitm::Exit_With_Message("research_choices returned an unavailable or invalid choice");
                    }
                }
            }
        }
    }

    bool Uses_Choices() { return state.enabled; }

    const field_choices* Choices(const s_player* player, int field) {
        if (!state.enabled || !Regular_Field(field)) return nullptr;
        const int id = Player_Id(player);
        if (id < 0) return nullptr;
        const auto& entry = state.fields[id][field];
        return entry.replaced ? &entry : nullptr;
    }

    const choice* Find_Choice(const s_player* player, int field, int application) {
        const auto* entry = Choices(player, field);
        if (entry != nullptr) {
            for (int i = 0; i < entry->count; ++i) {
                const auto& row = entry->rows[i];
                if (row.application == application && Is_Selectable(player, field, row)) return &row;
            }
        }
        return nullptr;
    }

    bool Is_Selectable(const s_player* player, int field, const choice& option) {
        if (player == nullptr || field <= 0 || field >= TECH_FIELD_COUNT) return false;
        const int status = player->tech_fields[field];
        if (option.kind == choice_kind::advance) {
            return status == opened && Regular_Field(field) && Is_Manual(player, field);
        }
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
        const auto* entry = Choices(player, field);
        return entry != nullptr && entry->manual && player != advancing &&
            player->tech_fields[field] == opened;
    }

    bool Select(s_player* player, int field, const choice& option) {
        const int id = Player_Id(player);
        if (id < 0 || !Is_Selectable(player, field, option)) return false;
        const auto* offered = Find_Choice(player, field, option.application);
        if (Choices(player, field) != nullptr && (offered == nullptr || offered->kind != option.kind)) return false;
        if (offered == nullptr && option.kind != choice_kind::native) return false;
        if (Network_Game()) {
            pending = {static_cast<uint8_t>(field), option.application, option.kind};
            return true;
        }
        if (!Apply(player, id, field, offered == nullptr ? option : *offered)) return false;
        if (option.kind == choice_kind::advance) Refresh_Choices();
        return true;
    }

    void Apply_Order(int player_id, const order& selection) {
        if (!state.enabled || selection.field == 0 || player_id < 0 || player_id >= MOX::NUM_PLAYERS) return;
        auto* player = &MOX::player[player_id];
        const auto* offered = Find_Choice(player, selection.field, selection.application);
        if (offered != nullptr && offered->kind == selection.kind) {
            Apply(player, player_id, selection.field, *offered);
        } else if (Choices(player, selection.field) == nullptr && selection.kind == choice_kind::native) {
            Apply(player, player_id, selection.field, {selection.kind, selection.application});
        }
    }

    void Apply_Local_Order() {
        Apply_Order(MOX::PLAYER_NUM, pending);
        pending = {};
    }

    bool Is_Granted_Without_Progression(const s_player* player) { return player == granting; }

    bool Cancel_If_Acquired(s_player* player, int application) {
        const auto* active = Active_Project(player);
        if (active == nullptr || active->application != application || player->research_breakthrough != 0 ||
            player->tech_applications[application] == TECH_RESEARCH_STATUS_AVAILABLE) return false;
        state.projects[Player_Id(player)] = {};
        player->current_research_field = 0;
        player->current_research_application = 0;
        return true;
    }

    bool Complete_Application(s_player* player, int field) {
        const auto* active = Active_Project(player);
        if (active == nullptr || active->field != field) return false;
        const int application = active->application;
        if (player->tech_applications[application] == TECH_RESEARCH_STATUS_AVAILABLE) {
            granting = player;
            COLCALC::Player_Gets_Tech_App(player, static_cast<int16_t>(application));
            granting = nullptr;
            if (DESIGN::rebuild_ship_designs_after_field[field]) {
                INITSHIP::Init_Ship_Designs(static_cast<int16_t>(Player_Id(player)));
            }
        }
        return true;
    }

    int Active_Application(const s_player* player) {
        const auto* active = Active_Project(player);
        return active == nullptr ? -1 : active->application;
    }

    int Active_Historical_Application(const s_player* player) {
        const auto* active = Active_Project(player);
        return active != nullptr && player->research_breakthrough == 0 &&
            player->tech_fields[active->field] == completed ? active->application : -1;
    }

    int32_t Active_Cost(s_player* player, int field) {
        const auto* active = Active_Project(player);
        return active != nullptr && active->field == field ? active->cost :
            COLCALC::Player_Research_Cost(player, static_cast<int16_t>(field));
    }

    uint32_t Serialized_Size() {
        if (!state.enabled) return 0;
        uint32_t size = 4 + 7 * MAX_PLAYERS;
        for (const auto& fields : state.fields) {
            for (const auto& entry : fields) {
                if (entry.replaced) size += 3 + 6 * entry.count;
            }
        }
        return size;
    }

    void Write(SERIAL::Writer_* writer) {
        if (!state.enabled) return;
        writer->Write_Uint32(magic);
        for (int i = 0; i < MAX_PLAYERS; ++i) {
            const auto& active = state.projects[i];
            writer->Write_Uint8(active.field);
            writer->Write_Uint8(active.application);
            writer->Write_Int32(active.cost);
            for (int field = 1; field < TECH_FIELD_BIOLOGY; ++field) {
                const auto& entry = state.fields[i][field];
                if (!entry.replaced) continue;
                writer->Write_Uint8(static_cast<uint8_t>(field));
                writer->Write_Uint8(entry.manual);
                writer->Write_Uint8(entry.count);
                for (int j = 0; j < entry.count; ++j) {
                    const auto& row = entry.rows[j];
                    writer->Write_Uint8(static_cast<uint8_t>(row.kind));
                    writer->Write_Uint8(row.application);
                    writer->Write_Int32(row.cost);
                }
            }
            writer->Write_Uint8(0);
        }
    }

    bool Read(SERIAL::Reader_* reader, bool install) {
        catalog candidate;
        if (reader != nullptr && reader->Remaining() != 0) {
            if (reader->Read_Uint32() != magic) return false;
            candidate.enabled = true;
            for (int i = 0; i < MAX_PLAYERS; ++i) {
                auto& active = candidate.projects[i];
                active.field = reader->Read_Uint8();
                active.application = reader->Read_Uint8();
                active.cost = reader->Read_Int32();
                if (active.field == 0 ? (active.application != 0 || active.cost != 0) :
                    (!Regular_Field(active.field) || !Is_Row_Valid({choice_kind::application, active.application, active.cost}))) return false;
                int last = 0;
                while (const int field = reader->Read_Uint8()) {
                    if (!Regular_Field(field) || field <= last || reader->Failed()) return false;
                    last = field;
                    auto& entry = candidate.fields[i][field];
                    const auto manual = reader->Read_Uint8();
                    entry.count = reader->Read_Uint8();
                    if (manual > 1 || entry.count > entry.rows.size()) return false;
                    entry.manual = manual != 0;
                    entry.replaced = true;
                    for (int j = 0; j < entry.count; ++j) {
                        auto& row = entry.rows[j];
                        row.kind = static_cast<choice_kind>(reader->Read_Uint8());
                        row.application = reader->Read_Uint8();
                        row.cost = reader->Read_Int32();
                        if (!Is_Row_Valid(row) || (row.kind == choice_kind::advance && !entry.manual)) return false;
                        for (int k = 0; k < j; ++k) if (entry.rows[k].application == row.application) return false;
                    }
                }
            }
        }
        if (reader != nullptr && (reader->Failed() || reader->Remaining() != 0)) return false;
        if (install) { state = candidate; pending = {}; }
        return true;
    }

    void Write_Order(SERIAL::Writer_* writer) {
        if (!state.enabled) return;
        writer->Write_Uint8(pending.field);
        writer->Write_Uint8(pending.application);
        writer->Write_Uint8(static_cast<uint8_t>(pending.kind));
    }

    bool Read_Order(SERIAL::Reader_* reader, order* result) {
        *result = {};
        if (!state.enabled) return reader->Remaining() == 0;
        result->field = reader->Read_Uint8();
        result->application = reader->Read_Uint8();
        result->kind = static_cast<choice_kind>(reader->Read_Uint8());
        if (reader->Failed() || reader->Remaining() != 0) return false;
        if (result->field == 0) return result->application == 0 && result->kind == choice_kind{};
        if (result->field >= TECH_FIELD_COUNT || result->application >= TECH_APP_COUNT) return false;
        return result->kind == choice_kind::native || result->kind == choice_kind::application ||
            (result->kind == choice_kind::advance && result->application == 0);
    }
}
