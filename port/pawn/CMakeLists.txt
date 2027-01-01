# The script VM: the runtime of Pawn 4.2, built into the game. Its source isn't in this
# repository.
#
# Don't change it, and don't add changed copies of its files. Its licence lets us hand out a
# program with Pawn linked into it without further conditions, as long as Pawn itself is
# unmodified. Our own code around it is Lib/Canine/script/fscriptvm.cpp.
set(MAGGOT_PAWN_DIR ${PROJECT_SOURCE_DIR}/../dep_src/pawn-4.2.7707 CACHE PATH
    "Folder with the source of Pawn 4.2")
cmake_path(ABSOLUTE_PATH MAGGOT_PAWN_DIR BASE_DIRECTORY ${PROJECT_SOURCE_DIR} NORMALIZE
    OUTPUT_VARIABLE pawn_dir)
if(NOT EXISTS ${pawn_dir}/amx/amx.c)
    message(FATAL_ERROR "There is no Pawn in ${pawn_dir}. Put the source of Pawn 4.2 there, "
        "or set MAGGOT_PAWN_DIR to the folder that has it. See docs/BUILD.md.")
endif()

add_library(pawn STATIC ${pawn_dir}/amx/amx.c)
target_include_directories(pawn SYSTEM PUBLIC ${pawn_dir}/amx)
target_compile_definitions(pawn
    PUBLIC  PAWN_CELL_SIZE=32           # like the game's scripts. 64-bit builds default to 64
    PRIVATE _CRT_SECURE_NO_WARNINGS)
set_property(TARGET pawn PROPERTY VS_JUST_MY_CODE_DEBUGGING $<CONFIG:Debug>)
