# Fang2, the original engine. Every source that is compiled is listed here;
# much of the folder (gc/, the Xbox half of dx/, the studio's own project
# files) is not part of the build.

# Platform-neutral core
set(FANG2_SOURCES
    falignedpool.cpp
    fang.cpp
    fanim.cpp
    fAntenna.cpp
    faudio.cpp
    fbitstream.cpp
    fbolt.cpp
    fboxfilter.cpp
    fcamanim.cpp
    fcamera.cpp
    FCamShake.cpp
    fcamstun.cpp
    FCheckPoint.cpp
    fclib.cpp
    fcoll.cpp
    fcoll_capsule.cpp
    fcoll_kDOP.cpp
    fcoll_sphere.cpp
    fcolor.cpp
    fdatapool.cpp
    fDataStreaming.cpp
    fdebris.cpp
    fdecal.cpp
    fdev.cpp
    Fdraw.cpp
    FEventListener.cpp
    fexplosion.cpp
    ff32hash.cpp
    ffile.cpp
    fgamedata.cpp
    fguid.cpp
    fhash.cpp
    fheap.cpp
    FkDOP.cpp
    flight.cpp
    flightgroup.cpp
    flightpool.cpp
    flinklist.cpp
    fliquid.cpp
    fmasterfile.cpp
    fmath_rand.cpp
    Fmesh.cpp
    fmesh_coll.cpp
    fmeshpool.cpp
    fmotion.cpp
    FMotionObj.cpp
    FMulPath1.cpp
    FNativeUtil.cpp
    fpad.cpp
    fparticle.cpp
    fperf.cpp
    fphysics.cpp
    FPointPath1.cpp
    FPointPath2.cpp
    fpsprite.cpp
    FQOTang1.cpp
    FQuatComp.cpp
    FQuatConst.cpp
    FQuatLookAt1.cpp
    FQuatObj.cpp
    FQuatSLERP.cpp
    FQuatTang2.cpp
    FQuatTang3.cpp
    FQuatTwirl.cpp
    frenderer.cpp
    fRenderSort.cpp
    fres.cpp
    fresload.cpp
    FScalarBlend.cpp
    FScalarConst.cpp
    FScalarObj.cpp
    FScalarSinus.cpp
    FScript.cpp
    FScriptInst.cpp
    FScriptSystem.cpp
    FScriptTypes.cpp
    fshaders.cpp
    fshadow.cpp
    fsndfx.cpp
    fsound.cpp
    fstringtable.cpp
    FSumPath1.cpp
    finterp.cpp
    ftext.cpp
    ftextmon.cpp
    FV3OCircleXZ.cpp
    FV3OConst.cpp
    FV3OLine1.cpp
    FVec3Obj.cpp
    fverlet.cpp
    fversion.cpp
    fviewport.cpp
    fvis.cpp
    fvtxpool.cpp
    fwire.cpp
    Fworld.cpp
    fworld_coll.cpp
    fxfm.cpp
    smoketrail.cpp
)

# DirectX and Windows
set(FANG2_WIN_SOURCES
    dx/fdx8.cpp
    dx/fDX8AMem.cpp
    dx/fdx8anim.cpp
    dx/fdx8audio.cpp
    dx/fdx8openal.cpp
    dx/fdx8draw.cpp
    dx/fdx8file.cpp
    dx/fxbforce.cpp
    dx/fdx8load.cpp
    dx/fdx8loop.cpp
    dx/fdx8mesh.cpp
    dx/fdx8mesh_coll.cpp
    dx/fdx8padio.cpp
    dx/fdx8psprite.cpp
    dx/fdx8sh.cpp
    dx/fdx8shadow.cpp
    dx/fdx8storage.cpp
    dx/fdx8sysinfo.cpp
    dx/fdx8tex.cpp
    dx/fdx8text.cpp
    dx/fdx8timer.cpp
    dx/fdx8vb.cpp
    dx/fdx8vid.cpp
    dx/fdx8viewport.cpp
    dx/fdx8xfm.cpp
    dx/fxbexception.cpp
    dx/fdx8kbm.cpp
    ${PROJECT_SOURCE_DIR}/port/dx9shim/dx9shim.cpp
)

# Bink, which plays the movies, only exists as 32-bit. A 64-bit build has none
# until Canine plays them with FFmpeg.
if(CMAKE_SIZEOF_VOID_P EQUAL 4)
    list(APPEND FANG2_WIN_SOURCES dx/fdx8movie2.cpp)
else()
    list(APPEND FANG2_WIN_SOURCES dx/fdx8movie2_none.cpp)
endif()

add_library(fang2win STATIC ${FANG2_SOURCES})

target_include_directories(fang2win PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(fang2win PRIVATE maggot_settings PUBLIC canine smallamx)

set_target_properties(fang2win PROPERTIES
    CXX_STANDARD 14
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
    VS_JUST_MY_CODE_DEBUGGING $<CONFIG:Debug>)

if(WIN32)
    target_sources(fang2win PRIVATE ${FANG2_WIN_SOURCES})
    target_include_directories(fang2win
        PUBLIC  ${PROJECT_SOURCE_DIR}/port/dx9shim      # stands in for the DX8 SDK headers
        PRIVATE ${PROJECT_SOURCE_DIR}/Lib/Bink
                ${PROJECT_SOURCE_DIR}/port/openal/include)

    # fdx8loop.cpp and fdx8padio.cpp include MFC headers.
    target_compile_definitions(fang2win PRIVATE _AFXDLL)

    # OpenAL Soft is loaded at run time, so it is not here.
    target_link_libraries(fang2win PRIVATE
        d3d9 dinput8 dxguid winmm dsound msacm32 ws2_32)
    if(CMAKE_SIZEOF_VOID_P EQUAL 4)
        target_link_libraries(fang2win PRIVATE ${PROJECT_SOURCE_DIR}/Lib/Bink/binkw32.lib)
    endif()
endif()

# ---------------------------------------------------------------------------
# Shaders: assemble dx/*.nvp, *.nvv and one .vsh into headers of bytecode
#
# TODO: The game will generate the shaders itself the first time it runs, and keep them in
# a cache, like the scripts (port/scriptconv). See "Later: convert at first run" in
# docs/PORT_PLAN.md.
# ---------------------------------------------------------------------------

if(WIN32)
    set(SHADER_SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/dx)
    set(SHADER_OUT_DIR ${CMAKE_CURRENT_BINARY_DIR}/shaders)
    set(SHADER_OUTPUTS)

    # The symbol is "dw", the file's name with a capital, and the shader kind.
    function(fang2_add_shader source output kind)
        get_filename_component(name ${source} NAME_WE)
        string(SUBSTRING ${name} 0 1 first)
        string(SUBSTRING ${name} 1 -1 rest)
        string(TOUPPER ${first} first)
        add_custom_command(
            OUTPUT ${SHADER_OUT_DIR}/${output}
            COMMAND shasm ${source} ${SHADER_OUT_DIR}/${output} dw${first}${rest}${kind}
            DEPENDS shasm ${source} ${SHADER_SRC_DIR}/fdx8vshader_const.h
            COMMENT "Assembling ${name}"
            VERBATIM)
        list(APPEND SHADER_OUTPUTS ${SHADER_OUT_DIR}/${output})
        set(SHADER_OUTPUTS ${SHADER_OUTPUTS} PARENT_SCOPE)
    endfunction()

    file(MAKE_DIRECTORY ${SHADER_OUT_DIR}/win)
    file(GLOB pixel_shaders CONFIGURE_DEPENDS ${SHADER_SRC_DIR}/*.nvp)
    file(GLOB vertex_shaders CONFIGURE_DEPENDS ${SHADER_SRC_DIR}/*.nvv)
    foreach(source IN LISTS pixel_shaders)
        get_filename_component(name ${source} NAME_WE)
        fang2_add_shader(${source} CompiledPShader${name}.h PixelShader)
    endforeach()
    foreach(source IN LISTS vertex_shaders)
        get_filename_component(name ${source} NAME_WE)
        fang2_add_shader(${source} CompiledVShader${name}.h VertexShader)
    endforeach()
    fang2_add_shader(${SHADER_SRC_DIR}/fdxsh_psprite.vsh win/fdxsh_psprite.cvs VertexShader)

    add_custom_target(fang2_shaders DEPENDS ${SHADER_OUTPUTS})
    add_dependencies(fang2win fang2_shaders)
    target_include_directories(fang2win PRIVATE ${SHADER_OUT_DIR})

    # Run after editing a shader: the game does not report one that Direct3D
    # rejects.
    add_custom_target(validate_shaders
        COMMAND shvalid ${SHADER_OUT_DIR}
        COMMENT "Creating every shader on a Direct3D 9 device"
        VERBATIM)
    add_dependencies(validate_shaders fang2_shaders)
endif()
