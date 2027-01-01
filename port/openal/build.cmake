# Builds OpenAL Soft from the source in dep_src and installs it in shared_libs, for 32-bit and
# 64-bit. Run it once, before configuring the game:
#
#   cmake -P port/openal/build.cmake
#
# The game's build then finds it with find_package(OpenAL), like any other library.
#
# These can be set with -D, before the -P:
#   SOURCE_DIR       source of OpenAL Soft
#   SHARED_LIBS_DIR  where to install it, in an x86 and an x64 folder
#   PLATFORMS        "Win32;x64", or one of them
#   TOOLSET          Visual Studio toolset. 1.25.2 doesn't compile with v145
#
# Don't change the source in dep_src. OpenAL Soft is under the LGPL, so a changed version would
# have to be handed out with its source.
cmake_minimum_required(VERSION 4.2)

set(repo_dir ${CMAKE_CURRENT_LIST_DIR}/../..)
if(NOT DEFINED SOURCE_DIR)
    set(SOURCE_DIR ${repo_dir}/../dep_src/openal-soft-1.25.2)
endif()
if(NOT DEFINED SHARED_LIBS_DIR)
    set(SHARED_LIBS_DIR ${repo_dir}/../shared_libs)
endif()
if(NOT DEFINED PLATFORMS)
    set(PLATFORMS Win32 x64)
endif()
if(NOT DEFINED TOOLSET)
    set(TOOLSET v143)
endif()
cmake_path(ABSOLUTE_PATH SOURCE_DIR NORMALIZE)
cmake_path(ABSOLUTE_PATH SHARED_LIBS_DIR NORMALIZE)

if(NOT EXISTS ${SOURCE_DIR}/include/AL/al.h)
    message(FATAL_ERROR "There is no OpenAL Soft in ${SOURCE_DIR}. Put the source of OpenAL Soft "
        "1.25.2 there, or set SOURCE_DIR to the folder that has it.")
endif()

function(run what log)
    message(STATUS "${what}")
    execute_process(COMMAND ${ARGN} RESULT_VARIABLE result OUTPUT_FILE ${log} ERROR_FILE ${log})
    if(NOT result EQUAL 0)
        file(STRINGS ${log} errors REGEX "error|Error" LIMIT_COUNT 10)
        list(JOIN errors "\n  " errors)
        message(FATAL_ERROR "${what} failed. It needs the ${TOOLSET} build tools, which the Visual "
            "Studio Installer has. See docs/BUILD.md. The log is ${log}\n  ${errors}")
    endif()
endfunction()

set(ENV{CL} /MP)        # one project with all files, so it needs this to use more than one core

foreach(platform IN LISTS PLATFORMS)
    if(platform STREQUAL "Win32")
        set(install_dir ${SHARED_LIBS_DIR}/x86)
    else()
        set(install_dir ${SHARED_LIBS_DIR}/${platform})
    endif()
    set(build_dir ${SHARED_LIBS_DIR}/build/openal-${platform})
    file(MAKE_DIRECTORY ${build_dir})

    # MultiThreaded: the DLL needs no Visual C++ runtime. OpenAL Soft has FORCE_STATIC_VCRT for
    # that, but it does nothing here.
    # The last group is what it would pick up if it happened to be installed.
    # --fresh: nothing is left from an attempt with other settings.
    run("Configuring OpenAL Soft for ${platform}" ${build_dir}/configure.log
        ${CMAKE_COMMAND} --fresh -S ${SOURCE_DIR} -B ${build_dir}
        -G "Visual Studio 18 2026" -A ${platform} -T ${TOOLSET}
        -D LIBTYPE=SHARED
        -D CMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded
        -D ALSOFT_UTILS=OFF
        -D ALSOFT_EXAMPLES=OFF
        -D ALSOFT_INSTALL_CONFIG=OFF
        -D ALSOFT_INSTALL_HRTF_DATA=OFF
        -D ALSOFT_INSTALL_AMBDEC_PRESETS=OFF
        -D ALSOFT_UPDATE_BUILD_VERSION=OFF
        -D ALSOFT_REQUIRE_WASAPI=ON
        -D ALSOFT_BACKEND_PIPEWIRE=OFF
        -D ALSOFT_BACKEND_PULSEAUDIO=OFF
        -D ALSOFT_BACKEND_JACK=OFF
        -D ALSOFT_BACKEND_PORTAUDIO=OFF)
    run("Building OpenAL Soft for ${platform}, which takes a minute or so" ${build_dir}/build.log
        ${CMAKE_COMMAND} --build ${build_dir} --config Release --parallel)
    run("Installing it in ${install_dir}" ${build_dir}/install.log
        ${CMAKE_COMMAND} --install ${build_dir} --config Release --prefix ${install_dir})
    file(REMOVE_RECURSE ${build_dir})
endforeach()

file(GLOB left ${SHARED_LIBS_DIR}/build/*)
if(NOT left)
    file(REMOVE_RECURSE ${SHARED_LIBS_DIR}/build)
endif()
