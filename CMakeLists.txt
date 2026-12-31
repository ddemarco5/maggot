# maggot - see docs/BUILD.md for how to build, docs/PORT_PLAN.md for where this
# is going.
#
#   cmake --preset win32                  32-bit, the one to play
#   cmake --build --preset release
#
#   cmake --preset x64                    64-bit, compiles but does not run yet
#   cmake --build --preset x64-release
#
# CMake 4.2 is the first version that knows Visual Studio 2026.
cmake_minimum_required(VERSION 4.2)

project(maggot LANGUAGES C CXX)

# ---------------------------------------------------------------------------
# What can be built today
# ---------------------------------------------------------------------------

# The Windows parts are kept in separate blocks (dx sources, MFC shell, import
# libraries), but nothing replaces them yet. See "After step 3" in the plan.
if(NOT MSVC)
    message(FATAL_ERROR "maggot can only be built with MSVC on Windows for now.")
endif()

# Remove once step 2b is done.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(NOTICE
        "This is a 64-bit build. It compiles and links, but it does not run yet: "
        "use 'cmake --preset win32' to play.")
endif()

set(CMAKE_CONFIGURATION_TYPES Debug Release CACHE STRING "" FORCE)

# ---------------------------------------------------------------------------
# Toolchain defaults that have to differ from CMake's
# ---------------------------------------------------------------------------

# The engine is built without C++ exceptions. CMake turns them on by default.
string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")

# Full debug information in Release as well: crash.log needs the .pdb. /DEBUG
# makes the Release link incremental and keeps unreferenced code, which is how
# the Visual Studio projects this replaces built it.
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT ProgramDatabase)
set(CMAKE_EXE_LINKER_FLAGS_RELEASE "/DEBUG /INCREMENTAL")

# ---------------------------------------------------------------------------
# Settings shared by the engine and the game
# ---------------------------------------------------------------------------

# These change type layouts or language rules, so every library that shares
# headers with Fang2 has to use them (Canine included, when it arrives).
add_library(maggot_settings INTERFACE)

target_compile_definitions(maggot_settings INTERFACE
    _FANGDEF_ENABLE_DEV_FEATURES
)

if(WIN32)
    target_compile_definitions(maggot_settings INTERFACE
        _FANGDEF_PLATFORM_WIN
        WIN32
        _WINDOWS
        _MBCS                       # multi-byte character set, not Unicode
        _CRT_SECURE_NO_WARNINGS
        _CRT_NONSTDC_NO_DEPRECATE
    )
endif()

if(MSVC)
    target_compile_options(maggot_settings INTERFACE
        /W3
        /MP
        /permissive                 # conformance mode off, for the 2003 code
        /Zc:wchar_t-                # wchar_t is unsigned short
        /Zc:inline
        /FC                         # full paths in assert messages
    )
endif()

# The language standard is set per target, so Canine can use C++23 later.
# C++14 is what the 2003 code has been built as so far (MSVC's default).

# ---------------------------------------------------------------------------

add_subdirectory(port/shasm)        # shader assembler, runs during the build
add_subdirectory(Lib/SmallAMX)      # script VM
add_subdirectory(Lib/Canine)        # our engine, taking over from Fang2
add_subdirectory(Lib/Fang2)         # original engine
add_subdirectory(App/ma)            # game and Windows shell

set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT ma_win)
