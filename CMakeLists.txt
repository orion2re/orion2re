cmake_minimum_required(VERSION 3.20)

include(cmake/version.cmake)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")
project(orion2re VERSION "${ORION2RE_VERSION}" LANGUAGES C CXX)
include(GNUInstallDirs)

configure_file(src/version.h.in generated/version/version.h @ONLY)
include_directories("${CMAKE_CURRENT_BINARY_DIR}/generated/version")
configure_file(cmake/orion2re.Info.plist generated/orion2re.Info.plist @ONLY)

include(CTest)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    if(CMAKE_SIZEOF_VOID_P EQUAL 4)
        set(ORION2RE_TARGET_ARCH x86)
    elseif(CMAKE_SIZEOF_VOID_P EQUAL 8)
        set(ORION2RE_TARGET_ARCH x64)
    else()
        message(FATAL_ERROR "Linux builds are only supported for x86 and x64 targets.")
    endif()
elseif(APPLE)
    set(ORION2RE_LITTLE_ENDIAN_COMPILE_FLAG -mlittle-endian)
elseif(WIN32)
    set(ORION2RE_WINDOWS_ARCH "" CACHE STRING "Target Windows architecture (x86 or x64)")
    set_property(CACHE ORION2RE_WINDOWS_ARCH PROPERTY STRINGS x86 x64)

    string(TOLOWER "${ORION2RE_WINDOWS_ARCH}" ORION2RE_WINDOWS_ARCH_NORMALIZED)

    if(NOT ORION2RE_WINDOWS_ARCH_NORMALIZED)
        set(ORION2RE_WINDOWS_ARCH_HINT "")

        if(CMAKE_VS_PLATFORM_NAME)
            set(ORION2RE_WINDOWS_ARCH_HINT "${CMAKE_VS_PLATFORM_NAME}")
        elseif(CMAKE_GENERATOR_PLATFORM)
            set(ORION2RE_WINDOWS_ARCH_HINT "${CMAKE_GENERATOR_PLATFORM}")
        elseif(DEFINED ENV{VSCMD_ARG_TGT_ARCH})
            set(ORION2RE_WINDOWS_ARCH_HINT "$ENV{VSCMD_ARG_TGT_ARCH}")
        endif()

        string(TOLOWER "${ORION2RE_WINDOWS_ARCH_HINT}" ORION2RE_WINDOWS_ARCH_HINT)

        if(ORION2RE_WINDOWS_ARCH_HINT STREQUAL "win32" OR ORION2RE_WINDOWS_ARCH_HINT STREQUAL "x86")
            set(ORION2RE_WINDOWS_ARCH_NORMALIZED x86)
        elseif(ORION2RE_WINDOWS_ARCH_HINT STREQUAL "x64" OR ORION2RE_WINDOWS_ARCH_HINT STREQUAL "amd64")
            set(ORION2RE_WINDOWS_ARCH_NORMALIZED x64)
        endif()

        if(ORION2RE_WINDOWS_ARCH_NORMALIZED)
            set(ORION2RE_WINDOWS_ARCH "${ORION2RE_WINDOWS_ARCH_NORMALIZED}" CACHE STRING "Target Windows architecture (x86 or x64)" FORCE)
            set_property(CACHE ORION2RE_WINDOWS_ARCH PROPERTY STRINGS x86 x64)
        endif()
    endif()

    if(NOT ORION2RE_WINDOWS_ARCH_NORMALIZED)
        message(FATAL_ERROR
            "Select a Windows target architecture with -DORION2RE_WINDOWS_ARCH=x86 or x64 "
            "and configure the generator or toolchain for the same target."
        )
    elseif(ORION2RE_WINDOWS_ARCH_NORMALIZED STREQUAL "x86")
        set(ORION2RE_TARGET_ARCH x86)
        set(ORION2RE_WINDOWS_POINTER_SIZE 4)
    elseif(ORION2RE_WINDOWS_ARCH_NORMALIZED STREQUAL "x64")
        set(ORION2RE_TARGET_ARCH x64)
        set(ORION2RE_WINDOWS_POINTER_SIZE 8)
    else()
        message(FATAL_ERROR "Unsupported ORION2RE_WINDOWS_ARCH value '${ORION2RE_WINDOWS_ARCH}'. Use x86 or x64.")
    endif()

    if(CMAKE_SIZEOF_VOID_P AND NOT CMAKE_SIZEOF_VOID_P EQUAL ORION2RE_WINDOWS_POINTER_SIZE)
        if(MSVC)
            message(FATAL_ERROR
                "ORION2RE_WINDOWS_ARCH=${ORION2RE_WINDOWS_ARCH_NORMALIZED} does not match the configured MSVC generator platform. "
                "Use -A Win32 for x86 or -A x64 for x64."
            )
        else()
            message(FATAL_ERROR
                "ORION2RE_WINDOWS_ARCH=${ORION2RE_WINDOWS_ARCH_NORMALIZED} does not match the configured Windows toolchain target."
            )
        endif()
    endif()
endif()

set(ORION2RE_VENDORED_SDL3_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendors/SDL")
set(ORION2RE_VENDORED_SDL3_COMMIT "829a65d769d935c4852f8159e964312c0957260a")
set(ORION2RE_VENDORED_DOCTEST_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendors/doctest")
set(ORION2RE_VENDORED_DOCTEST_COMMIT "2d0a9359a60c51affe2a9bebb1be1dca47868151")
set(ORION2RE_VENDORED_LIBUV_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendors/libuv")
set(ORION2RE_VENDORED_LIBUV_COMMIT "840404ce8ba7cc0204be52389a6cfff9f2c90fb6")
set(ORION2RE_VENDORED_LZ4_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendors/lz4")
set(ORION2RE_VENDORED_LZ4_COMMIT "ebb370ca83af193212df4dcbadcc5d87bc0de2f0")
set(ORION2RE_VENDORED_MINIZ_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendors/miniz")
set(ORION2RE_VENDORED_MINIZ_COMMIT "77d0dce8627735138c51770d1799a1ef48f2117d")
set(ORION2RE_VENDORED_LIBSMACKER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendors/libsmacker")
set(ORION2RE_VENDORED_YYJSON_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendors/yyjson")
set(ORION2RE_VENDORED_YYJSON_COMMIT "6447536015f3d600f3d65323b10976103b337ca7")
set(ORION2RE_VENDORED_LUA_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendors/lua")
set(ORION2RE_VENDORED_LUA_COMMIT "7579fc9d7ed90240487251dfb69168f8e64e9294")
set(ORION2RE_VENDORED_IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendors/imgui")
set(ORION2RE_VENDORED_IMGUI_COMMIT "f5befd2d29e66809cd1110a152e375a7f1981f06")

if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>" CACHE STRING "" FORCE)
endif()

set(ORION2RE_GAME_DIR "" CACHE PATH "Optional game directory used for runtime output and debugger working directory")
set(ORION2RE_BASE_DATA_DIR "${CMAKE_CURRENT_SOURCE_DIR}/data/base")
set(ORION2RE_PACKAGED_BASE_ARCHIVE "${CMAKE_CURRENT_BINARY_DIR}/data/base.zip")
set(ORION2RE_DEFAULT_CONFIG "${CMAKE_CURRENT_SOURCE_DIR}/data/orion2re.cfg")
set(ORION2RE_SUPPORTED_MODS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/data/mods")
set(ORION2RE_PACKAGED_MODS_DIR "${CMAKE_CURRENT_BINARY_DIR}/data/mods")

set(ORION2RE_LOCAL_CONFIG "${CMAKE_CURRENT_SOURCE_DIR}/cmake/local-user.cmake")
if(EXISTS "${ORION2RE_LOCAL_CONFIG}")
    include("${ORION2RE_LOCAL_CONFIG}")
endif()

option(ORION2RE_BUILD_GAME "Build the SDL game executable" ON)
option(ORION2RE_BUILD_TESTS "Build tests" OFF)
# Only the game executable has Objective-C++ code; tests and other platforms never compile it.
# Enabled here, after the option exists and before any add_subdirectory, which CMake requires.
if(APPLE AND ORION2RE_BUILD_GAME)
    enable_language(OBJCXX)
endif()

option(ORION2RE_USE_SYSTEM_PACKAGES
       "Use the system library for every vendored dependency instead of the bundled copy"
       OFF)
# For distributions that do not package libsmacker. Declared here because
# the master switch below leaves libsmacker alone when it is enabled.
option(ORION2RE_USE_FFMPEG_SMACKER
       "Decode Smacker video with the system FFmpeg libraries instead of libsmacker"
       OFF)

# The master switch enables every individual ORION2RE_USE_SYSTEM_*
# option. It is placed here, before the per-library selections below,
# so the yyjson selection (which runs before its option is declared)
# sees the switched values too. It takes precedence over the individual
# options: to keep a particular library vendored, leave the master
# switch off and enable the individual options for the libraries to
# take from the system instead.
if(ORION2RE_USE_SYSTEM_PACKAGES)
    set(ORION2RE_USE_SYSTEM_SDL3 ON CACHE BOOL "" FORCE)
    set(ORION2RE_USE_SYSTEM_LIBUV ON CACHE BOOL "" FORCE)
    set(ORION2RE_USE_SYSTEM_LZ4 ON CACHE BOOL "" FORCE)
    set(ORION2RE_USE_SYSTEM_MINIZ ON CACHE BOOL "" FORCE)
    set(ORION2RE_USE_SYSTEM_YYJSON ON CACHE BOOL "" FORCE)
    set(ORION2RE_USE_SYSTEM_DOCTEST ON CACHE BOOL "" FORCE)
    # A build directory configured before FFmpeg was selected still has
    # libsmacker switched on in its cache, so it is switched off again.
    if(ORION2RE_USE_FFMPEG_SMACKER)
        set(ORION2RE_USE_SYSTEM_LIBSMACKER OFF CACHE BOOL "" FORCE)
    else()
        set(ORION2RE_USE_SYSTEM_LIBSMACKER ON CACHE BOOL "" FORCE)
    endif()
    set(ORION2RE_USE_SYSTEM_IMGUI ON CACHE BOOL "" FORCE)
    set(ORION2RE_USE_SYSTEM_LUA ON CACHE BOOL "" FORCE)
endif()

set(ORION2RE_ENABLE_ASAN_DEFAULT OFF)
if(APPLE AND ORION2RE_BUILD_TESTS)
    set(ORION2RE_ENABLE_ASAN_DEFAULT ON)
endif()
option(ORION2RE_ENABLE_ASAN "Enable AddressSanitizer (and UBSan with GCC/Clang) for supported debug builds" ${ORION2RE_ENABLE_ASAN_DEFAULT})
option(ORION2RE_RELEASE_DEBUG_INFO "Generate a PDB for the MSVC Release game build" OFF)
if(APPLE AND ORION2RE_BUILD_TESTS AND NOT ORION2RE_ENABLE_ASAN)
    message(FATAL_ERROR
        "macOS tests require ASan and UBSan. Configure a Debug build with "
        "-DORION2RE_ENABLE_ASAN=ON, or use the osx-debug-asan-tests preset.")
endif()
set(ORION2RE_BUILD_CONFIG_TOOL_DEFAULT OFF)
if(ORION2RE_USE_SYSTEM_YYJSON)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(yyjson REQUIRED IMPORTED_TARGET yyjson)
    set(ORION2RE_YYJSON_INCLUDE_DIRS ${yyjson_INCLUDE_DIRS})
    set(ORION2RE_YYJSON_SOURCES "")
    if(NOT CMAKE_CROSSCOMPILING)
        set(ORION2RE_BUILD_CONFIG_TOOL_DEFAULT ON)
    endif()
else()
    if(NOT CMAKE_CROSSCOMPILING AND
       EXISTS "${ORION2RE_VENDORED_YYJSON_DIR}/src/yyjson.h" AND
       EXISTS "${ORION2RE_VENDORED_YYJSON_DIR}/src/yyjson.c")
        set(ORION2RE_BUILD_CONFIG_TOOL_DEFAULT ON)
    endif()
    set(ORION2RE_YYJSON_INCLUDE_DIRS "${ORION2RE_VENDORED_YYJSON_DIR}/src")
    set(ORION2RE_YYJSON_SOURCES "${ORION2RE_VENDORED_YYJSON_DIR}/src/yyjson.c")
endif()

option(ORION2RE_BUILD_CONFIG_TOOL
       "Build configuration tools and regenerate bindings when their inputs change"
       ${ORION2RE_BUILD_CONFIG_TOOL_DEFAULT})
option(ORION2RE_BUILD_DOCUMENTATION
       "Build the MkDocs documentation portal"
       OFF)
option(ORION2RE_ENFORCE_ORIGINAL_STRUCT_SIZES "Require structures to retain their original game sizes" OFF)
option(ORION2RE_EXCLUDE_RUNTIME_FROM_ALL "Exclude runtime executables from the default all target" ${ORION2RE_BUILD_TESTS})
option(ORION2RE_USE_SYSTEM_SDL3
       "Use the system SDL3 library instead of the vendored submodule"
       OFF)
option(ORION2RE_USE_SYSTEM_LIBUV
       "Use the system libuv library instead of the vendored submodule"
       OFF)
option(ORION2RE_USE_SYSTEM_LZ4
       "Use the system lz4 library instead of the vendored submodule"
       OFF)
option(ORION2RE_USE_SYSTEM_MINIZ
       "Use the system miniz library instead of the vendored submodule"
       OFF)
option(ORION2RE_USE_SYSTEM_YYJSON
       "Use the system yyjson library instead of the vendored submodule"
       OFF)
option(ORION2RE_USE_SYSTEM_DOCTEST
       "Use the system doctest library instead of the vendored submodule"
       OFF)
option(ORION2RE_USE_SYSTEM_LIBSMACKER
       "Use the system libsmacker library instead of the in-tree sources"
       OFF)
option(ORION2RE_USE_SYSTEM_IMGUI
       "Use the system Dear ImGui library instead of the vendored submodule"
       OFF)
option(ORION2RE_USE_SYSTEM_LUA
       "Use the system Lua library instead of the vendored submodule"
       OFF)

if(ORION2RE_ENABLE_ASAN)
    if(NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
        message(FATAL_ERROR "ORION2RE_ENABLE_ASAN requires a Debug build.")
    endif()

    if(MSVC)
        # CMake's default /RTC1 checks are incompatible with MSVC ASan.
        foreach(LANGUAGE IN ITEMS C CXX)
            string(REGEX REPLACE "/RTC[1su]+" ""
                CMAKE_${LANGUAGE}_FLAGS_DEBUG "${CMAKE_${LANGUAGE}_FLAGS_DEBUG}")
        endforeach()
        set(ORION2RE_SANITIZER_COMPILE_OPTIONS /fsanitize=address)
        set(ORION2RE_SANITIZER_LINK_OPTIONS /INFERASANLIBS /INCREMENTAL:NO)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        set(ORION2RE_SANITIZER_COMPILE_OPTIONS
            -fsanitize=address,undefined -fno-omit-frame-pointer
            -fno-sanitize-recover=undefined)
        set(ORION2RE_SANITIZER_LINK_OPTIONS -fsanitize=address,undefined)
    else()
        message(FATAL_ERROR "ORION2RE_ENABLE_ASAN is unsupported for the current compiler.")
    endif()
endif()

function(orion2re_enable_sanitizers TARGET_NAME)
    if(ORION2RE_ENABLE_ASAN)
        get_target_property(TARGET_TYPE ${TARGET_NAME} TYPE)
        if(TARGET_TYPE STREQUAL "INTERFACE_LIBRARY")
            # A system library is not ours to instrument.
            return()
        endif()
        target_compile_options(${TARGET_NAME} PRIVATE
            "$<$<COMPILE_LANGUAGE:C,CXX>:${ORION2RE_SANITIZER_COMPILE_OPTIONS}>")
        if(TARGET_TYPE STREQUAL "STATIC_LIBRARY")
            target_link_options(${TARGET_NAME} INTERFACE ${ORION2RE_SANITIZER_LINK_OPTIONS})
        else()
            target_link_options(${TARGET_NAME} PRIVATE ${ORION2RE_SANITIZER_LINK_OPTIONS})
        endif()
    endif()
endfunction()

if(ORION2RE_BUILD_GAME OR ORION2RE_BUILD_CONFIG_TOOL)
    if(ORION2RE_USE_SYSTEM_IMGUI)
        find_path(ORION2RE_IMGUI_INCLUDE_DIR NAMES imgui.h PATH_SUFFIXES imgui REQUIRED)
        set(ORION2RE_IMGUI_INCLUDE_DIRS "${ORION2RE_IMGUI_INCLUDE_DIR}")
        # The system package may ship the core sources under its include
        # directory, or only headers plus a prebuilt library (Debian/Ubuntu).
        # Prefer the sources when present; otherwise link the prebuilt
        # library. A headers-only package provides neither and fails here.
        if(EXISTS "${ORION2RE_IMGUI_INCLUDE_DIR}/imgui.cpp")
            set(ORION2RE_IMGUI_SOURCES
                "${ORION2RE_IMGUI_INCLUDE_DIR}/imgui.cpp"
                "${ORION2RE_IMGUI_INCLUDE_DIR}/imgui_draw.cpp"
                "${ORION2RE_IMGUI_INCLUDE_DIR}/imgui_tables.cpp"
                "${ORION2RE_IMGUI_INCLUDE_DIR}/imgui_widgets.cpp"
            )
            set(ORION2RE_IMGUI_USE_PREBUILT OFF)
        else()
            find_library(ORION2RE_IMGUI_LIBRARY NAMES imgui REQUIRED)
            set(ORION2RE_IMGUI_SOURCES "")
            set(ORION2RE_IMGUI_USE_PREBUILT ON)
        endif()
        # The font ships with the sources on some systems, or in the
        # package's data directory (<prefix>/share/imgui/fonts) on others;
        # otherwise fall back to the vendored copy.
        get_filename_component(ORION2RE_IMGUI_PREFIX "${ORION2RE_IMGUI_INCLUDE_DIR}/../.." ABSOLUTE)
        if(EXISTS "${ORION2RE_IMGUI_INCLUDE_DIR}/misc/fonts/ProggyTiny.ttf")
            set(ORION2RE_IMGUI_FONT "${ORION2RE_IMGUI_INCLUDE_DIR}/misc/fonts/ProggyTiny.ttf")
        elseif(EXISTS "${ORION2RE_IMGUI_PREFIX}/share/imgui/fonts/ProggyTiny.ttf")
            set(ORION2RE_IMGUI_FONT "${ORION2RE_IMGUI_PREFIX}/share/imgui/fonts/ProggyTiny.ttf")
        elseif(EXISTS "${ORION2RE_VENDORED_IMGUI_DIR}/misc/fonts/ProggyTiny.ttf")
            set(ORION2RE_IMGUI_FONT "${ORION2RE_VENDORED_IMGUI_DIR}/misc/fonts/ProggyTiny.ttf")
        else()
            message(FATAL_ERROR
                "System ImGui does not ship ProggyTiny.ttf and the vendored copy is missing. "
                "Run 'git submodule update --init vendors/imgui' and ensure it is pinned to ${ORION2RE_VENDORED_IMGUI_COMMIT}."
            )
        endif()
    else()
        if(NOT EXISTS "${ORION2RE_VENDORED_IMGUI_DIR}/imgui.h")
            message(FATAL_ERROR
                "The debug overlay requires the Dear ImGui submodule at vendors/imgui. "
                "Run 'git submodule update --init vendors/imgui' and ensure it is pinned to ${ORION2RE_VENDORED_IMGUI_COMMIT}."
            )
        endif()

        set(ORION2RE_IMGUI_INCLUDE_DIRS "${ORION2RE_VENDORED_IMGUI_DIR}")
        set(ORION2RE_IMGUI_SOURCES
            "${ORION2RE_VENDORED_IMGUI_DIR}/imgui.cpp"
            "${ORION2RE_VENDORED_IMGUI_DIR}/imgui_draw.cpp"
            "${ORION2RE_VENDORED_IMGUI_DIR}/imgui_tables.cpp"
            "${ORION2RE_VENDORED_IMGUI_DIR}/imgui_widgets.cpp"
        )
        set(ORION2RE_IMGUI_FONT "${ORION2RE_VENDORED_IMGUI_DIR}/misc/fonts/ProggyTiny.ttf")
        set(ORION2RE_IMGUI_USE_PREBUILT OFF)
    endif()

    if(ORION2RE_IMGUI_USE_PREBUILT)
        # The prebuilt system library leaves the stb_truetype and
        # stb_rect_pack implementations undefined (Debian/Ubuntu build
        # it with IMGUI_DISABLE_STB_TRUETYPE_IMPLEMENTATION and
        # IMGUI_DISABLE_STB_RECT_PACK_IMPLEMENTATION), so compile them
        # here from the imstb headers. An OBJECT library is used so the
        # stb objects are linked directly into consumers: a STATIC
        # library would not be pulled in, because the stb symbols only
        # become undefined once libimgui.a is processed, which is after
        # the static library.
        add_library(orion2re_imgui OBJECT
            "${CMAKE_CURRENT_SOURCE_DIR}/src/imgui_stb.cpp"
        )
        target_link_libraries(orion2re_imgui PUBLIC ${ORION2RE_IMGUI_LIBRARY})
        set(ORION2RE_IMGUI_SCOPE PUBLIC)
        # The stb implementations come from the imstb headers. Prefer
        # the system copy (version-matched to the prebuilt library);
        # fall back to the vendored copy if the system package does
        # not ship them.
        if(NOT EXISTS "${ORION2RE_IMGUI_INCLUDE_DIR}/imstb_truetype.h" OR
           NOT EXISTS "${ORION2RE_IMGUI_INCLUDE_DIR}/imstb_rectpack.h")
            list(APPEND ORION2RE_IMGUI_INCLUDE_DIRS "${ORION2RE_VENDORED_IMGUI_DIR}")
        endif()
    else()
        add_library(orion2re_imgui STATIC
            ${ORION2RE_IMGUI_SOURCES}
        )
        set(ORION2RE_IMGUI_SCOPE PUBLIC)
    endif()
    target_compile_features(orion2re_imgui ${ORION2RE_IMGUI_SCOPE} cxx_std_20)
    target_include_directories(orion2re_imgui ${ORION2RE_IMGUI_SCOPE}
        ${ORION2RE_IMGUI_INCLUDE_DIRS}
    )

    set(ORION2RE_DEBUG_OVERLAY_GENERATED_DIR
        "${CMAKE_CURRENT_BINARY_DIR}/generated/debug_overlay")
    set(ORION2RE_PROGGY_TINY_HEADER
        "${ORION2RE_DEBUG_OVERLAY_GENERATED_DIR}/proggy_tiny_font.h")
    add_custom_command(
        OUTPUT "${ORION2RE_PROGGY_TINY_HEADER}"
        COMMAND ${CMAKE_COMMAND}
            "-DINPUT_FILE=${ORION2RE_IMGUI_FONT}"
            "-DOUTPUT_FILE=${ORION2RE_PROGGY_TINY_HEADER}"
            "-DSYMBOL_NAME=k_proggy_tiny_font"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed_binary.cmake"
        DEPENDS
            "${ORION2RE_IMGUI_FONT}"
            "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed_binary.cmake"
        VERBATIM
    )
endif()

if(ORION2RE_BUILD_DOCUMENTATION AND CMAKE_CROSSCOMPILING)
    message(FATAL_ERROR
        "ORION2RE_BUILD_DOCUMENTATION requires a native build because configuration documentation reads game-linked native defaults."
    )
endif()

if(ORION2RE_BUILD_DOCUMENTATION AND NOT ORION2RE_BUILD_CONFIG_TOOL)
    message(FATAL_ERROR
        "ORION2RE_BUILD_DOCUMENTATION requires ORION2RE_BUILD_CONFIG_TOOL=ON."
    )
endif()

if(ORION2RE_BUILD_CONFIG_TOOL AND CMAKE_CROSSCOMPILING)
    message(FATAL_ERROR
        "ORION2RE_BUILD_CONFIG_TOOL requires a native build because documentation generation executes the game-linked tool."
    )
endif()

if(ORION2RE_BUILD_CONFIG_TOOL AND NOT ORION2RE_USE_SYSTEM_YYJSON AND
   (NOT EXISTS "${ORION2RE_VENDORED_YYJSON_DIR}/src/yyjson.h" OR
    NOT EXISTS "${ORION2RE_VENDORED_YYJSON_DIR}/src/yyjson.c"))
    message(FATAL_ERROR
        "Configuration tooling requires the yyjson submodule at vendors/yyjson. "
        "Run 'git submodule update --init vendors/yyjson' and ensure it is pinned to ${ORION2RE_VENDORED_YYJSON_COMMIT}."
    )
endif()

if((ORION2RE_BUILD_GAME OR ORION2RE_BUILD_TESTS OR ORION2RE_BUILD_CONFIG_TOOL) AND
   NOT ORION2RE_USE_SYSTEM_YYJSON AND
   (NOT EXISTS "${ORION2RE_VENDORED_YYJSON_DIR}/src/yyjson.h" OR
    NOT EXISTS "${ORION2RE_VENDORED_YYJSON_DIR}/src/yyjson.c"))
    message(FATAL_ERROR
        "Runtime mod loading requires the yyjson submodule at vendors/yyjson. "
        "Run 'git submodule update --init vendors/yyjson' and ensure it is pinned to ${ORION2RE_VENDORED_YYJSON_COMMIT}."
    )
endif()

if(ORION2RE_ENFORCE_ORIGINAL_STRUCT_SIZES)
    add_compile_definitions(ORION2RE_ENFORCE_ORIGINAL_STRUCT_SIZES=1)
endif()

if(ORION2RE_BUILD_GAME OR ORION2RE_BUILD_TESTS OR ORION2RE_BUILD_CONFIG_TOOL)
    if(NOT ORION2RE_USE_SYSTEM_LUA AND
       NOT EXISTS "${ORION2RE_VENDORED_LUA_DIR}/lua.h")
        message(FATAL_ERROR
            "Lua integration requires the Lua submodule at vendors/lua. "
            "Run 'git submodule update --init vendors/lua' and ensure it is pinned to ${ORION2RE_VENDORED_LUA_COMMIT}."
        )
    endif()

    if(ORION2RE_USE_SYSTEM_LUA)
        find_library(ORION2RE_LUA_LIBRARY NAMES lua5.5 lua REQUIRED)
        find_path(ORION2RE_LUA_INCLUDE_DIR NAMES lua.h PATH_SUFFIXES lua5.5 lua-5.5 REQUIRED)
        add_library(orion2re_lua INTERFACE)
        target_include_directories(orion2re_lua INTERFACE "${ORION2RE_LUA_INCLUDE_DIR}")
        target_link_libraries(orion2re_lua INTERFACE "${ORION2RE_LUA_LIBRARY}")
    else()
        set(ORION2RE_LUA_SOURCE_DIR "${ORION2RE_VENDORED_LUA_DIR}")
        add_library(orion2re_lua STATIC
            "${ORION2RE_LUA_SOURCE_DIR}/lapi.c"
            "${ORION2RE_LUA_SOURCE_DIR}/lauxlib.c"
            "${ORION2RE_LUA_SOURCE_DIR}/lbaselib.c"
            "${ORION2RE_LUA_SOURCE_DIR}/lcode.c"
            "${ORION2RE_LUA_SOURCE_DIR}/lctype.c"
            "${ORION2RE_LUA_SOURCE_DIR}/ldebug.c"
            "${ORION2RE_LUA_SOURCE_DIR}/ldo.c"
            "${ORION2RE_LUA_SOURCE_DIR}/ldump.c"
            "${ORION2RE_LUA_SOURCE_DIR}/lfunc.c"
            "${ORION2RE_LUA_SOURCE_DIR}/lgc.c"
            "${ORION2RE_LUA_SOURCE_DIR}/llex.c"
            "${ORION2RE_LUA_SOURCE_DIR}/lmem.c"
            "${ORION2RE_LUA_SOURCE_DIR}/lobject.c"
            "${ORION2RE_LUA_SOURCE_DIR}/lopcodes.c"
            "${ORION2RE_LUA_SOURCE_DIR}/lparser.c"
            "${ORION2RE_LUA_SOURCE_DIR}/lstate.c"
            "${ORION2RE_LUA_SOURCE_DIR}/lstring.c"
            "${ORION2RE_LUA_SOURCE_DIR}/lstrlib.c"
            "${ORION2RE_LUA_SOURCE_DIR}/ltable.c"
            "${ORION2RE_LUA_SOURCE_DIR}/ltablib.c"
            "${ORION2RE_LUA_SOURCE_DIR}/ltm.c"
            "${ORION2RE_LUA_SOURCE_DIR}/lundump.c"
            "${ORION2RE_LUA_SOURCE_DIR}/lvm.c"
            "${ORION2RE_LUA_SOURCE_DIR}/lzio.c"
        )
        target_include_directories(orion2re_lua PUBLIC "${ORION2RE_LUA_SOURCE_DIR}")
        target_compile_definitions(orion2re_lua PRIVATE LUA_NOCVTS2N=1)
        set_target_properties(orion2re_lua PROPERTIES
            C_STANDARD 99
            C_STANDARD_REQUIRED YES
            POSITION_INDEPENDENT_CODE YES
        )
    endif()
endif()

set(ORION2RE_TESTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/cmake/tests")

set(ORION2RE_SCALER_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/game/scalers/dirty_regions.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/game/scalers/hqx.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/game/scalers/mmpx.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/game/scalers/scaler.cpp"
)

if(ORION2RE_LITTLE_ENDIAN_COMPILE_FLAG)
    include(CheckCCompilerFlag)
    include(CheckCXXCompilerFlag)

    check_c_compiler_flag("${ORION2RE_LITTLE_ENDIAN_COMPILE_FLAG}" ORION2RE_C_SUPPORTS_LITTLE_ENDIAN_FLAG)
    check_cxx_compiler_flag("${ORION2RE_LITTLE_ENDIAN_COMPILE_FLAG}" ORION2RE_CXX_SUPPORTS_LITTLE_ENDIAN_FLAG)

    if(NOT ORION2RE_C_SUPPORTS_LITTLE_ENDIAN_FLAG OR NOT ORION2RE_CXX_SUPPORTS_LITTLE_ENDIAN_FLAG)
        message(FATAL_ERROR "The configured compiler must support ${ORION2RE_LITTLE_ENDIAN_COMPILE_FLAG} for macOS builds.")
    endif()
endif()

if(ORION2RE_BUILD_TESTS AND NOT ORION2RE_BUILD_GAME)
    message(FATAL_ERROR "ORION2RE_BUILD_TESTS currently requires ORION2RE_BUILD_GAME=ON because the test targets depend on SDL.")
endif()

if((ORION2RE_BUILD_GAME OR ORION2RE_BUILD_TESTS OR ORION2RE_BUILD_CONFIG_TOOL) AND
   NOT ORION2RE_USE_SYSTEM_SDL3 AND
   NOT EXISTS "${ORION2RE_VENDORED_SDL3_DIR}/CMakeLists.txt")
    message(FATAL_ERROR
        "This project requires the SDL3 submodule at vendors/SDL. "
        "Run 'git submodule update --init --recursive vendors/SDL' and ensure it is pinned to ${ORION2RE_VENDORED_SDL3_COMMIT}."
    )
endif()

if(ORION2RE_BUILD_TESTS AND ORION2RE_USE_SYSTEM_DOCTEST)
    find_package(doctest 2.4 REQUIRED)
endif()

if(ORION2RE_BUILD_TESTS AND NOT ORION2RE_USE_SYSTEM_DOCTEST AND
   NOT EXISTS "${ORION2RE_VENDORED_DOCTEST_DIR}/doctest/doctest.h")
    message(FATAL_ERROR
        "Tests require the doctest submodule at vendors/doctest. "
        "Run 'git submodule update --init --recursive vendors/doctest' and ensure it is pinned to ${ORION2RE_VENDORED_DOCTEST_COMMIT}."
    )
endif()

if(NOT ORION2RE_USE_SYSTEM_LIBUV AND
   NOT EXISTS "${ORION2RE_VENDORED_LIBUV_DIR}/CMakeLists.txt")
    message(FATAL_ERROR
        "The router service requires the libuv submodule at vendors/libuv. "
        "Run 'git submodule update --init --recursive vendors/libuv' and ensure it is pinned to ${ORION2RE_VENDORED_LIBUV_COMMIT}."
    )
endif()

if(NOT ORION2RE_USE_SYSTEM_LZ4 AND
   (NOT EXISTS "${ORION2RE_VENDORED_LZ4_DIR}/lib/lz4.h" OR NOT EXISTS "${ORION2RE_VENDORED_LZ4_DIR}/lib/lz4.c"))
    message(FATAL_ERROR
        "The router protocol requires the lz4 submodule at vendors/lz4. "
        "Run 'git submodule update --init --recursive vendors/lz4' and ensure it is pinned to ${ORION2RE_VENDORED_LZ4_COMMIT}."
    )
endif()

if((ORION2RE_BUILD_GAME OR ORION2RE_BUILD_TESTS OR ORION2RE_BUILD_CONFIG_TOOL) AND
   NOT ORION2RE_USE_SYSTEM_MINIZ AND
   (NOT EXISTS "${ORION2RE_VENDORED_MINIZ_DIR}/CMakeLists.txt" OR
    NOT EXISTS "${ORION2RE_VENDORED_MINIZ_DIR}/miniz.h" OR
    NOT EXISTS "${ORION2RE_VENDORED_MINIZ_DIR}/miniz.c"))
    message(FATAL_ERROR
        "VFS zip support requires the miniz submodule at vendors/miniz. "
        "Run 'git submodule update --init --recursive vendors/miniz' and ensure it is pinned to ${ORION2RE_VENDORED_MINIZ_COMMIT}."
    )
endif()

if(ORION2RE_USE_FFMPEG_SMACKER AND ORION2RE_USE_SYSTEM_LIBSMACKER)
    message(FATAL_ERROR
        "ORION2RE_USE_FFMPEG_SMACKER and ORION2RE_USE_SYSTEM_LIBSMACKER select different Smacker decoders; enable only one."
    )
endif()

if(NOT ORION2RE_USE_SYSTEM_LIBSMACKER AND NOT ORION2RE_USE_FFMPEG_SMACKER AND
   NOT EXISTS "${ORION2RE_VENDORED_LIBSMACKER_DIR}/smacker.c")
    message(FATAL_ERROR
        "This project requires libsmacker sources at vendors/libsmacker."
    )
endif()

# The libsmacker API implemented with FFmpeg. It is built apart from the
# game sources, which keep including "smacker.h".
set(ORION2RE_SMACKER_FFMPEG_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/game/smacker_ffmpeg")
set(ORION2RE_SMACKER_FFMPEG_SOURCES "${ORION2RE_SMACKER_FFMPEG_DIR}/smacker_ffmpeg.cpp")

if(ORION2RE_USE_FFMPEG_SMACKER)
    # FFmpeg 4.4 (libavformat 58.76) is the first whose Smacker demuxer
    # returns the audio packets of a frame before its video packet.
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(ORION2RE_FFMPEG REQUIRED IMPORTED_TARGET
        libavformat>=58.76 libavcodec libavutil)
    add_library(orion2re_smacker_ffmpeg STATIC ${ORION2RE_SMACKER_FFMPEG_SOURCES})
    target_compile_features(orion2re_smacker_ffmpeg PRIVATE cxx_std_20)
    target_link_libraries(orion2re_smacker_ffmpeg PRIVATE PkgConfig::ORION2RE_FFMPEG)
    set(ORION2RE_LIBSMACKER_LIBRARY orion2re_smacker_ffmpeg)
    set(ORION2RE_LIBSMACKER_INCLUDE_DIRS "${ORION2RE_SMACKER_FFMPEG_DIR}")
    set(ORION2RE_LIBSMACKER_SOURCES "")
elseif(ORION2RE_USE_SYSTEM_LIBSMACKER)
    find_library(ORION2RE_LIBSMACKER_LIBRARY NAMES smacker REQUIRED)
    find_path(ORION2RE_LIBSMACKER_INCLUDE_DIR NAMES smacker.h REQUIRED)
    set(ORION2RE_LIBSMACKER_INCLUDE_DIRS "${ORION2RE_LIBSMACKER_INCLUDE_DIR}")
    set(ORION2RE_LIBSMACKER_SOURCES "")
else()
    set(ORION2RE_LIBSMACKER_INCLUDE_DIRS "${ORION2RE_VENDORED_LIBSMACKER_DIR}")
    set(ORION2RE_LIBSMACKER_SOURCES
        "${ORION2RE_VENDORED_LIBSMACKER_DIR}/smacker.c"
        "${ORION2RE_VENDORED_LIBSMACKER_DIR}/smk_bitstream.c"
        "${ORION2RE_VENDORED_LIBSMACKER_DIR}/smk_hufftree.c"
    )
endif()

if(ORION2RE_BUILD_GAME OR ORION2RE_BUILD_TESTS OR ORION2RE_BUILD_CONFIG_TOOL)
    if(ORION2RE_USE_SYSTEM_SDL3)
        find_package(SDL3 3.4 REQUIRED)
        set(ORION2RE_SDL3_TARGET SDL3::SDL3)
    else()
        set(SDL_SHARED OFF CACHE BOOL "" FORCE)
        set(SDL_STATIC ON CACHE BOOL "" FORCE)
        set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
        set(SDL_TESTS OFF CACHE BOOL "" FORCE)

        add_subdirectory("${ORION2RE_VENDORED_SDL3_DIR}" EXCLUDE_FROM_ALL)
        set(ORION2RE_SDL3_TARGET SDL3::SDL3-static)
    endif()

    if(UNIX AND NOT APPLE AND SDL_UNIX_CONSOLE_BUILD AND ORION2RE_BUILD_GAME)
        message(WARNING
            "SDL_UNIX_CONSOLE_BUILD is enabled, so the orion2re game target is being built without desktop video backends and is not intended for gameplay. "
            "Use -DORION2RE_BUILD_GAME=OFF to build only orion2re-router."
        )
    endif()

    if(ORION2RE_USE_SYSTEM_MINIZ)
        find_package(miniz REQUIRED)
        set(ORION2RE_MINIZ_TARGET miniz::miniz)
    else()
        add_subdirectory("${ORION2RE_VENDORED_MINIZ_DIR}" EXCLUDE_FROM_ALL)
        set(ORION2RE_MINIZ_TARGET miniz)
    endif()
    add_subdirectory(src/game/scalers)
endif()

if(ORION2RE_USE_SYSTEM_LIBUV)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(libuv REQUIRED IMPORTED_TARGET libuv)
    set(ORION2RE_LIBUV_TARGET PkgConfig::libuv)
else()
    set(LIBUV_BUILD_SHARED OFF CACHE BOOL "" FORCE)
    set(LIBUV_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(LIBUV_BUILD_BENCH OFF CACHE BOOL "" FORCE)

    add_subdirectory("${ORION2RE_VENDORED_LIBUV_DIR}" EXCLUDE_FROM_ALL)
    set(ORION2RE_LIBUV_TARGET uv_a)
endif()

if(ORION2RE_USE_SYSTEM_LZ4)
    # lz4 installs a CMake package only when built with CMake; distributions
    # that build it with make (e.g. Fedora) ship just the pkg-config file.
    find_package(lz4 QUIET)
    if(TARGET LZ4::lz4)
        set(ORION2RE_LZ4_TARGET LZ4::lz4)
    else()
        find_package(PkgConfig REQUIRED)
        pkg_check_modules(liblz4 REQUIRED IMPORTED_TARGET liblz4)
        set(ORION2RE_LZ4_TARGET PkgConfig::liblz4)
    endif()
else()
    add_library(orion2re_lz4 STATIC
        "${ORION2RE_VENDORED_LZ4_DIR}/lib/lz4.c"
    )
    target_include_directories(orion2re_lz4 PUBLIC
        "${ORION2RE_VENDORED_LZ4_DIR}/lib"
    )
    set(ORION2RE_LZ4_TARGET orion2re_lz4)
endif()

set(ORION2RE_CONFIG_TOOL_CORE_SOURCES
    tools/config/file_util.cpp
    tools/config/file_util.h
    tools/config/generate_cpp.cpp
    tools/config/generate_cpp.h
    tools/config/generate_docs.cpp
    tools/config/generate_docs.h
    tools/config/json5_reader.cpp
    tools/config/json5_reader.h
    tools/config/schema_model.cpp
    tools/config/schema_model.h
)
set(ORION2RE_CONFIG_TOOL_SOURCES
    tools/config/config_tool.cpp
    ${ORION2RE_CONFIG_TOOL_CORE_SOURCES}
)

set(ORION2RE_CONFIG_SCHEMA "${CMAKE_CURRENT_SOURCE_DIR}/specs/config/main.json5")
set(ORION2RE_CONFIG_GENERATED_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/config/generated")
set(ORION2RE_CONFIG_GENERATED_FILES
    "${ORION2RE_CONFIG_GENERATED_DIR}/config.cpp"
    "${ORION2RE_CONFIG_GENERATED_DIR}/config_enums.cpp"
    "${ORION2RE_CONFIG_GENERATED_DIR}/config_enums.h"
    "${ORION2RE_CONFIG_GENERATED_DIR}/config_groups.h"
)

if(ORION2RE_BUILD_CONFIG_TOOL)
    add_executable(config-generator EXCLUDE_FROM_ALL
        ${ORION2RE_CONFIG_TOOL_SOURCES}
        ${ORION2RE_YYJSON_SOURCES}
    )
    target_compile_features(config-generator PRIVATE cxx_std_20)
    target_include_directories(config-generator PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/config"
        ${ORION2RE_YYJSON_INCLUDE_DIRS}
    )
    if(ORION2RE_USE_SYSTEM_YYJSON)
        target_link_libraries(config-generator PRIVATE PkgConfig::yyjson)
    endif()

    add_custom_target(config-schema-validate
        COMMAND $<TARGET_FILE:config-generator> validate "${ORION2RE_CONFIG_SCHEMA}"
        DEPENDS config-generator "${ORION2RE_CONFIG_SCHEMA}"
        VERBATIM
    )

    add_custom_target(config-regenerate
        ALL
        COMMAND $<TARGET_FILE:config-generator> generate
            "${ORION2RE_CONFIG_SCHEMA}"
            "${ORION2RE_CONFIG_GENERATED_DIR}"
        DEPENDS
            config-generator
            "${ORION2RE_CONFIG_SCHEMA}"
            ${ORION2RE_CONFIG_TOOL_SOURCES}
        VERBATIM
    )

    set_source_files_properties(${ORION2RE_CONFIG_GENERATED_FILES} PROPERTIES
        GENERATED TRUE
    )

    add_custom_target(config-generated-check
        COMMAND ${CMAKE_COMMAND} -E rm -rf "${CMAKE_CURRENT_BINARY_DIR}/generated-check"
        COMMAND $<TARGET_FILE:config-generator> check
            "${ORION2RE_CONFIG_SCHEMA}"
            "${ORION2RE_CONFIG_GENERATED_DIR}"
            "${CMAKE_CURRENT_BINARY_DIR}/generated-check"
        DEPENDS config-generator "${ORION2RE_CONFIG_SCHEMA}" ${ORION2RE_CONFIG_TOOL_SOURCES}
        VERBATIM
    )
elseif((ORION2RE_BUILD_GAME OR ORION2RE_BUILD_TESTS) AND
       (NOT EXISTS "${ORION2RE_CONFIG_GENERATED_DIR}/config.cpp" OR
        NOT EXISTS "${ORION2RE_CONFIG_GENERATED_DIR}/config_enums.cpp" OR
        NOT EXISTS "${ORION2RE_CONFIG_GENERATED_DIR}/config_enums.h" OR
        NOT EXISTS "${ORION2RE_CONFIG_GENERATED_DIR}/config_groups.h"))
    message(FATAL_ERROR
        "Building the game or tests requires generated configuration bindings. "
        "Enable ORION2RE_BUILD_CONFIG_TOOL and use a native build to generate them."
    )
endif()

if(ORION2RE_BUILD_GAME OR ORION2RE_BUILD_CONFIG_TOOL)
    file(GLOB_RECURSE ORION2RE_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
    )

    file(GLOB_RECURSE ORION2RE_HEADERS CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h"
    )

    list(REMOVE_ITEM ORION2RE_SOURCES ${ORION2RE_CONFIG_GENERATED_FILES})
    list(REMOVE_ITEM ORION2RE_SOURCES ${ORION2RE_SCALER_SOURCES})
    list(REMOVE_ITEM ORION2RE_SOURCES ${ORION2RE_SMACKER_FFMPEG_SOURCES})
    list(APPEND ORION2RE_SOURCES ${ORION2RE_CONFIG_GENERATED_FILES})
    list(REMOVE_ITEM ORION2RE_SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/windows_crash_dump.cpp"
    )
    # imgui_stb.cpp is compiled by the orion2re_imgui OBJECT library when
    # the prebuilt system library is used; keep it out of the game
    # objects or the stb symbols would be defined twice. When the
    # vendored (or sources) ImGui is used it is not compiled anywhere:
    # the stb implementations already come from imgui_draw.cpp there.
    list(REMOVE_ITEM ORION2RE_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/imgui_stb.cpp")

    add_library(orion2re_game_objects OBJECT
        ${ORION2RE_SOURCES}
        ${ORION2RE_HEADERS}
    )
    target_compile_features(orion2re_game_objects PRIVATE cxx_std_20)
    target_include_directories(orion2re_game_objects PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        ${ORION2RE_LIBSMACKER_INCLUDE_DIRS}
        ${ORION2RE_YYJSON_INCLUDE_DIRS}
    )
    target_precompile_headers(orion2re_game_objects PRIVATE
        "$<$<COMPILE_LANGUAGE:CXX>:${CMAKE_CURRENT_SOURCE_DIR}/src/pch.h>"
    )
    target_link_libraries(orion2re_game_objects PRIVATE
        SDL3::Headers
        ${ORION2RE_LIBUV_TARGET}
        ${ORION2RE_LZ4_TARGET}
        orion2re_lua
        ${ORION2RE_MINIZ_TARGET}
    )
    target_compile_definitions(orion2re_game_objects PRIVATE ORION2RE_ENABLE_DEBUG_OVERLAY=1)
    target_include_directories(orion2re_game_objects PRIVATE
        "${ORION2RE_DEBUG_OVERLAY_GENERATED_DIR}"
    )
    target_sources(orion2re_game_objects PRIVATE
        "${ORION2RE_PROGGY_TINY_HEADER}"
    )
    target_link_libraries(orion2re_game_objects PRIVATE orion2re_imgui)
    if(ORION2RE_BUILD_CONFIG_TOOL)
        add_dependencies(orion2re_game_objects config-regenerate)
    endif()
endif()

file(GLOB_RECURSE ORION2RE_BASE_DATA_FILES CONFIGURE_DEPENDS
    "${ORION2RE_BASE_DATA_DIR}/*"
)
set(ORION2RE_PACKAGE_BASE_DATA_COMMANDS
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/data"
    COMMAND ${CMAKE_COMMAND} -E tar cf "${ORION2RE_PACKAGED_BASE_ARCHIVE}"
        --format=zip -- .
)
if(ORION2RE_GAME_DIR)
    list(APPEND ORION2RE_PACKAGE_BASE_DATA_COMMANDS
        COMMAND ${CMAKE_COMMAND} -E make_directory "${ORION2RE_GAME_DIR}/data"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${ORION2RE_PACKAGED_BASE_ARCHIVE}"
            "${ORION2RE_GAME_DIR}/data/base.zip"
    )
endif()
add_custom_target(package-base-data
    ${ORION2RE_PACKAGE_BASE_DATA_COMMANDS}
    BYPRODUCTS "${ORION2RE_PACKAGED_BASE_ARCHIVE}"
    WORKING_DIRECTORY "${ORION2RE_BASE_DATA_DIR}"
    DEPENDS ${ORION2RE_BASE_DATA_FILES}
    VERBATIM
)

set(ORION2RE_PACKAGE_DEFAULT_CONFIG_COMMANDS
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/data"
    COMMAND ${CMAKE_COMMAND}
        "-DINPUT_FILE=${ORION2RE_DEFAULT_CONFIG}"
        "-DOUTPUT_FILE=${CMAKE_CURRENT_BINARY_DIR}/data/orion2re.cfg"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/copy_if_missing.cmake"
)
if(ORION2RE_GAME_DIR)
    list(APPEND ORION2RE_PACKAGE_DEFAULT_CONFIG_COMMANDS
        COMMAND ${CMAKE_COMMAND} -E make_directory "${ORION2RE_GAME_DIR}/data"
        COMMAND ${CMAKE_COMMAND}
            "-DINPUT_FILE=${ORION2RE_DEFAULT_CONFIG}"
            "-DOUTPUT_FILE=${ORION2RE_GAME_DIR}/data/orion2re.cfg"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/copy_if_missing.cmake"
    )
endif()
add_custom_target(package-default-config
    ${ORION2RE_PACKAGE_DEFAULT_CONFIG_COMMANDS}
    DEPENDS "${ORION2RE_DEFAULT_CONFIG}"
    VERBATIM
)

set(ORION2RE_SUPPORTED_MOD_ARCHIVES)
set(ORION2RE_SUPPORTED_MOD_NAMES)
file(GLOB ORION2RE_SUPPORTED_MOD_IDS CONFIGURE_DEPENDS
    RELATIVE "${ORION2RE_SUPPORTED_MODS_DIR}"
    "${ORION2RE_SUPPORTED_MODS_DIR}/*"
)
foreach(ORION2RE_SUPPORTED_MOD_ID IN LISTS ORION2RE_SUPPORTED_MOD_IDS)
    set(ORION2RE_SUPPORTED_MOD_SOURCE
        "${ORION2RE_SUPPORTED_MODS_DIR}/${ORION2RE_SUPPORTED_MOD_ID}")
    if(IS_DIRECTORY "${ORION2RE_SUPPORTED_MOD_SOURCE}")
        set(ORION2RE_SUPPORTED_MOD_ARCHIVE
            "${ORION2RE_PACKAGED_MODS_DIR}/${ORION2RE_SUPPORTED_MOD_ID}.zip")
        file(GLOB_RECURSE ORION2RE_SUPPORTED_MOD_FILES CONFIGURE_DEPENDS
            "${ORION2RE_SUPPORTED_MOD_SOURCE}/*"
        )
        add_custom_command(
            OUTPUT "${ORION2RE_SUPPORTED_MOD_ARCHIVE}"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${ORION2RE_PACKAGED_MODS_DIR}"
            COMMAND ${CMAKE_COMMAND} -E tar cf "${ORION2RE_SUPPORTED_MOD_ARCHIVE}"
                --format=zip -- .
            WORKING_DIRECTORY "${ORION2RE_SUPPORTED_MOD_SOURCE}"
            DEPENDS ${ORION2RE_SUPPORTED_MOD_FILES}
            VERBATIM
        )
        list(APPEND ORION2RE_SUPPORTED_MOD_ARCHIVES
            "${ORION2RE_SUPPORTED_MOD_ARCHIVE}")
        list(APPEND ORION2RE_SUPPORTED_MOD_NAMES
            "--mod" "${ORION2RE_SUPPORTED_MOD_ID}")
    endif()
endforeach()
add_custom_target(package-supported-mods
    DEPENDS ${ORION2RE_SUPPORTED_MOD_ARCHIVES}
)

if(ORION2RE_GAME_DIR)
    add_custom_target(deploy-supported-mods
        COMMAND ${CMAKE_COMMAND} -E make_directory
            "${ORION2RE_GAME_DIR}/data/mods"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${ORION2RE_SUPPORTED_MOD_ARCHIVES}
            "${ORION2RE_GAME_DIR}/data/mods"
        DEPENDS package-supported-mods
        VERBATIM
    )
endif()

if(ORION2RE_GAME_DIR)
    add_custom_target(package-runtime-data
        DEPENDS package-base-data package-default-config deploy-supported-mods
    )
else()
    add_custom_target(package-runtime-data
        DEPENDS package-base-data package-default-config package-supported-mods
    )
endif()

set(ORION2RE_ROUTER_SOURCES
    src/network/router_cli.cpp
    src/network/router_core.cpp
    src/network/router_protocol.cpp
    src/network/router_service.cpp
)

if(ORION2RE_BUILD_GAME)
    add_executable(orion2re
        src/main.cpp
        $<TARGET_OBJECTS:orion2re_game_objects>
        ${ORION2RE_LIBSMACKER_SOURCES}
        ${ORION2RE_YYJSON_SOURCES}
    )
    if(APPLE)
        target_sources(orion2re PRIVATE src/mac_game_files_picker.mm)
        target_include_directories(orion2re PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
        target_link_libraries(orion2re PRIVATE "-framework AppKit")
    endif()
    if(WIN32)
        set_source_files_properties(src/windows_crash_dump.cpp PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
        target_sources(orion2re PRIVATE src/windows_crash_dump.cpp)
        target_link_libraries(orion2re PRIVATE dbghelp)

        add_executable(test_windows_crash_dump EXCLUDE_FROM_ALL
            tests/windows/crash_dump_smoke.cpp src/windows_crash_dump.cpp)
        target_include_directories(test_windows_crash_dump PRIVATE src)
        target_link_libraries(test_windows_crash_dump PRIVATE dbghelp)
    endif()

    if(ORION2RE_EXCLUDE_RUNTIME_FROM_ALL)
        set_target_properties(orion2re PROPERTIES EXCLUDE_FROM_ALL YES)
    endif()

    source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}/src" FILES
        ${ORION2RE_SOURCES}
        ${ORION2RE_HEADERS}
    )

    target_compile_features(orion2re PRIVATE cxx_std_20)
    target_include_directories(orion2re PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        ${ORION2RE_LIBSMACKER_INCLUDE_DIRS}
        ${ORION2RE_YYJSON_INCLUDE_DIRS}
    )

    target_precompile_headers(orion2re PRIVATE
        "$<$<COMPILE_LANGUAGE:CXX>:${CMAKE_CURRENT_SOURCE_DIR}/src/pch.h>"
    )

    target_link_libraries(orion2re PRIVATE
        ${ORION2RE_SDL3_TARGET}
        ${ORION2RE_LIBUV_TARGET}
        ${ORION2RE_LZ4_TARGET}
        orion2re_lua
        orion2re_scalers
        ${ORION2RE_MINIZ_TARGET}
    )
    target_link_libraries(orion2re PRIVATE orion2re_imgui)
    if(ORION2RE_USE_SYSTEM_YYJSON)
        target_link_libraries(orion2re PRIVATE PkgConfig::yyjson)
    endif()
    if(ORION2RE_USE_SYSTEM_LIBSMACKER OR ORION2RE_USE_FFMPEG_SMACKER)
        target_link_libraries(orion2re PRIVATE ${ORION2RE_LIBSMACKER_LIBRARY})
    endif()
    add_executable(config-load-benchmark EXCLUDE_FROM_ALL
        tools/config/load_benchmark.cpp
        $<TARGET_OBJECTS:orion2re_game_objects>
        ${ORION2RE_LIBSMACKER_SOURCES}
        ${ORION2RE_YYJSON_SOURCES}
    )
    target_compile_features(config-load-benchmark PRIVATE cxx_std_20)
    target_include_directories(config-load-benchmark PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        ${ORION2RE_LIBSMACKER_INCLUDE_DIRS}
        ${ORION2RE_YYJSON_INCLUDE_DIRS})
    target_link_libraries(config-load-benchmark PRIVATE ${ORION2RE_SDL3_TARGET} ${ORION2RE_LIBUV_TARGET}
        ${ORION2RE_LZ4_TARGET} orion2re_lua orion2re_scalers ${ORION2RE_MINIZ_TARGET} orion2re_imgui)
    if(ORION2RE_USE_SYSTEM_YYJSON)
        target_link_libraries(config-load-benchmark PRIVATE PkgConfig::yyjson)
    endif()
    if(ORION2RE_USE_SYSTEM_LIBSMACKER OR ORION2RE_USE_FFMPEG_SMACKER)
        target_link_libraries(config-load-benchmark PRIVATE ${ORION2RE_LIBSMACKER_LIBRARY})
    endif()
    if(MSVC)
        target_compile_definitions(config-load-benchmark PRIVATE WIN32 _CRT_SECURE_NO_DEPRECATE _CRT_NONSTDC_NO_DEPRECATE)
    endif()
    add_executable(turn-benchmark EXCLUDE_FROM_ALL
        tools/turn_benchmark.cpp
        $<TARGET_OBJECTS:orion2re_game_objects>
        ${ORION2RE_LIBSMACKER_SOURCES}
        ${ORION2RE_YYJSON_SOURCES}
    )
    target_compile_features(turn-benchmark PRIVATE cxx_std_20)
    target_include_directories(turn-benchmark PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        ${ORION2RE_LIBSMACKER_INCLUDE_DIRS}
        ${ORION2RE_YYJSON_INCLUDE_DIRS})
    target_link_libraries(turn-benchmark PRIVATE ${ORION2RE_SDL3_TARGET} ${ORION2RE_LIBUV_TARGET}
        ${ORION2RE_LZ4_TARGET} orion2re_lua orion2re_scalers ${ORION2RE_MINIZ_TARGET} orion2re_imgui)
    if(ORION2RE_USE_SYSTEM_YYJSON)
        target_link_libraries(turn-benchmark PRIVATE PkgConfig::yyjson)
    endif()
    if(ORION2RE_USE_SYSTEM_LIBSMACKER OR ORION2RE_USE_FFMPEG_SMACKER)
        target_link_libraries(turn-benchmark PRIVATE ${ORION2RE_LIBSMACKER_LIBRARY})
    endif()
    if(MSVC)
        target_compile_definitions(turn-benchmark PRIVATE WIN32 _CRT_SECURE_NO_DEPRECATE _CRT_NONSTDC_NO_DEPRECATE)
    endif()
    add_dependencies(orion2re package-runtime-data)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        target_compile_definitions(orion2re PRIVATE
            ORION2RE_DATADIR="${CMAKE_INSTALL_FULL_DATADIR}/orion2re")
        install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/data/orion2re.desktop"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/applications" COMPONENT Runtime)
        install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/data/icons/orion2re.svg"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps" COMPONENT Runtime)
        install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/data/icons/orion2re.png"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps" COMPONENT Runtime)
    endif()
    install(TARGETS orion2re RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}" COMPONENT Runtime)
    install(FILES "${ORION2RE_PACKAGED_BASE_ARCHIVE}" "${ORION2RE_DEFAULT_CONFIG}"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/orion2re/data" COMPONENT Runtime)
    install(FILES ${ORION2RE_SUPPORTED_MOD_ARCHIVES}
        DESTINATION "${CMAKE_INSTALL_DATADIR}/orion2re/data/mods" COMPONENT Runtime)
    if(WIN32)
        enable_language(RC)
        configure_file(cmake/orion2re.rc.in generated/orion2re.rc @ONLY)
        target_sources(orion2re PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/orion2re.rc")
        set_property(SOURCE "${CMAKE_CURRENT_BINARY_DIR}/generated/orion2re.rc" APPEND PROPERTY
            OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/data/icons/orion2re.ico")
    endif()
    if(ORION2RE_BUILD_CONFIG_TOOL)
        add_dependencies(orion2re config-regenerate)
    endif()

    if(ORION2RE_GAME_DIR)
        add_custom_command(TARGET orion2re POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:orion2re>
                "${ORION2RE_GAME_DIR}/$<TARGET_FILE_NAME:orion2re>"
        )

        if(MSVC)
            add_custom_command(TARGET orion2re POST_BUILD
                COMMAND ${CMAKE_COMMAND}
                    "-DINPUT_FILE=$<TARGET_PDB_FILE:orion2re>"
                    "-DOUTPUT_FILE=${ORION2RE_GAME_DIR}/$<TARGET_PDB_FILE_NAME:orion2re>"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/copy_if_exists.cmake"
            )
        endif()
    endif()

    if(APPLE AND CMAKE_BUILD_TYPE STREQUAL "Release")
        add_custom_target(orion2re-app ALL DEPENDS orion2re)
        set(ORION2RE_APP_DIRS "${CMAKE_CURRENT_BINARY_DIR}")
        if(ORION2RE_GAME_DIR)
            list(APPEND ORION2RE_APP_DIRS "${ORION2RE_GAME_DIR}")
        endif()
        foreach(ORION2RE_APP_DIR IN LISTS ORION2RE_APP_DIRS)
            set(ORION2RE_APP_CONTENTS "${ORION2RE_APP_DIR}/Orion2 Redone.app/Contents")
            add_custom_command(TARGET orion2re-app POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E make_directory "${ORION2RE_APP_CONTENTS}/MacOS"
                COMMAND ${CMAKE_COMMAND} -E make_directory "${ORION2RE_APP_CONTENTS}/Resources"
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${CMAKE_CURRENT_BINARY_DIR}/generated/orion2re.Info.plist"
                    "${ORION2RE_APP_CONTENTS}/Info.plist"
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${CMAKE_CURRENT_SOURCE_DIR}/data/icons/orion2re.icns"
                    "${ORION2RE_APP_CONTENTS}/Resources/orion2re.icns"
                COMMAND ${CMAKE_COMMAND} -E create_symlink
                    "../../../$<TARGET_FILE_NAME:orion2re>"
                    "${ORION2RE_APP_CONTENTS}/MacOS/orion2re"
                VERBATIM
            )
        endforeach()

        # Self-contained app: real copies only, no links back into the build folder.
        # Python is needed only for this opt-in target's verifier.
        find_package(Python3 COMPONENTS Interpreter)
        if(Python3_FOUND)
            # Assemble, verify and sign in a staging folder, then move the
            # finished bundle into place, so a failed build leaves no bundle.
            set(ORION2RE_STANDALONE_DIR "${CMAKE_CURRENT_BINARY_DIR}/standalone")
            set(ORION2RE_STANDALONE_APP "${ORION2RE_STANDALONE_DIR}/Orion2 Redone.app")
            set(ORION2RE_STANDALONE_STAGING "${ORION2RE_STANDALONE_DIR}/.staging")
            set(ORION2RE_STANDALONE_STAGED_APP "${ORION2RE_STANDALONE_STAGING}/Orion2 Redone.app")
            set(ORION2RE_STANDALONE_RESOURCES
                "${ORION2RE_STANDALONE_STAGED_APP}/Contents/Resources")
            add_custom_target(orion2re-standalone-app
                COMMAND ${CMAKE_COMMAND} -E rm -rf
                    "${ORION2RE_STANDALONE_APP}" "${ORION2RE_STANDALONE_STAGING}"
                COMMAND ${CMAKE_COMMAND} -E make_directory
                    "${ORION2RE_STANDALONE_STAGED_APP}/Contents/MacOS"
                    "${ORION2RE_STANDALONE_RESOURCES}/data/mods"
                COMMAND ${CMAKE_COMMAND} -E copy
                    $<TARGET_FILE:orion2re>
                    "${ORION2RE_STANDALONE_STAGED_APP}/Contents/MacOS/orion2re"
                COMMAND ${CMAKE_COMMAND} -E copy
                    "${CMAKE_CURRENT_BINARY_DIR}/generated/orion2re.Info.plist"
                    "${ORION2RE_STANDALONE_STAGED_APP}/Contents/Info.plist"
                COMMAND ${CMAKE_COMMAND} -E copy
                    "${CMAKE_CURRENT_SOURCE_DIR}/data/icons/orion2re.icns"
                    "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
                    "${ORION2RE_STANDALONE_RESOURCES}"
                COMMAND ${CMAKE_COMMAND} -E copy
                    "${ORION2RE_PACKAGED_BASE_ARCHIVE}"
                    "${ORION2RE_DEFAULT_CONFIG}"
                    "${ORION2RE_STANDALONE_RESOURCES}/data"
                COMMAND ${CMAKE_COMMAND} -E copy
                    ${ORION2RE_SUPPORTED_MOD_ARCHIVES}
                    "${ORION2RE_STANDALONE_RESOURCES}/data/mods"
                COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/tools/verify_standalone_app.py"
                    "${ORION2RE_STANDALONE_STAGED_APP}" ${ORION2RE_SUPPORTED_MOD_NAMES}
                COMMAND codesign --force --sign - "${ORION2RE_STANDALONE_STAGED_APP}"
                COMMAND codesign --verify --strict "${ORION2RE_STANDALONE_STAGED_APP}"
                COMMAND ${CMAKE_COMMAND} -E rename
                    "${ORION2RE_STANDALONE_STAGED_APP}" "${ORION2RE_STANDALONE_APP}"
                COMMAND ${CMAKE_COMMAND} -E rm -rf "${ORION2RE_STANDALONE_STAGING}"
                DEPENDS orion2re package-runtime-data
                COMMENT "Assembling the standalone macOS app"
                VERBATIM
            )
        else()
            message(STATUS "Python 3 not found: target orion2re-standalone-app is unavailable")
        endif()
    endif()
endif()

if(ORION2RE_BUILD_CONFIG_TOOL)
    add_executable(config-tool EXCLUDE_FROM_ALL
        ${ORION2RE_CONFIG_TOOL_SOURCES}
        $<TARGET_OBJECTS:orion2re_game_objects>
        ${ORION2RE_LIBSMACKER_SOURCES}
        ${ORION2RE_YYJSON_SOURCES}
    )
    target_compile_features(config-tool PRIVATE cxx_std_20)
    target_compile_definitions(config-tool PRIVATE
        ORION2RE_CONFIG_TOOL_LINK_GAME=1
    )
    target_include_directories(config-tool PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/config"
        ${ORION2RE_LIBSMACKER_INCLUDE_DIRS}
        ${ORION2RE_YYJSON_INCLUDE_DIRS}
    )
    target_link_libraries(config-tool PRIVATE
        ${ORION2RE_SDL3_TARGET}
        ${ORION2RE_LIBUV_TARGET}
        ${ORION2RE_LZ4_TARGET}
        orion2re_lua
        orion2re_scalers
        ${ORION2RE_MINIZ_TARGET}
    )
    target_link_libraries(config-tool PRIVATE orion2re_imgui)
    if(ORION2RE_USE_SYSTEM_YYJSON)
        target_link_libraries(config-tool PRIVATE PkgConfig::yyjson)
    endif()
    if(ORION2RE_USE_SYSTEM_LIBSMACKER OR ORION2RE_USE_FFMPEG_SMACKER)
        target_link_libraries(config-tool PRIVATE ${ORION2RE_LIBSMACKER_LIBRARY})
    endif()

    set(ORION2RE_DOCUMENTATION_BUILD_DIR
        "${CMAKE_CURRENT_BINARY_DIR}/docs")
    set(ORION2RE_CONFIG_DOCUMENTATION_DIR
        "${ORION2RE_DOCUMENTATION_BUILD_DIR}/generated/configuration")
    set(ORION2RE_CONFIG_DOCUMENTATION_STAMP
        "${ORION2RE_DOCUMENTATION_BUILD_DIR}/config-docs.stamp")
    add_custom_command(
        OUTPUT "${ORION2RE_CONFIG_DOCUMENTATION_STAMP}"
        COMMAND ${CMAKE_COMMAND} -E rm -rf
            "${ORION2RE_CONFIG_DOCUMENTATION_DIR}"
        COMMAND $<TARGET_FILE:config-tool> docs
            "${ORION2RE_CONFIG_SCHEMA}"
            "${ORION2RE_CONFIG_DOCUMENTATION_DIR}"
        COMMAND ${CMAKE_COMMAND} -E touch
            "${ORION2RE_CONFIG_DOCUMENTATION_STAMP}"
        DEPENDS config-tool "${ORION2RE_CONFIG_SCHEMA}"
            ${ORION2RE_CONFIG_TOOL_SOURCES}
        VERBATIM
    )
    add_custom_target(config-docs
        DEPENDS "${ORION2RE_CONFIG_DOCUMENTATION_STAMP}"
    )
endif()

if(ORION2RE_BUILD_DOCUMENTATION)
    find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter)
    execute_process(
        COMMAND "${Python3_EXECUTABLE}" -c "import ensurepip, venv"
        RESULT_VARIABLE ORION2RE_PYTHON_MODULE_CHECK
        ERROR_VARIABLE ORION2RE_PYTHON_MODULE_ERROR
    )
    if(NOT ORION2RE_PYTHON_MODULE_CHECK EQUAL 0)
        message(FATAL_ERROR
            "Documentation requires Python modules 'venv' and 'ensurepip'. "
            "Install the platform's Python virtual-environment package and reconfigure. "
            "Python reported: ${ORION2RE_PYTHON_MODULE_ERROR}"
        )
    endif()

    set(ORION2RE_DOCUMENTATION_SOURCE_DIR
        "${CMAKE_CURRENT_SOURCE_DIR}/docs")
    set(ORION2RE_DOCUMENTATION_LOCK
        "${ORION2RE_DOCUMENTATION_SOURCE_DIR}/requirements.lock")
    set(ORION2RE_DOCUMENTATION_VENV
        "${CMAKE_CURRENT_SOURCE_DIR}/.venv")
    set(ORION2RE_DOCUMENTATION_SITE_DIR
        "${ORION2RE_DOCUMENTATION_BUILD_DIR}/site")
    set(ORION2RE_DOCUMENTATION_BOOTSTRAP_STAMP
        "${ORION2RE_DOCUMENTATION_VENV}/.orion2re-documentation.stamp")
    if(WIN32)
        set(ORION2RE_DOCUMENTATION_PYTHON
            "${ORION2RE_DOCUMENTATION_VENV}/Scripts/python.exe")
    else()
        set(ORION2RE_DOCUMENTATION_PYTHON
            "${ORION2RE_DOCUMENTATION_VENV}/bin/python")
    endif()

    add_custom_command(
        OUTPUT "${ORION2RE_DOCUMENTATION_BOOTSTRAP_STAMP}"
        COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/docs_environment.py"
            "${ORION2RE_DOCUMENTATION_VENV}"
            "${ORION2RE_DOCUMENTATION_LOCK}"
        COMMAND ${CMAKE_COMMAND} -E touch
            "${ORION2RE_DOCUMENTATION_BOOTSTRAP_STAMP}"
        DEPENDS "${ORION2RE_DOCUMENTATION_LOCK}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/docs_environment.py"
        COMMENT "Creating the pinned documentation environment"
        VERBATIM
    )
    add_custom_target(docs-bootstrap
        DEPENDS "${ORION2RE_DOCUMENTATION_BOOTSTRAP_STAMP}"
    )

    add_custom_target(docs-build
        COMMAND ${CMAKE_COMMAND} -E env
            "ORION2RE_GENERATED_CONFIG_DOCS=${ORION2RE_CONFIG_DOCUMENTATION_DIR}"
            "ORION2RE_DOCUMENTATION_SITE_DIR=${ORION2RE_DOCUMENTATION_SITE_DIR}"
            "DISABLE_MKDOCS_2_WARNING=true"
            "${ORION2RE_DOCUMENTATION_PYTHON}" -m mkdocs build
            --strict
            --config-file "${ORION2RE_DOCUMENTATION_SOURCE_DIR}/mkdocs.yml"
            --site-dir "${ORION2RE_DOCUMENTATION_SITE_DIR}"
        WORKING_DIRECTORY "${ORION2RE_DOCUMENTATION_SOURCE_DIR}"
        DEPENDS docs-bootstrap config-docs
        COMMENT "Building the documentation portal"
        VERBATIM
    )
    add_custom_target(docs-check DEPENDS docs-build)

    set(ORION2RE_PDF_VENV "${ORION2RE_DOCUMENTATION_BUILD_DIR}/pdf-venv")
    if(WIN32)
        set(ORION2RE_PDF_PYTHON "${ORION2RE_PDF_VENV}/Scripts/python.exe")
    else()
        set(ORION2RE_PDF_PYTHON "${ORION2RE_PDF_VENV}/bin/python")
    endif()
    set(ORION2RE_PDF_LOCK "${ORION2RE_DOCUMENTATION_SOURCE_DIR}/requirements-pdf.lock")
    set(ORION2RE_PDF_BOOTSTRAP_STAMP "${ORION2RE_PDF_VENV}/.bootstrap.stamp")
    add_custom_command(
        OUTPUT "${ORION2RE_PDF_BOOTSTRAP_STAMP}"
        COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/docs_environment.py"
            --pdf "${ORION2RE_PDF_VENV}" "${ORION2RE_PDF_LOCK}"
        COMMAND ${CMAKE_COMMAND} -E touch "${ORION2RE_PDF_BOOTSTRAP_STAMP}"
        DEPENDS "${ORION2RE_PDF_LOCK}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/docs_environment.py"
        COMMENT "Creating the pinned PDF environment (Python 3.11.5+ required)"
        VERBATIM
    )
    add_custom_target(docs-pdf-bootstrap DEPENDS "${ORION2RE_PDF_BOOTSTRAP_STAMP}")
    add_custom_target(docs-pdf
        COMMAND ${CMAKE_COMMAND} -E env
            "ORION2RE_GENERATED_CONFIG_DOCS=${ORION2RE_CONFIG_DOCUMENTATION_DIR}"
            "DISABLE_MKDOCS_2_WARNING=true"
            "${ORION2RE_PDF_PYTHON}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/build_documentation_pdf.py"
            --config "${ORION2RE_DOCUMENTATION_SOURCE_DIR}/mkdocs-pdf.yml"
            --site-dir "${ORION2RE_DOCUMENTATION_BUILD_DIR}/pdf-site"
            --output "${ORION2RE_DOCUMENTATION_BUILD_DIR}/orion2re-documentation.pdf"
        WORKING_DIRECTORY "${ORION2RE_DOCUMENTATION_SOURCE_DIR}"
        DEPENDS docs-pdf-bootstrap config-docs
        COMMENT "Building and validating the complete documentation PDF"
        VERBATIM
    )

    add_custom_target(docs-serve
        COMMAND ${CMAKE_COMMAND} -E env
            "ORION2RE_GENERATED_CONFIG_DOCS=${ORION2RE_CONFIG_DOCUMENTATION_DIR}"
            "ORION2RE_DOCUMENTATION_SITE_DIR=${ORION2RE_DOCUMENTATION_SITE_DIR}"
            "ORION2RE_CONFIG_DOCS_BUILD_DIR=${CMAKE_CURRENT_BINARY_DIR}"
            "DISABLE_MKDOCS_2_WARNING=true"
            "${ORION2RE_DOCUMENTATION_PYTHON}" -m mkdocs serve
            --strict
            --dev-addr 127.0.0.1:8000
            --config-file "${ORION2RE_DOCUMENTATION_SOURCE_DIR}/mkdocs.yml"
        WORKING_DIRECTORY "${ORION2RE_DOCUMENTATION_SOURCE_DIR}"
        DEPENDS docs-bootstrap config-docs
        USES_TERMINAL
        VERBATIM
    )

    add_custom_target(docs-clean
        COMMAND ${CMAKE_COMMAND} -E rm -rf
            "${ORION2RE_DOCUMENTATION_BUILD_DIR}/generated"
            "${ORION2RE_DOCUMENTATION_SITE_DIR}"
            "${ORION2RE_DOCUMENTATION_BUILD_DIR}/pdf-site"
            "${ORION2RE_DOCUMENTATION_BUILD_DIR}/orion2re-documentation.pdf"
            "${ORION2RE_CONFIG_DOCUMENTATION_STAMP}"
        COMMENT "Removing generated documentation while retaining the virtual environment"
        VERBATIM
    )
endif()

add_executable(orion2re-router
    tools/router_main.cpp
    ${ORION2RE_ROUTER_SOURCES}
)
install(TARGETS orion2re-router RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}" COMPONENT Runtime)

if(ORION2RE_EXCLUDE_RUNTIME_FROM_ALL)
    set_target_properties(orion2re-router PROPERTIES EXCLUDE_FROM_ALL YES)
endif()

target_compile_features(orion2re-router PRIVATE cxx_std_20)
target_include_directories(orion2re-router PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_link_libraries(orion2re-router PRIVATE
    ${ORION2RE_LIBUV_TARGET}
    ${ORION2RE_LZ4_TARGET}
)

if(ORION2RE_LITTLE_ENDIAN_COMPILE_FLAG)
    if(TARGET orion2re_game_objects)
        target_compile_options(orion2re_game_objects PRIVATE
            "${ORION2RE_LITTLE_ENDIAN_COMPILE_FLAG}")
    endif()
    if(TARGET orion2re_lua AND NOT ORION2RE_USE_SYSTEM_LUA)
        target_compile_options(orion2re_lua PRIVATE
            "${ORION2RE_LITTLE_ENDIAN_COMPILE_FLAG}")
    endif()
    if(TARGET orion2re)
        target_compile_options(orion2re PRIVATE "${ORION2RE_LITTLE_ENDIAN_COMPILE_FLAG}")
    endif()
    target_compile_options(orion2re-router PRIVATE "${ORION2RE_LITTLE_ENDIAN_COMPILE_FLAG}")
endif()
if(TARGET orion2re_game_objects)
    target_compile_definitions(orion2re_game_objects PRIVATE
        $<$<CONFIG:Debug>:ORION2RE_DEBUG_BUILD=1>
    )
endif()

if(WIN32 AND TARGET orion2re)
    set_target_properties(orion2re PROPERTIES WIN32_EXECUTABLE YES)
endif()

if(TARGET orion2re)
    target_compile_definitions(orion2re PRIVATE
        $<$<CONFIG:Debug>:ORION2RE_DEBUG_BUILD=1>
    )
endif()

if(ORION2RE_GAME_DIR AND TARGET orion2re)
    set_target_properties(orion2re PROPERTIES
        VS_DEBUGGER_WORKING_DIRECTORY "${ORION2RE_GAME_DIR}"
    )
endif()

if(MSVC)
    # Keep debug info with the objects until the game links its final PDB.
    set(ORION2RE_RELEASE_DEBUG_COMPILE_OPTION
        $<$<AND:$<CONFIG:Release>,$<BOOL:${ORION2RE_RELEASE_DEBUG_INFO}>>:/Z7>)
    if(TARGET orion2re)
        target_compile_options(orion2re PRIVATE
            "$<$<COMPILE_LANGUAGE:C,CXX>:/W3;/permissive-;${ORION2RE_RELEASE_DEBUG_COMPILE_OPTION}>")
    endif()
    target_compile_options(orion2re-router PRIVATE /W3 /permissive-)
    if(TARGET config-tool)
        target_compile_options(config-tool PRIVATE /W3 /permissive-)
    endif()
    if(TARGET config-generator)
        target_compile_options(config-generator PRIVATE /W3 /permissive-)
    endif()
    if(TARGET orion2re_game_objects)
        target_compile_options(orion2re_game_objects PRIVATE /W3 /permissive- ${ORION2RE_RELEASE_DEBUG_COMPILE_OPTION})
        target_compile_definitions(orion2re_game_objects PRIVATE
            WIN32
            _CRT_SECURE_NO_DEPRECATE
            _CRT_NONSTDC_NO_DEPRECATE
        )
    endif()
    if(TARGET orion2re)
        target_link_options(orion2re PRIVATE /MANIFESTUAC:NO)
    endif()

    if(TARGET orion2re)
        target_compile_definitions(orion2re PRIVATE
            WIN32
            _CRT_SECURE_NO_DEPRECATE
            _CRT_NONSTDC_NO_DEPRECATE
        )
    endif()

    target_compile_definitions(orion2re-router PRIVATE
        WIN32
        _CRT_SECURE_NO_DEPRECATE
        _CRT_NONSTDC_NO_DEPRECATE
    )

    if(TARGET orion2re)
        target_compile_options(orion2re PRIVATE
            $<$<AND:$<COMPILE_LANGUAGE:C,CXX>,$<CONFIG:Debug>,$<NOT:$<BOOL:${ORION2RE_ENABLE_ASAN}>>>:/RTC1>
            $<$<AND:$<COMPILE_LANGUAGE:C,CXX>,$<CONFIG:Debug>>:/GS>
            "$<$<AND:$<COMPILE_LANGUAGE:C,CXX>,$<CONFIG:Release>>:/Gy;/Oi;/GS>"
        )

        target_link_options(orion2re PRIVATE
            /DYNAMICBASE
            /NXCOMPAT
            $<$<AND:$<CONFIG:Release>,$<BOOL:${ORION2RE_RELEASE_DEBUG_INFO}>>:/DEBUG:FULL>
            $<$<CONFIG:Release>:/OPT:REF>
            $<$<CONFIG:Release>:/OPT:ICF>
        )
    endif()
    if(TARGET config-tool)
        target_link_options(config-tool PRIVATE
            /DYNAMICBASE
            /NXCOMPAT
            $<$<CONFIG:Release>:/OPT:REF>
            $<$<CONFIG:Release>:/OPT:ICF>
        )
    endif()
endif()

if(ORION2RE_ENABLE_ASAN)
    if(TARGET orion2re)
        target_compile_definitions(orion2re PRIVATE ORION2RE_ASAN_BUILD=1)
    endif()
    if(TARGET orion2re_game_objects)
        target_compile_definitions(orion2re_game_objects PRIVATE ORION2RE_ASAN_BUILD=1)
    endif()

    foreach(ORION2RE_SANITIZER_TARGET IN ITEMS
            orion2re_lua orion2re orion2re-router orion2re_game_objects
            config-tool config-load-benchmark turn-benchmark)
        if(TARGET ${ORION2RE_SANITIZER_TARGET})
            orion2re_enable_sanitizers(${ORION2RE_SANITIZER_TARGET})
        endif()
    endforeach()
endif()

if(ORION2RE_BUILD_TESTS)
    include("${ORION2RE_TESTS_DIR}/tests.cmake")
    add_executable(scaler-benchmark EXCLUDE_FROM_ALL
        tools/scaler_benchmark.cpp
        src/pch.cpp
    )
    target_compile_features(scaler-benchmark PRIVATE cxx_std_20)
    target_include_directories(scaler-benchmark PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        ${ORION2RE_LIBSMACKER_INCLUDE_DIRS}
    )
    target_precompile_headers(scaler-benchmark PRIVATE
        "$<$<COMPILE_LANGUAGE:CXX>:${CMAKE_CURRENT_SOURCE_DIR}/src/pch.h>"
    )
    target_link_libraries(scaler-benchmark PRIVATE SDL3::Headers orion2re_scalers)
    if(ORION2RE_BUILD_CONFIG_TOOL)
        foreach(ORION2RE_CONFIG_TEST_TARGET IN ITEMS
                test_config_enums
                test_lua_mod_runtime
                test_config_decode
                test_config_bindings
                test_config_lifecycle
                test_config_loader
                test_config_snapshot
                test_savegame)
            if(TARGET ${ORION2RE_CONFIG_TEST_TARGET})
                add_dependencies(${ORION2RE_CONFIG_TEST_TARGET} config-regenerate)
            endif()
        endforeach()
    endif()
endif()