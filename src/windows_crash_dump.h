#pragma once

namespace crash_dump {
    // Writes a minidump into <folder>\crashes when the process crashes or aborts. `folder` (may be
    // null): the folder that gets crashes\, else the executable's.
    bool Install_Windows_Handler(const wchar_t* folder = nullptr);
}
