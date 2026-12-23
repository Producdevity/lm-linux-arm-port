cmake_minimum_required(VERSION 3.20)
project(luigis_mansion C CXX ASM)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options("-fmacro-prefix-map=${CMAKE_SOURCE_DIR}/=")

# luigi: the shipped binary. It holds no code from the game: at first launch it translates
# the executable on the player's disc (gekko-recomp's AArch64 backend) into the cache folder.
# luigi-c (with LM_DISC): the same game compiled from a disc image at build time through
# gekko-recomp's C path, the reference for differential testing.
set(LM_DISC "" CACHE FILEPATH "Luigi's Mansion (USA) disc image (ISO) for luigi-c")
# Function boundaries from the Yasiki decompilation (CC0), commit 00b26266.
set(LM_SYMBOLS "${CMAKE_CURRENT_SOURCE_DIR}/config/GLME01.symbols.txt" CACHE FILEPATH "GLME01 function list (dtk symbols.txt)")
# gekko-recomp is a submodule (git clone --recurse-submodules); point GC_RECOMP_DIR at another
# checkout to build against local gekko-recomp work.
set(GC_RECOMP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/gc-recomp" CACHE PATH "gekko-recomp checkout")
set(GC_RECOMPILER "" CACHE FILEPATH "Host gcrecomp for cross builds")

if(GC_RECOMPILER)
    set(GC_BUILD_RECOMPILER OFF CACHE BOOL "" FORCE)
endif()
set(GC_TESTS OFF CACHE BOOL "" FORCE)
set(GC_FRONTEND ON CACHE BOOL "" FORCE)
set(GC_BACKEND ON CACHE BOOL "" FORCE)
set(STARLET_GLES ON CACHE BOOL "" FORCE)
if(NOT EXISTS "${GC_RECOMP_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "gekko-recomp not found in ${GC_RECOMP_DIR}; run git submodule update --init --recursive")
endif()
add_subdirectory("${GC_RECOMP_DIR}" gc-recomp)

add_executable(luigi src/main.cpp src/game_fixes.cpp)
target_link_libraries(luigi PRIVATE gcrt_frontend)
# Through gekko-recomp's overlay: the menu's Game tab and the Game Boy Horror map on a second screen.
if(TARGET spo::static)
    add_library(lm_overlay STATIC src/game_options.cpp src/second_screen/guide_map.cpp src/second_screen/screen.cpp)
    target_include_directories(lm_overlay PUBLIC src)
    target_link_libraries(lm_overlay PUBLIC gcrt_frontend)
    target_link_libraries(luigi PRIVATE lm_overlay)
    target_compile_definitions(luigi PRIVATE LM_OVERLAY)
    add_executable(second-screen-preview tools/second_screen_preview.cpp src/second_screen/guide_map.cpp)
    target_include_directories(second-screen-preview PRIVATE src)
    target_link_libraries(second-screen-preview PRIVATE starlet_disc)
endif()
set_target_properties(luigi PROPERTIES ENABLE_EXPORTS ON)
# The translator's inputs sit next to the binary, as in the port folder.
foreach(file GLME01.symbols.txt GLME01.cfg)
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/config/${file}" "${CMAKE_CURRENT_BINARY_DIR}/${file}" COPYONLY)
endforeach()

if(LM_DISC)
    set(recompile_args DISC "${LM_DISC}" SYMBOLS "${LM_SYMBOLS}"
        CONFIG "${CMAKE_CURRENT_SOURCE_DIR}/config/GLME01.cfg")
    if(GC_RECOMPILER)
        list(APPEND recompile_args RECOMPILER "${GC_RECOMPILER}")
    endif()
    gc_recompile(glme01_code ${recompile_args})
    add_executable(luigi-c src/main.cpp src/game_fixes.cpp)
    target_compile_definitions(luigi-c PRIVATE LM_COMPILED)
    target_link_libraries(luigi-c PRIVATE glme01_code gcrt_frontend)
    # Exported symbols let the in-process sampler name recompiled functions.
    set_target_properties(luigi-c PROPERTIES ENABLE_EXPORTS ON)
endif()
