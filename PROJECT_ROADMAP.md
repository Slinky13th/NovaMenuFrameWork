# NovaMenuFramework — Project Roadmap

## Overview

NovaMenuFramework is a modular C++17 framework for building a GTA V Story Mode mod menu. The project follows a clean architecture with no GTA-specific dependencies in core code, enabling independent development, testing, and demonstration.

**Platform:** Windows GTA V Story Mode (Win32/DirectX 11)  
**Dev target:** Linux/SDL2+OpenGL3 via `novedemo`  
**Display:** 3440x1440 ultrawide; menu at 2560x1180 centered (440,130)  
**Color identity:** Electric-blue palette (`col(r,g,b,a)` packs RGBA as `(ai<<24)|(bi<<16)|(gi<<8)|ri`)

---

## Completed Milestones

### Milestone 1: Foundation
- Logger (thread-safe singleton, console + file)
- CommandRegistry (named command lookup/execute)
- Menu model (Item/Toggle/IntRange/FloatRange/Choice/Submenu)
- MenuManager (navigation state machine)
- EventBus (typed pub/sub)
- Test harness with CTest integration
- **380 checks, 0 failures**

### Milestone 2: Modular Foundation
| # | Component | Status |
|---|-----------|--------|
| 1 | Module System | Complete — Module interface + ModuleRegistry, 57 tests |
| 2 | Application Lifecycle | Complete — init/shutdown/update/restart, 107 tests |
| 3 | Backend Interface | Complete — Backend base + SimBackend, 31 tests |
| 4 | Input Handling | Complete — InputManager with keybindings, collision rejection, multi-source, 512 tests |
| 5 | Dear ImGui GUI Prototype | Complete — SdlRenderer + MenuRenderer, dark theme, all item types, keyboard nav |

**Total: 595+ checks, 0 failures across all components.**

---

### Milestone 3: Menu Functionality (in progress)

#### Goal
Add production-grade menu features: configuration persistence, profiles, search, keybindings, notifications, UI scaling, and theming.

| Phase | Feature | Status | Files |
|-------|---------|--------|-------|
| 1 | JSON config save/load with validation & versioning | TODO | `include/nova/config/json_helper.hpp`, `src/config/json_helper.cpp` |
| 2 | Profile management (create/switch/list/delete/save/load) | TODO | `include/nova/config/profile_manager.hpp`, `src/config/profile_manager.cpp` |
| 3 | ConfigManager — unified config access with MenuState integration | TODO | `include/nova/config/config_manager.hpp`, `src/config/config_manager.cpp` |
| 4 | Global search filtering across all menu items | TODO | (integrated into MenuRenderer) |
| 5 | Customizable keybinding profiles | TODO | (extends InputManager + ConfigManager) |
| 6 | Notification system (toast popups, queue, auto-dismiss) | TODO | `include/nova/gui/notification.hpp`, `src/gui/notification.cpp` |
| 7 | UI scale adjustment | TODO | (integrated into MenuRenderer) |
| 8 | Theme customization | TODO | (extends Theme + ConfigManager) |
| 9 | Reset-to-default for all controls | TODO | (extends MenuState) |
| 10 | GUI integration — connect all features to MenuRenderer | TODO | (update `menu_renderer.cpp`) |

#### Requirements
- Config handles missing/corrupted files gracefully with defaults
- Value validation before saving
- Config versioning for future schema migrations
- No crashes on any edge case
- Persistent toggle/slider/dropdown states across restarts
- All 10 original menu sections preserved (including Scripts, Settings, Console)

---

### Milestone 4: Modular Feature Framework (pending)

#### Goal
Implement a feature registry with categories, lifecycle management, and simulated offline features.

| Component | Description | Files |
|-----------|-------------|-------|
| Feature base class | Abstract `Feature` with unique ID, category, enable/disable, config key | `include/nova/features/feature.hpp` |
| Feature categories | Self, Vehicle, Weapons, World, Teleport, Recovery, Protections | `include/nova/features/categories.hpp` |
| Feature registry | Registration, lookup, lifecycle (init/update/shutdown), ordering | `include/nova/features/feature_registry.hpp` |
| Simulated features | Offline-only simulated features per category | `src/features/sim_*.cpp` |
| GUI integration | Connect feature framework to MenuRenderer | (update `menu_renderer.cpp`) |

#### Requirements
- Unique feature IDs with duplicate registration rejection
- Category-based filtering and grouping
- Lifecycle: init → update → shutdown (mirrors Module lifecycle)
- Feature-specific config keys
- Simulated features clearly labeled as such
- All 10 original menu sections preserved

---

### Milestone 5: GTA V Integration (future, not yet started)
- Game state detection and window handling
- DirectX 11 overlay rendering
- GTA-native data access (memory reading/writing)
- Process injection hooks
- Anti-cheat awareness for Story Mode only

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
├── FeatureRegistry
│   ├── Self features (invincible, super jump, etc.)
│   ├── Vehicle features
│   ├── Weapons features
│   ├── World features (time, weather, gravity)
│   ├── Teleport features (simulated)
│   ├── Recovery features (heal, respawn)
│   └── Protections features (anti-killcam, etc.)
├── NotificationManager (toast popups)
└── MenuManager + MenuRenderer
    ├── Global search
    ├── UI scale
    └── Theme customization
```

---

## Build & Test

```sh
# Build all targets
cmake -S . -B build && cmake --build build -j2

# Run unit tests
./build/nova_tests

# Run via CTest
ctest --test-dir build --output-on-failure

# Visual GUI demo
./build/novedemo
```

---

## Development Rules

1. Work in small, independently testable tasks.
2. Inspect existing code before modifying it.
3. Preserve working functionality — no broad rewrites.
4. Add tests for every new core component.
5. Build and run tests after each component.
6. All changes remain uncommitted until user approval.
7. No GTA-specific integration yet — use clearly labeled simulations.
8. Update PROJECT_STATUS.md and PROJECT_ROADMAP.md after completion.

---

## Scope Restrictions

- C++17 only, no external dependencies beyond SDL2 + ImGui (GUI)
- Story Mode / offline only — no online features
- No actual GTA V integration until Milestone 5
- Simulated features clearly labeled as simulations
- No process injection or memory manipulation in this phase
