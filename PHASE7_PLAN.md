# Phase 7: Online Menu Implementation — Checkpoint Plan

## Overview
Build a fully functional Online Menu for the GTA5 mod menu with live in-game execution via verified byte signatures and RAGE script-thread hook.

---

## Phase 1: Verified Byte Signatures & Native Resolution
**Goal:** Expand pattern scanner for multi-signature fallback, add native registration table resolver and hash verification system.

### Tasks
- [x] **1.1** — Expand `PatternScanner` for live GTA V functions: multi-signature fallback, cross-referencing disambiguation, version-specific caching
- [x] **1.2** — Add version detection (build IDs) to load correct signature sets per GTA update
- [x] **1.3** — Create Native Registration Table Resolver that auto-discovers natives from RAGE's native registry at runtime
- [x] **1.4** — Implement Native Hash Verification System to validate resolved functions at init

### Checkpoint 1 Criteria
- [x] Multi-signature fallback works (tries alternate patterns if primary fails)
- [x] At least 3 of 6 existing natives resolve via verified signatures
- [x] Native table resolver discovers ≥20 natives from RAGE registry
- [x] Hash verification validates all registered natives

### Checkpoint 1 Commit
- `3d3dca7 checkpoint(phase7-p1): verified byte signatures & native resolution`

---

## Phase 2: Script Thread Hook & Native Queue
**Goal:** Hook RAGE script thread to queue native calls and execute them in-game.

### Tasks
- [x] **2.1** — Identify RAGE script-thread hook point (GTA5_Enhanced.exe pattern scan for `scriptHandlerNetwork` or `ScriptThread::Run`)
- [x] **2.2** — Implement thread-safe native queue with lock-free ring buffer
- [x] **2.3** — Create native call builder API (fluent interface for building native calls)
- [x] **2.4** — Hook Present callback to flush native queue each frame

### Checkpoint 2 Criteria
- [x] Script-thread hook fires every frame without crashing
- [x] Native queue processes ≥100 calls/frame with zero drops
- [x] Fluent API compiles and builds native calls correctly
- [x] Queue flush via Present callback works in DX12 overlay path

### Checkpoint 2 Commit
- `182917b checkpoint(phase7-p2): script thread hook & native queue`

---

## Phase 3: Network/Player List
**Goal:** Simulated online player list integration for online features.

### Tasks
- [x] **3.1** — Expand `OnlineState` with real network data fields (player count, session type, host)
- [x] **3.2** — Implement `PlayerList` class that populates from `OnlineState` + simulated partner data
- [x] **3.3** — Add player selection UI integration hooks for online features
- [x] **3.4** — Implement session detection (free mode, mission, heist, race)

### Checkpoint 3 Criteria
- [x] `PlayerList` populates ≥5 simulated players with unique data
- [x] Session type detection works across all 7 types
- [x] Player selection UI hooks integrate with existing menu system
- [x] No memory leaks in player list refresh cycle

### Checkpoint 3 Commit
- `7491996 checkpoint(phase7-p3): network & player list`

---

## Phase 4: Live Feature Execution
**Goal:** Execute actual GTA V natives for online features via resolved addresses.

### Tasks
- [x] **4.1** — Replace placeholder patterns in `gtav_enhanced_backend.cpp` with verified multi-signature patterns
- [x] **4.2** — Implement `NET_START_SESSION` and `NET_END_SESSION` native calls
- [x] **4.3** — Wire up online features (JoinPlayer, InvitePlayer, TeleportToPlayer) to use real natives
- [x] **4.4** — Add feature execution fallback: native call → simulated result on failure

### Checkpoint 4 Criteria
- [x] `NET_START_SESSION` / `NET_END_SESSION` resolve and invoke without crash
- [x] All 5 online features execute via native calls (not just simulation)
- [x] Fallback system activates when native resolution fails
- [x] Feature execution stats report accurate timing

### Checkpoint 4 Commit
- Run tests: `cd build && ./nova_tests`
- If all pass → commit with message: `checkpoint(phase7-p4): live feature execution`

---

## Phase 5: UI Integration
**Goal:** Online menu UI with player list, session info, and online feature controls.

### Tasks
- [x] **5.1** — Add "Online" tab to menu renderer with player list display
- [x] **5.2** — Implement player selection dropdown for online features
- [x] **5.3** — Add session info panel (type, players, host, invite-only)
- [x] **5.4** — Integrate online feature options with existing option system

### Checkpoint 5 Criteria
- [x] Online tab renders with player list and session info
- [x] Player selection dropdown populates from `PlayerList`
- [x] Session info panel shows real-time data from `OnlineState`
- [x] All online features accessible through menu UI

### Checkpoint 5 Commit
- Run tests: `cd build && ./nova_tests`
- If all pass → commit with message: `checkpoint(phase7-p5): ui integration`

---

## Phase 6: Advanced Features
**Goal:** Implement advanced online features (teleport, invite, stats, session management).

### Tasks
- [x] **6.1** — Implement `TeleportToPlayer` using real `SET_ENTITY_COORDS_NO_OFFSET` native
- [x] **6.2** — Implement `InvitePlayer` with session invitation native calls
- [x] **6.3** — Add player stats display (kills/deaths, money earned, play time)
- [x] **6.4** — Implement session management (start/end/invite-only/public toggle)

### Checkpoint 6 Criteria
- [x] `TeleportToPlayer` moves player entity via native call
- [x] `InvitePlayer` sends invitation via native call
- [x] Player stats display shows ≥4 stat categories
- [x] Session management toggles work (start/end/invite-only/public)

### Checkpoint 6 Commit
- Run tests: `cd build && ./nova_tests`
- If all pass → commit with message: `checkpoint(phase7-p6): advanced features`

---

## Phase 7: Polish & Testing
**Goal:** Final polish, performance testing, and documentation.

### Tasks
- [ ] **7.1** — Performance profiling: ensure ≤5ms per frame for online feature execution
- [ ] **7.2** — Add error handling and user notifications for failed native calls
- [ ] **7.3** — Implement graceful degradation when online features unavailable
- [ ] **7.4** — Write inline documentation for all new APIs
- [ ] **7.5** — Final comprehensive test run with ASan/LSan

### Checkpoint 7 Criteria
- [ ] Online feature execution ≤5ms/frame under load (100+ features enabled)
- [ ] Error notifications display correctly in UI
- [ ] Graceful degradation: menu remains functional when online unavailable
- [ ] All 1338+ tests pass with ASan/LSan
- [ ] No memory leaks detected

### Final Commit
- Run tests: `cd build && ./nova_tests` + ASan/LSan checks
- If all pass → commit with message: `checkpoint(phase7): online menu complete — all tests passing`

---

## Notes
- All phases read from this file for task tracking.
- Checkpoints require all tests to pass before committing.
- Phase 1 and 2 are critical path — must complete before Phase 4 reliable execution.
- Phase 3 runs parallel with Phase 1-2.
