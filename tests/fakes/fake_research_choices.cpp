#include "pch.h"
#include "game/research_choices.h"
#include "game/serialization.h"

namespace research {
    void Refresh_Choices(bool) {}
    bool Is_Manual(const s_player*, int) { return false; }
    bool Uses_Choices() { return false; }
    void Apply_Local_Order() {}
    bool Is_Granted_Without_Progression(const s_player*) { return false; }
    bool Cancel_If_Acquired(s_player*, int) { return false; }
    bool Complete_Application(s_player*, int) { return false; }
    int Active_Application(const s_player*) { return -1; }
#ifdef TEST_RESEARCH_COST
    int32_t Active_Cost(s_player* player, int field) { return COLCALC::Player_Research_Cost(player, field); }
#endif
    uint32_t Serialized_Size() { return 0; }
    void Write(SERIAL::Writer_*) {}
    void Write_Order(SERIAL::Writer_*) {}
#ifdef TEST_RESEARCH_SERIALIZATION
    bool Read(SERIAL::Reader_* reader, bool) { return reader == nullptr || reader->Remaining() == 0; }
    bool Read_Order(SERIAL::Reader_* reader, order* result) { *result = {}; return reader->Remaining() == 0; }
#endif
    void Apply_Order(int, const order&) {}
}
