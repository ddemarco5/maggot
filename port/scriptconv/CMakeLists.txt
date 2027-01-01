# Converts the game's compiled scripts, which Pawn 4.2 can't load as they are, and puts
# the results in data/scripts beside the executable, where the game reads them.
#
# TODO: The game will do this itself the first time it runs, and keep the results in a
# cache. The scripts are retail data, so a build that other people get can't come with
# them. See "Later: convert at first run" in the plan.

# The conversion is part of Canine and doesn't need the rest of the engine, so its two
# files are compiled into the tool.
set(CANINE_DIR ${PROJECT_SOURCE_DIR}/Lib/Canine)
add_executable(scriptconv
    scriptconv.cpp
    ${CANINE_DIR}/disc/fdisc_script.cpp
    ${CANINE_DIR}/script/fscriptconv.cpp)
target_include_directories(scriptconv PRIVATE ${CANINE_DIR}/disc ${CANINE_DIR}/script)
target_compile_options(scriptconv PRIVATE /W3 /EHsc)
set_target_properties(scriptconv PROPERTIES
    CXX_STANDARD 23
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF)

set(MAGGOT_ASSETS_DIR ${PROJECT_SOURCE_DIR}/../assets CACHE PATH
    "Folder with the retail data (mettlearms_xb.mst)")
cmake_path(ABSOLUTE_PATH MAGGOT_ASSETS_DIR BASE_DIRECTORY ${PROJECT_SOURCE_DIR} NORMALIZE
    OUTPUT_VARIABLE assets_dir)
set(master_file ${assets_dir}/mettlearms_xb.mst)

# The list is written last, and stands for all of the scripts. What is in the master file
# isn't known until the tool runs.
if(EXISTS ${master_file})
    set(script_dir ${PROJECT_BINARY_DIR}/$<CONFIG>/data/scripts)
    add_custom_command(
        OUTPUT ${script_dir}/scripts.txt
        COMMAND scriptconv ${master_file} ${script_dir} ${script_dir}/scripts.txt
        DEPENDS scriptconv ${master_file}
        COMMENT "Converting the scripts"
        VERBATIM)
    add_custom_target(scripts ALL DEPENDS ${script_dir}/scripts.txt)
else()
    message(WARNING "There is no ${master_file}, so the build can't convert the scripts, "
        "and levels will run without them. "
        "Set MAGGOT_ASSETS_DIR to the folder that has it.")
endif()
