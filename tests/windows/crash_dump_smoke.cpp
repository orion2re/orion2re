#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdlib>
#include <cstring>

#include "windows_crash_dump.h"

// No argument: a normal exit. "crash": an unhandled exception. "abort": abort(), as a failed
// assert or an uncaught C++ exception ends. A second argument: the folder that gets crashes\.
int main(int argc, char** argv) {
    SetErrorMode(SEM_NOGPFAULTERRORBOX);
    wchar_t folder[MAX_PATH] = {};
    if (argc > 2 && MultiByteToWideChar(CP_UTF8, 0, argv[2], -1, folder, MAX_PATH) == 0) {
        return 1;
    }
    if (!crash_dump::Install_Windows_Handler(argc > 2 ? folder : nullptr)) {
        return 1;
    }
    if (argc > 1 && std::strcmp(argv[1], "abort") == 0) {
#if defined(_MSC_VER) || defined(_UCRT)
        _set_abort_behavior(0, _WRITE_ABORT_MSG); // no message box
#endif
        std::abort();
    }
    if (argc > 1) {
        RaiseException(0xE0420001, EXCEPTION_NONCONTINUABLE, 0, nullptr);
    }
    return 0;
}
