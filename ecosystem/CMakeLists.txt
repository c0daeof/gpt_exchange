cmake_minimum_required(VERSION 3.20)
project(ecosystem LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(EXTERNAL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../external")

# --- SDL3 (from external/, offline) ---
set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
set(SDL_UNINSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory("${EXTERNAL_DIR}/SDL" "${CMAKE_BINARY_DIR}/SDL3" EXCLUDE_FROM_ALL)

# --- ImGui (from external/imgui, offline) ---
set(IMGUI_DIR "${EXTERNAL_DIR}/imgui")
add_library(imgui STATIC
    "${IMGUI_DIR}/imgui.cpp"
    "${IMGUI_DIR}/imgui_draw.cpp"
    "${IMGUI_DIR}/imgui_tables.cpp"
    "${IMGUI_DIR}/imgui_widgets.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_sdl3.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp"
)
target_include_directories(imgui PUBLIC "${IMGUI_DIR}" "${IMGUI_DIR}/backends")
target_link_libraries(imgui PUBLIC SDL3::SDL3 ${CMAKE_DL_LIBS})

if(WIN32)
    set(OPENGL_TARGET opengl32)
else()
    find_library(GL_LIBRARY NAMES GL REQUIRED)
    set(OPENGL_TARGET ${GL_LIBRARY})
endif()

# --- Tests (not part of dist/) ---
enable_testing()

add_executable(test_fixed tests/test_fixed.cpp)
target_include_directories(test_fixed PRIVATE src)
target_compile_options(test_fixed PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME test_fixed COMMAND test_fixed)

add_executable(test_rng tests/test_rng.cpp)
target_include_directories(test_rng PRIVATE src)
target_compile_options(test_rng PRIVATE -Wall -Wextra -Wpedantic)
if(UNIX)
    target_link_libraries(test_rng PRIVATE m)
endif()
add_test(NAME test_rng COMMAND test_rng)

add_executable(test_world tests/test_world.cpp src/world.cpp src/organism.cpp src/genome.cpp src/plasticity.cpp)
target_include_directories(test_world PRIVATE src)
target_compile_options(test_world PRIVATE -Wall -Wextra -Wpedantic)
if(UNIX)
    target_link_libraries(test_world PRIVATE m)
endif()
add_test(NAME test_world COMMAND test_world)

add_executable(test_brain tests/test_brain.cpp src/genome.cpp src/brain.cpp)
target_include_directories(test_brain PRIVATE src)
target_compile_options(test_brain PRIVATE -Wall -Wextra -Wpedantic)
if(UNIX)
    target_link_libraries(test_brain PRIVATE m)
endif()
add_test(NAME test_brain COMMAND test_brain)

set(SIM_SOURCES
    src/world.cpp
    src/organism.cpp
    src/evolution.cpp
    src/genome.cpp
    src/brain.cpp
    src/plasticity.cpp
)

add_executable(ecosystem_sim src/main_host.cpp ${SIM_SOURCES})
target_include_directories(ecosystem_sim PRIVATE src)
target_compile_options(ecosystem_sim PRIVATE -Wall -Wextra -Wpedantic)
if(UNIX)
    target_link_libraries(ecosystem_sim PRIVATE m)
endif()

add_executable(ecosystem_vis src/main_visual.cpp src/render.cpp src/sim_visual.cpp ${SIM_SOURCES})
target_include_directories(ecosystem_vis PRIVATE src)
target_compile_definitions(ecosystem_vis PRIVATE SDL_MAIN_HANDLED)
target_compile_options(ecosystem_vis PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(ecosystem_vis PRIVATE imgui SDL3::SDL3 ${OPENGL_TARGET})
if(UNIX)
    target_link_libraries(ecosystem_vis PRIVATE m)
endif()

add_executable(test_model_c tests/test_model_c.cpp ${SIM_SOURCES})
target_include_directories(test_model_c PRIVATE src)
target_compile_options(test_model_c PRIVATE -Wall -Wextra -Wpedantic)
if(UNIX)
    target_link_libraries(test_model_c PRIVATE m)
endif()
add_test(NAME test_model_c COMMAND test_model_c)

add_executable(test_plasticity tests/test_plasticity.cpp ${SIM_SOURCES})
target_include_directories(test_plasticity PRIVATE src)
target_compile_options(test_plasticity PRIVATE -Wall -Wextra -Wpedantic)
if(UNIX)
    target_link_libraries(test_plasticity PRIVATE m)
endif()
add_test(NAME test_plasticity COMMAND test_plasticity)

add_executable(test_evolution tests/test_evolution.cpp ${SIM_SOURCES})
target_include_directories(test_evolution PRIVATE src)
target_compile_options(test_evolution PRIVATE -Wall -Wextra -Wpedantic)
if(UNIX)
    target_link_libraries(test_evolution PRIVATE m)
endif()
add_test(NAME test_evolution COMMAND test_evolution)
add_executable(test_sensors tests/test_sensors.cpp ${SIM_SOURCES})
target_include_directories(test_sensors PRIVATE src)
target_compile_options(test_sensors PRIVATE -Wall -Wextra -Wpedantic)
if(UNIX)
    target_link_libraries(test_sensors PRIVATE m)
endif()
add_test(NAME test_sensors COMMAND test_sensors)
add_executable(test_memory tests/test_memory.cpp ${SIM_SOURCES})
target_include_directories(test_memory PRIVATE src)
target_compile_options(test_memory PRIVATE -Wall -Wextra -Wpedantic)
if(UNIX)
    target_link_libraries(test_memory PRIVATE m)
endif()
add_test(NAME test_memory COMMAND test_memory)
add_executable(test_brain_snapshot tests/test_brain_snapshot.cpp src/sim_visual.cpp ${SIM_SOURCES})
target_include_directories(test_brain_snapshot PRIVATE src)
target_compile_options(test_brain_snapshot PRIVATE -Wall -Wextra -Wpedantic)
if(UNIX)
    target_link_libraries(test_brain_snapshot PRIVATE m)
endif()
add_test(NAME test_brain_snapshot COMMAND test_brain_snapshot)

# --- dist/ (self-contained Windows output) ---
set(DIST_DIR "${CMAKE_CURRENT_SOURCE_DIR}/dist")
set(SCRIPT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/scripts")

if(WIN32)
    find_program(MINGW_OBJDUMP
        NAMES x86_64-w64-mingw32-objdump objdump
        REQUIRED)
    get_filename_component(MINGW_PREFIX "${CMAKE_CXX_COMPILER}" DIRECTORY)
    foreach(candidate
            "${MINGW_PREFIX}/../x86_64-w64-mingw32/bin"
            "/usr/x86_64-w64-mingw32/bin"
            "${MINGW_PREFIX}")
        if(EXISTS "${candidate}")
            list(APPEND MINGW_DLL_DIRS "${candidate}")
        endif()
    endforeach()

    set(DIST_EXES
        "$<TARGET_FILE:ecosystem_sim>"
        "$<TARGET_FILE:ecosystem_vis>"
    )

    add_custom_target(dist_populate ALL
        COMMAND "${CMAKE_COMMAND}"
            "-DEXES=${DIST_EXES}"
            "-DSDL3_DLL=$<TARGET_FILE:SDL3-shared>"
            "-DDIST_DIR=${DIST_DIR}"
            "-DOBJDUMP=${MINGW_OBJDUMP}"
            "-DMINGW_DLL_DIRS=${MINGW_DLL_DIRS}"
            -P "${SCRIPT_DIR}/make_dist.cmake"
        DEPENDS ecosystem_sim ecosystem_vis
        COMMENT "Populating dist/ with exes and required DLLs"
        VERBATIM
    )

    add_custom_target(dist_check ALL
        COMMAND "${CMAKE_COMMAND}"
            "-DEXE_NAMES=ecosystem_sim.exe;ecosystem_vis.exe"
            "-DDIST_DIR=${DIST_DIR}"
            "-DOBJDUMP=${MINGW_OBJDUMP}"
            -P "${SCRIPT_DIR}/check_dist.cmake"
        DEPENDS dist_populate
        COMMENT "Checking dist/ completeness"
        VERBATIM
    )
endif()
