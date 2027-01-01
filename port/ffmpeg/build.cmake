# Builds FFmpeg from the source in dep_src and installs it in shared_libs, for 32-bit and 64-bit.
# Run it once, before configuring the game:
#
#   cmake -P port/ffmpeg/build.cmake
#
# The game's build then finds it with find_package(FFmpeg).
#
# FFmpeg's own build needs sh and make. sh comes with Git for Windows. make is a separate install
# (choco install make).
#
# These can be set with -D, before the -P:
#   SOURCE_DIR       source of FFmpeg
#   SHARED_LIBS_DIR  where to install it, in an x86 and an x64 folder
#   PLATFORMS        "Win32;x64", or one of them
#   BASH, MAKE       the programs, if they aren't found
#
# Don't change the source in dep_src. FFmpeg is under the LGPL, so a changed version would have to
# be handed out with its source. For the same reason, don't add --enable-gpl or --enable-nonfree.
cmake_minimum_required(VERSION 4.2)

set(repo_dir ${CMAKE_CURRENT_LIST_DIR}/../..)
if(NOT DEFINED SOURCE_DIR)
    set(SOURCE_DIR ${repo_dir}/../dep_src/ffmpeg-9.1)
endif()
if(NOT DEFINED SHARED_LIBS_DIR)
    set(SHARED_LIBS_DIR ${repo_dir}/../shared_libs)
endif()
if(NOT DEFINED PLATFORMS)
    set(PLATFORMS Win32 x64)
endif()
cmake_path(ABSOLUTE_PATH SOURCE_DIR NORMALIZE)
cmake_path(ABSOLUTE_PATH SHARED_LIBS_DIR NORMALIZE)

if(NOT EXISTS ${SOURCE_DIR}/libavcodec/avcodec.h)
    message(FATAL_ERROR "There is no FFmpeg in ${SOURCE_DIR}. Put the source of FFmpeg 9.1 there, or "
        "set SOURCE_DIR to the folder that has it.")
endif()

# Only what the game's movies need: Bink files with Bink video and sound.
# --disable-autodetect: it would pick up other libraries that happen to be installed.
# --disable-x86asm: the assembler code needs nasm, and there is none for Bink video.
# The prefix is relative because it ends up as text in the DLLs.
set(options
    --toolchain=msvc
    --prefix=install
    --enable-shared
    --disable-static
    --disable-debug
    --disable-everything
    --disable-autodetect
    --disable-x86asm
    --disable-programs
    --disable-doc
    --disable-avdevice
    --disable-avfilter
    --disable-swscale
    --disable-swresample
    --enable-protocol=file
    --enable-demuxer=bink
    --enable-decoder=bink,binkaudio_dct,binkaudio_rdft)
list(JOIN options " " options)

# --- The tools ---

# Git's own folder first: the bash in system32 is the one of WSL.
find_program(GIT git)
cmake_path(GET GIT PARENT_PATH git_dir)
cmake_path(GET git_dir PARENT_PATH git_dir)
find_program(BASH bash HINTS ${git_dir}/usr/bin ${git_dir}/../usr/bin NO_DEFAULT_PATH)
find_program(MAKE make)
if(NOT BASH OR NOT MAKE)
    message(FATAL_ERROR "FFmpeg's build needs bash, from Git for Windows, and make (choco install "
        "make). Found: ${BASH}, ${MAKE}. See docs/BUILD.md.")
endif()

cmake_path(SET vswhere "$ENV{ProgramFiles\(x86\)}/Microsoft Visual Studio/Installer/vswhere.exe")
execute_process(COMMAND ${vswhere} -latest -products * -property installationPath
    OUTPUT_VARIABLE vs_dir OUTPUT_STRIP_TRAILING_WHITESPACE)
cmake_path(SET vcvars "${vs_dir}/VC/Auxiliary/Build/vcvarsall.bat")
if(NOT EXISTS ${vcvars})
    message(FATAL_ERROR "There is no Visual Studio with C++ tools. See docs/BUILD.md.")
endif()

cmake_path(GET BASH PARENT_PATH sh_dir)
cmake_path(NATIVE_PATH sh_dir sh_dir)
cmake_path(NATIVE_PATH BASH bash)
cmake_path(NATIVE_PATH MAKE make)
cmake_path(NATIVE_PATH vcvars vcvars)
cmake_host_system_information(RESULT cores QUERY NUMBER_OF_LOGICAL_CORES)

# --- Build ---

function(run what log)
    message(STATUS "${what}")
    execute_process(COMMAND ${ARGN} RESULT_VARIABLE result OUTPUT_FILE ${log} ERROR_FILE ${log}
        WORKING_DIRECTORY ${build_dir})
    if(NOT result EQUAL 0)
        file(STRINGS ${log} errors REGEX "error|Error|not found" LIMIT_COUNT 10)
        list(JOIN errors "\n  " errors)
        message(FATAL_ERROR "${what} failed. The log is ${log}\n  ${errors}")
    endif()
endfunction()

foreach(platform IN LISTS PLATFORMS)
    if(platform STREQUAL "Win32")
        set(install_dir ${SHARED_LIBS_DIR}/x86)
        set(vcvars_arch x64_x86)
    else()
        set(install_dir ${SHARED_LIBS_DIR}/${platform})
        set(vcvars_arch ${platform})
    endif()
    set(build_dir ${SHARED_LIBS_DIR}/build/ffmpeg-${platform})

    # A build outside the source needs a symbolic link, which Windows doesn't let everyone make. So
    # it is built in a copy.
    message(STATUS "Copying the source of FFmpeg")
    file(REMOVE_RECURSE ${build_dir})
    file(COPY ${SOURCE_DIR}/ DESTINATION ${build_dir} PATTERN tests/ref EXCLUDE)

    # sh has a link.exe and Windows has a find.exe and a sort.exe, which are the wrong ones. So the
    # order has to be: compiler, sh, Windows.
    # d1trimfile: leaves the build folder out of the file names in the DLLs' error messages.
    # V=1: without it, FFmpeg puts so much text in one command that it is cut off.
    file(CONFIGURE OUTPUT ${build_dir}/maggot_build.bat CONTENT [[
@echo off
call "@vcvars@" @vcvars_arch@ || exit /b 1
for %%i in (cl.exe) do set "PATH=%%~dp$PATH:i;@sh_dir@;%PATH%"
set CL=/d1trimfile:"%CD%\\"
if "%1"=="configure" "@bash@" ./configure @options@
if "%1"=="make" "@make@" -j@cores@ && "@make@" V=1 install
]] @ONLY NEWLINE_STYLE CRLF)

    run("Configuring FFmpeg for ${platform}, which takes a minute or two" ${build_dir}/maggot_configure.log
        cmd /c .\\maggot_build.bat configure)
    run("Building FFmpeg for ${platform}" ${build_dir}/maggot_build.log
        cmd /c .\\maggot_build.bat make)

    message(STATUS "Installing it in ${install_dir}")
    # FFmpeg puts the .lib files beside the DLLs.
    file(GLOB dlls ${build_dir}/install/bin/*.dll)
    file(GLOB libs ${build_dir}/install/bin/*.lib)
    file(COPY ${dlls} DESTINATION ${install_dir}/bin)
    file(COPY ${libs} DESTINATION ${install_dir}/lib)
    file(COPY ${build_dir}/install/include/ DESTINATION ${install_dir}/include)
    file(REMOVE_RECURSE ${build_dir})
endforeach()

file(GLOB left ${SHARED_LIBS_DIR}/build/*)
if(NOT left)
    file(REMOVE_RECURSE ${SHARED_LIBS_DIR}/build)
endif()
