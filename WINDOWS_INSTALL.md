# NovaMenu — Windows Installation & Testing Guide (GTA V Enhanced)

## 1. Files to Copy from Linux (`build_win64/`) to Windows
You only need **one file** to run the mod menu in GTA V Enhanced:

- **Source (Linux):** `/home/slinky/gta5_mod_menu/build_win64/libNovaMenu.dll`
- **Destination (Windows):** Any folder on your Windows PC, such as:
  `C:\NovaMenu\libNovaMenu.dll`

*(Note: `libNovaMenu.dll` is compiled with static MinGW runtimes (`-static-libgcc`, `-static-libstdc++`, `-lwinpthread`), so you do **not** need to copy any extra `.dll` runtime files.)*

### Optional: Custom Fonts (If Used)
If you add custom `.ttf` fonts later, place them in a `fonts\` subfolder next to the DLL (`C:\NovaMenu\fonts\`). `platform.hpp` resolves paths relative to `GetModuleFileNameW()`.

### Auto-Created Config & Log Directory on Windows
When `libNovaMenu.dll` is injected for the first time, it automatically creates:
- **Path:** `%APPDATA%\NovaMenu\` (typically `C:\Users\<YourUsername>\AppData\Roaming\NovaMenu\`)
- **Files created inside:**
  - `novamenu_dx12.log` (attach and pattern-scan diagnostics)
  - `initialized` (first-run marker)
  - Config profiles and saved settings JSON files

---

## 2. Prepare GTA V Enhanced (Disable BattlEye for Story Mode)
GTA V Enhanced (`GTA5_Enhanced.exe`) ships with BattlEye enabled by default, which blocks standard DLL injection. For **Story Mode / Single-Player** testing:

1. Open the **Rockstar Games Launcher**.
2. Go to **Settings** -> select **Grand Theft Auto V Enhanced** (or General settings).
3. Uncheck **Enable BattlEye** (or add `-nobattleye` to the launch arguments).
4. Launch **GTA V Enhanced** and load into **Story Mode** (do not go into GTA Online).

---

## 3. How to Inject `libNovaMenu.dll`
1. Wait until you are fully loaded into **Story Mode** (standing in-game, past the loading screens).
2. Open your preferred x64 Windows DLL injector (such as **Xenos**, **Process Hacker / System Informer**, or **Extreme Injector**).
3. Select target process: **`GTA5_Enhanced.exe`** (64-bit).
4. Select DLL: **`C:\NovaMenu\libNovaMenu.dll`**.
5. Keep injection method on standard **`LoadLibraryA` / `LoadLibraryW`** (do **not** use manual map without TLS/CRT initialization, as `DllMain` uses `CreateThread` and C++ static globals).
6. Click **Inject**.

---

## 4. Controls & Ejecting Cleanly
- **`INSERT`:** Toggle the **NovaMenu** DX12 overlay open/closed (blocks game mouse/keyboard pass-through while open).
- **`END`:** Cleanly unhook DX12 `Present` / `ExecuteCommandLists` and `WndProc`, free resources, and eject `libNovaMenu.dll` (`FreeLibraryAndExitThread`) without closing the game.

---

## 5. Troubleshooting
- **Nothing appears on screen after injecting:**
  1. Check `%APPDATA%\NovaMenu\novamenu_dx12.log` to confirm `NovaMenu attached to GTA5_Enhanced.exe` was written.
  2. Confirm **GTA V Enhanced** is running in **DirectX 12** mode (default for `GTA5_Enhanced.exe`).
  3. Confirm **BattlEye** is disabled in the Rockstar Games Launcher.
- **Injector reports "Access Denied" or fails to inject:**
  - Run your DLL injector **as Administrator** and verify BattlEye is disabled before launching the game.
