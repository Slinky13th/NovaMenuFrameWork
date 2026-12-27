# NovaMenuFramework — Project Status

## Milestone 1: Foundation (complete)

### Completed components
- **Logger** (`src/core/logger.cpp`, `include/nova/core/logger.hpp`) — thread-safe singleton with leveled logging to console and file. Fixed a bug where `init()` called `std::ofstream::open()` on an already-open stream, which latched `failbit` permanently and silently discarded all subsequent writes. `init()` now flushes/closes any open stream, clears the state, creates the parent directory, reopens in append mode, and sets `ready_` from `is_open() && good()`. Added a public `flush()` for deterministic test assertions.
- **CommandRegistry** (`include/nova/core/command_registry.hpp`) — named command lookup/execution with reject-duplicate registration.
- **Menu model** (`include/nova/core/menu.hpp`) — `Item` base plus `Toggle`, `IntRange`, `Choice`, `Submenu` (child ownership), dirty-marking, and action callbacks.
- **MenuManager** (`src/core/menu_manager.cpp`, `include/nova/core/menu_manager.hpp`) — navigation state machine over the submenu tree (up/down/left/right/accept, adjust, depth, change callbacks).
- **EventBus** (`include/nova/core/events.hpp`) — typed pub/sub event dispatch.
- **Types** (`include/nova/core/types.hpp`) — shared enums (`MenuItemType`, `LogLevel`, ...) and `Action`.
- **App target** (`src/main.cpp`, `nova_menu`) — sim backend by default, optional Lua scripting.
- **Test harness** (`tests/test_harness.hpp`, `tests/test_main.cpp`) — shared `CHECK` macro, single `main()`, aggregated pass/fail counters.
- **CTest integration** (`CMakeLists.txt`) — `nova_tests` executable target with `-Wall -Wextra -Wpedantic`, `enable_testing()` + `add_test`.

### Test status
- **185 checks, 0 failures** — verified via both direct binary run and CTest.
- `ctest --test-dir build`: `1/1 nova_tests ... Passed`.
- Coverage: command_registry, menu_item, menu_manager, event_bus, logger (init/reinit, append, levels, parent-dir creation).

### Build
```sh
cmake -S . -B build            # clean configure (C++17, no external deps)
cmake --build build -j2
ctest --test-dir build --output-on-failure
```

## Current architecture
```
include/nova/core/
  types.hpp            shared enums + Action
  logger.hpp           thread-safe logging (console + file)
  command_registry.hpp named command lookup/execute
  menu.hpp             Item/Toggle/IntRange/Choice/Submenu model
  menu_manager.hpp     navigation state machine
  events.hpp           typed pub/sub EventBus
src/
  main.cpp             app entry (nova_menu target)
  core/logger.cpp      logging implementation
  core/menu_manager.cpp navigation implementation
tests/
  test_harness.hpp     CHECK macro + counters
  test_main.cpp        single main(), aggregates all suites
  *_tests.cpp          per-component suites
```
All components are header-only except Logger and MenuManager. No third-party dependencies.

## Milestone 2 roadmap
- Input layer: keyboard/hook event capture mapped onto MenuManager directions (replace the sim backend).
- Rendering: backend abstraction over the menu tree (depth-indented text, then native overlay), driven by `MenuManager` change callbacks.
- Menu persistence: serialize/deserialize menu state (values of Toggle/IntRange/Choice) to disk via Logger-style file handling.
- Settings integration: bridge `CommandRegistry` commands to menu item actions so settings changes are executable from both console and menu.
- Expand test suite as each component lands; keep CTest green at every step.
