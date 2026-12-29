cmake_minimum_required(VERSION 3.20)
project(ReverendEngine VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

# raylib 6.2 is provided by MSYS2 ucrt64 (C:/msys64/ucrt64).
# Configure with:  cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=C:/msys64/ucrt64
find_package(raylib REQUIRED)

set(REVEREND_SOURCES
    src/main.cpp
    src/core/batch.cpp
    src/core/audio.cpp
    src/world/world.cpp
    src/world/world_render.cpp
    src/sim/simulation.cpp
    src/sim/sim_village.cpp
    src/game/game.cpp
    src/game/game_render.cpp
    src/game/game_ui.cpp
    src/verify/harness.cpp
    src/verify/smoke.cpp
    src/verify/capture.cpp
    src/verify/soak.cpp
    src/verify/probe_camind.cpp
    src/verify/slice_test.cpp
    src/witness/witness_camera.cpp
    src/witness/witness_rig.cpp
    src/witness/witness_scene.cpp
    src/witness/witness_mode.cpp
    src/verify/probe_witness.cpp
)

add_executable(reverend_engine ${REVEREND_SOURCES})
target_include_directories(reverend_engine PRIVATE src)
target_link_libraries(reverend_engine PRIVATE raylib)
if(WIN32)
    target_link_libraries(reverend_engine PRIVATE psapi)
endif()
target_compile_options(reverend_engine PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic>
)

if(WIN32)
    set(MSYS2_UCRT_BIN "C:/msys64/ucrt64/bin" CACHE PATH "MSYS2 ucrt64 runtime directory")
    # glfw3.dll is raylib 6.x's windowing backend - without it the exe fails
    # with "glfw3.dll was not found" when launched outside the MSYS2 shell.
    foreach(dll libraylib.dll glfw3.dll libgcc_s_seh-1.dll libstdc++-6.dll libwinpthread-1.dll)
        add_custom_command(TARGET reverend_engine POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${MSYS2_UCRT_BIN}/${dll}"
                "$<TARGET_FILE_DIR:reverend_engine>/${dll}"
        )
    endforeach()
endif()

# Fonts and any future assets are copied next to the executable so the game can
# be launched from build/ directly (Explorer, VS Code, etc.).
add_custom_command(TARGET reverend_engine POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/assets"
        "$<TARGET_FILE_DIR:reverend_engine>/assets"
)

# `cmake --build build --target run` (or `build.bat run`) launches the game.
add_custom_target(run
    COMMAND $<TARGET_FILE:reverend_engine>
    WORKING_DIRECTORY $<TARGET_FILE_DIR:reverend_engine>
    DEPENDS reverend_engine
    USES_TERMINAL
)

add_custom_target(smoke
    COMMAND $<TARGET_FILE:reverend_engine> --smoke
    WORKING_DIRECTORY $<TARGET_FILE_DIR:reverend_engine>
    DEPENDS reverend_engine
    USES_TERMINAL
)
