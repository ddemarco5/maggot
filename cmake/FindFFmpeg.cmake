# Finds FFmpeg's libraries. FFmpeg's own build makes no CMake package, so CMake needs this to know
# how. It looks where CMake always looks: CMAKE_PREFIX_PATH first, then the system. Windows only,
# like the game.
#
#   find_package(FFmpeg COMPONENTS avcodec avformat avutil)
#
# makes the targets FFmpeg::avcodec and so on, and sets FFmpeg_FOUND and FFmpeg_BIN_DIR, the folder
# with the DLLs.

set(ffmpeg_required)

foreach(component IN LISTS FFmpeg_FIND_COMPONENTS)
    string(TOUPPER ${component} upper)
    set(header lib${component}/version.h)

    # The libraries have to be from the same build as each other, so the first one decides where
    # the others are.
    if(FFmpeg_ROOT_DIR)
        set(where PATHS ${FFmpeg_ROOT_DIR} NO_DEFAULT_PATH)
    else()
        set(where)
    endif()
    find_path(FFmpeg_${component}_INCLUDE_DIR ${header} ${where} PATH_SUFFIXES include)
    if(FFmpeg_${component}_INCLUDE_DIR AND NOT FFmpeg_ROOT_DIR)
        cmake_path(GET FFmpeg_${component}_INCLUDE_DIR PARENT_PATH FFmpeg_ROOT_DIR)
    endif()
    # FFmpeg's "make install" puts the .lib files in bin.
    find_library(FFmpeg_${component}_LIBRARY ${component} PATHS ${FFmpeg_ROOT_DIR} NO_DEFAULT_PATH
        PATH_SUFFIXES lib bin)
    list(APPEND ffmpeg_required FFmpeg_${component}_LIBRARY FFmpeg_${component}_INCLUDE_DIR)
    mark_as_advanced(FFmpeg_${component}_LIBRARY FFmpeg_${component}_INCLUDE_DIR)

    # The DLL's name has the major version in it, such as avcodec-63.dll.
    if(FFmpeg_${component}_INCLUDE_DIR)
        set(version_file ${FFmpeg_${component}_INCLUDE_DIR}/lib${component}/version_major.h)
        if(NOT EXISTS ${version_file})
            set(version_file ${FFmpeg_${component}_INCLUDE_DIR}/${header})
        endif()
        file(STRINGS ${version_file} major REGEX "define LIB${upper}_VERSION_MAJOR +[0-9]+")
        string(REGEX MATCH "[0-9]+" major "${major}")
        find_file(FFmpeg_${component}_DLL ${component}-${major}.dll PATHS ${FFmpeg_ROOT_DIR}
            NO_DEFAULT_PATH PATH_SUFFIXES bin)
        list(APPEND ffmpeg_required FFmpeg_${component}_DLL)
        mark_as_advanced(FFmpeg_${component}_DLL)
    endif()
endforeach()

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(FFmpeg REQUIRED_VARS ${ffmpeg_required})

if(FFmpeg_FOUND)
    foreach(component IN LISTS FFmpeg_FIND_COMPONENTS)
        if(NOT TARGET FFmpeg::${component})
            add_library(FFmpeg::${component} SHARED IMPORTED)
            set_target_properties(FFmpeg::${component} PROPERTIES
                INTERFACE_INCLUDE_DIRECTORIES ${FFmpeg_${component}_INCLUDE_DIR}
                IMPORTED_IMPLIB ${FFmpeg_${component}_LIBRARY}
                IMPORTED_LOCATION ${FFmpeg_${component}_DLL})
        endif()
        cmake_path(GET FFmpeg_${component}_DLL PARENT_PATH FFmpeg_BIN_DIR)
    endforeach()
endif()
