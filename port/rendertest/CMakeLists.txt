# Draws fixed scenes with the engine, without the game, and saves a picture of each. It isn't part
# of the game, and only built when asked for:
#
#   cmake --build --preset x64-release --target rendertest
#
# See "Comparing pictures" in docs/BUILD.md.
#
# rendertest_vk is the same with the Vulkan renderer.

# It saves the pictures with the game's own code.
set(GAME_WIN_DIR ${PROJECT_SOURCE_DIR}/App/ma/win)

# The engine needs MFC, and FFmpeg only when it plays a movie. See App/ma/CMakeLists.txt.
set(CMAKE_MFC_FLAG 2)
set(CMAKE_CXX_STANDARD_LIBRARIES "")

function(rendertest_add_program name renderer)
    add_executable(${name} EXCLUDE_FROM_ALL
        rendertest.cpp
        scenes.cpp
        ${GAME_WIN_DIR}/ScreenGrab.cpp
        ${PROJECT_SOURCE_DIR}/port/crashlog/crashlog.cpp)
    target_include_directories(${name} PRIVATE ${GAME_WIN_DIR})
    target_include_directories(${name} SYSTEM PRIVATE ${PROJECT_SOURCE_DIR}/port/stb)
    target_link_libraries(${name} PRIVATE maggot_settings fang2win ${renderer} pawn delayimp)
    target_compile_definitions(${name} PRIVATE _AFXDLL)
    target_link_options(${name} PRIVATE
        /DELAYLOAD:$<TARGET_FILE_NAME:FFmpeg::avcodec>
        /DELAYLOAD:$<TARGET_FILE_NAME:FFmpeg::avformat>
        /DELAYLOAD:$<TARGET_FILE_NAME:FFmpeg::avutil>)
    set_target_properties(${name} PROPERTIES
        CXX_STANDARD 14
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
        RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/$<CONFIG>)
endfunction()

rendertest_add_program(rendertest render_dx9)
rendertest_add_program(rendertest_vk render_vk)
