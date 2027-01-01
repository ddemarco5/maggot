# Draws fixed scenes with the engine, without the game, and saves a picture of each. It isn't part
# of the game, and only built when asked for:
#
#   cmake --build --preset x64-release --target rendertest
#
# See "Comparing pictures" in docs/BUILD.md.
#
# TODO: Build it a second time with the Vulkan renderer, when there is one (step 5d in
# docs/PORT_PLAN.md).

# It saves the pictures with the game's own code.
set(GAME_WIN_DIR ${PROJECT_SOURCE_DIR}/App/ma/win)
add_executable(rendertest EXCLUDE_FROM_ALL
    rendertest.cpp
    scenes.cpp
    ${GAME_WIN_DIR}/ScreenGrab.cpp
    ${PROJECT_SOURCE_DIR}/port/crashlog/crashlog.cpp)
target_include_directories(rendertest PRIVATE ${GAME_WIN_DIR})
target_include_directories(rendertest SYSTEM PRIVATE ${PROJECT_SOURCE_DIR}/port/stb)
target_link_libraries(rendertest PRIVATE maggot_settings fang2win render_dx9 pawn delayimp)
set_target_properties(rendertest PROPERTIES
    CXX_STANDARD 14
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
    RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/$<CONFIG>)

# The engine needs MFC, and FFmpeg only when it plays a movie. See App/ma/CMakeLists.txt.
set(CMAKE_MFC_FLAG 2)
set(CMAKE_CXX_STANDARD_LIBRARIES "")
target_compile_definitions(rendertest PRIVATE _AFXDLL)
target_link_options(rendertest PRIVATE
    /DELAYLOAD:$<TARGET_FILE_NAME:FFmpeg::avcodec>
    /DELAYLOAD:$<TARGET_FILE_NAME:FFmpeg::avformat>
    /DELAYLOAD:$<TARGET_FILE_NAME:FFmpeg::avutil>)
