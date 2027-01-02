#include "pch.h"
#include "game/research_choices.h"
#include "game/serialization.h"

namespace research {
    void Reset_Pending_Advance() {}
    bool Is_Manual(const s_player*, int) { return false; }
    bool Uses_Choices() { return false; }
    void Apply_Local_Advance() {}
    bool Is_Granted_Without_Progression(const s_player*) { return false; }
    bool Cancel_If_Acquired(s_player*, int) { return false; }
    void Clear_Invalid_Selection(s_player*) {}
    bool Complete_Application(s_player*, int) { return false; }
    int Active_Application(const s_player*) { return -1; }
#ifdef TEST_RESEARCH_COST
    int32_t Active_Cost(s_player* player, int field) { return COLCALC::Player_Research_Cost(player, field); }
#endif
    void Write_Advance(SERIAL::Writer_*) {}
#ifdef TEST_RESEARCH_SERIALIZATION
    bool Validate_Legacy_Save(SERIAL::Reader_* reader) { return !reader->Failed(); }
    bool Read_Advance(SERIAL::Reader_* reader, uint8_t* field) { *field = 0; return reader->Remaining() == 0; }
#endif
    bool Can_Advance(const s_player*, int) { return false; }
    void Apply_Advance(s_player*, int) {}
    void Validate_Selection(const s_player*, s_player*) {}
}
