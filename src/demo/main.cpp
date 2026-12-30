// src/demo/main.cpp
//
// NovaMenuFramework — Standalone GUI Demo
//
// A self-contained demonstration of the NovaMenu GUI layer, built on top of:
//   - SdlRenderer (SDL2 + OpenGL3 windowing)
//   - MenuRenderer (ImGui overlay bridging Menu/MenuManager to widgets)
//   - InputManager (keyboard navigation with action binding)
//
// This binary is completely independent from the production nova_menu target.
// It reuses only the GUI library sources (sdl_renderer.cpp, menu_renderer.cpp)
// and core headers — no framework lifecycle or module system is required.
//
// Controls:
//   F5        Toggle menu visibility
//   Up/Down   Navigate items
//   Left      Go back to parent category
//   Right     Enter submenu / expand
//   Enter     Activate item (toggle, select choice)
//   Escape    Close menu
//   Mouse     Click buttons, drag sliders, pick combo

#include <SDL.h>
#include <SDL_opengl.h>
#include "imgui.h"
#include "imgui_impl_sdl2.h"
#include "imgui_impl_opengl3.h"

#include "nova/gui/sdl_renderer.hpp"
#include "nova/gui/menu_renderer.hpp"
#include "nova/gui/font_loader.hpp"
#include "nova/core/menu.hpp"
#include "nova/core/menu_manager.hpp"
#include "nova/core/types.hpp"
#include "nova/input/input_manager.hpp"
#include "nova/features/online_state.hpp"
#include "nova/features/player_list.hpp"
#include "nova/features/vehicle_features.hpp"

// ---------------------------------------------------------------------------
// Demo menu tree builder — all item types exercised.
// ---------------------------------------------------------------------------

static nova::Submenu* buildDemoMenu() {
    auto* root = new nova::Submenu("Nova Menu");

    // --- Gameplay category ---
    auto* gameplay = new nova::Submenu("Gameplay");
    auto* invincible  = gameplay->add<nova::Toggle>("Invincible", false);
    (void)invincible;
    auto* superJump   = gameplay->add<nova::Toggle>("Super Jump", false);
    (void)superJump;
    auto* noclip      = gameplay->add<nova::Toggle>("No Clip", false);
    (void)noclip;
    auto* speedMod    = gameplay->add<nova::IntRange>("Speed Modifier", 1, 10, 5);
    (void)speedMod;
    root->addRaw(gameplay);

    // --- Weapons category with nested submenu ---
    auto* weapons     = new nova::Submenu("Weapons");
    auto* weaponMode  = weapons->add<nova::Choice>("Weapon Mode",
        std::vector<std::string>{"Normal", "Rapid Fire", "Explosive", "Infinite Ammo"});
    (void)weaponMode;
    auto* ammoCount   = weapons->add<nova::IntRange>("Ammo Count", 10, 9999, 500);
    (void)ammoCount;

    // Nested submenu: Vehicle Weapons
    auto* vehicleWeapons = new nova::Submenu("Vehicle Weapons");
    auto* rocketMode   = vehicleWeapons->add<nova::Choice>("Rocket Type",
        std::vector<std::string>{"Standard", "Homming", "Firework"});
    (void)rocketMode;
    auto* missileCount = vehicleWeapons->add<nova::IntRange>("Missile Count", 0, 100, 24);
    (void)missileCount;
    auto* turretOn     = vehicleWeapons->add<nova::Toggle>("Turret Enabled", false);
    (void)turretOn;
    weapons->addRaw(vehicleWeapons);

    root->addRaw(weapons);

    // --- World category ---
    auto* world       = new nova::Submenu("World");
    auto* timeOfDay   = world->add<nova::FloatRange>("Time of Day", 0.0f, 24.0f, 12.0f);
    (void)timeOfDay;
    auto* weather     = world->add<nova::Choice>("Weather",
        std::vector<std::string>{"Clear", "Rainy", "Foggy", "Snowy", "Blizzard"});
    (void)weather;
    auto* dayCycle    = world->add<nova::Toggle>("Accelerated Day Cycle", false);
    (void)dayCycle;
    root->addRaw(world);

    // --- Player category ---
    auto* player      = new nova::Submenu("Player");
    auto* health      = player->add<nova::IntRange>("Health", 100, 500, 200);
    (void)health;
    auto* armor       = player->add<nova::IntRange>("Armor", 0, 200, 100);
    (void)armor;
    auto* wantedLevel = player->add<nova::Choice>("Wanted Level",
        std::vector<std::string>{"None", "1 Star", "2 Stars", "3 Stars", "4 Stars", "5 Stars"});
    (void)wantedLevel;
    auto* stamina     = player->add<nova::FloatRange>("Stamina Regen", 0.1f, 5.0f, 1.0f);
    (void)stamina;
    root->addRaw(player);

    // --- Vehicle category (Categorized Spawner + Modifiers) ---
    {
        auto* vehicle = new nova::Submenu("Vehicle");
        const auto& classes = nova::features::VehicleSpawnFeature::classNames();
        auto* classChoice = vehicle->add<nova::Choice>("Vehicle Class", classes);

        std::vector<std::string> initialModels;
        for (const auto& e : nova::features::VehicleSpawnFeature::modelsForClass(classes[0])) {
            initialModels.push_back(e.displayName);
        }
        auto* modelChoice = vehicle->add<nova::Choice>("Vehicle Model", initialModels);

        classChoice->setAction([classChoice, modelChoice] {
            const auto& entries = nova::features::VehicleSpawnFeature::modelsForClass(classChoice->current());
            std::vector<std::string> names;
            for (const auto& e : entries) names.push_back(e.displayName);
            modelChoice->setOptions(names);
            modelChoice->setIndex(0);
        });

        auto* spawnBtn = new nova::Item("Spawn Selected Vehicle", nova::MenuItemType::Action);
        spawnBtn->setAction([classChoice, modelChoice] {
            const auto& entries = nova::features::VehicleSpawnFeature::modelsForClass(classChoice->current());
            std::string spawnName = "adder";
            if (modelChoice->index() < entries.size()) spawnName = entries[modelChoice->index()].spawnName;
            std::uint32_t hash = nova::features::joaat(spawnName);
            printf("[vehicle] Spawning %s (%s -> 0x%08X)\n",
                   modelChoice->current().c_str(), spawnName.c_str(), hash);
        });
        vehicle->addRaw(spawnBtn);
        vehicle->add<nova::FloatRange>("Vehicle Speed Multiplier", 1.0f, 5.0f, 1.0f);
        root->addRaw(vehicle);
    }

    // --- Online category (Cherax-style Player List, Session Info & Actions) ---
    {
        auto& st = nova::features::OnlineState::instance();
        st.setPlayerName("Slinky_Host");
        st.setRank(420);
        st.setSessionType(nova::features::OnlineSession::Type::FreeMode);
        st.setSessionName("Los Santos Free Mode");
        st.setMaxPlayers(30);
        st.setCurrentPlayers(5);
        st.setIsHost(true);
        st.setPublic(true);

        nova::features::OnlinePlayer p1{}; p1.name = "CheraxDev_01"; p1.rank = 315; p1.positionX = 120.0f; p1.positionY = -340.0f; p1.positionZ = 42.0f;
        nova::features::OnlinePlayer p2{}; p2.name = "NightRider99"; p2.rank = 188; p2.positionX = -510.0f; p2.positionY = 220.0f; p2.positionZ = 83.0f;
        nova::features::OnlinePlayer p3{}; p3.name = "ValkyrieGTA";  p3.rank = 540; p3.positionX = 890.0f; p3.positionY = -1020.0f; p3.positionZ = 28.0f;
        nova::features::OnlinePlayer p4{}; p4.name = "GhostProtocol"; p4.rank = 92; p4.positionX = 35.0f; p4.positionY = 640.0f; p4.positionZ = 195.0f;
        st.addPartner(p1);
        st.addPartner(p2);
        st.addPartner(p3);
        st.addPartner(p4);
        nova::features::PlayerList::instance().refresh();

        auto* online = new nova::Submenu("Online");
        online->add<nova::Item>("Join Selected Player", nova::MenuItemType::Action);
        online->add<nova::Item>("Invite Selected Player", nova::MenuItemType::Action);
        online->add<nova::Item>("Teleport To Player", nova::MenuItemType::Action);
        online->add<nova::Item>("Session Info & Stats", nova::MenuItemType::Action);
        root->addRaw(online);
    }

    // --- Settings category ---
    auto* settings    = new nova::Submenu("Settings");
    auto* volume      = settings->add<nova::IntRange>("Master Volume", 0, 100, 75);
    (void)volume;
    auto* sfxVolume   = settings->add<nova::IntRange>("SFX Volume", 0, 100, 80);
    (void)sfxVolume;
    auto* mouseSens   = settings->add<nova::FloatRange>("Mouse Sensitivity", 0.1f, 5.0f, 1.0f);
    (void)mouseSens;
    auto* lang        = settings->add<nova::Choice>("Language",
        std::vector<std::string>{"English", "Japanese", "Spanish", "French"});
    (void)lang;

    // Action button at the bottom of Settings.
    auto* resetAll    = new nova::Item("Reset All to Defaults", nova::MenuItemType::Action);
    resetAll->setAction([] {
        printf("[demo] Reset All — all items marked dirty for re-render\n");
    });
    settings->addRaw(resetAll);
    root->addRaw(settings);

    // --- About category (read-only info) ---
    auto* about       = new nova::Submenu("About");
    about->addRaw(new nova::Item("Version: 0.1.0-alpha", nova::MenuItemType::Action));
    about->addRaw(new nova::Item("Build: standalone GUI demo", nova::MenuItemType::Action));
    about->addRaw(new nova::Item("Controls: F5 toggle, Arrows nav, Enter accept", nova::MenuItemType::Action));
    root->addRaw(about);

    return root;
}

// ---------------------------------------------------------------------------
// ImGui key-code translation: SDL key -> nova::KeyCode.
// ---------------------------------------------------------------------------

static std::optional<nova::KeyCode> sdlToNovaKey(SDL_Keycode key) {
    switch (key) {
        case SDLK_UP:       return nova::KeyCode::Up;
        case SDLK_DOWN:     return nova::KeyCode::Down;
        case SDLK_LEFT:     return nova::KeyCode::Left;
        case SDLK_RIGHT:    return nova::KeyCode::Right;
        case SDLK_RETURN:
        case SDLK_RETURN2:  return nova::KeyCode::Enter;
        case SDLK_ESCAPE:   return nova::KeyCode::Escape;
        case SDLK_F5:       return nova::KeyCode::F5;
        default:            return std::nullopt;
    }
}

// ---------------------------------------------------------------------------
// Main — standalone GUI demo.
// ---------------------------------------------------------------------------

int main() {
    // --- SDL window -------------------------------------------------------
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) < 0) {
        fprintf(stderr, "SDL2 init failed: %s\n", SDL_GetError());
        return 1;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    // Get display bounds for dynamic sizing (~78% width × ~82% height).
    SDL_DisplayMode mode;
    SDL_GetDesktopDisplayMode(0, &mode);
    float displayW = static_cast<float>(mode.w);
    float displayH = static_cast<float>(mode.h);

    // Target menu size as percentage of display.
    constexpr float MENU_W_PCT = 0.78f;
    constexpr float MENU_H_PCT = 0.82f;

    int winW = static_cast<int>(displayW * MENU_W_PCT);
    int winH = static_cast<int>(displayH * MENU_H_PCT);

    // Clamp to reasonable bounds (minimum 1000px, maximum 2560px).
    winW = std::max(1000, std::min(winW, 2560));
    winH = std::max(700, std::min(winH, 1440));

    int winX = static_cast<int>((displayW - winW) / 2.0f);
    int winY = static_cast<int>((displayH - winH) / 2.0f);

    SDL_Window* window = SDL_CreateWindow(
        "NovaMenu — GUI Demo",
        winX, winY, winW, winH,
        SDL_WINDOW_SHOWN | SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE
    );
    if (!window) {
        fprintf(stderr, "SDL window creation failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    void* glContext = SDL_GL_CreateContext(window);
    SDL_GL_MakeCurrent(window, glContext);
    SDL_GL_SetSwapInterval(1); // VSync

    printf("NovaMenu GUI Demo started\n");
    printf("  Display: %dx%d | Window: %dx%d (%.0f%% × %.0f%%)\n",
           static_cast<int>(displayW), static_cast<int>(displayH),
           winW, winH, MENU_W_PCT * 100.0f, MENU_H_PCT * 100.0f);
    printf("  Controls: F5=toggle, Arrows=navigate, Enter=accept, Esc=back\n");

    // --- ImGui setup ------------------------------------------------------
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    // Larger base font for the oversized menu (17px vs original 14px).
    float baseFontSize = 17.0f;
    bool fontsLoaded = nova::gui::loadCustomFonts(io, baseFontSize);
    if (!fontsLoaded) {
        printf("[demo] Custom fonts unavailable — falling back to default\n");
        io.Fonts->AddFontDefault();
    } else {
        printf("[demo] Custom fonts loaded (Inter + Lucide)\n");
    }

    ImGui_ImplSDL2_InitForOpenGL(window, glContext);
    ImGui_ImplOpenGL3_Init("#version 330");

    // --- Dark theme -------------------------------------------------------
    nova::gui::MenuRenderer::setupDarkTheme();

    // --- Menu tree & manager ----------------------------------------------
    auto* rootMenu = buildDemoMenu();
    nova::MenuManager menuMgr;
    menuMgr.setRoot(rootMenu);

    bool menuVisible = true;
    menuMgr.setChangeCallback([&] {
        for (auto& item : rootMenu->items()) {
            if (item) item->markDirty();
        }
    });

    // --- Menu renderer ----------------------------------------------------
    nova::gui::MenuRenderer menuRenderer;
    menuRenderer.setMenuManager(&menuMgr);

    // --- Input manager ----------------------------------------------------
    nova::InputManager inputMgr;
    inputMgr.resetToDefaults();

    // --- Main loop --------------------------------------------------------
    bool running = true;
    int frameCount = 0;

    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL2_ProcessEvent(&event);
            if (event.type == SDL_QUIT) {
                running = false;
                break;
            }
            if (event.type == SDL_WINDOWEVENT &&
                event.window.event == SDL_WINDOWEVENT_CLOSE &&
                event.window.windowID == SDL_GetWindowID(window)) {
                running = false;
                break;
            }

            // Translate keyboard keys to nova::KeyCode for InputManager.
            if (event.type == SDL_KEYDOWN || event.type == SDL_KEYUP) {
                auto nkey = sdlToNovaKey(event.key.keysym.sym);
                if (nkey.has_value()) {
                    if (event.type == SDL_KEYDOWN) {
                        inputMgr.keyDown(*nkey, nova::InputSource::Keyboard);
                    } else {
                        inputMgr.keyUp(*nkey, nova::InputSource::Keyboard);
                    }
                }
            }
        }

        // F5 toggle: read from ImGui's native key mapping.
        if (ImGui::IsKeyReleased(ImGuiKey_F5)) {
            menuVisible = !menuVisible;
        }

        // Menu keyboard navigation via InputManager bindings.
        const auto& state = inputMgr.state();
        if (menuVisible) {
            if (state.up) {
                menuMgr.navigate(nova::MenuManager::Direction::Up);
            }
            if (state.down) {
                menuMgr.navigate(nova::MenuManager::Direction::Down);
            }
            if (state.left) {
                menuMgr.navigate(nova::MenuManager::Direction::Left);
            }
            if (state.right) {
                menuMgr.navigate(nova::MenuManager::Direction::Right);
            }
            if (state.accept) {
                menuMgr.select();
            }
            if (state.back) {
                menuVisible = false;
            }
        }

        // --- Render ---------------------------------------------------------
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();

        if (menuVisible) {
            // Size the menu window to fill ~78%×~82% of display.
            int curW, curH;
            SDL_GetWindowSize(window, &curW, &curH);
            float targetW = curW * MENU_W_PCT;
            float targetH = curH * MENU_H_PCT;

            ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(),
                ImGuiCond_Always, ImVec2(0.5f, 0.5f));
            ImGui::SetNextWindowSize(ImVec2(targetW, targetH));

            // No resize/collapse/decoration — fully custom panel.
            ImGuiWindowFlags flags = ImGuiWindowFlags_NoMove
                | ImGuiWindowFlags_NoResize
                | ImGuiWindowFlags_NoCollapse
                | ImGuiWindowFlags_NoSavedSettings
                | ImGuiWindowFlags_NoDecoration
                | ImGuiWindowFlags_NoBackground;

            if (ImGui::Begin("NovaMenu", nullptr, flags)) {
                menuRenderer.draw();
                ImGui::End();
            } else {
                ImGui::End();
            }
        } else {
            // Polished "menu hidden" overlay.
            int curW, curH;
            SDL_GetWindowSize(window, &curW, &curH);
            ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(),
                ImGuiCond_Always, ImVec2(0.5f, 0.5f));
            ImGui::SetNextWindowSize(ImVec2(340, 140));
            ImGuiWindowFlags flags = ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse
                | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDecoration;
            if (ImGui::Begin("Menu Hidden", nullptr, flags)) {
                // Top accent bar
                ImVec2 wp = ImGui::GetWindowPos();
                ImVec2 ws = ImGui::GetWindowSize();
                ImGui::GetForegroundDrawList()->AddRectFilled(
                    wp, ImVec2(wp.x + ws.x, wp.y + 3), IM_COL32(0, 180, 255, 140));

                ImGui::SetCursorPosY(18);
                ImGui::TextColored(ImVec4(0.70f, 0.95f, 1.00f, 1.0f), "Nova Menu is hidden");

                ImGui::Separator();
                ImGui::SetCursorPosY(38);
                ImGui::TextColored(ImVec4(0.38f, 0.38f, 0.45f, 1.0f), "Press");
                ImGui::SameLine(0, 2);
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.00f, 0.78f, 1.00f, 0.90f));
                ImGui::Text(" F5 ");
                ImGui::PopStyleColor();
                ImGui::TextColored(ImVec4(0.38f, 0.38f, 0.45f, 1.0f), "to show menu");

                ImGui::SetCursorPosY(62);
                ImGui::Text("Press");
                ImGui::SameLine(0, 2);
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.70f, 0.95f, 1.00f, 0.80f));
                ImGui::Text(" Escape ");
                ImGui::PopStyleColor();
                ImGui::TextColored(ImVec4(0.38f, 0.38f, 0.45f, 1.0f), "to close");
            }
            ImGui::End();
        }

        ImGui::Render();
        int displayW2, displayH2;
        SDL_GL_GetDrawableSize(window, &displayW2, &displayH2);
        glViewport(0, 0, displayW2, displayH2);
        glClearColor(0.06f, 0.06f, 0.08f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        SDL_GL_SwapWindow(window);

        ++frameCount;

        // Safety: auto-exit after 30 minutes of running.
        if (frameCount > 540000) {
            printf("[demo] Auto-exit after 30 minutes\n");
            break;
        }
    }

    // --- Cleanup ----------------------------------------------------------
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();

    SDL_GL_DeleteContext(glContext);
    SDL_DestroyWindow(window);
    SDL_Quit();

    printf("NovaMenu GUI Demo finished cleanly (%d frames rendered)\n", frameCount);
    return 0;
}
