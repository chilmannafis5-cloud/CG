cmake_minimum_required(VERSION 3.20)
project(insanity LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(insanity
    app/main.cpp
    sim/world.cpp
)

target_include_directories(insanity PRIVATE sim)
# third_party is a system include: suppress warnings from vendored headers
target_include_directories(insanity SYSTEM PRIVATE third_party)

# Determinism rule (GrandPlan.md pillar 2):
# NO -ffast-math / -Ofast / -funroll-loops, ever. Floating point never enters
# the simulation core; these flags exist only to enforce that discipline.
if (MSVC)
    target_compile_options(insanity PRIVATE /O2 /W4 /permissive-)
else ()
    target_compile_options(insanity PRIVATE -O2 -Wall -Wextra -Wpedantic)
endif ()

# Bundle the MSYS2 runtime DLLs next to the exe so insanity.exe runs from any
# shell (or double-click) without PATH setup. Without this, the exe fails with
# 0xC0000135 (STATUS_DLL_NOT_FOUND) outside an MSYS2 terminal.
get_filename_component(TOOLCHAIN_BIN "${CMAKE_CXX_COMPILER}" DIRECTORY)
foreach(dll IN ITEMS libstdc++-6.dll libgcc_s_seh-1.dll libwinpthread-1.dll)
    add_custom_command(TARGET insanity POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${TOOLCHAIN_BIN}/${dll}"
                "$<TARGET_FILE_DIR:insanity>/${dll}"
        COMMENT "Bundling ${dll} next to insanity.exe")
endforeach()
