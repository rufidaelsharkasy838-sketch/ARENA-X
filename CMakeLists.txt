cmake_minimum_required(VERSION 3.20)

project(arena_x
    VERSION 1.0.0
    DESCRIPTION "ARENA-X: High-performance C17 Arena Allocator Library"
    LANGUAGES C
)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(ARENA_X_BUILD_TESTS "Build ARENA-X unit tests" ON)
option(ARENA_X_BUILD_BENCHMARKS "Build ARENA-X benchmarks" ON)
option(ARENA_X_BUILD_EXAMPLES "Build ARENA-X examples" ON)
option(ARENA_X_BUILD_GUI "Build ARENA-X Studio Raylib GUI" ON)
option(ARENA_X_WERROR "Treat compiler warnings as errors" ON)

add_library(arena_x STATIC
    src/arena_core.c
    src/arena_diag.c
)

target_include_directories(arena_x
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

function(arena_x_apply_warnings target_name)
    if(MSVC)
        target_compile_options(${target_name} PRIVATE /W4)
        if(ARENA_X_WERROR)
            target_compile_options(${target_name} PRIVATE /WX)
        endif()
        target_compile_definitions(${target_name} PRIVATE _CRT_SECURE_NO_WARNINGS)
    else()
        target_compile_options(${target_name} PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -Wshadow
            -Wconversion
            -Wstrict-prototypes
        )
        if(ARENA_X_WERROR)
            target_compile_options(${target_name} PRIVATE -Werror)
        endif()
    endif()
endfunction()

arena_x_apply_warnings(arena_x)

if(ARENA_X_BUILD_TESTS)
    enable_testing()

    add_executable(test_arena_basic tests/test_arena_basic.c)
    target_link_libraries(test_arena_basic PRIVATE arena_x)
    arena_x_apply_warnings(test_arena_basic)
    add_test(NAME arena_x_basic COMMAND test_arena_basic)

    add_executable(test_arena_advanced tests/test_arena_advanced.c)
    target_link_libraries(test_arena_advanced PRIVATE arena_x)
    arena_x_apply_warnings(test_arena_advanced)
    add_test(NAME arena_x_advanced COMMAND test_arena_advanced)
endif()

if(ARENA_X_BUILD_BENCHMARKS)
    add_executable(bench_arena benchmarks/bench_arena.c)
    target_link_libraries(bench_arena PRIVATE arena_x)
    arena_x_apply_warnings(bench_arena)
endif()

if(ARENA_X_BUILD_EXAMPLES)
    add_executable(example_basic examples/example_basic.c)
    target_link_libraries(example_basic PRIVATE arena_x)
    arena_x_apply_warnings(example_basic)

    add_executable(example_advanced examples/example_advanced.c)
    target_link_libraries(example_advanced PRIVATE arena_x)
    arena_x_apply_warnings(example_advanced)
endif()

if(ARENA_X_BUILD_GUI)
    find_package(raylib 5.0 QUIET)
    if(NOT raylib_FOUND)
        include(FetchContent)
        set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
        set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
        FetchContent_Declare(
            raylib
            URL https://github.com/raysan5/raylib/archive/refs/tags/5.5.tar.gz
            DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        )
        FetchContent_MakeAvailable(raylib)
    endif()

    add_executable(arena_x_studio
        gui/main.c
        gui/app.c
        gui/theme.c
        gui/navigation.c
        gui/dashboard.c
        gui/arena_manager.c
        gui/allocation_simulator.c
        gui/memory_map.c
        gui/alignment_lab.c
        gui/checkpoint_center.c
        gui/debug_center.c
        gui/benchmark_lab.c
        gui/strategy_comparison.c
        gui/platform_win.c
    )
    target_include_directories(arena_x_studio PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/gui)
    target_link_libraries(arena_x_studio PRIVATE arena_x raylib)
    if(WIN32)
        target_link_libraries(arena_x_studio PRIVATE winmm gdi32 opengl32 user32 shell32)
    endif()
    arena_x_apply_warnings(arena_x_studio)

    if(ARENA_X_BUILD_TESTS)
        add_executable(test_gui_integration
            tests/test_gui_integration.c
            gui/app.c
            gui/platform_win.c
        )
        target_include_directories(test_gui_integration PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/gui)
        target_link_libraries(test_gui_integration PRIVATE arena_x)
        target_compile_definitions(test_gui_integration PRIVATE ARENA_X_HEADLESS_TEST=1)
        arena_x_apply_warnings(test_gui_integration)
        add_test(NAME arena_x_gui_integration COMMAND test_gui_integration)
    endif()
endif()
