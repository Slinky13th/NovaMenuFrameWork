cmake_minimum_required(VERSION 3.16)
project(NovaMenuFramework VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(NOVA_BUILD_SIM "Build desktop simulation frontend" ON)

file(GLOB_RECURSE NOVA_SOURCES
    "src/*.cpp"
)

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
endif()

# pthreads for std::thread on Linux
find_package(Threads REQUIRED)
target_link_libraries(nova_menu PRIVATE Threads::Threads)

# Unit tests
add_executable(nova_tests tests/test_main.cpp tests/command_registry_tests.cpp tests/menu_item_tests.cpp tests/menu_manager_tests.cpp tests/event_bus_tests.cpp tests/logger_tests.cpp tests/module_tests.cpp tests/application_tests.cpp tests/backend_tests.cpp tests/input_tests.cpp src/core/menu_manager.cpp src/core/logger.cpp src/app/application.cpp src/backends/sim_backend.cpp src/input/input_manager.cpp)
target_include_directories(nova_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
if (MSVC)
    target_compile_options(nova_tests PRIVATE /W4 /permissive-)
else()
    target_compile_options(nova_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
target_link_libraries(nova_tests PRIVATE Threads::Threads)

enable_testing()
add_test(NAME nova_tests COMMAND nova_tests)
