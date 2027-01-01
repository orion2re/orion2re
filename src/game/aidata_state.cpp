#include "pch.h"

namespace AIDATA {
    void Begin_Turn(s_state& ai, int32_t stardate) {
        Reset(ai);
        ai.stardate = stardate;
        ai.initialized = true;
    }

    void Complete_Turn(s_state& ai) {
        ai.complete = ai.initialized;
    }
} // namespace AIDATA
