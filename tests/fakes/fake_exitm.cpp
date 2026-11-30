#include "pch.h"
#include <stdexcept>

namespace exitm {
    [[noreturn]] void __cdecl Exit_With_Message(const char* message) {
#if defined(TEST_THROW_FATAL_EXIT)
        throw std::runtime_error(message);
#else
        platform::Request_Fatal_Exit(message);
        platform::Check_Exit();
        std::abort();
#endif
    }

    [[noreturn]] void __cdecl Exit_Normally(const char* message) {
        platform::Request_Exit(message);
        platform::Check_Exit();
        std::abort();
    }

    [[noreturn]] void __cdecl Exit_With_message2(const char* message) {
        Exit_With_Message(message);
    }
}