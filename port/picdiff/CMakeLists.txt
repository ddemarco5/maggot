# Compares two folders of pictures, such as the ones that two renderers made of the same level.
# It isn't part of the game, and only built when asked for:
#
#   cmake --build --preset x64-release --target picdiff
#
# See "Comparing pictures" in docs/BUILD.md.
add_executable(picdiff EXCLUDE_FROM_ALL picdiff.cpp)
target_include_directories(picdiff SYSTEM PRIVATE ${PROJECT_SOURCE_DIR}/port/stb)
target_compile_definitions(picdiff PRIVATE _CRT_SECURE_NO_WARNINGS)
target_compile_options(picdiff PRIVATE /W4 /EHsc)
set_target_properties(picdiff PROPERTIES
    CXX_STANDARD 23
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
    RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/$<CONFIG>)
