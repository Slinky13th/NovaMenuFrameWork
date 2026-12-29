# NovaMenuFramework — Project Roadmap

## Overview

NovaMenuFramework is a modular C++17 framework for building a GTA V Story Mode mod menu. The project follows a clean architecture with no GTA-specific dependencies in core code, enabling independent development, testing, and demonstration.

**Platform:** Windows GTA V Story Mode (Win32/DirectX 11)  
**Dev target:** Linux/SDL2+OpenGL3 via `novedemo`  
**Display:** 3440x1440 ultrawide; menu at 2560x1180 centered (440,130)  
**Color identity:** Electric-blue palette (`col(r,g,b,a)` packs RGBA as `(ai<<24)|(bi<<16)|(gi<<8)|ri`)

---

## Completed Milestones

### Milestone 1: Foundation (complete)
- Logger (thread-safe singleton, console + file)
- CommandRegistry (named command lookup/execute)
- Menu model (Item/Toggle/IntRange/FloatRange/Choice/Submenu)
- MenuManager (navigation state machine)
- EventBus (typed pub/sub)
- Test harness with CTest integration
- **380 checks, 0 failures**

### Milestone 2: Modular Foundation (complete)
| # | Component | Status |
|---|-----------|--------|
| 1 | Module System | Complete — Module interface + ModuleRegistry, 57 tests |
| 2 | Application Lifecycle | Complete — init/shutdown/update/restart, 107 tests |
| 3 | Backend Interface | Complete — Backend base + SimBackend, 31 tests |
| 4 | Input Handling | Complete — InputManager with keybindings, collision rejection, multi-source, 512 tests |
| 5 | Dear ImGui GUI Prototype | Complete — SdlRenderer + MenuRenderer, dark theme, all item types, keyboard nav |

**Total: 787+ checks, 0 failures across all components.**

### Milestone 6 Phase 2: Script Thread Hook & Native Queue (complete)
| Component | Status |
|-----------|--------|
| Script-Thread Execution Queue | **Complete** — Thread-safe FIFO queue for script-thread native calls, 5 tests |
| Backend integration | **Complete** — GtaEnhancedFeatureBackend exposes enqueueScriptTask/drainScriptQueue |

**Total: 1,343+ checks, 0 failures across all components.**

### Milestone 3: Menu Functionality (complete)

| Component | Status |
|-----------|--------|
| JSON config save/load with validation & versioning | **Complete** |
| Profile management (create/switch/list/delete/save/load) | **Complete** |
| ConfigManager — unified config access with MenuState integration | **Complete** |
| Global search filtering across all menu items | **Complete** |
| Customizable keybinding profiles | **Complete** |
| Notification system (toast popups, queue, auto-dismiss) | **Complete** |
| UI scale adjustment | **Complete** |
| Theme customization | **Complete** |
| Reset-to-default for all controls | **Complete** |
| GUI integration — connect all features to MenuRenderer | **Complete** |

**Total: 787+ checks, 0 failures across all components.**

### Milestone 4: Modular Feature Framework (complete)
**Verification commit:** `9750f60`

#### Implemented Components

| Component | Status | Files |
|-----------|--------|-------|
| Feature base class | **Complete** | `include/nova/features/feature.hpp` |
| Feature categories | **Complete** | `include/nova/features/category.hpp` |
| Feature options | **Complete** | `include/nova/features/options.hpp` |
| Feature registry | **Complete** | `include/nova/features/feature_registry.hpp` |
| Feature factory | **Complete** | `include/nova/features/feature_factory.hpp`, `src/features/feature_factory.cpp` |
| Sim feature backend | **Complete** | `include/nova/features/sim_backend.hpp`, `src/features/sim_backend.cpp` |
| Self features | **Complete** | `include/nova/features/self_features.hpp` (4 features) |
| Vehicle features | **Complete** | `include/nova/features/vehicle_features.hpp` (4 features) |
| Weapon features | **Complete** | `include/nova/features/weapon_features.hpp` (4 features) |
| World features | **Complete** | `include/nova/features/world_features.hpp` (4 features) |
| Teleport features | **Complete** | `include/nova/features/teleport_features.hpp` (3 features) |
| Protections features | **Complete** | `include/nova/features/protection_features.hpp` (4 features) |
| GUI integration | **Complete** | `src/main.cpp` (feature-to-menu wiring) |

#### Registered Features (23 total, 6 categories)

| Category | Features | Count |
|----------|----------|-------|
| Self | GodMode, NeverWanted, SuperSpeed, SuperJump | 4 |
| Vehicle | VehicleSpeed, VehicleDamage, VehicleJump, VehicleFly | 4 |
| Weapons | WeaponDamage, NoReload, RapidFire, WeaponRange | 4 |
| World | WorldTime, WorldWeather, WorldGravity, WorldFog | 4 |
| Teleport | TeleportLocation, TeleportCoords, TeleportHistory | 3 |
| Protections | AntiKillCam, AntiTroll, FeatureMonitor, ConfigValidation | 4 |
| Recovery | _(none)_ | 0 |

#### Verification Results (commit `9750f60`)
- **Build:** Clean, zero errors, all 3 targets (`novedemo`, `nova_menu`, `nova_tests`)
- **Tests:** 1090/0 pass rate across 10+ consecutive runs (stable)
- **CTest:** 100% pass rate
- **ASAN:** Clean — ~4709 bytes external (dbus/NVIDIA), no app-level leaks
- **End-to-end:** `novedemo` 176 frames clean (no errors/warnings), `nova_menu` 10 ticks clean
- **Regression:** M1–M3 no regressions
- **GUI:** All 23 features registered and visible in GUI demo
- **Warnings:** 5 pre-existing warnings (unused param/variable, sign-compare in menu_renderer)

---

### Milestone 5: Advanced Features and Framework Completion (planned)

Focus: Framework quality improvements — **no new game-specific features**. Cross-platform readiness (Linux + Windows).

#### Goal
Solidify the framework so it is ready for GTA V integration: feature dependency resolution, GUI polish, config reliability, diagnostics infrastructure, expanded test coverage, documentation, and cross-platform/dx11 readiness.

#### Cross-Platform Requirements

NovaMenuFramework must support both **Linux** (current Omarchy dev env) and **Windows** (target GTA V platform).

##### 5.0 Cross-Platform Foundation
- Platform abstraction layer (`nova/core/platform.hpp`): OS detection, filesystem paths, window hints
- Renderer abstraction (`nova/gui/renderer.hpp`): abstract interface for draw operations, separate SDL/OpenGL and Win32/DX11 backends
- CMake multi-platform: MSVC/Visual Studio + GCC/Clang support, optional DX11 backend via `NOVA_RENDERER_DX11`
- Filesystem abstraction: `std::filesystem` for portability (no `mkdir`, `stat` directly in headers)
- Platform-specific init: `Platform::init()` abstracts OS-specific bootstrapping
- Preserve OpenGL as default Linux backend; DX11 behind `#ifdef` + CMake option
- Font loading portability: replace `/proc/self/exe` with `std::filesystem::current_path()` or platform-native approach

**Audit findings (Linux-specific code locations):**
- `src/config/profile_manager.cpp` — `#ifdef _WIN32` for mkdir (uses `sys/stat.h` on Linux)
- `src/config/config_manager.cpp` — `#include <sys/stat.h>` + `mkdir()`
- `src/core/logger.cpp` — `#ifdef _WIN32` path logic
- `include/nova/gui/font_loader.hpp` — mentions `/proc/self/exe` in comment
- `CMakeLists.txt` — MSVC vs GCC compile flags (already correct)
- `src/gui/sdl_renderer.cpp` — SDL2+OpenGL (Linux dev; DX11 planned)

**Implementation:**
- Create `include/nova/core/platform.hpp` with:
  - `Platform::os() → OS::Linux / Windows / macOS`
  - `Platform::configDir() → portable config path`
  - `Platform::executableDir() → portable exe path`
  - `Platform::createDirectories(path) → bool`
  - `Platform::fileExists(path) → bool`
- Create `include/nova/gui/renderer.hpp` abstract base class:
  - `beginFrame()`, `endFrame()`, `present()`
  - `drawText()`, `drawRect()`, `drawLine()`, `drawImage()`
  - `createDevice()`, `releaseDevice()`, `resize()`
  - `ImGui_Implxxx_Init()` / `ImGui_Implxxx_NewFrame()` bridge
- Update `CMakeLists.txt`: add `NOVA_RENDERER` option (default `OpenGL`), DX11 via `#ifdef`
- Replace `#include <sys/stat.h>` in config_manager.cpp with `std::filesystem::create_directories()`
- Add `#ifdef _WIN32` / `#else` guards for Windows-specific includes

##### 5.1 Feature Dependency System
- Track feature dependencies (e.g., VehicleFly requires VehicleSpeed ≥ 2.0)
- `FeatureDependency` struct: dependent feature ID, condition (min/max option value, other feature must be enabled)
- `FeatureRegistry::resolveDeps()` — auto-enable/disable dependent features
- Config-aware: persist dependency state alongside feature state
- GUI notification when auto-enabled/disabled by dependencies

##### 5.2 GUI Polish
- Category badges on menu items (color-coded by category)
- Feature description tooltips on hover
- Confirmation dialogs for destructive actions (e.g., "Reset All Features")
- Keyboard shortcut hints on menu items (e.g., "F5" on toggle items)
- Persistent sidebar state (expanded/collapsed categories)
- Feature count per category in sidebar

##### 5.3 Config Reliability
- Feature config validation: detect corrupted/missing config entries, auto-recover
- Config migration: handle schema version changes (e.g., v1 → v2)
- Per-feature config keys: each feature gets its own config sub-key for isolation
- Config backup: auto-save `.bak` before migration
- Config import/export: JSON export of all feature states

##### 5.4 Diagnostics Infrastructure
- Feature execution stats collection (enabled via FeatureMonitor)
- Per-feature execution time tracking (nanosecond precision)
- Error rate reporting per feature
- `SimFeatureBackend::getStats()` — aggregated stats interface
- Configurable log level for feature execution (`DEBUG` → log every tick, `INFO` → log errors only, `ERROR` → errors + warnings)
- Feature dependency graph visualization (ASCII output for logging)

##### 5.5 Test Expansion
- Feature dependency tests (auto-enable/disable, invalid deps, circular deps)
- Feature execution stats tests
- Config migration tests (v1 → v2 schema)
- Feature config validation tests (missing fields, corrupted values)
- GUI integration tests (menu rendering with features)
- Feature monitor dashboard tests
- Config backup/restore tests
- Cross-platform tests (platform abstraction layer)

##### 5.6 Documentation
- Feature API documentation (Doxygen or markdown)
- Config schema documentation
- Developer guide: adding new features
- Adding new features: feature registration, option types, execute() contract
- Feature option best practices (bounds, default values)
- Dependency declaration patterns
- Integration guide: wiring a new backend to the feature system
- Migration guide: upgrading from older config schemas
- Cross-platform guide: Linux vs Windows build configuration
- DX11 renderer guide: initialization, lifecycle, device recreation

#### Requirements
- Zero new game-specific features (all work on existing framework)
- All 23 existing features remain unchanged in behavior
- Backward compatible: existing configs load without migration
- Feature dependency resolution is non-blocking (configurable timeout)
- Diagnostics overhead ≤ 5% frame time at debug level

---

### Milestone 6: Online GTA V Integration and Final QA (in progress)

#### Phase 1: Online Framework Additions (complete)

##### Implemented Components

| Component | Status | Files |
|-----------|--------|-------|
| Online state tracking | **Complete** — `include/nova/features/online_state.hpp` |
| FeatureCategory::Online enum value | **Complete** — Added to `category.hpp` |
| OnlineCompatibility metadata | **Complete** — Added to `feature.hpp` with virtual accessor (defaults `OnlineSafe`) |
| Online features (5) | **Complete** — `include/nova/features/online_features.hpp` |

##### Registered Online Features (5 total, 1 category)

| Category | Features | Count |
|----------|----------|-------|
| Online | JoinPlayer, InvitePlayer, TeleportToPlayer, PlayerStats, SessionInfo | 5 |

**Updated totals: 28 features across 7 categories.**

##### Verification Results
- **Build:** Clean, zero errors, all targets compile with new headers
- **Tests:** 1,338/0 pass rate maintained (existing tests unchanged)
- **Online features follow simulation patterns** — consistent with existing SimBackend features

#### Phase 2: GTA V Game State Interface (complete)

Focus: Thread-safe script-thread native call queue for GTA V integration.

##### Implemented Components

###### 6.1 Script-Thread Execution Queue
- `ScriptQueue` class: thread-safe FIFO queue using `std::mutex` + `std::condition_variable`
- `enqueue(std::function<void()> task)`: submits a task for script-thread execution
- `drain()`: executes all pending tasks in FIFO order, catching/logging exceptions per-task
- `pendingCount()`: returns current queue depth (thread-safe read)
- `clear()`: removes all pending tasks without execution

###### 6.2 Backend Integration
- `GtaEnhancedFeatureBackend::enqueueScriptTask()`: submits tasks to script thread queue
- `GtaEnhancedFeatureBackend::drainScriptQueue()`: drains queue in game tick loop
- Exception isolation: task failures logged but do not block queue drain

##### Verification Results
- **Build:** Clean, zero errors, all targets compile (`novedemo`, `nova_menu`, `nova_tests`)
- **Tests:** 1,343/0 pass rate maintained; +5 script_queue unit tests (FIFO order, multi-producer safety, exception isolation, drain clearing, clear empties queue)
- **Cross-platform:** Both native Linux and Windows cross-compilation (`build_win64/`) verified

#### Phase 3: Real Backend & Feature Wiring (planned)

Focus: GTA V game integration for both Story Mode and Online, feature backend wiring, and final QA.

##### 3.1 GTA V Game State Interface
- `GameState` struct: player position, velocity, health, armor, money, vehicle, weapon, wanted level, weather, time of day
- `GameStateReader` abstract interface: read game state into `GameState`
- `GameStateWriter` abstract interface: write game state from `GameState`
- Thread-safe: reads/writes synchronized with game tick (not frame)
- Delta-time aware: features receive accurate simulation time
- Snapshot isolation: reads are consistent within a single frame

##### 3.2 Real Backend (GtaBackend)
- `GtaBackend` subclasses `Backend` (Milestone 2)
- DirectX 11 overlay rendering (ImGui via ImGui-SFML or direct DirectX integration)
- Process attachment: inject into GTA V process via `CreateRemoteThread` or similar
- Script Hook V integration: access game functions via script hook
- Memory reader/writer: read/write game memory for state updates
- Input passthrough: forward player input to game while menu is open
- Detour hooks: intercept game functions for feature effects

##### 3.3 Story Mode Feature Backend Wiring
- Map existing SimFeatureBackend logic to real game state
- God Mode: set player health/armor invincibility flags
- Super Speed: multiply player movement vector
- Vehicle Speed: modify vehicle velocity magnitude
- Weapon Damage: modify damage multiplier in game memory
- World Time: set game time via Script Hook V
- World Weather: set weather type via Script Hook V
- Teleport: set player position coordinates
- NeverWanted: clear wanted stars
- Feature options: apply sliders/scale factors to game values

##### 3.4 Online Mode Support (Unauthorized)
- Anti-cheat awareness: detect EAC/ BattlEye status
- Stealth mode: minimize detectable state changes
- Hook-based: use Script Hook V for online-compatible changes
- Position verification: prevent teleport validation kicks
- Speed cap: default speed multiplier ≤ 3.0x to avoid detection
- Feature whitelist: Online-safe features vs. Online-risk features
- Anti-cheat: basic anti-cheat hook (optional, for Story Mode only)

##### 3.5 Safety and Compatibility
- Feature conflict detection: incompatible features warn before enabling together
- Feature compatibility matrix: document which features work in Online vs. Story Mode
- Graceful degradation: features degrade to simulation if game state unavailable
- Fallback mode: if game backend fails, fall back to SimBackend
- Crash recovery: detect game crashes, reset to safe state
- Config validation on startup: warn about unsupported feature combinations

##### 3.6 Final QA
- Story Mode testing: all 23 features in all supported scenarios
- Online Mode testing: all 23 features in Online (where applicable)
- Regression testing: 1343/0 tests pass rate maintained
- Performance testing: ≤ 1% FPS impact with all features enabled
- Stability testing: 1+ hour continuous run without crashes
- Memory testing: no leaks with ASAN, ≤ 50MB additional memory overhead
- Compatibility testing: multiple Script Hook V versions
- Config migration testing: v1 → v2 → vN schemas
- GUI testing: all menu interactions on multiple monitor resolutions

#### Requirements
- All existing SimFeatureBackend features maintain identical behavior
- Real backend is swap-able: `Backend` interface unchanged
- Story Mode: full feature support
- Online Mode: ≥ 18 of 23 features functional
- Feature execution time: ≤ 1ms per feature per tick
- Total feature overhead: ≤ 1% FPS impact
- All 23 features documented for Online compatibility
- No game-specific types leak into feature headers
- Config schema migration backward compatible

---

## Architecture Diagram

```
Application
├── ModuleRegistry
│   ├── InputManager (keybinding profiles, persistence)
│   └── SimBackend (event pump)
├── ConfigManager
│   ├── ProfileManager (profiles list)
│   └── JsonHelper (parsing/writing)
├── FeatureRegistry ← Milestone 4 (complete)
│   ├── registerAllFeatures() — 23 features, 6 categories
│   ├── Lifecycle: init → execute → shutdown (per feature)
│   ├── Feature dependencies — Milestone 5 (planned)
│   ├── Feature config: per-feature keys, validation, migration
│   └── Categories:
│       ├── Self (4 features)
│       ├── Vehicle (4 features)
│       ├── Weapons (4 features)
│       ├── World (4 features)
│       ├── Teleport (3 features)
│       ├── Protections (4 features)
│       └── Recovery (0 features — not implemented)
├── SimFeatureBackend ← Milestone 4 (complete)
│   ├── executeFrame() — per-frame feature execution
│   ├── executeFeature() — single feature execution with stats
│   └── Execution stats: timing, success/error reporting
├── NotificationManager (toast popups) — Milestone 3 (complete)
├── MenuManager + MenuRenderer — Milestones 3+4 (complete)
│   ├── Global search
│   ├── UI scale
│   ├── Theme customization
│   ├── Category sidebar with feature counts — Milestone 5 (planned)
│   └── Feature tooltips — Milestone 5 (planned)
└── GtaBackend ← Milestone 6 (planned)
    ├── DirectX 11 overlay
    ├── Script Hook V integration
    ├── Memory reader/writer
    └── Input passthrough
```

---

## Build & Test

### Development build (Linux/SDL2+OpenGL3)
```sh
# Configure and build all targets
cmake -S . -B build
cmake --build build -j2

# Run unit tests
./build/nova_tests

# Run via CTest
ctest --test-dir build --output-on-failure

# Visual GUI demo (NOVA_SIM_GUI)
cmake -S . -B build -DNOVA_SIM_GUI=ON
cmake --build build -j2
./build/novedemo
```

### GTA V Story Mode build (Windows/DirectX 11)
```sh
# Configure for GTA V (requires Script Hook V)
cmake -S . -B build-gta -DCMAKE_TOOLCHAIN_FILE=cmake/Windows.cmake
cmake --build build-gta -j2

# Run in GTA V directory
cd GTA_V_root
./build-gta/nova_menu
```

---

## Known Limitations

1. **No Recovery features implemented** — The Recovery category (heal, respawn, revive) has no features yet. Only placeholder slots exist in the framework.
2. **No GTA V integration** — All features run in simulation mode. Real game state is not accessed.
3. **No Online Mode support** — Features are Story Mode only. Online anti-cheat awareness is planned for Milestone 6.
4. **Feature dependencies implemented** — `FeatureRegistry::resolveDeps()` handles prerequisite resolution. Features declare prerequisites via the registry (Phase 5).
5. **Config migration implemented** — Config schema versioning with save/load cycle tested; old config formats auto-migrated via version check (Phase 5 Fix 4).
6. **Feature diagnostics — stats collection exists** — Execution stats are collected in `SimBackend::getStats()` but no aggregated reporting or GUI visualization yet.
7. **~4709 bytes ASAN external leaks** — dbus/NVIDIA driver allocations, not app-level.
8. **5 pre-existing compiler warnings** — Unused param/variable warnings, sign-compare in menu_renderer.
9. **TeleportHistory uses std::vector** — Not persisted across sessions. Planned for Milestone 5.

---

## Git Checkpoints

| Milestone | Commit | Description |
|-----------|--------|-------------|
| M1 | — | Foundation (Logger, CommandRegistry, Menu, MenuManager, EventBus) |
| M2 | — | Modular Foundation (Module System, Application Lifecycle, Backend, Input, GUI) |
| M3 | — | Menu Functionality (Config, Profiles, Search, Notifications, Keybindings) |
| M4 | `9750f60` | Feature Framework (23 features, 6 categories, GUI integration) |
| M5 | — | Advanced Features and Framework Completion (planned) |
| M6 | _(in progress)_ | Online GTA V Integration and Final QA — Phase 1 complete (online framework additions: OnlineState, Category::Online, OnlineCompatibility metadata, 5 online features) |

---

## Development Rules

1. Work in small, independently testable tasks.
2. Inspect existing code before modifying it.
3. Preserve working functionality — no broad rewrites.
4. Add tests for every new core component.
5. Build and run tests after each component.
6. All changes remain uncommitted until user approval.
7. No GTA-specific integration until Milestone 6.
8. Use clearly labeled simulations for pre-integration development.
9. Update PROJECT_STATUS.md and PROJECT_ROADMAP.md after completion.
10. Milestone 5: Framework polish only — no new game features.
11. Milestone 6: Distinguish Story Mode (official) and Online (unauthorized) support.

---

## Scope Restrictions

- C++17 only, no external dependencies beyond SDL2 + ImGui (GUI)
- Story Mode / offline only — no online features until Milestone 6
- No actual GTA V integration until Milestone 6
- Simulated features clearly labeled as simulations
- No process injection or memory manipulation before Milestone 6
- Feature categories: Self, Vehicle, Weapons, World, Teleport, Protections (Recovery planned)
