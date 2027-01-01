# maggot - see docs/BUILD.md for how to build, docs/PORT_PLAN.md for where this
# is going.
#
#   cmake --preset win32                  32-bit
#   cmake --build --preset release
#
#   cmake --preset x64                    64-bit
#   cmake --build --preset x64-release
#
# CMake 4.2 is the first version that knows Visual Studio 2026.
cmake_minimum_required(VERSION 4.2)

project(maggot LANGUAGES C CXX)

# ---------------------------------------------------------------------------
# What can be built today
# ---------------------------------------------------------------------------

# The Windows parts are kept in separate blocks (dx sources, MFC shell, import
# libraries), but nothing replaces them yet. See "After step 5" in the plan.
if(NOT MSVC)
    message(FATAL_ERROR "maggot can only be built with MSVC on Windows for now.")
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
        # A pointer cut to 32 bits, or made from 32 bits, is always a bug in 64-bit. Scripts get
        # handles instead (fscripthandle.h).
        /we4302 /we4311 /we4312
    )
endif()

# The language standard is set per target, so Canine can use C++23 later.
# C++14 is what the 2003 code has been built as so far (MSVC's default).

# ---------------------------------------------------------------------------
# Libraries
# ---------------------------------------------------------------------------

# These are found in the usual places: CMAKE_PREFIX_PATH, a package manager's toolchain file, or
# the system. Our own builds of them are in shared_libs, which is searched as well.
set(MAGGOT_SHARED_LIBS_DIR ${PROJECT_SOURCE_DIR}/../shared_libs CACHE PATH
    "Folder with our builds of other projects' libraries, in an x86 and an x64 folder")
if(CMAKE_SIZEOF_VOID_P EQUAL 4)
    set(shared_libs_dir ${MAGGOT_SHARED_LIBS_DIR}/x86)
else()
    set(shared_libs_dir ${MAGGOT_SHARED_LIBS_DIR}/x64)
endif()
cmake_path(ABSOLUTE_PATH shared_libs_dir BASE_DIRECTORY ${PROJECT_SOURCE_DIR} NORMALIZE)
list(APPEND CMAKE_PREFIX_PATH ${shared_libs_dir})
list(APPEND CMAKE_MODULE_PATH ${PROJECT_SOURCE_DIR}/cmake)

find_package(OpenAL CONFIG)
if(NOT OpenAL_FOUND)
    message(FATAL_ERROR "OpenAL Soft isn't in ${shared_libs_dir} or anywhere else CMake looks. "
        "Build it once with\n  cmake -P port/openal/build.cmake\nand configure again. See "
        "docs/BUILD.md.")
endif()

# For the movies
find_package(FFmpeg COMPONENTS avcodec avformat avutil)
if(NOT FFmpeg_FOUND)
    message(FATAL_ERROR "FFmpeg isn't in ${shared_libs_dir} or anywhere else CMake looks. Build it "
        "once with\n  cmake -P port/ffmpeg/build.cmake\nand configure again. See docs/BUILD.md.")
endif()

# FFmpeg can be built without any of its decoders, so ask it. This is done again each time, because
# the DLLs can be replaced.
set(saved_path "$ENV{PATH}")
set(ENV{PATH} "${FFmpeg_BIN_DIR};${saved_path}")
try_run(has_bink_result has_bink_compiled
    SOURCES ${PROJECT_SOURCE_DIR}/port/ffmpeg/has_bink.c
    LINK_LIBRARIES FFmpeg::avcodec FFmpeg::avformat FFmpeg::avutil
    COMPILE_OUTPUT_VARIABLE has_bink_compile_output
    RUN_OUTPUT_VARIABLE has_bink_output
    NO_CACHE)
set(ENV{PATH} "${saved_path}")
if(NOT has_bink_compiled)
    message(FATAL_ERROR "The FFmpeg in ${FFmpeg_BIN_DIR} can't be used. A small test program doesn't "
        "compile with it. It may be for the other width, 32-bit or 64-bit.\n${has_bink_compile_output}")
elseif(NOT has_bink_result EQUAL 0)
    message(FATAL_ERROR "The movies need libavformat and libavcodec with the Bink decoder enabled, and "
        "the FFmpeg in ${FFmpeg_BIN_DIR} doesn't have it. Missing: ${has_bink_output}.\n"
        "port/ffmpeg/build.cmake builds one that does. See docs/BUILD.md.")
endif()
message(STATUS "FFmpeg's Bink decoder: found")

# For the Vulkan renderer: the headers of Vulkan, volk and Vulkan Memory Allocator. All of them come with
# the Vulkan SDK, and there is no library to link with. So its 64-bit version will do for 32-bit too.
find_path(MAGGOT_VULKAN_INCLUDE_DIR
    NAMES Volk/volk.h
    HINTS ENV VULKAN_SDK
    PATH_SUFFIXES Include include
    DOC "Folder with vulkan/vulkan.h, Volk/volk.h and vma/vk_mem_alloc.h")
foreach(header vulkan/vulkan.h vulkan/vk_enum_string_helper.h Volk/volk.h vma/vk_mem_alloc.h)
    if(NOT EXISTS "${MAGGOT_VULKAN_INCLUDE_DIR}/${header}")
        message(FATAL_ERROR "${header} wasn't found. Install the Vulkan SDK, with its Volk and Vulkan Memory "
            "Allocator headers, and configure again. See docs/BUILD.md.")
    endif()
endforeach()

# And its shader compiler, which runs during the build.
find_program(MAGGOT_GLSLC
    NAMES glslc
    HINTS ENV VULKAN_SDK
    PATH_SUFFIXES Bin bin
    DOC "The shader compiler glslc of the Vulkan SDK")
if(NOT MAGGOT_GLSLC)
    message(FATAL_ERROR "glslc wasn't found. Install the Vulkan SDK, and configure again. See docs/BUILD.md.")
endif()
message(STATUS "Vulkan SDK: ${MAGGOT_VULKAN_INCLUDE_DIR}")

# ---------------------------------------------------------------------------

add_subdirectory(port/shasm)        # shader assembler, runs during the build
add_subdirectory(port/scriptconv)   # script converter, runs during the build
add_subdirectory(port/picdiff)      # compares pictures, built when asked for
add_subdirectory(port/pawn)         # script VM
add_subdirectory(Lib/Canine)        # our engine, taking over from Fang2
add_subdirectory(Lib/Fang2)         # original engine
add_subdirectory(App/ma)            # game and Windows shell
add_subdirectory(port/rendertest)   # draws test scenes, built when asked for

# TODO: ma_win, when Vulkan draws everything (step 5p in docs/PORT_PLAN.md).
set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT ma_win_dx9)
