cmake_minimum_required(VERSION 3.16)
project(NovaMenuFramework VERSION 0.1.0 LANGUAGES CXX)

# Prevent Windows headers from defining min/max macros.
add_compile_definitions(NOMINMAX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(NOVA_BUILD_SIM "Build desktop simulation frontend" ON)
option(NOVA_RENDERER "Renderer backend (OpenGL or DX11)" "OpenGL")
option(NOVA_RENDERER_DX11 "Enable DirectX 11 renderer (optional)" OFF)

if(NOVA_RENDERER STREQUAL "DX11" OR NOVA_RENDERER_DX11)
    add_compile_definitions(NOVA_RENDERER_DX11=1)
    message(STATUS "Renderer: DirectX 11 enabled")
else()
    message(STATUS "Renderer: OpenGL (default)")
endif()

file(GLOB_RECURSE NOVA_SOURCES "src/*.cpp")

# Exclude standalone application entry points from shared sources.
list(FILTER NOVA_SOURCES EXCLUDE REGEX "src/demo/")
list(FILTER NOVA_SOURCES EXCLUDE REGEX "src/dllmain\\.cpp$")
list(FILTER NOVA_SOURCES EXCLUDE REGEX "src/injector/")

add_executable(nova_menu ${NOVA_SOURCES})


target_include_directories(nova_menu PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

if (MSVC)
    target_compile_options(nova_menu PRIVATE /W4 /permissive-)
else()
    target_compile_options(nova_menu PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Optional scripting (Lua) - enabled automatically if found
find_package(Lua QUIET)
if (Lua_FOUND)
    target_compile_definitions(nova_menu PRIVATE NOVA_HAS_LUA=1)
    target_include_directories(nova_menu PRIVATE ${LUA_INCLUDE_DIR})
    target_link_libraries(nova_menu PRIVATE ${LUA_LIBRARIES})
    message(STATUS "Lua found: scripting enabled")
else()
    target_compile_definitions(nova_menu PRIVATE NOVA_HAS_LUA=0)
    message(STATUS "Lua not found: scripting stub mode")
endif()

if (NOVA_BUILD_SIM)
    target_compile_definitions(nova_menu PRIVATE NOVA_SIM_BACKEND=1)

    # Dear ImGui for GUI mode (unconditional; imgui sources compile everywhere).
    set(IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/deps/imgui")
    target_compile_definitions(nova_menu PRIVATE NOVA_SIM_GUI=1)
    target_include_directories(nova_menu PRIVATE
        ${IMGUI_DIR}
        ${IMGUI_DIR}/backends
    )
    target_sources(nova_menu PRIVATE
        ${IMGUI_DIR}/imgui.cpp
        ${IMGUI_DIR}/imgui_demo.cpp
        ${IMGUI_DIR}/imgui_draw.cpp
        ${IMGUI_DIR}/imgui_tables.cpp
        ${IMGUI_DIR}/imgui_widgets.cpp
    )

    # SDL2-dependent backends: Linux only.
    if(WIN32)
        target_sources(nova_menu PRIVATE ${IMGUI_DIR}/backends/imgui_impl_dx12.cpp ${IMGUI_DIR}/backends/imgui_impl_win32.cpp)
        target_link_libraries(nova_menu PRIVATE d3d12 dxgi dxguid d3dcompiler dwmapi)
    endif()
    if(NOT WIN32)
        find_package(PkgConfig QUIET)
        if (PKGCONFIG_FOUND)
            pkg_check_modules(SDL2 REQUIRED sdl2)
            target_compile_definitions(nova_menu PRIVATE NOVA_HAS_SDL2=1)
            find_package(OpenGL QUIET)
            target_include_directories(nova_menu PRIVATE ${SDL2_INCLUDE_DIRS})
            target_sources(nova_menu PRIVATE
                ${IMGUI_DIR}/backends/imgui_impl_sdl2.cpp
                ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
            )
            target_link_libraries(nova_menu PRIVATE ${SDL2_LDFLAGS})
            if (OpenGL_FOUND)
                target_link_libraries(nova_menu PRIVATE ${OPENGL_LIBRARIES})
                target_include_directories(nova_menu PRIVATE ${OPENGL_INCLUDE_DIR})
            else()
                target_link_libraries(nova_menu PRIVATE GL)
            endif()
            message(STATUS "SDL2 + ImGui found: GUI mode enabled")
        else()
            message(STATUS "SDL2 not found: GUI mode disabled (headless only)")
        endif()
    endif()
endif()
find_package(Threads REQUIRED)
target_link_libraries(nova_menu PRIVATE Threads::Threads)

# Unit tests
add_executable(nova_tests tests/test_main.cpp tests/command_registry_tests.cpp tests/menu_item_tests.cpp tests/menu_manager_tests.cpp tests/event_bus_tests.cpp tests/logger_tests.cpp tests/module_tests.cpp tests/application_tests.cpp tests/backend_tests.cpp tests/input_tests.cpp tests/config_tests.cpp tests/config_persistence_tests.cpp tests/notification_tests.cpp tests/keybinding_tests.cpp tests/global_search_tests.cpp tests/feature_tests.cpp tests/concurrency_tests.cpp tests/concurrency_regression_tests.cpp tests/integration_tests.cpp tests/script_queue_tests.cpp tests/native_resolver_tests.cpp tests/native_ring_buffer_tests.cpp tests/native_call_builder_tests.cpp tests/script_thread_hook_tests.cpp tests/online_live_execution_tests.cpp tests/online_ui_tests.cpp tests/online_advanced_tests.cpp tests/online_phase7_polish_tests.cpp src/core/menu_manager.cpp src/core/logger.cpp src/app/application.cpp src/backends/sim_backend.cpp src/input/input_manager.cpp src/input/keybindings.cpp src/config/json_helper.cpp src/config/profile_manager.cpp src/config/config_manager.cpp src/features/sim_backend.cpp src/features/feature_factory.cpp src/features/feature_dependency.cpp src/features/game_state.cpp src/gui/renderer_registry.cpp src/gta/script_queue.cpp src/gta/native_invoker.cpp src/gta/native_table_resolver.cpp src/gta/native_hash_verifier.cpp src/gta/script_thread_hook.cpp src/gta/pattern_scanner.cpp)
target_include_directories(nova_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
# Use the simulated script hook implementation in unit tests.
target_compile_definitions(nova_tests PRIVATE NOVA_TESTING=1)
if (MSVC)
    target_compile_options(nova_tests PRIVATE /W4 /permissive-)
else()
    target_compile_options(nova_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
target_link_libraries(nova_tests PRIVATE Threads::Threads)

# ImGui sources: compile unconditionally (linux, win32, cross-compile).
set(IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/deps/imgui")
target_sources(nova_tests PRIVATE
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_demo.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
)
target_include_directories(nova_tests PRIVATE
    ${IMGUI_DIR}
    ${IMGUI_DIR}/backends
)

# SDL2-dependent sources: only on non-Windows when SDL2 is available.
if(NOT WIN32)
    pkg_check_modules(SDL2 QUIET sdl2)
    if (SDL2_FOUND)
        target_compile_definitions(nova_tests PRIVATE NOVA_HAS_SDL2=1)
        find_package(OpenGL QUIET)
        target_sources(nova_tests PRIVATE src/gui/sdl_renderer.cpp)
        target_sources(nova_tests PRIVATE
            ${IMGUI_DIR}/backends/imgui_impl_sdl2.cpp
            ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
        )
        target_include_directories(nova_tests PRIVATE ${SDL2_INCLUDE_DIRS})
        target_link_libraries(nova_tests PRIVATE ${SDL2_LDFLAGS})
        if (OpenGL_FOUND)
            target_link_libraries(nova_tests PRIVATE ${OPENGL_LIBRARIES})
            target_include_directories(nova_tests PRIVATE ${OPENGL_INCLUDE_DIR})
        else()
            target_link_libraries(nova_tests PRIVATE GL)
        endif()
    endif()
endif()

# ImGui is always compiled for nova_tests, so define NOVA_SIM_GUI unconditionally.
target_compile_definitions(nova_tests PRIVATE NOVA_SIM_GUI=1)

# GUI tests (notification, menu_renderer, gui_tests): compile unconditionally.
# They depend on ImGui but NOT SDL2, so they work everywhere imgui is available.
target_sources(nova_tests PRIVATE
    tests/gui_tests.cpp
    src/gui/menu_renderer.cpp
    src/gui/notification.cpp
    src/gui/font_loader.cpp
)

# Component 5: GUI renderer tests (requires SDL2; Linux only).
if (NOVA_BUILD_SIM AND PKGCONFIG_FOUND AND NOT WIN32)
    pkg_check_modules(SDL2 QUIET sdl2)
    if (SDL2_FOUND)
        target_sources(nova_tests PRIVATE tests/sdl_renderer_tests.cpp)
    endif()
endif()

# Component 6: Standalone GUI demo binary (novedemo).
# Demonstrates the NovaMenu GUI layer with all item types, keyboard nav,
# and nested submenus. Completely separate from the production nova_menu target.
if (NOVA_BUILD_SIM AND PKGCONFIG_FOUND AND NOT WIN32)
    pkg_check_modules(SDL2 QUIET sdl2)
    if (SDL2_FOUND)
        find_package(OpenGL QUIET)
        set(IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/deps/imgui")

        add_executable(novedemo src/demo/main.cpp)
        target_include_directories(novedemo PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/include
            ${SDL2_INCLUDE_DIRS}
            ${IMGUI_DIR}
            ${IMGUI_DIR}/backends
        )
        target_compile_definitions(novedemo PRIVATE NOVA_SIM_GUI=1)
        target_sources(novedemo PRIVATE
            src/config/json_helper.cpp
            src/config/profile_manager.cpp
            src/config/config_manager.cpp
            src/gui/sdl_renderer.cpp
            src/gui/menu_renderer.cpp
            src/gui/notification.cpp
            src/gui/font_loader.cpp
            src/core/logger.cpp
            src/core/menu_manager.cpp
            src/input/input_manager.cpp
            src/input/keybindings.cpp
            ${IMGUI_DIR}/imgui.cpp
            ${IMGUI_DIR}/imgui_demo.cpp
            ${IMGUI_DIR}/imgui_draw.cpp
            ${IMGUI_DIR}/imgui_tables.cpp
            ${IMGUI_DIR}/imgui_widgets.cpp
            ${IMGUI_DIR}/backends/imgui_impl_sdl2.cpp
            ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
        )
        target_compile_options(novedemo PRIVATE -Wall -Wextra -Wpedantic)
        target_link_libraries(novedemo PRIVATE ${SDL2_LDFLAGS})
        if (OpenGL_FOUND)
            target_link_libraries(novedemo PRIVATE ${OPENGL_LIBRARIES})
            target_include_directories(novedemo PRIVATE ${OPENGL_INCLUDE_DIR})
        else()
            target_link_libraries(novedemo PRIVATE GL)
        endif()
        target_link_libraries(novedemo PRIVATE Threads::Threads)
        message(STATUS "novedemo: standalone GUI demo enabled")
    endif()
endif()

# ---------------------------------------------------------------------------
# Windows DLL target
# ---------------------------------------------------------------------------
if(WIN32)
    set(NOVA_DLL_SOURCES ${NOVA_SOURCES})
    list(APPEND NOVA_DLL_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/dllmain.cpp")
    list(FILTER NOVA_DLL_SOURCES EXCLUDE REGEX "src/main\\.cpp$")
    list(FILTER NOVA_DLL_SOURCES EXCLUDE REGEX "src/gui/sdl_renderer\\.cpp$")
    add_library(NovaMenu SHARED ${NOVA_DLL_SOURCES})
    target_compile_definitions(NovaMenu PRIVATE _WIN32_WINNT=0x0601 WIN32_LEAN_AND_MEAN NOVA_SIM_GUI=1 NOVA_HAS_SDL2=0)
    set(IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/deps/imgui")
    target_include_directories(NovaMenu PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include ${IMGUI_DIR} ${IMGUI_DIR}/backends)
    target_sources(NovaMenu PRIVATE
        ${IMGUI_DIR}/imgui.cpp ${IMGUI_DIR}/imgui_demo.cpp ${IMGUI_DIR}/imgui_draw.cpp
        ${IMGUI_DIR}/imgui_tables.cpp ${IMGUI_DIR}/imgui_widgets.cpp
        ${IMGUI_DIR}/backends/imgui_impl_dx12.cpp ${IMGUI_DIR}/backends/imgui_impl_win32.cpp
    )
    target_link_libraries(NovaMenu PRIVATE d3d12 dxgi dxguid d3dcompiler dwmapi shell32 ole32 uuid)

    if(MINGW)
    target_link_options(NovaMenu PRIVATE
        -static
        -static-libgcc
        -static-libstdc++
    )
endif()

   if (MSVC)
        target_compile_options(NovaMenu PRIVATE /W4 /permissive-)
    else()
        target_compile_options(NovaMenu PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endif()

enable_testing()
add_test(NAME nova_tests COMMAND nova_tests)
set_tests_properties(nova_tests PROPERTIES
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    ENVIRONMENT "LSAN_OPTIONS=suppressions=${CMAKE_SOURCE_DIR}/lsan.supp"
)
