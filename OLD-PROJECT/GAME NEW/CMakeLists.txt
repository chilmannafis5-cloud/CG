cmake_minimum_required(VERSION 3.24)

project(WuxiaTraversal
    VERSION 0.1.0
    DESCRIPTION "Third-person traversal foundation for a long-term wuxia action RPG."
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Prefer the raylib CMake package. Fall back to pkg-config for environments
# where only the .pc file is installed.
find_package(raylib CONFIG QUIET)
if(TARGET raylib)
    set(WUXIA_RAYLIB_TARGET raylib)
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(RAYLIB REQUIRED IMPORTED_TARGET raylib)
    set(WUXIA_RAYLIB_TARGET PkgConfig::RAYLIB)
endif()

# ENGGINE - reusable engine and engineering platform.
#
# Three layers, kept separate so future projects can reuse the engine and its
# tooling without dragging game code along:
#   enggine      - engine core: math, collision, player/camera, procedural
#                  character systems, rendering, UI framework.
#   enggine_tools- the engineering environment: Character Laboratory UI,
#                  diagnostics, metrics, combat sandbox, automation helpers.
#   wuxia_game   - project-specific content: wuxia domain contexts, gameplay
#                  panels, traversal courtyard.
# The two executables are thin clients: the game demonstrates the engine, the
# Character Laboratory hosts the engineering environment.
set(ENGGINE_CORE_SOURCES
    src/CollisionWorld.cpp
    src/Player.cpp
    src/CameraRig.cpp
    src/ProceduralMesh.cpp
    src/Biomechanics.cpp
    src/CharacterBuilder.cpp
    src/CharacterPresentation.cpp
    src/SceneRenderer.cpp
    src/UiFramework.cpp
    src/WorldObject.cpp
    src/Interaction.cpp
    src/Agent.cpp
    src/Perception.cpp)

add_library(enggine STATIC ${ENGGINE_CORE_SOURCES})
target_include_directories(enggine PUBLIC src)
target_link_libraries(enggine PUBLIC ${WUXIA_RAYLIB_TARGET})

# Engineering tools belong to ENGGINE, not to any single game.
set(ENGGINE_TOOLS_SOURCES
    src/AutomationSupport.cpp
    src/CharacterLabPreview.cpp
    src/CharacterLabUi.cpp
    src/BiomechanicsMetrics.cpp
    src/CombatSandbox.cpp
    src/DebugLayers.cpp
    src/FrameProfiler.cpp
    src/LabSessionRecorder.cpp
    src/OrbitCamera.cpp
    src/PropertyInspector.cpp
    src/WorldSandbox.cpp
    src/PerceptionMetrics.cpp
    src/PerceptionSandbox.cpp)

add_library(enggine_tools STATIC ${ENGGINE_TOOLS_SOURCES})
target_link_libraries(enggine_tools PUBLIC enggine)

# Project-specific content for the wuxia client.
set(WUXIA_GAME_SOURCES
    src/GameplayTypes.cpp
    src/AttributeContext.cpp
    src/CultivationContext.cpp
    src/TalentContext.cpp
    src/CharacterContext.cpp
    src/GameplayContext.cpp
    src/GameplayPanels.cpp
    src/GameplayUi.cpp
    src/TraversalEnvironment.cpp
    src/CombatPreview.cpp)

add_library(wuxia_game STATIC ${WUXIA_GAME_SOURCES})
target_link_libraries(wuxia_game PUBLIC enggine)

function(wuxia_enable_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive-)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

function(wuxia_finalize_executable target)
    if(MINGW)
        # Bake the GCC and C++ runtimes into the executable. raylib/glfw stay as
        # adjacent DLLs because they are imported shared libraries.
        target_link_options(${target} PRIVATE
            -static-libgcc
            -static-libstdc++
            -static)
    endif()

    if(WIN32)
        foreach(runtime_dll IN LISTS WUXIA_RUNTIME_DLLS)
            if(EXISTS "${WUXIA_MSYS2_UCRT64_BIN}/${runtime_dll}")
                add_custom_command(TARGET ${target} POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different
                        "${WUXIA_MSYS2_UCRT64_BIN}/${runtime_dll}"
                        "$<TARGET_FILE_DIR:${target}>/${runtime_dll}")
            else()
                message(WARNING "Runtime DLL not found: ${WUXIA_MSYS2_UCRT64_BIN}/${runtime_dll}")
            endif()
        endforeach()
    endif()
endfunction()

if(WIN32)
    set(WUXIA_MSYS2_UCRT64_BIN "C:/msys64/ucrt64/bin" CACHE PATH
        "MSYS2 UCRT64 runtime directory used to stage raylib/glfw DLLs")
    set(WUXIA_RUNTIME_DLLS "libraylib.dll;glfw3.dll")
endif()

wuxia_enable_warnings(enggine)
wuxia_enable_warnings(enggine_tools)
wuxia_enable_warnings(wuxia_game)

# Game client: demonstrates ENGGINE with wuxia content.
add_executable(wuxia_traversal src/main.cpp)
target_link_libraries(wuxia_traversal PRIVATE wuxia_game)
wuxia_enable_warnings(wuxia_traversal)
wuxia_finalize_executable(wuxia_traversal)

# Engineering environment client: hosts ENGGINE's Character Laboratory.
add_executable(character_lab src/CharacterLabMain.cpp)
target_link_libraries(character_lab PRIVATE enggine_tools)
wuxia_enable_warnings(character_lab)
wuxia_finalize_executable(character_lab)
