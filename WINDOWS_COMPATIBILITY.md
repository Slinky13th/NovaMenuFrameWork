# Windows Compatibility

This document tracks the current Windows (MSVC / MinGW) build and runtime state of the NovaMenuFramework.

## Platform Abstraction

The portable platform layer is in `include/nova/core/platform.hpp`. It provides:

- `NOVA_OS_WINDOWS` / `NO_OS_LINUX` compile-time OS detection macros.
- `nova::core::nativePath()` — converts forward-slash paths to backslashes on Windows.
- `nova::core::filesystem::exists()`, `create_directories()`, `copy_file()`, `remove()`, `move_file()` — wrappers around `std::filesystem` that propagate `std::error_code` (no exceptions).
- File-reading helpers that return `std::optional<std::string>`.

### Verified

- ✅ `std::filesystem` calls compile and link on C++17 with both GCC and MSVC.
- ✅ `localtime_s` (MSVC) / `localtime_r` (GCC) in `Logger` — Windows-portable.
- ✅ `platform::nativePath()` correctly converts path separators on Windows.
- ✅ `move_file()` checks the `std::error_code` return value of `std::filesystem::rename`.

## Rendering Backends

### OpenGL (Default — Linux/macOS)

- `nova::gui::SdlRenderer` (SDL2 + OpenGL3) is the production GUI backend.
- ✅ Compiles and runs on Linux with SDL2 + OpenGL.
- ✅ All 17 unit tests pass (see `tests/sdl_renderer_tests.cpp`).

### DirectX 11 (Windows — stub)

- `nova::gui::DX11Renderer` is **declared** in `include/nova/gui/renderer.hpp` but has **no implementation source file**.
- `NOVA_RENDERER_DX11` CMake compile definition enables the `DX11Renderer` class declaration (conditional in `renderer.hpp` line 175).
- `RendererRegistry::get_default_backend()` returns `DX11` when `NOVA_RENDERER_DX11` is defined, `OpenGL` otherwise.

**Status: Missing implementation.** To enable DX11:
1. Create `src/gui/dx11_renderer.cpp` implementing all `IRenderer` virtuals.
2. Wire `RendererRegistry::register_factory(RenderBackend::DX11, ...)` in a composition root.
3. Add `d3d11.lib` / `dxgi.lib` linking to CMake.

### Software Renderer (Fallback — stub)

- `RenderBackend::Software` enum variant exists in `renderer.hpp`.
- No implementation or factory registration exists.

## SDL Subsystem

- `SDL_Quit()` is called once in `SdlRenderer::destroy()`, which is only called on successful window creation.
- Double-destroy is idempotent (`if (!active_) return`).
- ✅ Tested and verified with 17 unit tests (create/destroy lifecycle, double-destroy, reuse).

## Dependencies

| Dependency        | Linux | Windows | Notes                         |
|-------------------|-------|---------|-------------------------------|
| SDL2              | ✅     | ✅       | pkg-config / vcpkg / NuGet    |
| Dear ImGui        | ✅     | ✅       | Header-only + imgui.cpp       |
| OpenGL (GL3)      | ✅     | ✅       | System library / Windows SDK  |
| std::filesystem   | ✅     | ✅       | C++17, CMake ≥3.16            |
| Lua (optional)    | ✅     | ✅       | Optional, falls back to stub  |
| DirectX 11        | ❌     | ✅       | Stub only — no .cpp source    |

## Build Commands (Windows)

### MSVC (Visual Studio 2022+)

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

### MinGW (MSYS2 / Cygwin)

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -G "MinGW Makefiles"
cmake --build build -j
ctest --test-dir build --output-on-failure
```

### DX11 Build (Windows)

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DNOVA_RENDERER_DX11=ON
cmake --build build -j
```

## Known Issues

| # | Issue | Severity | Platform | Status |
|---|-------|----------|----------|--------|
| 1 | DX11 renderer has no .cpp implementation | Medium | Windows | Needs `dx11_renderer.cpp` |
| 2 | `init(void*)` unused parameter warning | Low | All | Cosmetic — `window_handle` not used by SdlRenderer |
| 3 | `RendererRegistry::create_renderer` unused parameter warning | Low | All | `window_handle` passed but not used |
| 4 | `buildCategoryMenu` passes `nullptr` for menuMgr during setup | Low | All | Toggle actions guard with `if (mg)` |
| 5 | `buildDemoMenu()` declared but unused (non-GUI build) | Low | All | Tracked — cosmetic |

## Migration Notes

- `include/nova/gui/sdl_renderer.hpp` — `reset()` is now declared (not empty inline) and implemented in `sdl_renderer.cpp`.
- `include/nova/gui/renderer.hpp` — IRenderer interface is pure virtual; all backends must implement every method.
- Feature dependency resolution is integrated into `FeatureRegistry` — no external setup needed.
- Config migration uses `std::filesystem`, `.bak` backup, and auto-recover on init.
