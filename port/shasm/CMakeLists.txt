# Host tools: they run during the build and are not part of the game. Console
# programs with none of the game's compiler settings.

# ps.1.1/vs.1.1 assembler. Lib/Fang2/CMakeLists.txt runs it on every shader.
add_executable(shasm shasm.cpp)

# Creates every generated shader on a real Direct3D 9 device. Only built when
# asked for, through the validate_shaders target in Lib/Fang2/CMakeLists.txt.
add_executable(shvalid EXCLUDE_FROM_ALL shvalid.cpp)
target_link_libraries(shvalid PRIVATE d3d9 user32)

foreach(tool IN ITEMS shasm shvalid)
    target_compile_definitions(${tool} PRIVATE _CRT_SECURE_NO_WARNINGS)
    target_compile_options(${tool} PRIVATE /EHsc)
    set_target_properties(${tool} PROPERTIES
        CXX_STANDARD 14
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF)
endforeach()
