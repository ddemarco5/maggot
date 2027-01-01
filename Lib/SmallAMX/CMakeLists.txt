# The 2002 script VM. Pawn replaces it in step 3b (docs/PORT_PLAN.md).
add_library(smallamx STATIC
    amx.c
    amxcons.c
    amxcore.c
)
target_include_directories(smallamx PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(smallamx PRIVATE maggot_settings)
set_property(TARGET smallamx PROPERTY VS_JUST_MY_CODE_DEBUGGING $<CONFIG:Debug>)
