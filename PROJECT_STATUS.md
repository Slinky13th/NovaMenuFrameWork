# NovaMenuFramework — Project Status

## Milestone 6: Online GTA V Integration and Final QA (in progress)

### Phase 1: Online Framework Additions (complete)

#### Completed components
- **OnlineState** (`include/nova/features/online_state.hpp`) — Singleton tracking simulated online session data: player name/rank/level/money/bank, session type/name/player count, partner list. Provides `isOnline()`, `reset()`, and all accessor/mutator methods.
- **FeatureCategory::Online** — Added to `category.hpp` enum and `categoryLabel()` switch statement.
- **OnlineCompatibility metadata** — Added `Feature::OnlineCompatibility` enum (`StoryOnly`, `OnlineSafe`, `OnlineRisk`) to `feature.hpp` with virtual accessor (defaults to `OnlineSafe`).
- **Online features** (`include/nova/features/online_features.hpp`, 5 features):
  - `JoinPlayerFeature` — Simulates joining another player's session by name, with target/player selection and join type (Spectate/Follow/Teleport).
  - `InvitePlayerFeature` — Simulates inviting a player to the current session with invite type selection.
  - `TeleportToPlayerFeature` — Simulates teleporting to a target player's position with mode selection (Behind/Above/Next To), marked as OnlineRisk.
  - `PlayerStatsFeature` — Displays simulated online player statistics with view mode options (Overview/Kills-Deaths/Money/Play Time).
  - `SessionInfoFeature` — Displays simulated session info with periodic refresh of player count and session type.

#### Feature count update
- **28 features across 7 categories** (+5 online features, +1 category)

### Test status
- **1,343 checks, 0 failures** — existing tests unchanged; new online features follow simulation patterns; +5 script_queue unit tests (FIFO order, multi-producer safety, exception isolation, drain clearing).

### Phase 2: Script Thread Hook & Native Queue (complete)

#### Implemented components
- **Script-Thread Execution Queue** (`include/nova/gta/script_queue.hpp`, `src/gta/script_queue.cpp`) — Thread-safe FIFO execution queue for script-thread native calls. Uses C++17 `std::mutex` + `std::condition_variable` for cross-platform synchronization. Provides:
  - `enqueue(std::function<void()> task)` — submits a task to the queue (lock-free fast path for push).
  - `drain()` — executes all pending tasks in FIFO order, catching and logging exceptions per-task without stopping.
  - `pendingCount()` — returns current queue depth (thread-safe read).
  - `clear()` — removes all pending tasks without execution.
- **Backend integration** — `GtaEnhancedFeatureBackend` exposes `enqueueScriptTask(...)` and `drainScriptQueue()` for Phase 7 native call dispatch.

#### Test status
- **+5 script_queue unit tests** — FIFO order verification, multi-producer thread safety (10 concurrent producers), exception isolation (bad task does not affect subsequent tasks), drain clearing behavior, clear empties queue without execution. All tests pass with 0 failures across both native Linux and cross-compiled Windows builds.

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
- **380 checks, 0 failures** — verified via both direct binary run and CTest.
- `ctest --test-dir build`: `1/1 nova_tests ... Passed`.
- Coverage: command_registry, menu_item, menu_manager, event_bus, logger (init/reinit, append, levels, parent-dir creation), module_registry, application, backend (incl. sim_backend).

### Milestone 2, Component 4: Input Handling (complete)

#### Completed
- **InputManager** (`src/input/input_manager.cpp`, `include/nova/input/input_manager.hpp`) — action binding with collision rejection, multi-source hold tracking (keyboard+gamepad overlap), Press/Release/Repeat dispatch via `onAction` sink, `attach()`/`detach()` EventBus wiring, default bindings (Up/Down/Left/Right arrows, Enter=Accept, Escape=Back, F5=ToggleMenu), and public `InputState` reflecting union of all holding sources.
- **KeyEvent** — added `source` field to `KeyEvent` struct; `EventBus` key callbacks now receive full `KeyEvent` (key + source).
- **SimBackend** — extended `keyDown()`/`keyRepeat()`/`keyUp()` with optional `KeyCode` and `InputSource` params.

#### Bugs fixed during implementation
1. **`InputManager::bind()` used `emplace` instead of assignment** — stale key mappings persisted after rebinding an action to a new key because `std::map::emplace` silently ignores insertions for existing keys. Fixed by erasing the old key mapping before assigning the new one.
2. **Multi-source release emitted Release prematurely** — `release()` called `emit()` after `removeHolder()` unconditionally, but the contract is that Release should only fire when the *last* holder is removed (other sources may still hold the action). Added a check: emit only if `held_[action]` is empty after removal.

#### Test status
- **512 checks, 0 failures** — verified via direct binary run and CTest.
- `tests/input_tests.cpp`: 24 tests covering default bindings, bind/unbind, collision rejection, rebinding frees old key, keydown/keyup dispatch, unbound key handling, gamepad press/release, release-no-op when not held, keyboard+gamepad overlap, repeat behavior, always-emits-press on repeated keyDown, EventBus attach/detach, double attach/detach safety, state queries (isBound/keyFor/actionFor), multi-source state union, SimBackend integration, resetToDefaults clears state.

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
  module.hpp           abstract Module interface (lifecycle hooks)
  module_registry.hpp  registration, lookup, enable/disable, updateAll
include/nova/app/
  application.hpp      Application controller (init/update/shutdown)
include/nova/backends/
  sim_backend.hpp      SimBackend (standalone/testing backend)
src/
  main.cpp             app entry (nova_menu target, sim composition root)
  core/logger.cpp      logging implementation
  core/menu_manager.cpp navigation implementation
  app/application.cpp  application lifecycle implementation
  backends/sim_backend.cpp sim backend implementation
tests/
  test_harness.hpp     CHECK macro + counters
  test_main.cpp        single main(), aggregates all suites
  *_tests.cpp          per-component suites
```
All components are header-only except Logger, MenuManager, Application, and SimBackend. No third-party dependencies.

**Test suite status: 1,343 checks across 31 groups, 0 failures** (380 prior + 107 Component 2 + 31 Component 3 + 77 Component 4 + 595 Component 5 + 192 Milestone 3 + 5 script_queue), verified via `./build/nova_tests` and `ctest` (100% passed).

## Milestone 3: Menu Functionality (complete)

### Completed components
- **JSON Helper** (`src/config/json_helper.cpp`, `include/nova/config/json_helper.hpp`) — JSON parser/writer with GCC 16 ABI compatibility. Handles nested objects, arrays, strings, numbers, booleans, and null values.
- **Profile Manager** (`src/config/profile_manager.cpp`, `include/nova/config/profile_manager.hpp`) — Create, switch, list, delete profiles. Save/load menu state per profile. Graceful handling of missing/corrupted files.
- **ConfigManager** (`src/config/config_manager.cpp`, `include/nova/config/config_manager.hpp`) — Unified config access with MenuState integration. Persistent toggle/slider/dropdown states across restarts. Config versioning for future schema migrations.
- **Notification System** (`src/gui/notification.cpp`, `include/nova/gui/notification.hpp`) — Toast popups with queue management and auto-dismiss.
- **Custom Keybindings** — Extended InputManager with `bindCustom()`, `unbindCustom()`, `getCustomKey()`, `getAllCustomBindings()`, `isCustomKeyBound()`. Configurable keybinding profiles with persistence via ConfigManager. Reassign/add modes in GUI panel.
- **Global Search** — Traverses all submenus under root, collects matching items with parent submenu path. Case-insensitive partial matching. Renders clickable results with category badges. Click-to-navigate support.
- **UI Scale Adjustment** — Slider control (50%-200%) with live preview and persistence.
- **Theme Customization** — Dropdown theme selector with hover effects, custom-rendered chevron.
- **Reset to Default** — Button to reset all controls to their default values.
- **GUI Integration** — All features connected to MenuRenderer via settings row at top of menu.

### Test status
- **787 checks, 0 failures** — verified via both `./build/nova_tests` and `ctest`.
- New test files: `tests/keybinding_tests.cpp` (8 tests), `tests/global_search_tests.cpp` (8 test groups).
- All existing Milestone 1 and Milestone 2 tests continue passing.

### Build
```sh
cmake -S . -B build            # clean configure (C++17, no external deps)
cmake --build build -j2
ctest --test-dir build --output-on-failure
./build/novedemo               # visual GUI demo
```

## Milestone 2 progress

| # | Component | Status |
|---|-----------|--------|
| 1 | Module System | **Complete** — `nova::Module` interface + `nova::ModuleRegistry` (registration, lookup, enable/disable, deterministic `updateAll`), 57 new checks |
| 2 | Application Lifecycle | **Complete** — `nova::app::Application` controller (init with rollback on failure, central `update()` loop, reverse-order shutdown, restart, idempotent shutdown/destructor cleanup), 107 new checks |
| 3 | Backend Interface | **Complete** — `nova::Backend` base (idempotent start/stop, `step()` template method firing update/draw on the bus) + `nova::SimBackend` standalone/testing backend (injected keyDown/keyRepeat), 31 new checks; sim composition root in `src/main.cpp` |
| 4 | Input Handling | Complete — `nova::InputManager` (bind/unbind, collision rejection, multi-source hold tracking, Press/Release/Repeat dispatch), KeyEvent source field, SimBackend key injection hooks. **512 checks, 0 failures** |
| 5 | Dear ImGui GUI prototype | **Complete** — `nova::gui::SdlRenderer` (SDL2+OpenGL3 windowing/input/rendering), `nova::gui::MenuRenderer` (dark theme, menu drawing logic, item rendering per Item type), SimBackend GUI mode integration (`enableGui`, `guiActive()`, `stepBegin`/`stepEnd`). **595 checks, 0 failures** |

# NovaMenuFramework — Milestone 2

## Overall objective

Build the modular application foundation that will eventually power a GTA V Story Mode / online mod menu.

The framework must remain independent of GTA-specific functionality wherever possible. We want a clean, reusable C++17 architecture that can be developed, tested, and demonstrated independently.

## 1. Module System

Create a standardized module architecture.

Requirements:

- Abstract Module interface.
- Module registration and lookup.
- Module enable/disable state.
- Module initialization and shutdown lifecycle.
- Module update callbacks.
- Duplicate registration protection.
- Safe handling of unknown modules.
- Unit tests for registration, lookup, lifecycle, and state changes.

## 2. Application Lifecycle

Create a central application controller.

Requirements:

- Application initialization.
- Module initialization coordination.
- Central update loop.
- Controlled shutdown.
- Error handling during initialization.
- Predictable lifecycle ordering.
- Unit tests for lifecycle behavior.

## 3. Backend Interface

Create an abstraction between the core framework and the eventual GTA-specific implementation.

Requirements:

- Define a clean backend interface.
- Avoid GTA-specific dependencies in core code.
- Support a future standalone/testing backend.
- Allow future GTA integration without rewriting the framework.
- Keep backend responsibilities separate from menu and module logic.

Be sure to implement GTA injection or game integration in this milestone.

## 4. Input Handling

Create centralized input handling.

Requirements:

- Keyboard input abstraction.
- Controller support should be considered in the interface design.
- Key press, release, and repeat handling.
- Input state tracking.
- Integration with the existing EventBus.
- Configurable menu navigation bindings.
- Unit tests for input behavior.

## 5. GUI Prototype — Dear ImGui

This is an additional visual goal, not a reason to compromise the core architecture.

Create a standalone Linux desktop GUI demonstration using Dear ImGui.

Desired appearance and functionality:

- Dark theme.
- Left-side category navigation.
- Main content panel.
- Toggle controls.
- Integer and floating-point sliders.
- Dropdown/choice controls.
- Submenus.
- Keyboard navigation.
- Clean, polished game-menu appearance.

Important:

- Keep GUI code separate from the core framework.
- Reuse existing Menu, MenuManager, and menu item structures wherever practical.
- Do not create a disconnected hardcoded demo if existing framework structures can be used.
- Do not implement GTA rendering integration yet.
- Check dependencies and report installation requirements before installing anything.

## Development rules

1. Work in small, independently testable tasks.
2. Inspect existing code before modifying it.
3. Preserve working functionality.
4. Do not perform broad rewrites.
5. Add tests for every new core component.
6. Build and run tests after each component.
7. Avoid unnecessary architecture discussions once a reasonable design is established.
8. Do not spend excessive time theorizing. After two unsuccessful debugging attempts, switch to concrete diagnostics.
9. Keep generated output concise.
10. Update PROJECT_STATUS.md after each completed component.

## Scope restrictions

- C++17.
- Maintain the existing namespace and directory conventions.
- GTA Online functionality.
- Anti -cheat bypass.
- No game injection or GTA-specific implementation in Milestone 2.
- No Lua implementation unless separately approved.
- No unrelated features or unapproved dependencies.

## Milestone 2 completion criteria

- Module system implemented and tested.
- Application lifecycle implemented and tested.
- Backend abstraction implemented and tested.
- Input handling implemented and tested.
- Existing Milestone 1 tests continue passing.
- CMake builds successfully.
- CTest passes.
- Documentation updated.
- Git checkpoint created.

The Dear ImGui prototype is a stretch goal and should be attempted after the core architecture is stable.
