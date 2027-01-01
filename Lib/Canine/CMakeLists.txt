# Canine, maggot's own engine. It replaces Fang2 one module at a time; the
# rules are in docs/PORT_PLAN.md. Take a module's old sources out of
# Lib/Fang2/CMakeLists.txt in the same change that adds the new ones here.

set(CANINE_SOURCES
    # CPU, and later the timer and other parts of the system underneath
    system/fcpu.cpp

    # Layouts of the game's files, and a safe way to read them
    disc/fdisc_aigraph.cpp
    disc/fdisc_anim.cpp
    disc/fdisc_font.cpp
    disc/fdisc_gamedata.cpp
    disc/fdisc_mesh.cpp
    disc/fdisc_particle.cpp
    disc/fdisc_script.cpp
    disc/fdisc_sound.cpp
    disc/fdisc_tex.cpp
    disc/fdisc_world.cpp

    # Maths
    math/fmath.cpp
    math/fmath_geo.cpp
    math/fmath_mtx.cpp
    math/fmath_quat.cpp
    math/fmath_vec.cpp

    # Meshes, from the file to the structs of the engine
    mesh/fmeshload.cpp
    mesh/fmeshreg.cpp

    # The same for animations, particle effects and sound effects
    anim/fanimload.cpp
    particle/fparticleload.cpp
    sound/fsndfxload.cpp

    # And for levels
    world/fworldload.cpp

    # Scripts, from the disc's format to the one of Pawn 4.2 (port/scriptconv compiles that
    # too, and for now it is the only user), and running them
    script/fscriptconv.cpp
    script/fscripthandle.cpp
    script/fscriptvm.cpp

    # The game's window, its focus and mouse cursor, and the list of display modes. For Windows only
    window/fvidmode_win.cpp
    window/fwindow_win.cpp

    # Movies. What draws them is in the renderer: fmoviedraw_vk.cpp is below, and fmoviedraw_dx9.cpp
    # is built with render_dx9 (Lib/Fang2/CMakeLists.txt).
    movie/fmovie2.cpp
    movie/fmoviefile.cpp
    movie/fmoviesound.cpp
)

add_library(canine STATIC ${CANINE_SOURCES})

target_include_directories(canine PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/anim
    ${CMAKE_CURRENT_SOURCE_DIR}/disc
    ${CMAKE_CURRENT_SOURCE_DIR}/math
    ${CMAKE_CURRENT_SOURCE_DIR}/mesh
    ${CMAKE_CURRENT_SOURCE_DIR}/movie
    ${CMAKE_CURRENT_SOURCE_DIR}/particle
    ${CMAKE_CURRENT_SOURCE_DIR}/render
    ${CMAKE_CURRENT_SOURCE_DIR}/script
    ${CMAKE_CURRENT_SOURCE_DIR}/sound
    ${CMAKE_CURRENT_SOURCE_DIR}/system
    ${CMAKE_CURRENT_SOURCE_DIR}/window
    ${CMAKE_CURRENT_SOURCE_DIR}/world)

# Canine and Fang2 use each other's modules. CMake allows such a cycle between
# static libraries.
target_link_libraries(canine PRIVATE
    maggot_settings
    fang2win
    OpenAL::OpenAL
    FFmpeg::avcodec
    FFmpeg::avformat
    FFmpeg::avutil)

# The headers are shared with Fang2 and the game, so they stay valid C++14.
set_target_properties(canine PROPERTIES
    CXX_STANDARD 23
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
    VS_JUST_MY_CODE_DEBUGGING $<CONFIG:Debug>)

# The Vulkan renderer. A program links either this or render_dx9 (Lib/Fang2/CMakeLists.txt), which
# define the same functions.
add_library(render_vk STATIC
    movie/fmoviedraw_vk.cpp
    vk/fcorona_vk.cpp
    vk/fdraw_vk.cpp
    vk/fmesh_vk.cpp
    vk/frenderback_vk.cpp
    vk/fsh_vk.cpp
    vk/ftex_vk.cpp
    vk/fvid_vk.cpp
    vk/fviewport_vk.cpp
    vk/fvk_device.cpp
    vk/fvk_frame.cpp
    vk/fvk_libs.cpp
    vk/fvk_memory.cpp
    vk/fvk_pipeline.cpp
    vk/fvk_swapchain.cpp
    vk/fvk_texture.cpp
    vk/fvk_upload.cpp
)
# The shaders are compiled to SPIR-V, as lists of numbers that fvk_pipeline.cpp includes.
set(RENDER_VK_SHADERS
    fdraw.vert
    fdraw.frag
)
set(RENDER_VK_SHADER_DIR ${CMAKE_CURRENT_BINARY_DIR}/shaders)
file(MAKE_DIRECTORY ${RENDER_VK_SHADER_DIR})
foreach(shader ${RENDER_VK_SHADERS})
    set(compiled ${RENDER_VK_SHADER_DIR}/${shader}.inc)
    add_custom_command(
        OUTPUT ${compiled}
        COMMAND ${MAGGOT_GLSLC} --target-env=vulkan1.3 -O -Werror -mfmt=c -MD -MF ${compiled}.d
            -o ${compiled} ${CMAKE_CURRENT_SOURCE_DIR}/vk/shaders/${shader}
        MAIN_DEPENDENCY ${CMAKE_CURRENT_SOURCE_DIR}/vk/shaders/${shader}
        DEPFILE ${compiled}.d
        COMMENT "Compiling ${shader}"
        VERBATIM)
    target_sources(render_vk PRIVATE ${compiled})
endforeach()

target_include_directories(render_vk PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/vk
    ${RENDER_VK_SHADER_DIR})
target_include_directories(render_vk SYSTEM PRIVATE ${MAGGOT_VULKAN_INCLUDE_DIR})
target_link_libraries(render_vk PRIVATE maggot_settings fang2win)
set_target_properties(render_vk PROPERTIES
    CXX_STANDARD 23
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
    VS_JUST_MY_CODE_DEBUGGING $<CONFIG:Debug>)
