// src/gui/menu_renderer.cpp
//
// Bridges Menu/MenuManager to Dear ImGui widgets.
// Renders a premium gaming-overlay with:
//   - Large floating panel (~78% x ~82% of display)
//   - Icon sidebar navigation (Lucide icons) with vertical line separator
//   - Sub-tab buttons below header for top-level categories
//   - Search bar for filtering items
//   - Two-column card grid of interactive controls
//   - Breadcrumb header with centered brand name
//   - Detached rounded hotkey footer bar (below main window)

#include "nova/gui/menu_renderer.hpp"
#include "nova/core/menu_manager.hpp"
#include "nova/core/menu.hpp"
#include "nova/config/config_manager.hpp"
#include "nova/gui/notification.hpp"
#include "nova/input/keybindings.hpp"
#include "nova/features/online_features.hpp"
#include "nova/features/online_state.hpp"
#include "nova/features/player_list.hpp"
#include "imgui.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#endif


#ifdef _WIN32
namespace {
void nova_menu_diag(const char* message) {
    const char* local_app_data = std::getenv("LOCALAPPDATA");
    if (!local_app_data || !*local_app_data) {
        OutputDebugStringA(message);
        return;
    }

    namespace fs = std::filesystem;
    std::error_code ec;
    fs::path dir = fs::path(local_app_data) / "NovaMenu";
    fs::create_directories(dir, ec);
    if (ec) {
        OutputDebugStringA(message);
        return;
    }

    std::ofstream file(dir / "novamenu_dx12.log", std::ios::app);
    if (file.is_open()) file << "[MENU] " << message << "\n";
    else OutputDebugStringA(message);
}
}
#define NOVA_MENU_DIAG(message) nova_menu_diag(message)
#else
#define NOVA_MENU_DIAG(message) ((void)0)
#endif
namespace nova::gui {

// ---------------------------------------------------------------------------
// NovaMenu electric-blue visual identity.
// ---------------------------------------------------------------------------

static inline ImU32 col(float r, float g, float b, float a = 1.0f) {
    // Pack RGBA as ImU32 for ImGui on little-endian.
    // Memory byte order: [r, g, b, a] → OpenGL reads as RGBA correctly.
    unsigned char ri = static_cast<unsigned char>(r * 255.0f);
    unsigned char gi = static_cast<unsigned char>(g * 255.0f);
    unsigned char bi = static_cast<unsigned char>(b * 255.0f);
    unsigned char ai = static_cast<unsigned char>(a * 255.0f);
    return (ai << 24) | (bi << 16) | (gi << 8) | ri;
}

// Electric-blue palette — all colors use RGBA float values via col() helper.
// Window Background: ImVec4(0.04f, 0.05f, 0.08f, 1.00f)
// Card & Sidebar Fill: ImVec4(0.06f, 0.08f, 0.13f, 1.00f)
// Vibrant Electric Blue (borders, active tab, toggles, buttons, dividers): ImVec4(0.15f, 0.55f, 1.00f, 1.00f)
// Soft Blue Glow / Hover: ImVec4(0.20f, 0.65f, 1.00f, 0.45f)

const ImU32 BLUE_PRIMARY     = col(0.141f, 0.522f, 0.980f, 1.00f);
const ImU32 BLUE_BRIGHT      = col(0.20f, 0.65f, 1.00f, 1.00f);
const ImU32 BLUE_SECONDARY   = col(0.42f, 0.72f, 1.00f, 1.00f);
const ImU32 BLUE_SUBTLE      = col(0.141f, 0.522f, 0.980f, 0.25f);
const ImU32 BLUE_GLOW        = col(0.141f, 0.522f, 0.980f, 0.10f);
const ImU32 BLUE_GLOW_STRONG = col(0.20f, 0.65f, 1.00f, 0.15f);

const ImU32 BG_DEEP          = col(0.04f, 0.05f, 0.08f, 1.00f);
const ImU32 BG_CARD          = col(0.06f, 0.08f, 0.13f, 1.00f);
const ImU32 BG_SIDEBAR       = col(0.04f, 0.06f, 0.10f, 0.94f);
const ImU32 BG_SEARCH        = col(0.05f, 0.07f, 0.12f, 1.00f);

const ImU32 BORDER_SUBTLE    = col(0.12f, 0.24f, 0.35f, 0.40f);
const ImU32 BORDER_ACTIVE    = col(0.20f, 0.65f, 1.00f, 1.00f);

const ImU32 TEXT_PRIMARY     = col(0.941f, 0.961f, 0.976f, 1.00f);
const ImU32 TEXT_SECONDARY   = col(0.58f, 0.64f, 0.72f, 1.00f);
const ImU32 TEXT_DIM         = col(0.30f, 0.40f, 0.50f, 1.00f);
const ImU32 TEXT_MUTE        = col(0.24f, 0.33f, 0.44f, 1.00f);

// Lucide icon codepoints
#define ICON_GAMEPAD       "\xee\x83\x9e"
#define ICON_SWORD         "\xee\x8a\xb3"
#define ICON_GLOBE         "\xee\x83\xa8"
#define ICON_USER          "\xee\x86\x9f"
#define ICON_SETTINGS      "\xee\x85\x94"
#define ICON_INFO          "\xee\x83\xb9"
#define ICON_SEARCH        "\xee\x9b\xb7"   // magnifying glass (placeholder)

// ---------------------------------------------------------------------------
// MenuRenderer state
// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// Dark electric-blue theme setup for ImGui.
// ---------------------------------------------------------------------------

void MenuRenderer::setupDarkTheme() {
    ImGuiStyle& style = ImGui::GetStyle();

    // Rounded corners everywhere
    style.WindowRounding    = 10.0f;
    style.FrameRounding     = 8.0f;
    style.GrabRounding      = 6.0f;
    style.TabRounding       = 8.0f;
    style.ScrollbarRounding = 6.0f;

    // Minimal spacing for compact gaming overlay
    style.WindowPadding      = ImVec2(16.0f, 16.0f);
    style.FramePadding       = ImVec2(10.0f, 6.0f);
    style.CellPadding        = ImVec2(8.0f, 4.0f);
    style.ItemSpacing        = ImVec2(10.0f, 8.0f);
    style.ItemInnerSpacing   = ImVec2(6.0f, 4.0f);
    style.TouchExtraPadding  = ImVec2(0.0f, 0.0f);
    style.IndentSpacing      = 14.0f;
    style.GrabMinSize        = 20.0f;

    style.PopupBorderSize     = 1.5f;

    // Electric-blue palette
    constexpr float blueR = 0.141f, blueG = 0.522f, blueB = 0.980f;

    ImGui::StyleColorsDark();

    // Override with electric-blue accent
    auto& c   = style.Colors[ImGuiCol_Text];                  c   = ImVec4(0.941f, 0.961f, 0.976f, 1.00f);
    auto& c2  = style.Colors[ImGuiCol_TextDisabled];          c2  = ImVec4(0.30f, 0.35f, 0.45f, 1.00f);
    auto& bg  = style.Colors[ImGuiCol_WindowBg];              bg  = ImVec4(0.035f, 0.045f, 0.065f, 1.00f);
    auto& fb  = style.Colors[ImGuiCol_FrameBg];               fb  = ImVec4(0.055f, 0.075f, 0.115f, 1.00f);
    auto& fbh = style.Colors[ImGuiCol_FrameBgHovered];        fbh = ImVec4(0.08f, 0.12f, 0.18f, 1.00f);
    auto& fba = style.Colors[ImGuiCol_FrameBgActive];         fba = ImVec4(0.10f, 0.15f, 0.22f, 1.00f);
    auto& title = style.Colors[ImGuiCol_TitleBg];             title = ImVec4(0.06f, 0.08f, 0.12f, 1.00f);
    auto& titleA = style.Colors[ImGuiCol_TitleBgActive];      titleA = ImVec4(blueR * 0.5f, blueG * 0.5f, blueB * 0.5f, 1.00f);
    auto& titleC = style.Colors[ImGuiCol_TitleBgCollapsed];   titleC = ImVec4(0.06f, 0.08f, 0.12f, 0.75f);
    auto& ch = style.Colors[ImGuiCol_CheckMark];              ch = ImVec4(blueR * 0.9f, blueG * 0.9f, blueB * 0.9f, 1.00f);
    auto& sb = style.Colors[ImGuiCol_ScrollbarBg];            sb = ImVec4(0.035f, 0.045f, 0.065f, 1.00f);
    auto& sg = style.Colors[ImGuiCol_ScrollbarGrab];          sg = ImVec4(blueR * 0.7f, blueG * 0.7f, blueB * 0.7f, 1.00f);
    auto& sgh = style.Colors[ImGuiCol_ScrollbarGrabHovered];  sgh = ImVec4(blueR * 0.85f, blueG * 0.85f, blueB * 0.85f, 1.00f);
    auto& sga = style.Colors[ImGuiCol_ScrollbarGrabActive];   sga = ImVec4(blueR, blueG, blueB, 1.00f);
    auto& se = style.Colors[ImGuiCol_Separator];              se = ImVec4(blueR * 0.5f, blueG * 0.5f, blueB * 0.5f, 0.30f);
    auto& seh = style.Colors[ImGuiCol_SeparatorHovered];      seh = ImVec4(blueR * 0.7f, blueG * 0.7f, blueB * 0.7f, 0.50f);
    auto& sea = style.Colors[ImGuiCol_SeparatorActive];       sea = ImVec4(blueR * 0.8f, blueG * 0.8f, blueB * 0.8f, 0.60f);
    auto& inb = style.Colors[ImGuiCol_ResizeGrip];            inb = ImVec4(blueR * 0.3f, blueG * 0.3f, blueB * 0.3f, 0.15f);
    auto& inh = style.Colors[ImGuiCol_ResizeGripHovered];     inh = ImVec4(blueR * 0.5f, blueG * 0.5f, blueB * 0.5f, 0.40f);
    auto& ina = style.Colors[ImGuiCol_ResizeGripActive];     ina = ImVec4(blueR * 0.6f, blueG * 0.6f, blueB * 0.6f, 0.60f);
    auto& slg = style.Colors[ImGuiCol_SliderGrab];            slg = ImVec4(blueR * 0.7f, blueG * 0.7f, blueB * 0.7f, 0.80f);
    auto& slga = style.Colors[ImGuiCol_SliderGrabActive];     slga = ImVec4(0.16f, 0.55f, 1.00f, 1.00f);
    auto& bt = style.Colors[ImGuiCol_Button];                 bt = ImVec4(blueR * 0.3f, blueG * 0.3f, blueB * 0.3f, 0.40f);
    auto& bth = style.Colors[ImGuiCol_ButtonHovered];         bth = ImVec4(blueR * 0.4f, blueG * 0.4f, blueB * 0.4f, 0.55f);
    auto& bta = style.Colors[ImGuiCol_ButtonActive];          bta = ImVec4(blueR * 0.5f, blueG * 0.5f, blueB * 0.5f, 0.70f);
    auto& sel = style.Colors[ImGuiCol_TabSelected];           sel = ImVec4(blueR * 0.20f, blueG * 0.20f, blueB * 0.20f, 1.00f);
    auto& selh = style.Colors[ImGuiCol_TabHovered];          selh = ImVec4(blueR * 0.15f, blueG * 0.15f, blueB * 0.15f, 0.80f);
    auto& bd = style.Colors[ImGuiCol_Border];                 bd = ImVec4(blueR * 0.4f, blueG * 0.4f, blueB * 0.4f, 0.50f);
    auto& bdo = style.Colors[ImGuiCol_BorderShadow];          bdo = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    auto& tb = style.Colors[ImGuiCol_TextSelectedBg];         tb = ImVec4(blueR * 0.3f, blueG * 0.3f, blueB * 0.3f, 0.35f);
    auto& pc = style.Colors[ImGuiCol_PopupBg];               pc = ImVec4(0.035f, 0.045f, 0.065f, 0.92f);
    auto& comb = style.Colors[ImGuiCol_ChildBg];             comb = ImVec4(0.055f, 0.075f, 0.115f, 1.00f);
    auto& nav = style.Colors[ImGuiCol_NavWindowingHighlight]; nav = ImVec4(blueR, blueG, blueB, 0.60f);
    // Remaining ImGuiCol entries not set by StyleColorsDark override — explicit blue tones.
    auto& nvd = style.Colors[ImGuiCol_NavWindowingDimBg];       nvd = ImVec4(blueR * 0.15f, blueG * 0.15f, blueB * 0.15f, 0.20f);
    auto& ddP = style.Colors[ImGuiCol_DragDropTarget];          ddP = ImVec4(blueR * 0.8f, blueG * 0.8f, blueB * 0.8f, 0.60f);

    auto& tbD = style.Colors[ImGuiCol_TabDimmed];               tbD = ImVec4(0.06f, 0.08f, 0.12f, 1.00f);
    auto& tbDU= style.Colors[ImGuiCol_TabDimmedSelected];       tbDU= ImVec4(blueR * 0.25f, blueG * 0.25f, blueB * 0.25f, 1.00f);
    auto& mlB = style.Colors[ImGuiCol_MenuBarBg];               mlB = ImVec4(0.035f, 0.045f, 0.065f, 1.00f);
    auto& seRA= style.Colors[ImGuiCol_SeparatorActive];         seRA= ImVec4(blueR * 0.8f, blueG * 0.8f, blueB * 0.8f, 0.60f);
}

// ---------------------------------------------------------------------------
// Forward declarations — helpers used inside draw() by card rendering branches.
// ---------------------------------------------------------------------------

static bool& getToggleRef(MenuState& ms, int catIdx, int idx);
static float getNumericRef(const MenuState& ms, int catIdx, int idx);
static void setNumericRef(MenuState& ms, int catIdx, int idx, float val);

// ---------------------------------------------------------------------------
bool MenuRenderer::draw() {
    static std::atomic<bool> s_menu_diag_done{false};
    const bool diagnose = !s_menu_diag_done.exchange(true);
    if (diagnose) NOVA_MENU_DIAG("NOVA MENU: draw entered");
    if (!manager_) return false;

    bool closeRequested = false;

    // Update toast notifications (uses ImGui delta time).
    notifications_.update(ImGui::GetIO().DeltaTime);

    // --- Layout constants (proportional to window size) ---------------------
    ImVec2 winPos = ImGui::GetWindowPos();
    float  winW   = ImGui::GetWindowWidth();
    float  availH = ImGui::GetContentRegionAvail().y;

    constexpr float SIDEBAR_W      = 48.0f;  // Narrow sidebar for icons only
    constexpr float PAD_LEFT       = 20.0f;
    constexpr float PAD_RIGHT      = 20.0f;
    constexpr float HEADER_H       = 56.0f;
    constexpr float SUBTAB_H       = 32.0f;
    constexpr float SEARCH_H       = 42.0f;
    constexpr float FOOTER_Y_OFFSET = -52.0f;  // hotkey bar inside viewport, 12px above bottom edge
    constexpr float FOOTER_H        = 40.0f;
    constexpr float CARD_PAD       = 16.0f;
    constexpr float ICON_RADIUS    = 24.0f;
    constexpr float CARD_GAP       = 14.0f;

        if (diagnose) NOVA_MENU_DIAG("CHECKPOINT: before outer glow");
    // --- Outer panel glow (behind everything) -------------------------------
    {
        constexpr int glowSpread = 32;
        auto* dl = ImGui::GetWindowDrawList();
        float gx = winPos.x - glowSpread;
        float gy = winPos.y - glowSpread;
        float gw = winW + glowSpread * 2.0f;

        // Wide, dim outer glow on all four edges (clipped to window bounds)
        dl->AddRectFilled(
            ImVec2(gx, gy), ImVec2(gx + gw, winPos.y), BLUE_GLOW_STRONG, 12.0f);
        // Removed bottom-edge glow strip — it appeared as an empty blue bar inside the window.
        // Left and right edge glows preserved for corner-to-corner continuity.
        dl->AddRectFilled(
            ImVec2(gx, winPos.y), ImVec2(winPos.x, winPos.y + availH), BLUE_GLOW, 12.0f);
        dl->AddRectFilled(
            ImVec2(winPos.x + winW, winPos.y),
            ImVec2(gx + gw, winPos.y + availH), BLUE_GLOW, 12.0f);

        // Corner highlights (top corners only — bottom removed to avoid visible artifacts)
        constexpr float cornerR = glowSpread / 2.5f;
        dl->AddRectFilled(
            ImVec2(gx - cornerR, gy - cornerR),
            ImVec2(gx + cornerR, gy + cornerR), BLUE_GLOW_STRONG, 14.0f);
        dl->AddRectFilled(
            ImVec2(winPos.x + winW - cornerR, gy - cornerR),
            ImVec2(winPos.x + winW + cornerR, gy + cornerR), BLUE_GLOW_STRONG, 14.0f);
    }

        if (diagnose) NOVA_MENU_DIAG("CHECKPOINT: before header");
    // --- Header -------------------------------------------------------------
    {
        float y0 = winPos.y + PAD_LEFT;
        float x1 = winPos.x + winW - PAD_RIGHT;

        // Header background strip
        ImGui::GetWindowDrawList()->AddRectFilled(
            ImVec2(winPos.x, y0), ImVec2(x1, y0 + HEADER_H), BG_DEEP, 8.0f);

        // Top accent line (two lines: wider+dimmer + narrow+brighter)
        ImGui::GetWindowDrawList()->AddLine(
            ImVec2(winPos.x, y0), ImVec2(x1, y0), col(0.141f, 0.522f, 0.980f, 0.25f));
        ImGui::GetWindowDrawList()->AddLine(
            ImVec2(winPos.x, y0 + 1.0f), ImVec2(x1, y0 + 1.0f),
            col(0.16f, 0.55f, 1.00f, 0.60f));

        // --- Centered brand name --------------------------------------------
        const char* brand = "NOVAMENU";
        float fontSize = ImGui::CalcTextSize(brand).x;
        float brandX = winPos.x + winW / 2.0f - fontSize / 2.0f;
        float brandY = y0 + HEADER_H / 2.0f - 7.0f;

        // Glow behind text
        ImGui::GetWindowDrawList()->AddText(ImVec2(brandX - 1, brandY),
            col(0.141f, 0.522f, 0.980f, 0.30f), brand);
        ImGui::GetWindowDrawList()->AddText(ImVec2(brandX + 1, brandY),
            col(0.141f, 0.522f, 0.980f, 0.30f), brand);

        // Bright text
        ImGui::GetWindowDrawList()->AddText(ImVec2(brandX, brandY),
            col(0.941f, 0.961f, 0.976f, 1.00f), brand);

        // --- Right: close button --------------------------------------------
        float closeSize = 30.0f;
        ImVec2 closePos(x1 - closeSize - 12.0f, y0 + HEADER_H / 2.0f - closeSize / 2.0f);
        bool closeHovered = (ImGui::GetIO().MousePos.x >= closePos.x &&
                             ImGui::GetIO().MousePos.x <= closePos.x + closeSize &&
                             ImGui::GetIO().MousePos.y >= closePos.y &&
                             ImGui::GetIO().MousePos.y <= closePos.y + closeSize);

        if (closeHovered) {
            ImGui::GetWindowDrawList()->AddRectFilled(
                closePos, ImVec2(closePos.x + closeSize, closePos.y + closeSize),
                col(0.15f, 0.30f, 0.45f, 0.50f), 6.0f);
        }
        ImGui::GetWindowDrawList()->AddLine(
            ImVec2(closePos.x + 8, closePos.y + 8),
            ImVec2(closePos.x + closeSize - 8, closePos.y + closeSize - 8),
            closeHovered ? col(0.30f, 0.70f, 1.00f) : col(0.40f, 0.55f, 0.65f));
        ImGui::GetWindowDrawList()->AddLine(
            ImVec2(closePos.x + closeSize - 8, closePos.y + 8),
            ImVec2(closePos.x + 8, closePos.y + closeSize - 8),
            closeHovered ? col(0.30f, 0.70f, 1.00f) : col(0.40f, 0.55f, 0.65f));

        if (closeHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            closeRequested = true;
        }

        // Push content below header
        ImGui::Dummy(ImVec2(0, HEADER_H + 10));
    }

        if (diagnose) NOVA_MENU_DIAG("CHECKPOINT: before sub-tabs");
    // --- Sub-tabs: horizontal tab bar below header --------------------------
    {
        auto* sub = manager_->getRoot() ? manager_->getRoot() : manager_->currentSubmenu();
        if (!sub || sub->size() == 0) {
            ImGui::Dummy(ImVec2(0, SUBTAB_H + 6));
        } else {
            float y0 = winPos.y + PAD_LEFT + HEADER_H + 10;
            float x0 = winPos.x + PAD_LEFT;
            float availW = winW - PAD_LEFT - PAD_RIGHT;

            // Collect top-level submenus for tab labels
            std::vector<std::string> tabLabels;
            std::vector<const Submenu*> tabSubs;
            for (size_t i = 0; i < sub->size(); ++i) {
                const Item* item = sub->at(i);
                if (item && item->type() == MenuItemType::Submenu) {
                    tabLabels.push_back(item->label());
                    tabSubs.push_back(static_cast<const Submenu*>(item));
                }
            }

            if (!tabLabels.empty()) {
                // Calculate total width of all tabs for centering
                float maxTabWidth = 0.0f;
                for (size_t i = 0; i < tabLabels.size(); ++i) {
                    float tw = ImGui::CalcTextSize(tabLabels[i].c_str()).x + 28.0f;
                    if (tw > maxTabWidth) maxTabWidth = tw;
                }
                float totalTabsW = maxTabWidth * tabLabels.size() + (tabLabels.size() - 1) * 20.0f;
                float startX = x0 + (availW - totalTabsW) / 2.0f;

                auto* activeSub = manager_->currentSubmenu();

                for (size_t i = 0; i < tabLabels.size(); ++i) {
                    bool isActive = (activeSub && activeSub->label() == tabLabels[i]);
                    bool isHovered = ImGui::IsMouseHoveringRect(
                        ImVec2(startX, y0), ImVec2(startX + maxTabWidth, y0 + SUBTAB_H));

                    // Tab background (only on hover or active)
                    if (isHovered || isActive) {
                        ImU32 bgCol = isActive ? col(0.10f, 0.25f, 0.45f, 0.40f)
                                               : col(0.08f, 0.15f, 0.30f, 0.25f);
                        ImGui::GetWindowDrawList()->AddRectFilled(
                            ImVec2(startX, y0), ImVec2(startX + maxTabWidth, y0 + SUBTAB_H),
                            bgCol, 6.0f);
                    }

                    // Tab text
                    ImVec2 txtPos(ImVec2(startX + maxTabWidth / 2.0f -
                                ImGui::CalcTextSize(tabLabels[i].c_str()).x / 2.0f,
                                y0 + SUBTAB_H / 2.0f - 7.0f));
                    ImU32 txtCol = isActive ? BLUE_BRIGHT : TEXT_SECONDARY;
                    ImGui::GetWindowDrawList()->AddText(txtPos, txtCol, tabLabels[i].c_str());

                    // Blue underline for active tab
                    if (isActive) {
                        ImGui::GetWindowDrawList()->AddLine(
                            ImVec2(startX + 10.0f, y0 + SUBTAB_H - 1.0f),
                            ImVec2(startX + maxTabWidth - 10.0f, y0 + SUBTAB_H - 1.0f),
                            BLUE_BRIGHT, 2.0f);
                    }

                    // Click to navigate directly to tab `i` (including index 0 = Gameplay)
                    if (isHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                        manager_->reset();
                        for (size_t step = 0; step < i; ++step) {
                            manager_->navigate(nova::MenuManager::Direction::Down);
                        }
                        manager_->navigate(nova::MenuManager::Direction::Right);
                    }

                    startX += maxTabWidth + 20.0f;
                }

                // Push past sub-tabs
                ImGui::Dummy(ImVec2(0, SUBTAB_H + 6));
            }
        }
    }

        if (diagnose) NOVA_MENU_DIAG("CHECKPOINT: before search bar");
    // --- Search bar ---------------------------------------------------------
    {
        float y0 = winPos.y + PAD_LEFT + HEADER_H + 10 + SUBTAB_H + 6;
        float x0 = winPos.x + PAD_LEFT + SIDEBAR_W + PAD_LEFT;
        float w  = winW - PAD_LEFT - SIDEBAR_W - PAD_RIGHT;

        // Background
        ImGui::GetWindowDrawList()->AddRectFilled(
            ImVec2(x0, y0), ImVec2(x0 + w, y0 + SEARCH_H), BG_SEARCH, 8.0f);
        ImGui::GetWindowDrawList()->AddRect(
            ImVec2(x0, y0), ImVec2(x0 + w, y0 + SEARCH_H), BORDER_SUBTLE, 8.0f, 0, 1.5f);

        // Magnifying glass icon drawn via ImDrawList (circle + line)
        float iconCX = x0 + 16.0f;
        float iconCY = y0 + SEARCH_H / 2.0f;
        ImGui::GetWindowDrawList()->AddCircle(ImVec2(iconCX, iconCY), 5.0f, TEXT_DIM, 8);
        ImGui::GetWindowDrawList()->AddLine(
            ImVec2(iconCX + 3.5f, iconCY + 3.5f), ImVec2(iconCX + 7.0f, iconCY + 7.0f), TEXT_DIM, 1.5f);

        // Placeholder text "Search options..." when search is empty
        if (search_.empty()) {
            const char* placeholder = "Search options...";
            ImVec2 pPos(x0 + 34.0f, y0 + (SEARCH_H - 20) / 2.0f);
            ImGui::GetWindowDrawList()->AddText(pPos, col(0.30f, 0.40f, 0.55f, 0.80f), placeholder);
        }

        // Input text field
        ImGui::SetCursorPosX(x0 + 38.0f);
        ImGui::SetCursorPosY(y0 + (SEARCH_H - 22) / 2.0f);
        ImGui::PushStyleColor(ImGuiCol_Text, TEXT_PRIMARY);
        ImGui::InputText("##search", search_.data(), search_.capacity(),
                         ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_NoHorizontalScroll);
        ImGui::PopStyleColor();

        // Clear button when text present
        if (!search_.empty()) {
            ImVec2 clearPos(ImVec2(x0 + w - 36.0f, y0 + (SEARCH_H - 20) / 2.0f));
            ImGui::GetWindowDrawList()->AddText(clearPos, TEXT_DIM, "\xe1\xb2\xb2");

            // Click to clear
            if (ImGui::IsMouseHoveringRect(
                    ImVec2(x0 + w - 48.0f, y0 + 6),
                    ImVec2(x0 + w - 8, y0 + SEARCH_H - 6)) &&
                ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                search_.clear();
            }
        }

        // Push content below search
        ImGui::Dummy(ImVec2(0, SEARCH_H + 14));
    }

        if (diagnose) NOVA_MENU_DIAG("CHECKPOINT: before sidebar and content");
    // --- Sidebar + Content --------------------------------------------------
    {
        auto* sub = manager_->currentSubmenu();
        if (!sub) return false;

        const bool isTopLevel = (manager_->depth() == 0);

        // Calculate layout before any early-exit checks.
        float contentTop;
        float availContentH;
        float contentX;
        float availW;

        const float footerReserve = FOOTER_H + 26.0f;
        if (isTopLevel) {
            contentTop = winPos.y + PAD_LEFT + HEADER_H + 10 + SUBTAB_H + 6 + 14 + SEARCH_H + 14;
            availContentH = availH - (HEADER_H + 10 + SUBTAB_H + 6 + 14 + SEARCH_H + 14 + footerReserve);
            contentX = winPos.x + PAD_LEFT + SIDEBAR_W + PAD_LEFT;
            availW   = winW - PAD_LEFT - SIDEBAR_W - PAD_RIGHT;
        } else {
            constexpr float subPageTopPad = 104.0f;
            contentTop = winPos.y + PAD_LEFT + HEADER_H + subPageTopPad;
            availContentH = availH - (HEADER_H + subPageTopPad + footerReserve);
            contentX = winPos.x + PAD_LEFT;
            availW   = winW - PAD_LEFT - PAD_RIGHT;
        }

        // --- Keybindings editor panel (special case) --------------------------
        if (isTopLevel && sub->label() == "Keybindings") {
            renderKeybindingEditor(winPos, winW, availH);
            ImGui::Dummy(ImVec2(0, availContentH));
            return draw(); // re-enter to draw footer + notifications
        }

        // --- Left sidebar: icon-only with vertical line separator -----------
        if (isTopLevel) {
            // Count actual submenus for dynamic sizing
            int submenuCount = 0;
            if (sub) {
                for (size_t i = 0; i < sub->size(); ++i) {
                    const Item* item = sub->at(i);
                    if (item && item->type() == MenuItemType::Submenu)
                        ++submenuCount;
                }
            }
            if (submenuCount == 0) submenuCount = 1;

            float iconSpacing = 8.0f;
            float totalIconsH = ICON_RADIUS * 2.0f * submenuCount + iconSpacing * (submenuCount > 1 ? submenuCount - 1 : 0);

            float sidebarY = contentTop;
            float sidebarH = std::min(availContentH, totalIconsH);
            ImVec2 sidebarPos(winPos.x + PAD_LEFT, sidebarY);
            ImVec2 sidebarSize(SIDEBAR_W - 8, sidebarH);

            // Sidebar background
            ImGui::GetWindowDrawList()->AddRectFilled(
                sidebarPos, ImVec2(sidebarPos.x + sidebarSize.x, sidebarPos.y + sidebarSize.y),
                BG_SIDEBAR, 10.0f);

            // Crisp vertical electric-blue divider line
            float lineX = sidebarPos.x + sidebarSize.x / 2.0f;
            ImGui::GetWindowDrawList()->AddLine(
                ImVec2(lineX, sidebarPos.y + 8.0f),
                ImVec2(lineX, sidebarPos.y + sidebarSize.y - 8.0f),
                col(0.141f, 0.522f, 0.980f, 0.30f), 1.5f);

            // Centered shield icon at top of sidebar (via ImDrawList)
            {
                const float shieldCX = sidebarPos.x + sidebarSize.x / 2.0f;
                const float shieldTop = sidebarPos.y + 6.0f;
                const float shieldW = 14.0f;
                const float shieldH = 18.0f;
                ImVec2 pts[7] = {
                    ImVec2(shieldCX, shieldTop),                                        // top point
                    ImVec2(shieldCX + shieldW / 2.0f, shieldTop + 3.0f),               // upper right
                    ImVec2(shieldCX + shieldW / 2.0f, shieldTop + shieldH * 0.45f),    // mid right
                    ImVec2(shieldCX + shieldW * 0.35f, shieldTop + shieldH * 0.70f),   // lower right curve
                    ImVec2(shieldCX, shieldTop + shieldH),                             // bottom center
                    ImVec2(shieldCX - shieldW * 0.35f, shieldTop + shieldH * 0.70f),   // lower left curve
                    ImVec2(shieldCX - shieldW / 2.0f, shieldTop + shieldH * 0.45f),    // mid left
                };
                ImGui::GetWindowDrawList()->AddConvexPolyFilled(pts, 7, col(0.141f, 0.522f, 0.980f, 0.35f));
                ImGui::GetWindowDrawList()->AddPolyline(pts, 7, col(0.141f, 0.522f, 0.980f, 0.60f), 0, 1.0f);
            }

            // Icon positions -- vertically centered
            float iconYStart = sidebarPos.y + (sidebarH - totalIconsH) / 2.0f;

            // Clip rect to prevent icons from drawing beyond sidebar bounds
            if (totalIconsH > sidebarH) {
                ImGui::GetWindowDrawList()->PushClipRect(
                    ImVec2(sidebarPos.x, sidebarPos.y),
                    ImVec2(sidebarPos.x + sidebarSize.x, sidebarPos.y + sidebarSize.y),
                    true);
            }

            // Navigation icons for each top-level category
            static const char* iconChars[] = {
                ICON_GAMEPAD, ICON_SWORD, ICON_GLOBE, ICON_USER, ICON_SETTINGS, ICON_INFO
            };

            int currentIdx = manager_->depth() > 0 ? manager_->selectedIndex() : -1;

            if (diagnose) {
                NOVA_MENU_DIAG((std::string("SIDEBAR: submenu size = ") + std::to_string(sub ? sub->size() : 0)).c_str());
            }
            if (sub && sub->size() != 0) {
                // Pre-fetch category counts and names for badge display.
                NOVA_MENU_DIAG("SIDEBAR: before getCategoryCounts");
                auto counts = getCategoryCounts();
                NOVA_MENU_DIAG("SIDEBAR: after getCategoryCounts");
                const auto& names = category_names_;
                if (names.empty()) {
                    // Fallback category names for badges.
                    static const std::vector<std::string> fallbackNames = {
                        "Self", "Weapons", "World", "Teleport", "Protections", "Vehicle"
                    };
                    // Use fallback directly in the loop below.
                }

                for (size_t i = 0; i < sub->size(); ++i) {
                    const Item* item = sub->at(i);
                    if (!item || item->type() != MenuItemType::Submenu) continue;

                    const char* iconGlyph = (i < (sizeof(iconChars) / sizeof(iconChars[0]))) ? iconChars[i] : ICON_INFO;

                    bool isCurrent = (static_cast<int>(i) == currentIdx);
                    ImVec2 iconCenter(
                        winPos.x + PAD_LEFT + SIDEBAR_W / 2.0f - 14.0f,
                        iconYStart + i * (ICON_RADIUS * 2.0f + iconSpacing));

                    // Determine category name for this index.
                    std::string catName;
                    if (i < names.size()) catName = names[i];
                    else catName = "Unknown";

                    // Subtle rounded electric-blue highlight pill behind active icon (34x34px)
                    if (isCurrent) {
                        const float pillSize = 34.0f;
                        ImVec2 pillMin(iconCenter.x - pillSize / 2.0f, iconCenter.y - pillSize / 2.0f);
                        ImVec2 pillMax(iconCenter.x + pillSize / 2.0f, iconCenter.y + pillSize / 2.0f);
                        ImGui::GetWindowDrawList()->AddRectFilled(
                            pillMin, pillMax, col(0.141f, 0.522f, 0.980f, 0.12f), 8.0f);
                        ImGui::GetWindowDrawList()->AddRect(
                            pillMin, pillMax, col(0.141f, 0.522f, 0.980f, 0.35f), 8.0f, 0, 1.0f);
                    }

                    // Icon text (Lucide glyph) -- centered on the sidebar line
                    ImVec2 iconTextPos(ImVec2(iconCenter.x - ImGui::CalcTextSize(iconGlyph).x / 2.0f,
                                              iconCenter.y - 7.0f));
                    ImGui::GetWindowDrawList()->AddText(iconTextPos,
                        isCurrent ? BLUE_BRIGHT : TEXT_SECONDARY, iconGlyph);

                    // Feature count badge (right side of sidebar, beside icon)
                    auto countIt = counts.find(catName);
                    int catCount = (countIt != counts.end()) ? countIt->second : 0;
                    if (catCount > 0) {
                        std::string countStr = std::to_string(catCount);
                        ImVec2 countSize = ImGui::CalcTextSize(countStr.c_str());
                        const float badgeW = 16.0f;  // fixed-width pill for single digits
                        const float badgeH = 14.0f;
                        ImVec2 badgeCenter(iconCenter.x + ICON_RADIUS * 0.55f, iconCenter.y);
                        ImVec2 badgeMin(badgeCenter.x - badgeW / 2.0f, badgeCenter.y - badgeH / 2.0f);
                        ImVec2 badgeMax(badgeCenter.x + badgeW / 2.0f, badgeCenter.y + badgeH / 2.0f);

                        // Badge background
                        ImGui::GetWindowDrawList()->AddRectFilled(
                            badgeMin, badgeMax,
                            isCurrent ? col(0.141f, 0.522f, 0.980f, 0.40f) : col(0.10f, 0.15f, 0.25f, 0.50f),
                            4.0f);

                        // Badge border
                        ImGui::GetWindowDrawList()->AddRect(
                            badgeMin, badgeMax,
                            col(0.141f, 0.522f, 0.980f, isCurrent ? 0.60f : 0.20f),
                            4.0f, 0, 1.0f);

                        // Count text centered in badge
                        ImVec2 countTextPos(ImVec2(badgeCenter.x - countSize.x / 2.0f,
                                                    badgeCenter.y - countSize.y / 2.0f));
                        ImGui::GetWindowDrawList()->AddText(countTextPos,
                            isCurrent ? TEXT_PRIMARY : col(0.60f, 0.75f, 1.00f, 0.70f),
                            countStr.c_str());
                    }

                    // Hover detection for tooltip display
                    ImVec2 mouse = ImGui::GetIO().MousePos;
                    float dx = mouse.x - iconCenter.x;
                    float dy = mouse.y - iconCenter.y;
                    bool hovered = (dx * dx + dy * dy) <= (ICON_RADIUS + 4.0f) * (ICON_RADIUS + 4.0f);

                    // Show category description tooltip on hover.
                    if (hovered && !catName.empty()) {
                        // Look up description in category_descriptions_.
                        static const std::unordered_map<std::string, std::string> fallbackDescs = {
                            {"Self", "God Mode, No Ragdoll, Speed Multipliers, Health & Armor"},
                            {"Weapons", "Infinite Ammo, No Recoil, Rapid Fire, Damage Multiplier"},
                            {"World", "Freeze Time, Gravity, Time Factor, Weather Control"},
                            {"Teleport", "Teleport to Waypoint, Coordinates, Map Locations"},
                            {"Protections", "Unlimited Wanted, Never Wanted, Explosion Proof"},
                            {"Vehicle", "Fly Mode, Speed Boost, Engine Power, Jump Force"},
                            {"Online", "Player List, Session Info, Join, Invite, Teleport & Stats"}
                        };
                        auto descIt = category_descriptions_.find(catName);
                        const char* tooltip = nullptr;
                        if (descIt != category_descriptions_.end()) {
                            tooltip = descIt->second.c_str();
                        } else {
                            auto fbIt = fallbackDescs.find(catName);
                            if (fbIt != fallbackDescs.end()) {
                                tooltip = fbIt->second.c_str();
                            }
                        }
                        if (tooltip) {
                            // Build tooltip text with category name + count.
                            char tooltipBuf[256];
                            snprintf(tooltipBuf, sizeof(tooltipBuf),
                                     "%s\n%s (%d features)",
                                     catName.c_str(), tooltip, catCount);
                            ImGui::SetTooltip("%s", tooltipBuf);
                        }
                    }

                    // Click detection for navigation
                    if (hovered && !isCurrent && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                        manager_->navigate(nova::MenuManager::Direction::Up);   // reset depth
                        manager_->navigate(nova::MenuManager::Direction::Right); // enter submenu
                        currentIdx = static_cast<int>(i);
                    }
                }
            }

            // Restore clip rect if we pushed one
            if (totalIconsH > sidebarH) {
                ImGui::GetWindowDrawList()->PopClipRect();
            }

            // Push past sidebar (only on top level)
            if (isTopLevel) {
                ImGui::Dummy(ImVec2(SIDEBAR_W, availContentH));
            }
        }  // end sidebar block

        // --- Right content panel: two-column card grid ----------------------
        {
                // contentX and availW are set above based on depth level.

            // --- Phase 5: Cherax-style Online Tab View -------------------------
            if (sub && sub->label() == "Online" && search_.empty()) {
                syncOnlineState();
                float colW = (availW - CARD_PAD * 2 - CARD_GAP) * 0.5f;
                float leftX = contentX + CARD_PAD;
                float rightX = leftX + colW + CARD_GAP;
                float topY = contentTop + 4.0f;
                float panelH = std::max(240.0f, availContentH - 12.0f);

                // Left Card: Player List & Player Selection Dropdown
                ImGui::SetCursorScreenPos(ImVec2(leftX, topY));
                ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 12.0f));
                ImGui::BeginChild("##OnlinePlayerCard", ImVec2(colW, panelH), true);
                ImGui::TextColored(ImVec4(0.20f, 0.65f, 1.00f, 1.00f), "PLAYERS (%zu)", cached_online_players_.size());
                ImGui::Separator();

                std::string preview = selectedOnlinePlayerName();
                if (preview.empty()) preview = "No Players";
                ImGui::SetNextItemWidth(-1.0f);
                if (ImGui::BeginCombo("##OnlinePlayerDropdown", preview.c_str())) {
                    for (std::size_t idx = 0; idx < cached_online_players_.size(); ++idx) {
                        bool isSel = (idx == selected_online_player_idx_);
                        if (ImGui::Selectable(cached_online_players_[idx].c_str(), isSel)) {
                            selectOnlinePlayer(idx);
                        }
                        if (isSel) ImGui::SetItemDefaultFocus();
                    }
                    ImGui::EndCombo();
                }
                ImGui::Spacing();
                for (std::size_t idx = 0; idx < cached_online_players_.size(); ++idx) {
                    bool isSel = (idx == selected_online_player_idx_);
                    char rowBuf[128];
                    snprintf(rowBuf, sizeof(rowBuf), "[%zu] %s", idx + 1, cached_online_players_[idx].c_str());
                    if (ImGui::Selectable(rowBuf, isSel)) {
                        selectOnlinePlayer(idx);
                    }
                }
                ImGui::EndChild();

                // Right Top Card: Real-time Session Info Panel
                float infoH = panelH * 0.44f;
                float featH = panelH - infoH - CARD_GAP;
                auto info = getSessionInfoDisplay();

                ImGui::SetCursorScreenPos(ImVec2(rightX, topY));
                ImGui::BeginChild("##OnlineSessionInfoCard", ImVec2(colW, infoH), true);
                ImGui::TextColored(ImVec4(0.20f, 0.65f, 1.00f, 1.00f), "SESSION INFO");
                ImGui::Separator();
                ImGui::Text("Type: %s", info.sessionType.c_str());
                ImGui::Text("Players: %d / %d", info.currentPlayers, info.maxPlayers);
                ImGui::Text("Host: %s", info.isHost ? "Local Player (Host)" : "Remote Host");
                ImGui::Text("Privacy: %s", info.isInviteOnly ? "Invite Only" : "Public");
                ImGui::Spacing();
                if (ImGui::Button("Start Session", ImVec2(colW * 0.45f, 0.0f))) {
                    nova::features::OnlineState::instance().startLiveSession(
                        nova::features::OnlineSession::Type::FreeMode, info.isInviteOnly);
                }
                ImGui::SameLine();
                if (ImGui::Button("End Session", ImVec2(colW * 0.45f, 0.0f))) {
                    nova::features::OnlineState::instance().endLiveSession();
                }
                bool inviteOnly = info.isInviteOnly;
                if (ImGui::Checkbox("Invite-Only Session", &inviteOnly)) {
                    nova::features::OnlineState::instance().setPublic(!inviteOnly);
                }
                ImGui::EndChild();

                // Right Bottom Card: Online Feature Controls
                ImGui::SetCursorScreenPos(ImVec2(rightX, topY + infoH + CARD_GAP));
                ImGui::BeginChild("##OnlineFeatureControlsCard", ImVec2(colW, featH), true);
                ImGui::TextColored(ImVec4(0.20f, 0.65f, 1.00f, 1.00f), "ONLINE ACTIONS");
                ImGui::Separator();
                if (ImGui::Button("Join Selected Player", ImVec2(-1.0f, 0.0f))) {
                    triggerOnlineFeature("join_player");
                }
                if (ImGui::Button("Invite Selected Player", ImVec2(-1.0f, 0.0f))) {
                    triggerOnlineFeature("invite_player");
                }
                if (ImGui::Button("Teleport To Player", ImVec2(-1.0f, 0.0f))) {
                    triggerOnlineFeature("teleport_to_player");
                }
                if (ImGui::Button("Refresh Player Stats", ImVec2(-1.0f, 0.0f))) {
                    triggerOnlineFeature("player_stats");
                }
                if (ImGui::Button("Sync Session Info", ImVec2(-1.0f, 0.0f))) {
                    triggerOnlineFeature("session_info");
                }
                ImGui::Spacing();
                ImGui::Separator();
                static int joinModeIdx = 0;
                const char* joinModes[] = {"Spectate", "Follow", "Teleport To"};
                ImGui::Combo("Join Mode", &joinModeIdx, joinModes, 3);
                static int invModeIdx = 0;
                const char* invModes[] = {"Free Mode", "Mission", "Heist"};
                ImGui::Combo("Invite Mode", &invModeIdx, invModes, 3);
                static int tpModeIdx = 0;
                const char* tpModes[] = {"Behind", "Above", "Next To"};
                ImGui::Combo("Teleport Mode", &tpModeIdx, tpModes, 3);
                static int statsViewIdx = 0;
                const char* statsViews[] = {"Overview", "Kills/Deaths", "Money Earned", "Play Time"};
                ImGui::Combo("Stats View", &statsViewIdx, statsViews, 4);
                auto& os = nova::features::OnlineState::instance();
                ImGui::TextColored(ImVec4(0.58f, 0.72f, 0.95f, 1.00f),
                    "Rank: %d | Cash: $%.0f | Bank: $%.0f | Level: %d",
                    os.rank(), os.money(), os.bank(), os.level());
                ImGui::EndChild();
                ImGui::PopStyleVar();

                return false;
            }

            constexpr float CARD_H       = 125.0f;  // reduced to 125px — guarantees 12px+ footer clearance
            constexpr float CARD_HEADER  = 36.0f;

            // Calculate card width and number of columns
            int cols = availW >= 420 ? 2 : 1;
            float cardAreaW = availW - CARD_PAD * 2;
            float singleCardW = (cardAreaW - (cols - 1) * CARD_GAP) / cols;

            // Visible-item category mapping.
            struct VisItem {
                const Item* item = nullptr;
                int catIdx = -1;       // 0=self, 1=weapons, 2=world, 3=player
                int localIdx = -1;     // position within that category's items
                int navSubmenu = -1;   // index of parent submenu for navigation (global search)
            };

            // Helper: lowercase comparison for search.
            auto matchesSearch = [](const std::string& label, const std::string& query) {
                if (query.empty()) return true;
                std::string lowerLabel = label;
                std::transform(lowerLabel.begin(), lowerLabel.end(),
                               lowerLabel.begin(), ::tolower);
                std::string lowerSearch = query;
                std::transform(lowerSearch.begin(), lowerSearch.end(),
                               lowerSearch.begin(), ::tolower);
                return lowerLabel.find(lowerSearch) != std::string::npos;
            };

            // Helper: map submenu label to category index.
            auto getCatIdx = [](const std::string& label) -> int {
                if (label == "Self" || label == "Player")       return 0;
                if (label == "Weapons" || label == "Weapon")     return 1;
                if (label == "World")                            return 2;
                if (label == "Pedestrians" || label == "NPC")    return 3;
                return -1;
            };

            // Collect visible items.
            std::vector<VisItem> visItems;
            auto* root = manager_ ? manager_->getRoot() : nullptr;

            if (!search_.empty()) {
                // --- Global search: collect matching items from ALL submenus --------
                if (root) {
                    for (size_t si = 0; si < root->size(); ++si) {
                        const Item* smItem = root->at(si);
                        if (!smItem || smItem->type() != MenuItemType::Submenu) continue;
                        const Submenu* sm = static_cast<const Submenu*>(smItem);

                        for (size_t i = 0; i < sm->size(); ++i) {
                            const Item* item = sm->at(i);
                            if (!item || item->type() == MenuItemType::Submenu) continue;
                            if (!matchesSearch(item->label(), search_)) continue;

                            int catIdx = getCatIdx(sm->label());
                            VisItem vi{item, catIdx, static_cast<int>(i), static_cast<int>(si)};
                            visItems.push_back(vi);
                        }
                    }
                }
            } else {
                // --- Normal mode: items from current submenu only -------------------
                for (size_t i = 0; i < sub->size(); ++i) {
                    const Item* item = sub->at(i);
                    if (!item) continue;
                    // At depth > 0, skip Submenu items (they are navigation nodes).
                    // At depth 0, render them as cards so the root panel is not empty.
                    if (item->type() == MenuItemType::Submenu && manager_->depth() > 0) continue;

                    // Determine category index from submenu label.
                    int catIdx = -1;
                    if (sub && !sub->label().empty()) {
                        catIdx = getCatIdx(sub->label());
                    }

                    // Hard cap: max 4 visible cards (2x2 grid) to fit within window.
                    if (static_cast<int>(visItems.size()) >= cols * 2) break;

                    VisItem vi{item, catIdx, static_cast<int>(i), -1};
                    visItems.push_back(vi);
                }
            }

            // Calculate rows needed
            int rowsNeeded = (visItems.size() + cols - 1) / cols;
            float totalContentH = rowsNeeded * (CARD_H + CARD_GAP) - CARD_GAP;

            // Clamp to available height -- stop rendering if overflow
            if (totalContentH > availContentH + CARD_H) {
                int maxRows = static_cast<int>((availContentH) / (CARD_H + CARD_GAP)) + 1;
                visItems.resize(std::min(visItems.size(),
                                             static_cast<size_t>(maxRows * cols)));
            }

            // Render cards
            for (size_t idx = 0; idx < visItems.size(); ++idx) {
                const VisItem& vi = visItems[idx];
                const Item* item = vi.item;
                int colIdx = static_cast<int>(idx % cols);
                int rowIdx = static_cast<int>(idx / cols);

                float cardX = contentX + CARD_PAD + colIdx * (singleCardW + CARD_GAP);
                float cardY = contentTop + rowIdx * (CARD_H + CARD_GAP);

                // Stop if below available area -- ensure ≥15px padding below last card before footer.
                constexpr float MIN_FOOTER_GAP = 63.0f; // 40px footer + 15px pad + 8px FOOTER_Y_OFFSET
                if (cardY > winPos.y + availH - MIN_FOOTER_GAP) break;

                bool isCurrent = (manager_->depth() > 0 && static_cast<int>(idx) == manager_->selectedIndex());
                bool hovered = ImGui::IsMouseHoveringRect(
                    ImVec2(cardX, cardY), ImVec2(cardX + singleCardW, cardY + CARD_H));

                // Draw card background
                ImU32 bgCol = isCurrent ? col(0.08f, 0.18f, 0.35f)
                         : (hovered ? col(0.07f, 0.14f, 0.28f) : BG_CARD);
                ImGui::GetWindowDrawList()->AddRectFilled(
                    ImVec2(cardX, cardY), ImVec2(cardX + singleCardW, cardY + CARD_H),
                    bgCol, 10.0f);

                // Border
                ImU32 borderCol = isCurrent ? BORDER_ACTIVE
                         : (hovered ? col(0.20f, 0.65f, 1.00f, 0.70f) : BORDER_SUBTLE);
                ImGui::GetWindowDrawList()->AddRect(
                    ImVec2(cardX, cardY), ImVec2(cardX + singleCardW, cardY + CARD_H),
                    borderCol, 10.0f, 0, 1.5f);

                // Left-edge blue accent bar
                float accentH = hovered ? CARD_H : (isCurrent ? CARD_H : CARD_H * 0.4f);
                ImU32 accentCol = isCurrent ? BLUE_BRIGHT
                         : (hovered ? BLUE_SECONDARY : col(0.141f, 0.522f, 0.980f, 0.20f));
                ImGui::GetWindowDrawList()->AddRectFilled(
                    ImVec2(cardX, cardY), ImVec2(cardX + 3.0f, cardY + accentH),
                    accentCol, 10.0f);

                // Top subtle highlight
                ImGui::GetWindowDrawList()->AddLine(
                    ImVec2(cardX + 1, cardY + 1),
                    ImVec2(cardX + singleCardW - 1, cardY + 1),
                    col(0.15f, 0.35f, 0.60f, hovered ? 0.25f : 0.12f));

                // Card title -- centered at top (rendered once, no duplicate)
                ImVec2 titlePos(ImVec2(cardX + singleCardW / 2.0f -
                            ImGui::CalcTextSize(item->label().c_str()).x / 2.0f,
                            cardY + 10.0f));
                ImGui::GetWindowDrawList()->AddText(titlePos, TEXT_PRIMARY, item->label().c_str());

                // Global search: show parent submenu badge below title.
                if (vi.navSubmenu >= 0 && root) {
                    const Item* navItem = root->at(static_cast<size_t>(vi.navSubmenu));
                    if (navItem && navItem->type() == MenuItemType::Submenu) {
                        const Submenu* navSm = static_cast<const Submenu*>(navItem);
                        const char* parentLabel = navSm->label().c_str();
                        float badgeW = ImGui::CalcTextSize(parentLabel).x + 16.0f;
                        float badgeH = 20.0f;
                        float badgeX = cardX + (singleCardW - badgeW) / 2.0f;
                        float badgeY = cardY + CARD_HEADER - 2.0f;

                        // Subtle badge background
                        ImGui::GetWindowDrawList()->AddRectFilled(
                            ImVec2(badgeX, badgeY),
                            ImVec2(badgeX + badgeW, badgeY + badgeH),
                            col(0.141f, 0.522f, 0.980f, 0.12f), 4.0f);
                        ImGui::GetWindowDrawList()->AddRect(
                            ImVec2(badgeX, badgeY),
                            ImVec2(badgeX + badgeW, badgeY + badgeH),
                            col(0.141f, 0.522f, 0.980f, 0.30f), 4.0f, 0, 1.0f);

                        ImVec2 badgeTextPos(ImVec2(badgeX + 8.0f, badgeY + 3.0f));
                        ImGui::GetWindowDrawList()->AddText(badgeTextPos, TEXT_SECONDARY, parentLabel);
                    }
                }

                // Thin blue divider below title
                ImGui::GetWindowDrawList()->AddLine(
                    ImVec2(cardX + 16.0f, cardY + CARD_HEADER),
                    ImVec2(cardX + singleCardW - 16.0f, cardY + CARD_HEADER),
                    col(0.141f, 0.522f, 0.980f, 0.30f));

                // Card body: render control
                float bodyY = cardY + CARD_HEADER + 8;
                float bodyW = singleCardW - CARD_PAD * 2;

                switch (item->type()) {
                    case MenuItemType::Toggle: {
                        auto* toggle = static_cast<const Toggle*>(item);
                        bool val = const_cast<Toggle*>(toggle)->value();

                        // Sync with MenuState for persistent card control state.
                        if (vi.catIdx >= 0) {
                            bool& msVal = getToggleRef(menu_state_, vi.catIdx, vi.localIdx);
                            if (msVal != val) { const_cast<Toggle*>(toggle)->setValue(msVal); val = msVal; }
                        }

                        ImVec2 ctrlPos(cardX + CARD_PAD, bodyY);

                        // CustomToggle row: label left, blue circular indicator right
                        // Label
                        ImVec2 lblPos(ImVec2(ctrlPos.x, ctrlPos.y + 6.0f));
                        ImGui::GetWindowDrawList()->AddText(lblPos, TEXT_SECONDARY, item->label().c_str());

                        // Shortcut badge (right side of label row)
                        {
                            auto sit = shortcuts_.find(item->label());
                            if (sit != shortcuts_.end() && !sit->second.empty()) {
                                const char* shortcut = sit->second.c_str();
                                ImVec2 scSize = ImGui::CalcTextSize(shortcut);
                                const float badgeX = cardX + singleCardW - CARD_PAD - scSize.x - 8.0f;
                                const float badgeY = ctrlPos.y + 6.0f;
                                ImGui::GetWindowDrawList()->AddRectFilled(
                                    ImVec2(badgeX - 3.0f, badgeY - 1.0f),
                                    ImVec2(badgeX + scSize.x + 3.0f, badgeY + scSize.y + 2.0f),
                                    col(0.141f, 0.522f, 0.980f, 0.20f), 4.0f);
                                ImVec2 scPos(badgeX, badgeY);
                                ImGui::GetWindowDrawList()->AddText(scPos, col(0.60f, 0.80f, 1.00f, 0.80f), shortcut);
                            }
                        }

                        // Blue pill track background (right-aligned)
                        float trackX = cardX + singleCardW - CARD_PAD - 52.0f;
                        ImU32 trackCol = val ? BLUE_PRIMARY : col(0.08f, 0.14f, 0.22f, 0.45f);
                        ImGui::GetWindowDrawList()->AddRectFilled(
                            ImVec2(trackX, ctrlPos.y + 18.0f),
                            ImVec2(trackX + 52.0f, ctrlPos.y + 46.0f),
                            trackCol, 14.0f);

                        // Thumb circle (blue when active)
                        float thumbX = val ? (trackX + 36.0f) : (trackX + 6.0f);
                        ImU32 thumbCol = val ? BLUE_BRIGHT : col(0.25f, 0.40f, 0.60f);
                        ImGui::GetWindowDrawList()->AddCircleFilled(
                            ImVec2(thumbX + 8, ctrlPos.y + 18.0f + 14.0f), 10.0f, thumbCol);

                        // Thumb glow when active
                        if (val) {
                            ImGui::GetWindowDrawList()->AddCircleFilled(
                                ImVec2(thumbX + 8, ctrlPos.y + 18.0f + 14.0f), 14.0f,
                                col(0.141f, 0.522f, 0.980f, 0.25f));
                        }

                        // Status text below thumb circle (not overlapping)
                        ImVec2 statusPos(ImVec2(trackX + 26.0f - ImGui::CalcTextSize(val ? "ON" : "OFF").x / 2.0f,
                                                ctrlPos.y + 18.0f + 32.0f));
                        ImGui::GetWindowDrawList()->AddText(statusPos,
                            val ? BLUE_SECONDARY : TEXT_DIM, val ? "ON" : "OFF");

                        // Click detection for toggle
                        ImVec2 mouse = ImGui::GetIO().MousePos;
                        bool hit = (mouse.x >= trackX && mouse.x <= trackX + 52.0f &&
                                    mouse.y >= ctrlPos.y + 18.0f && mouse.y <= ctrlPos.y + 46.0f);
                        if (hit && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                            bool newVal = !val;
                            const_cast<Toggle*>(toggle)->setValue(newVal);
                            if (vi.catIdx >= 0) getToggleRef(menu_state_, vi.catIdx, vi.localIdx) = newVal;
                        }

                        // Hover tooltip
                        if (hovered) {
                            ImGui::SetTooltip("Toggle %s", item->label().c_str());
                        }
                        break;
                    }

                    case MenuItemType::IntRange: {
                        auto* range = static_cast<const IntRange*>(item);
                        int val = range->value();

                        // Sync with MenuState for persistent card control state.
                        if (vi.catIdx >= 0) {
                            float msVal = getNumericRef(menu_state_, vi.catIdx, vi.localIdx);
                            int msInt = static_cast<int>(msVal);
                            if (msInt != val) { const_cast<IntRange*>(range)->setValue(msInt); val = msInt; }
                        }

                        // --- Compact custom slider widget (Fix 2) -------------------------
                        // Layout: one compact row (28px total height) inside card bounds.
                        // Row A (top): label left, formatted value right.
                        // Row B (bottom): 6px electric-blue progress track + grabber dot.

                        const float sliderY = bodyY;                          // top of widget area
                        const float trackW  = singleCardW - CARD_PAD * 2;    // inner width
                        const float trackH  = 6.0f;
                        const float trackX  = cardX + CARD_PAD;
                        const float trackY  = sliderY + 26.0f;               // clean clearance below label row

                        // Value text on right side of label row
                        char valBuf[16];
                        snprintf(valBuf, sizeof(valBuf), "%d", val);
                        const float valW = ImGui::CalcTextSize(valBuf).x;
                        ImVec2 valPos(cardX + singleCardW - 14.0f - valW, sliderY + 7.0f);
                        ImGui::GetWindowDrawList()->AddText(valPos, BLUE_BRIGHT, valBuf);

                        // Label on left side of label row
                        ImVec2 lblPos(cardX + CARD_PAD, sliderY + 7.0f);
                        ImGui::GetWindowDrawList()->AddText(lblPos, TEXT_SECONDARY, item->label().c_str());

                        // Shortcut badge (right side of label row, left of value)
                        {
                            auto sit = shortcuts_.find(item->label());
                            if (sit != shortcuts_.end() && !sit->second.empty()) {
                                const char* shortcut = sit->second.c_str();
                                ImVec2 scSize = ImGui::CalcTextSize(shortcut);
                                const float badgeX = cardX + singleCardW - 14.0f - valW - scSize.x - 12.0f;
                                const float badgeY = sliderY + 7.0f;
                                ImGui::GetWindowDrawList()->AddRectFilled(
                                    ImVec2(badgeX - 3.0f, badgeY - 1.0f),
                                    ImVec2(badgeX + scSize.x + 3.0f, badgeY + scSize.y + 2.0f),
                                    col(0.141f, 0.522f, 0.980f, 0.20f), 4.0f);
                                ImVec2 scPos(badgeX, badgeY);
                                ImGui::GetWindowDrawList()->AddText(scPos, col(0.60f, 0.80f, 1.00f, 0.80f), shortcut);
                            }
                        }

                        // Progress track background
                        ImGui::GetWindowDrawList()->AddRectFilled(
                            ImVec2(trackX, trackY),
                            ImVec2(trackX + trackW, trackY + trackH),
                            col(0.055f, 0.075f, 0.115f), 3.0f);

                        // Filled portion (electric-blue progress)
                        const float frac = range->max() != range->min()
                            ? (static_cast<float>(val - range->min()) / (range->max() - range->min()))
                            : 0.0f;
                        const float clampedFrac = std::clamp(frac, 0.0f, 1.0f);
                        if (clampedFrac > 0.001f) {
                            ImGui::GetWindowDrawList()->AddRectFilled(
                                ImVec2(trackX, trackY),
                                ImVec2(trackX + trackW * clampedFrac, trackY + trackH),
                                col(0.141f, 0.522f, 0.980f, 0.65f), 3.0f);
                        }

                        // Circular grabber dot at progress endpoint
                        const float grabX = trackX + trackW * clampedFrac;
                        const float grabY = trackY + trackH / 2.0f;
                        ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(grabX, grabY), 8.5f, col(0.20f, 0.65f, 1.00f, 0.25f));
                        ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(grabX, grabY), 5.5f, BLUE_BRIGHT);
                        ImGui::GetWindowDrawList()->AddCircle(ImVec2(grabX, grabY), 5.5f, TEXT_PRIMARY, 16, 1.2f);

                        // Interaction: detect hover and click on the slider area
                        ImVec2 mousePos = ImGui::GetIO().MousePos;
                        bool sliderHovered = (mousePos.x >= trackX && mousePos.x <= trackX + trackW &&
                                              mousePos.y >= trackY - 6.0f && mousePos.y <= trackY + trackH + 6.0f);

                        if (sliderHovered && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                            const float newFrac = std::clamp((mousePos.x - trackX) / trackW, 0.0f, 1.0f);
                            int newVal = static_cast<int>(range->min() + newFrac * (range->max() - range->min()));
                            newVal = std::clamp(newVal, range->min(), range->max());
                            const_cast<IntRange*>(range)->setValue(newVal);
                            val = newVal;
                            if (vi.catIdx >= 0) {
                                setNumericRef(menu_state_, vi.catIdx, vi.localIdx, static_cast<float>(val));
                            }
                        }

                        // Hover tooltip
                        if (hovered && sliderHovered) {
                            char tip[64];
                            snprintf(tip, sizeof(tip), "%s: %d (range %d-%d)",
                                     item->label().c_str(), val, range->min(), range->max());
                            ImGui::SetTooltip("%s", tip);
                        }
                        break;
                    }

                    case MenuItemType::FloatRange: {
                        auto* range = static_cast<const FloatRange*>(item);
                        float val = range->value();

                        // Sync with MenuState for persistent card control state.
                        if (vi.catIdx >= 0) {
                            float msVal = getNumericRef(menu_state_, vi.catIdx, vi.localIdx);
                            if (msVal != val) { const_cast<FloatRange*>(range)->setValue(msVal); val = msVal; }
                        }

                        // --- Compact custom slider widget (Fix 2 — FloatRange) ---------------
                        // Layout: one compact row (28px total height) inside card bounds.
                        // Row A (top): label left, formatted value right.
                        // Row B (bottom): 6px electric-blue progress track + grabber dot.

                        const float sliderY = bodyY;                          // top of widget area
                        const float trackW  = singleCardW - CARD_PAD * 2;    // inner width
                        const float trackH  = 6.0f;
                        const float trackX  = cardX + CARD_PAD;
                        const float trackY  = sliderY + 26.0f;               // clean clearance below label row

                        // Value text on right side of label row
                        char valBuf[24];
                        snprintf(valBuf, sizeof(valBuf), "%.1f", val);
                        const float valW = ImGui::CalcTextSize(valBuf).x;
                        ImVec2 valPos(cardX + singleCardW - 14.0f - valW, sliderY + 7.0f);
                        ImGui::GetWindowDrawList()->AddText(valPos, BLUE_BRIGHT, valBuf);

                        // Label on left side of label row
                        ImVec2 lblPos(cardX + CARD_PAD, sliderY + 7.0f);
                        ImGui::GetWindowDrawList()->AddText(lblPos, TEXT_SECONDARY, item->label().c_str());

                        // Shortcut badge (right side of label row, left of value)
                        {
                            auto sit = shortcuts_.find(item->label());
                            if (sit != shortcuts_.end() && !sit->second.empty()) {
                                const char* shortcut = sit->second.c_str();
                                ImVec2 scSize = ImGui::CalcTextSize(shortcut);
                                const float badgeX = cardX + singleCardW - 14.0f - valW - scSize.x - 12.0f;
                                const float badgeY = sliderY + 7.0f;
                                ImGui::GetWindowDrawList()->AddRectFilled(
                                    ImVec2(badgeX - 3.0f, badgeY - 1.0f),
                                    ImVec2(badgeX + scSize.x + 3.0f, badgeY + scSize.y + 2.0f),
                                    col(0.141f, 0.522f, 0.980f, 0.20f), 4.0f);
                                ImVec2 scPos(badgeX, badgeY);
                                ImGui::GetWindowDrawList()->AddText(scPos, col(0.60f, 0.80f, 1.00f, 0.80f), shortcut);
                            }
                        }

                        // Progress track background
                        ImGui::GetWindowDrawList()->AddRectFilled(
                            ImVec2(trackX, trackY),
                            ImVec2(trackX + trackW, trackY + trackH),
                            col(0.055f, 0.075f, 0.115f), 3.0f);

                        // Filled portion (electric-blue progress)
                        const float frac = range->max() != range->min()
                            ? ((val - range->min()) / (range->max() - range->min()))
                            : 0.0f;
                        const float clampedFrac = std::clamp(frac, 0.0f, 1.0f);
                        if (clampedFrac > 0.001f) {
                            ImGui::GetWindowDrawList()->AddRectFilled(
                                ImVec2(trackX, trackY),
                                ImVec2(trackX + trackW * clampedFrac, trackY + trackH),
                                col(0.141f, 0.522f, 0.980f, 0.65f), 3.0f);
                        }

                        // Circular grabber dot at progress endpoint
                        const float grabX = trackX + trackW * clampedFrac;
                        const float grabY = trackY + trackH / 2.0f;
                        ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(grabX, grabY), 8.5f, col(0.20f, 0.65f, 1.00f, 0.25f));
                        ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(grabX, grabY), 5.5f, BLUE_BRIGHT);
                        ImGui::GetWindowDrawList()->AddCircle(ImVec2(grabX, grabY), 5.5f, TEXT_PRIMARY, 16, 1.2f);

                        // Interaction: detect hover and click on the slider area
                        ImVec2 mousePos = ImGui::GetIO().MousePos;
                        bool sliderHovered = (mousePos.x >= trackX && mousePos.x <= trackX + trackW &&
                                              mousePos.y >= trackY - 6.0f && mousePos.y <= trackY + trackH + 6.0f);

                        if (sliderHovered && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                            const float newFrac = std::clamp((mousePos.x - trackX) / trackW, 0.0f, 1.0f);
                            float newVal = range->min() + newFrac * (range->max() - range->min());
                            newVal = std::clamp(newVal, range->min(), range->max());
                            const_cast<FloatRange*>(range)->setValue(newVal);
                            val = newVal;
                            if (vi.catIdx >= 0) {
                                setNumericRef(menu_state_, vi.catIdx, vi.localIdx, val);
                            }
                        }

                        // Hover tooltip
                        if (hovered && sliderHovered) {
                            char tip[64];
                            snprintf(tip, sizeof(tip), "%s: %.1f (range %.1f-%.1f)",
                                     item->label().c_str(), val, range->min(), range->max());
                            ImGui::SetTooltip("%s", tip);
                        }
                        break;
                    }

                    case MenuItemType::Choice: {
                        auto* choice = static_cast<const Choice*>(item);
                        int idxVal = const_cast<Choice*>(choice)->index();

                        // Sync with MenuState for persistent card control state.
                        if (vi.catIdx == 2) {  // World category — weather_index
                            int& msWeather = menu_state_.weather_index;
                            if (msWeather != idxVal) { const_cast<Choice*>(choice)->setIndex(msWeather); idxVal = msWeather; }

                            // Styled dropdown button with blue pill look
                            ImVec2 ctrlPos(cardX + CARD_PAD, bodyY);
                            ImVec2 ctrlSize(bodyW, 34.0f);

                            bool btnHovered = ImGui::IsMouseHoveringRect(
                                ctrlPos, ImVec2(ctrlPos.x + ctrlSize.x, ctrlPos.y + ctrlSize.y));

                            // Background
                            ImU32 bgCol = btnHovered ? col(0.08f, 0.18f, 0.35f) : col(0.055f, 0.075f, 0.115f);
                            ImGui::GetWindowDrawList()->AddRectFilled(ctrlPos,
                                ImVec2(ctrlPos.x + ctrlSize.x, ctrlPos.y + ctrlSize.y), bgCol, 8.0f);

                            // Border
                            ImU32 borderCol = btnHovered ? BORDER_ACTIVE : BORDER_SUBTLE;
                            ImGui::GetWindowDrawList()->AddRect(ctrlPos,
                                ImVec2(ctrlPos.x + ctrlSize.x, ctrlPos.y + ctrlSize.y),
                                borderCol, 8.0f, 0, 1.5f);

                            // Label on left
                            ImVec2 lblPos(ImVec2(ctrlPos.x + 10.0f, ctrlPos.y + 7.0f));
                            ImGui::GetWindowDrawList()->AddText(lblPos, TEXT_SECONDARY, item->label().c_str());

                            // Shortcut badge (between label and value)
                            {
                                auto sit = shortcuts_.find(item->label());
                                if (sit != shortcuts_.end() && !sit->second.empty()) {
                                    const char* shortcut = sit->second.c_str();
                                    ImVec2 scSize = ImGui::CalcTextSize(shortcut);
                                    const float badgeX = ctrlPos.x + ctrlSize.x - 14.0f
                                        - ImGui::CalcTextSize(choice->current().c_str()).x - scSize.x - 18.0f;
                                    const float badgeY = ctrlPos.y + 8.0f;
                                    ImGui::GetWindowDrawList()->AddRectFilled(
                                        ImVec2(badgeX - 3.0f, badgeY - 1.0f),
                                        ImVec2(badgeX + scSize.x + 3.0f, badgeY + scSize.y + 2.0f),
                                        col(0.141f, 0.522f, 0.980f, 0.20f), 4.0f);
                                    ImVec2 scPos(badgeX, badgeY);
                                    ImGui::GetWindowDrawList()->AddText(scPos, col(0.60f, 0.80f, 1.00f, 0.80f), shortcut);
                                }
                            }

                            // Current value on right (blue)
                            ImVec2 valLblPos(ImVec2(ctrlPos.x + ctrlSize.x - 14.0f -
                                        ImGui::CalcTextSize(choice->current().c_str()).x,
                                        ctrlPos.y + 7.0f));
                            ImGui::GetWindowDrawList()->AddText(valLblPos, BLUE_SECONDARY,
                                                                choice->current().c_str());

                            // Chevron on far right with 18px padding before it (Fix 3)
                            float valTextW = ImGui::CalcTextSize(choice->current().c_str()).x;
                            float chevX = ctrlPos.x + ctrlSize.x - 14.0f - valTextW - 6.0f - 18.0f;
                            float chevY = ctrlPos.y + ctrlSize.y / 2.0f;
                            ImGui::GetWindowDrawList()->AddLine(
                                ImVec2(chevX, chevY - 3.0f), ImVec2(chevX + 6.0f, chevY - 3.0f), TEXT_SECONDARY);
                            ImGui::GetWindowDrawList()->AddLine(
                                ImVec2(chevX + 1.5f, chevY - 1.5f), ImVec2(chevX + 4.5f, chevY - 1.5f), TEXT_SECONDARY);

                            // Click to cycle (opens native combo for selection)
                            if (btnHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                                ImGui::SetCursorPosX(ctrlPos.x);
                                ImGui::SetCursorPosY(ctrlPos.y - 2);

                                std::vector<const char*> labels;
                                for (auto& s : choice->options()) labels.push_back(s.c_str());

                                ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.055f, 0.075f, 0.115f, 1.0f));
                                ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.08f, 0.12f, 0.18f, 1.0f));
                                ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, ImVec4(0.035f, 0.045f, 0.065f, 1.0f));
                                ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, ImVec4(0.141f, 0.522f, 0.980f, 1.0f));
                                ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, ImVec4(0.16f, 0.55f, 1.00f, 1.0f));

                                if (ImGui::Combo("##combo", &idxVal, labels.data(), static_cast<int>(labels.size()))) {
                                    const_cast<Choice*>(choice)->setIndex(idxVal);
                                    menu_state_.weather_index = idxVal;
                                }
                                ImGui::PopStyleColor(5);
                            }

                            // Hover tooltip
                            if (hovered) {
                                char tip[64];
                                snprintf(tip, sizeof(tip), "%s: %s", item->label().c_str(),
                                         choice->current().c_str());
                                ImGui::SetTooltip("%s", tip);
                            }
                        } else {
                            // Fallback: no category mapping — render normally.
                            // Styled dropdown button with blue pill look
                            ImVec2 ctrlPos(cardX + CARD_PAD, bodyY);
                            ImVec2 ctrlSize(bodyW, 34.0f);

                            bool btnHovered = ImGui::IsMouseHoveringRect(
                                ctrlPos, ImVec2(ctrlPos.x + ctrlSize.x, ctrlPos.y + ctrlSize.y));

                            // Background
                            ImU32 bgCol = btnHovered ? col(0.08f, 0.18f, 0.35f) : col(0.055f, 0.075f, 0.115f);
                            ImGui::GetWindowDrawList()->AddRectFilled(ctrlPos,
                                ImVec2(ctrlPos.x + ctrlSize.x, ctrlPos.y + ctrlSize.y), bgCol, 8.0f);

                            // Border
                            ImU32 borderCol = btnHovered ? BORDER_ACTIVE : BORDER_SUBTLE;
                            ImGui::GetWindowDrawList()->AddRect(ctrlPos,
                                ImVec2(ctrlPos.x + ctrlSize.x, ctrlPos.y + ctrlSize.y),
                                borderCol, 8.0f, 0, 1.5f);

                            // Label on left
                            ImVec2 lblPos(ImVec2(ctrlPos.x + 10.0f, ctrlPos.y + 7.0f));
                            ImGui::GetWindowDrawList()->AddText(lblPos, TEXT_SECONDARY, item->label().c_str());

                            // Current value on right (blue)
                            ImVec2 valLblPos(ImVec2(ctrlPos.x + ctrlSize.x - 14.0f -
                                        ImGui::CalcTextSize(choice->current().c_str()).x,
                                        ctrlPos.y + 7.0f));
                            ImGui::GetWindowDrawList()->AddText(valLblPos, BLUE_SECONDARY,
                                                                choice->current().c_str());

                            // Chevron on far right with 18px padding before it (Fix 3)
                            float valTextW = ImGui::CalcTextSize(choice->current().c_str()).x;
                            float chevX = ctrlPos.x + ctrlSize.x - 14.0f - valTextW - 6.0f - 18.0f;
                            float chevY = ctrlPos.y + ctrlSize.y / 2.0f;
                            ImGui::GetWindowDrawList()->AddLine(
                                ImVec2(chevX, chevY - 3.0f), ImVec2(chevX + 6.0f, chevY - 3.0f), TEXT_SECONDARY);
                            ImGui::GetWindowDrawList()->AddLine(
                                ImVec2(chevX + 1.5f, chevY - 1.5f), ImVec2(chevX + 4.5f, chevY - 1.5f), TEXT_SECONDARY);

                            // Click to cycle (opens native combo for selection)
                            if (btnHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                                ImGui::SetCursorPosX(ctrlPos.x);
                                ImGui::SetCursorPosY(ctrlPos.y - 2);

                                std::vector<const char*> labels;
                                for (auto& s : choice->options()) labels.push_back(s.c_str());

                                ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.055f, 0.075f, 0.115f, 1.0f));
                                ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.08f, 0.12f, 0.18f, 1.0f));
                                ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, ImVec4(0.035f, 0.045f, 0.065f, 1.0f));
                                ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, ImVec4(0.141f, 0.522f, 0.980f, 1.0f));
                                ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, ImVec4(0.16f, 0.55f, 1.00f, 1.0f));

                                if (ImGui::Combo("##combo", &idxVal, labels.data(), static_cast<int>(labels.size()))) {
                                    const_cast<Choice*>(choice)->setIndex(idxVal);
                                }
                                ImGui::PopStyleColor(5);
                            }

                            // Hover tooltip
                            if (hovered) {
                                char tip[64];
                                snprintf(tip, sizeof(tip), "%s: %s", item->label().c_str(),
                                         choice->current().c_str());
                                ImGui::SetTooltip("%s", tip);
                            }
                        }
                        break;
                    }

                    case MenuItemType::Action: {
                        // Action button centered in card
                        ImVec2 btnSize(bodyW - 16.0f, 34.0f);
                        ImVec2 btnPos(cardX + CARD_PAD + (bodyW - btnSize.x) / 2.0f, bodyY + 4.0f);

                        bool btnHovered = ImGui::IsMouseHoveringRect(
                            btnPos, ImVec2(btnPos.x + btnSize.x, btnPos.y + btnSize.y));
                        bool btnActive = ImGui::IsItemActive();

                        // Background
                        ImU32 bgCol;
                        if (btnActive) {
                            bgCol = col(0.15f, 0.35f, 0.55f);
                        } else if (btnHovered) {
                            bgCol = col(0.12f, 0.28f, 0.48f);
                        } else {
                            bgCol = col(0.07f, 0.16f, 0.32f);
                        }
                        ImGui::GetWindowDrawList()->AddRectFilled(btnPos,
                            ImVec2(btnPos.x + btnSize.x, btnPos.y + btnSize.y), bgCol, 8.0f);

                        // Border
                        ImU32 borderCol = btnHovered ? BORDER_ACTIVE : col(0.10f, 0.22f, 0.40f, 0.40f);
                        ImGui::GetWindowDrawList()->AddRect(btnPos,
                            ImVec2(btnPos.x + btnSize.x, btnPos.y + btnSize.y),
                            borderCol, 8.0f, 0, 1.5f);

                        // Shortcut badge (top-right of button area)
                        {
                            auto sit = shortcuts_.find(item->label());
                            if (sit != shortcuts_.end() && !sit->second.empty()) {
                                const char* shortcut = sit->second.c_str();
                                ImVec2 scSize = ImGui::CalcTextSize(shortcut);
                                const float badgeX = btnPos.x + btnSize.x - scSize.x - 8.0f;
                                const float badgeY = btnPos.y + 4.0f;
                                ImGui::GetWindowDrawList()->AddRectFilled(
                                    ImVec2(badgeX - 2.0f, badgeY - 1.0f),
                                    ImVec2(badgeX + scSize.x + 2.0f, badgeY + scSize.y + 2.0f),
                                    col(0.141f, 0.522f, 0.980f, 0.20f), 4.0f);
                                ImVec2 scPos(badgeX, badgeY);
                                ImGui::GetWindowDrawList()->AddText(scPos, col(0.60f, 0.80f, 1.00f, 0.80f), shortcut);
                            }
                        }

                        // Centered button text
                        ImVec2 txtPos = ImVec2(btnPos.x + btnSize.x / 2.0f -
                                    ImGui::CalcTextSize(item->label().c_str()).x / 2.0f,
                                    btnPos.y + btnSize.y / 2.0f - 7.0f);
                        ImGui::GetWindowDrawList()->AddText(txtPos,
                            btnHovered ? BLUE_BRIGHT : TEXT_PRIMARY, item->label().c_str());

                        // Click to activate
                        if (btnHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                            const_cast<Item*>(item)->activate();
                        }

                        // Hover tooltip
                        if (hovered) {
                            char tip[64];
                            snprintf(tip, sizeof(tip), "Execute: %s", item->label().c_str());
                            ImGui::SetTooltip("%s", tip);
                        }
                        break;
                    }

                    case MenuItemType::Submenu: {
                        // Render submenu as a navigation card at depth 0 with interactive widgets.
                        const Submenu* sm = static_cast<const Submenu*>(item);
                        float bodyY = cardY + CARD_HEADER + 8;
                        float bodyW = singleCardW - CARD_PAD * 2;

                        // Row 1: CustomToggle row — label left, blue dot right
                        {
                            ImVec2 lblPos(cardX + CARD_PAD, bodyY + 6.0f);
                            ImGui::GetWindowDrawList()->AddText(lblPos, TEXT_SECONDARY, "Navigate");

                            float dotCX = cardX + singleCardW - CARD_PAD - 10.0f;
                            float dotCY = bodyY + 12.0f;
                            ImGui::GetWindowDrawList()->AddCircleFilled(
                                ImVec2(dotCX, dotCY), 6.0f, col(0.141f, 0.522f, 0.980f, 0.30f));
                            ImGui::GetWindowDrawList()->AddCircleFilled(
                                ImVec2(dotCX, dotCY), 3.5f, BLUE_PRIMARY);
                        }

                        // Row 2: Rounded blue button — "Open Menu"
                        {
                            float btnW = bodyW - 16.0f;
                            float btnH = 30.0f;
                            ImVec2 btnPos(cardX + CARD_PAD + (bodyW - btnW) / 2.0f, bodyY + 34.0f);

                            bool btnHovered = ImGui::IsMouseHoveringRect(
                                btnPos, ImVec2(btnPos.x + btnW, btnPos.y + btnH));
                            ImU32 bgCol = btnHovered ? col(0.15f, 0.45f, 0.75f, 0.65f)
                                                      : col(0.10f, 0.30f, 0.55f, 0.50f);
                            ImGui::GetWindowDrawList()->AddRectFilled(
                                btnPos, ImVec2(btnPos.x + btnW, btnPos.y + btnH), bgCol, 8.0f);
                            ImGui::GetWindowDrawList()->AddRect(
                                btnPos, ImVec2(btnPos.x + btnW, btnPos.y + btnH),
                                btnHovered ? BORDER_ACTIVE : col(0.141f, 0.522f, 0.980f, 0.35f),
                                8.0f, 0, 1.0f);

                            ImVec2 txtPos(btnPos.x + btnW / 2.0f - ImGui::CalcTextSize("Open Menu").x / 2.0f,
                                          btnPos.y + btnH / 2.0f - 7.0f);
                            ImGui::GetWindowDrawList()->AddText(txtPos, TEXT_PRIMARY, "Open Menu");

                            if (btnHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                                manager_->navigate(nova::MenuManager::Direction::Up);
                                manager_->navigate(nova::MenuManager::Direction::Right);
                            }
                        }

                        // Row 3: Numeric stepper (-/+) with item count
                        {
                            int count = static_cast<int>(sm->size());
                            float stepperY = bodyY + 72.0f;
                            float btnSize = 24.0f;
                            float spacer = 8.0f;

                            // Minus button
                            ImVec2 minusPos(cardX + CARD_PAD, stepperY);
                            bool minusHovered = ImGui::IsMouseHoveringRect(
                                minusPos, ImVec2(minusPos.x + btnSize, minusPos.y + btnSize));
                            ImGui::GetWindowDrawList()->AddRectFilled(
                                minusPos, ImVec2(minusPos.x + btnSize, minusPos.y + btnSize),
                                minusHovered ? col(0.15f, 0.45f, 0.75f, 0.55f) : col(0.08f, 0.16f, 0.30f, 0.40f),
                                6.0f);
                            ImGui::GetWindowDrawList()->AddLine(
                                ImVec2(minusPos.x + 6.0f, stepperY + btnSize / 2.0f),
                                ImVec2(minusPos.x + btnSize - 6.0f, stepperY + btnSize / 2.0f),
                                minusHovered ? TEXT_PRIMARY : col(0.58f, 0.64f, 0.72f, 0.90f), 1.5f);

                            // Count text
                            char countBuf[16];
                            snprintf(countBuf, sizeof(countBuf), "%d", count);
                            float txtW = ImGui::CalcTextSize(countBuf).x;
                            ImVec2 countPos(cardX + CARD_PAD + btnSize + spacer + (40.0f - txtW) / 2.0f, stepperY + btnSize / 2.0f - 7.0f);
                            ImGui::GetWindowDrawList()->AddText(countPos, TEXT_PRIMARY, countBuf);

                            // Plus button
                            ImVec2 plusPos(cardX + CARD_PAD + btnSize + spacer + 40.0f, stepperY);
                            bool plusHovered = ImGui::IsMouseHoveringRect(
                                plusPos, ImVec2(plusPos.x + btnSize, plusPos.y + btnSize));
                            ImGui::GetWindowDrawList()->AddRectFilled(
                                plusPos, ImVec2(plusPos.x + btnSize, plusPos.y + btnSize),
                                plusHovered ? col(0.15f, 0.45f, 0.75f, 0.55f) : col(0.08f, 0.16f, 0.30f, 0.40f),
                                6.0f);
                            ImGui::GetWindowDrawList()->AddLine(
                                ImVec2(plusPos.x + 6.0f, stepperY + btnSize / 2.0f),
                                ImVec2(plusPos.x + btnSize - 6.0f, stepperY + btnSize / 2.0f),
                                plusHovered ? TEXT_PRIMARY : col(0.58f, 0.64f, 0.72f, 0.90f), 1.5f);
                            ImGui::GetWindowDrawList()->AddLine(
                                ImVec2(plusPos.x + btnSize / 2.0f, stepperY + 6.0f),
                                ImVec2(plusPos.x + btnSize / 2.0f, stepperY + btnSize - 6.0f),
                                plusHovered ? TEXT_PRIMARY : col(0.58f, 0.64f, 0.72f, 0.90f), 1.5f);

                            if (plusHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                                manager_->navigate(nova::MenuManager::Direction::Up);
                                manager_->navigate(nova::MenuManager::Direction::Right);
                            }
                        }
                        break;
                    }
                }

            // Global search: click-to-navigate on result cards.
            if (!search_.empty() && vi.navSubmenu >= 0 && root) {
                ImVec2 mousePos = ImGui::GetIO().MousePos;
                bool cardClicked = (mousePos.x >= cardX && mousePos.x <= cardX + singleCardW &&
                                     mousePos.y >= cardY && mousePos.y <= cardY + CARD_H) &&
                                    ImGui::IsMouseClicked(ImGuiMouseButton_Left);

                if (cardClicked) {
                    // Navigate to the parent submenu and select the item.
                    manager_->navigate(nova::MenuManager::Direction::Up);   // reset to root
                    for (int i = 0; i < vi.navSubmenu; ++i) {
                        manager_->navigate(nova::MenuManager::Direction::Right);
                    }
                    // Select the item within that submenu.
                    size_t sel = static_cast<size_t>(vi.localIdx);
                    if (sel > 0 && manager_->currentSubmenu()) {
                        for (size_t i = 0; i < sel; ++i) {
                            manager_->navigate(nova::MenuManager::Direction::Down);
                        }
                    }
                }
            }
        }

        // No results message -- positioned above footer zone
        if (visItems.empty() && !search_.empty()) {
                float noResY = contentTop + std::min(availContentH * 0.35f, availContentH - FOOTER_Y_OFFSET - 40) - 10.0f;
                ImVec2 noResPos(ImVec2(contentX + availW / 2.0f - 60.0f,
                                       noResY));
                ImGui::GetWindowDrawList()->AddText(noResPos, TEXT_DIM, "No results found");
            }
        }

        // Push past content area
        ImGui::Dummy(ImVec2(0, availContentH));
    }  // end sidebar+content scope (closes { at line 410)

    // --- Settings row: theme selector + reset-to-default ----------------------
    {
        constexpr float SETTINGS_H = 56.0f;

        // Recompute contentTop for the settings panel (mirrors the content block logic).
        auto* sub_now = manager_->currentSubmenu();
        const bool is_top = sub_now && (manager_->depth() == 0);
        float contentTop_now = is_top
            ? (winPos.y + PAD_LEFT + HEADER_H + 10 + SUBTAB_H + 6 + 14 + SEARCH_H + 14)
            : (winPos.y + PAD_LEFT + HEADER_H + 72.0f);

        float settingsY = winPos.y + availH - FOOTER_Y_OFFSET - SETTINGS_H - 12.0f;
        if (settingsY < contentTop_now) settingsY = contentTop_now;

        float settingsPad = 40.0f;
        float settingsW = winW - settingsPad * 2.0f;
        ImVec2 settingsPos(winPos.x + settingsPad, settingsY);

        // Settings panel background
        ImGui::GetWindowDrawList()->AddRectFilled(
            settingsPos, ImVec2(settingsPos.x + settingsW, settingsY + SETTINGS_H),
            col(0.05f, 0.08f, 0.14f, 0.85f), 8.0f);

        // Top accent line
        ImGui::GetWindowDrawList()->AddLine(
            ImVec2(settingsPos.x + 16.0f, settingsY),
            ImVec2(settingsPos.x + settingsW - 16.0f, settingsY),
            col(0.141f, 0.522f, 0.980f, 0.20f));

        // --- Theme selector dropdown -------------------------------------------
        {
            const auto& themes = getAvailableThemes();
            int currentThemeIdx = 0;
            for (int i = 0; i < static_cast<int>(themes.size()); ++i) {
                if (themes[i] == current_theme_) { currentThemeIdx = i; break; }
            }

            float themeBtnW = 160.0f;
            float themeBtnH = 32.0f;
            ImVec2 themePos(settingsPos.x + 16.0f, settingsY + (SETTINGS_H - themeBtnH) / 2.0f);

            // Dropdown label
            ImGui::GetWindowDrawList()->AddText(
                ImVec2(themePos.x, themePos.y - 14.0f), TEXT_SECONDARY, "Theme");

            bool themeHovered = ImGui::IsMouseHoveringRect(
                themePos, ImVec2(themePos.x + themeBtnW, themePos.y + themeBtnH));

            // Dropdown background
            ImU32 themeBg = themeHovered ? col(0.08f, 0.18f, 0.35f) : col(0.055f, 0.075f, 0.115f);
            ImGui::GetWindowDrawList()->AddRectFilled(
                themePos, ImVec2(themePos.x + themeBtnW, themePos.y + themeBtnH), themeBg, 6.0f);

            // Border
            ImU32 themeBorder = themeHovered ? BORDER_ACTIVE : BORDER_SUBTLE;
            ImGui::GetWindowDrawList()->AddRect(
                themePos, ImVec2(themePos.x + themeBtnW, themePos.y + themeBtnH),
                themeBorder, 6.0f, 0, 1.5f);

            // Current theme text (left)
            ImVec2 themeTxtPos(ImVec2(themePos.x + 10.0f, themePos.y + themeBtnH / 2.0f - 7.0f));
            ImGui::GetWindowDrawList()->AddText(themeTxtPos, TEXT_PRIMARY, current_theme_.c_str());

            // Chevron (right)
            float chevX = themePos.x + themeBtnW - 18.0f;
            float chevY = themePos.y + themeBtnH / 2.0f;
            ImGui::GetWindowDrawList()->AddLine(
                ImVec2(chevX, chevY - 3.0f), ImVec2(chevX + 6.0f, chevY - 3.0f), TEXT_SECONDARY);
            ImGui::GetWindowDrawList()->AddLine(
                ImVec2(chevX + 1.5f, chevY - 1.5f), ImVec2(chevX + 4.5f, chevY - 1.5f), TEXT_SECONDARY);

            // Click to open combo — build C-string array for ImGui::Combo
            if (themeHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                std::vector<const char*> cstr_items;
                cstr_items.reserve(themes.size());
                for (const auto& t : themes) cstr_items.push_back(t.c_str());

                int comboIdx = currentThemeIdx;
                if (ImGui::Combo("##theme_combo", &comboIdx,
                            cstr_items.data(), static_cast<int>(cstr_items.size()))) {
                    current_theme_ = themes[comboIdx];
                    config_->set_string("theme", current_theme_);
                    // Apply the new theme's UI scale (re-apply font scaling).
                    applyUIScale();

                    // Persist immediately.
                    if (config_) config_->save();
                }
                ImGui::PopStyleColor(5);
            }
        }

        // --- UI Scale slider -------------------------------------------------
        {
            float scaleBtnW = 160.0f;
            float scaleBtnH = 32.0f;
            ImVec2 scalePos(settingsPos.x + settingsPad + 200.0f,
                            settingsY + (SETTINGS_H - scaleBtnH) / 2.0f);

            // Label
            ImGui::GetWindowDrawList()->AddText(
                ImVec2(scalePos.x, scalePos.y - 14.0f), TEXT_SECONDARY, "UI Scale");

            // Background pill
            float sliderX = scalePos.x + 5.0f;
            float sliderY = scalePos.y + scaleBtnH / 2.0f - 4.0f;
            float sliderW = scaleBtnW - 10.0f;
            float sliderH = 8.0f;

            // Track background
            ImGui::GetWindowDrawList()->AddRectFilled(
                ImVec2(sliderX, sliderY), ImVec2(sliderX + sliderW, sliderY + sliderH),
                col(0.055f, 0.075f, 0.115f), 4.0f);

            // Filled portion
            float scaleFrac = (static_cast<float>(ui_scale_pct_) - 50.0f) / 100.0f; // 50-200% → 0-1
            float clampedFrac = std::clamp(scaleFrac, 0.0f, 1.0f);
            if (clampedFrac > 0.001f) {
                ImGui::GetWindowDrawList()->AddRectFilled(
                    ImVec2(sliderX, sliderY),
                    ImVec2(sliderX + sliderW * clampedFrac, sliderY + sliderH),
                    BLUE_PRIMARY, 4.0f);
            }

            // Grabber dot
            float grabX = sliderX + sliderW * clampedFrac;
            ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(grabX, sliderY + sliderH / 2.0f), 6.0f, BLUE_BRIGHT);

            // Value text
            char scaleBuf[8];
            snprintf(scaleBuf, sizeof(scaleBuf), "%d%%", ui_scale_pct_);
            float valW = ImGui::CalcTextSize(scaleBuf).x;
            ImVec2 valPos(ImVec2(scalePos.x + scaleBtnW - 5.0f - valW, scalePos.y + scaleBtnH / 2.0f - 7.0f));
            ImGui::GetWindowDrawList()->AddText(valPos, BLUE_BRIGHT, scaleBuf);

            // Interaction
            ImVec2 mouse = ImGui::GetIO().MousePos;
            bool scaleHovered = (mouse.x >= sliderX && mouse.x <= sliderX + sliderW &&
                                 mouse.y >= sliderY - 6.0f && mouse.y <= sliderY + sliderH + 6.0f);
            if (scaleHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                float newFrac = std::clamp((mouse.x - sliderX) / sliderW, 0.0f, 1.0f);
                int newScale = static_cast<int>(50.0f + newFrac * 150.0f); // 50-200%
                newScale = std::clamp(newScale, 50, 200);
                ui_scale_pct_ = newScale;
                if (config_) {
                    config_->set_int("ui_scale", ui_scale_pct_);
                    applyUIScale();
                    config_->save();
                }
            }
        }

        // --- Reset to default button -------------------------------------------
        {
            constexpr float resetBtnW = 140.0f;
            constexpr float resetBtnH = 32.0f;
            ImVec2 resetPos(settingsPos.x + settingsW - resetBtnW - 16.0f,
                            settingsY + (SETTINGS_H - resetBtnH) / 2.0f);

            bool resetHovered = ImGui::IsMouseHoveringRect(
                resetPos, ImVec2(resetPos.x + resetBtnW, resetPos.y + resetBtnH));

            // Button background
            ImU32 resetBg = resetHovered ? col(0.15f, 0.35f, 0.55f) : col(0.08f, 0.16f, 0.32f);
            ImGui::GetWindowDrawList()->AddRectFilled(
                resetPos, ImVec2(resetPos.x + resetBtnW, resetPos.y + resetBtnH), resetBg, 6.0f);

            // Border
            ImU32 resetBorder = resetHovered ? col(0.50f, 0.75f, 1.00f, 0.80f) : col(0.141f, 0.522f, 0.980f, 0.35f);
            ImGui::GetWindowDrawList()->AddRect(
                resetPos, ImVec2(resetPos.x + resetBtnW, resetPos.y + resetBtnH),
                resetBorder, 6.0f, 0, 1.5f);

            // Button text (centered)
            ImVec2 resetTxtPos(ImVec2(resetPos.x + resetBtnW / 2.0f - ImGui::CalcTextSize("Reset to Defaults").x / 2.0f,
                                       resetPos.y + resetBtnH / 2.0f - 7.0f));
            ImGui::GetWindowDrawList()->AddText(resetTxtPos,
                resetHovered ? TEXT_PRIMARY : TEXT_SECONDARY, "Reset to Defaults");

            // Click handler
            if (resetHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                resetToDefaults();
                // Also call the external callback if registered.
                if (reset_callback_) {
                    reset_callback_();
                }
            }
        }
    }

    // --- Footer: detached rounded hotkey bar --------------------------------
    {
        constexpr float PAD_RIGHT = 20.0f;

        // Position footer BELOW the main window with 8px gap
        float footerY = winPos.y + availH + FOOTER_Y_OFFSET;
        float x1 = winPos.x + winW - PAD_RIGHT;

        // Detached rounded bar (smaller than full width, floating below)
        float footerPad = 40.0f;
        float footerW = x1 - winPos.x - footerPad * 2.0f;
        ImVec2 footerPos(winPos.x + footerPad, footerY);

        // Background with blue accent
        ImGui::GetWindowDrawList()->AddRectFilled(
            footerPos, ImVec2(footerPos.x + footerW, footerY + FOOTER_H),
            col(0.06f, 0.10f, 0.18f, 0.90f), 8.0f);

        // Top accent line (blue)
        ImGui::GetWindowDrawList()->AddLine(
            ImVec2(footerPos.x + 8.0f, footerY), ImVec2(footerPos.x + footerW - 8.0f, footerY),
            col(0.141f, 0.522f, 0.980f, 0.30f));

        // Crisp white hotkey hints
        const char* hint = "New Hotkey (F10)   |   Clear Hotkeys (F11)   |   Toggle Favorite (F9)";
        float hintW = ImGui::CalcTextSize(hint).x;
        ImVec2 hintPos(ImVec2(footerPos.x + footerW / 2.0f - hintW / 2.0f,
                               footerY + FOOTER_H / 2.0f - 7.0f));
        ImGui::GetWindowDrawList()->AddText(hintPos, TEXT_PRIMARY, hint);
    }

    // Close requested via X button (returned to caller)
    (void)closeRequested;

    // Draw toast notifications in bottom-right corner.
    notifications_.draw();

    // Draw confirmation dialog overlay (blocks interaction until dismissed).
    drawConfirmationDialog();

    return closeRequested;
}

// ---------------------------------------------------------------------------
// Item rendering -- all menu item types (used by nested submenus).
// ---------------------------------------------------------------------------

void MenuRenderer::renderItems() {
    if (!manager_) return;

    const Item* current = manager_->current();
    if (!current) return;

    float indent = manager_->depth() * 16.0f;
    ImGui::Indent(indent);

    switch (current->type()) {
        case MenuItemType::Action: {
            ImVec2 btnSize(-FLT_MIN, 36.0f);
            if (ImGui::Button(current->label().c_str(), btnSize)) {
                const_cast<Item*>(current)->activate();
            }
            if (ImGui::IsItemHovered() || ImGui::IsItemActive()) {
                ImVec2 bp = ImGui::GetItemRectMin();
                float bw = ImGui::GetItemRectSize().x;
                ImGui::GetWindowDrawList()->AddLine(
                    ImVec2(bp.x, bp.y + ImGui::GetItemRectSize().y + 1),
                    ImVec2(bp.x + bw, bp.y + ImGui::GetItemRectSize().y + 1),
                    col(0.141f, 0.522f, 0.980f, ImGui::IsItemHovered() ? 0.55f : 0.78f));
            }
            break;
        }

        case MenuItemType::Toggle: {
            auto* toggle = static_cast<const Toggle*>(current);
            bool val = const_cast<Toggle*>(toggle)->value();
            if (val) {
                ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.10f, 0.25f, 0.45f, 0.50f));
                ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.12f, 0.30f, 0.55f, 0.55f));
                ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImVec4(0.15f, 0.35f, 0.65f, 0.60f));
                ImGui::PushStyleColor(ImGuiCol_CheckMark, ImVec4(0.941f, 0.961f, 0.976f, 1.00f));
            }
            if (ImGui::Checkbox(toggle->label().c_str(), &val)) {
                const_cast<Toggle*>(toggle)->setValue(val);
            }
            if (val) ImGui::PopStyleColor(4);
            ImGui::TextColored(ImVec4(val ? 0.141f : 0.35f, val ? 0.522f : 0.35f, val ? 0.980f : 0.42f, 0.70f),
                               "%s", val ? "enabled" : "disabled");
            break;
        }

        case MenuItemType::IntRange: {
            auto* range = static_cast<const IntRange*>(current);
            int val = range->value();
            ImGui::Text("%s", range->label().c_str());
            ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.055f, 0.075f, 0.115f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_SliderGrab, ImVec4(0.141f, 0.522f, 0.980f, 0.70f));
            ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, ImVec4(0.16f, 0.55f, 1.00f, 0.90f));
            ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.08f, 0.12f, 0.18f, 1.0f));
            if (ImGui::SliderInt("##slider", &val, range->min(), range->max())) {
                const_cast<IntRange*>(range)->setValue(val);
            }
            ImGui::PopStyleColor(4);
            char buf[16];
            snprintf(buf, sizeof(buf), "%d", val);
            float availW = ImGui::GetContentRegionAvail().x;
            ImGui::SameLine(availW - 70.0f);
            ImGui::TextColored(ImVec4(0.141f, 0.522f, 0.980f, 0.90f), "%s", buf);
            char minBuf[16], maxBuf[16];
            snprintf(minBuf, sizeof(minBuf), "%d", range->min());
            snprintf(maxBuf, sizeof(maxBuf), "%d", range->max());
            ImGui::TextColored(ImVec4(0.28f, 0.35f, 0.45f, 1.0f), " %s     %s", minBuf, maxBuf);
            break;
        }

        case MenuItemType::FloatRange: {
            auto* range = static_cast<const FloatRange*>(current);
            float val = range->value();
            ImGui::Text("%s", range->label().c_str());
            ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.055f, 0.075f, 0.115f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_SliderGrab, ImVec4(0.141f, 0.522f, 0.980f, 0.70f));
            ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, ImVec4(0.16f, 0.55f, 1.00f, 0.90f));
            ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.08f, 0.12f, 0.18f, 1.0f));
            if (ImGui::SliderFloat("##slider", &val, range->min(), range->max())) {
                const_cast<FloatRange*>(range)->setValue(val);
            }
            ImGui::PopStyleColor(4);
            char buf[16];
            snprintf(buf, sizeof(buf), "%.1f", val);
            float availW = ImGui::GetContentRegionAvail().x;
            ImGui::SameLine(availW - 70.0f);
            ImGui::TextColored(ImVec4(0.141f, 0.522f, 0.980f, 0.90f), "%s", buf);
            char minBuf[16], maxBuf[16];
            snprintf(minBuf, sizeof(minBuf), "%.1f", range->min());
            snprintf(maxBuf, sizeof(maxBuf), "%.1f", range->max());
            ImGui::TextColored(ImVec4(0.28f, 0.35f, 0.45f, 1.0f), " %s     %s", minBuf, maxBuf);
            break;
        }

        case MenuItemType::Choice: {
            auto* choice = static_cast<const Choice*>(current);
            int idx = const_cast<Choice*>(choice)->index();
            ImGui::Text("%s", choice->label().c_str());
            std::vector<std::string> labels;
            for (auto& s : choice->options()) labels.push_back(s);
            std::vector<const char*> rawLabels;
            for (auto& s : labels) rawLabels.push_back(s.c_str());
            ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.055f, 0.075f, 0.115f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.08f, 0.12f, 0.18f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, ImVec4(0.035f, 0.045f, 0.065f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, ImVec4(0.141f, 0.522f, 0.980f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, ImVec4(0.16f, 0.55f, 1.00f, 1.0f));
            if (ImGui::Combo("##combo", &idx, rawLabels.data(), static_cast<int>(rawLabels.size()))) {
                const_cast<Choice*>(choice)->setIndex(idx);
            }
            ImGui::PopStyleColor(5);
            if (!choice->options().empty()) {
                float availW = ImGui::GetContentRegionAvail().x;
                ImGui::SameLine(availW - 100.0f);
                ImGui::TextColored(ImVec4(0.141f, 0.522f, 0.980f, 0.70f), "%s", choice->current().c_str());
            }
            break;
        }

        case MenuItemType::Submenu: {
            auto* sub = static_cast<const Submenu*>(current);
            if (ImGui::CollapsingHeader(sub->label().c_str(), ImGuiTreeNodeFlags_None)) {
                ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(10.0f, 5.0f));
                ImGui::Indent(12.0f);
                for (size_t i = 0; i < sub->size(); ++i) {
                    const Item* child = sub->at(i);
                    if (!child) continue;
                    renderItem(child);
                }
                ImGui::Unindent(12.0f);
                ImGui::PopStyleVar();
            }
            break;
        }
    }

    ImGui::Unindent(indent);
}

void MenuRenderer::renderItem(const nova::Item* item) {
    if (!item) return;
    switch (item->type()) {
        case MenuItemType::Action: {
            if (ImGui::Button(item->label().c_str(), ImVec2(-FLT_MIN, 36.0f))) {
                const_cast<Item*>(item)->activate();
            }
            break;
        }
        case MenuItemType::Toggle: {
            auto* toggle = static_cast<const Toggle*>(item);
            bool val = const_cast<Toggle*>(toggle)->value();
            if (val) {
                ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.10f, 0.25f, 0.45f, 0.50f));
                ImGui::PushStyleColor(ImGuiCol_CheckMark, ImVec4(0.941f, 0.961f, 0.976f, 1.00f));
            }
            if (ImGui::Checkbox(toggle->label().c_str(), &val)) {
                const_cast<Toggle*>(toggle)->setValue(val);
            }
            if (val) ImGui::PopStyleColor(2);
            break;
        }
        case MenuItemType::IntRange: {
            auto* range = static_cast<const IntRange*>(item);
            int val = range->value();
            ImGui::PushStyleColor(ImGuiCol_SliderGrab, ImVec4(0.141f, 0.522f, 0.980f, 0.70f));
            if (ImGui::SliderInt(range->label().c_str(), &val, range->min(), range->max())) {
                const_cast<IntRange*>(range)->setValue(val);
            }
            ImGui::PopStyleColor();
            break;
        }
        case MenuItemType::FloatRange: {
            auto* range = static_cast<const FloatRange*>(item);
            float val = range->value();
            ImGui::PushStyleColor(ImGuiCol_SliderGrab, ImVec4(0.141f, 0.522f, 0.980f, 0.70f));
            if (ImGui::SliderFloat(range->label().c_str(), &val, range->min(), range->max())) {
                const_cast<FloatRange*>(range)->setValue(val);
            }
            ImGui::PopStyleColor();
            break;
        }
        case MenuItemType::Choice: {
            auto* choice = static_cast<const Choice*>(item);
            int idx = const_cast<Choice*>(choice)->index();
            std::vector<const char*> items;
            for (auto& s : choice->options()) items.push_back(s.c_str());
            if (ImGui::Combo(choice->label().c_str(), &idx, items.data(), static_cast<int>(items.size()))) {
                const_cast<Choice*>(choice)->setIndex(idx);
            }
            break;
        }
        case MenuItemType::Submenu: {
            auto* sub = static_cast<const Submenu*>(item);
            if (ImGui::CollapsingHeader(sub->label().c_str())) {
                ImGui::Indent(10.0f);
                for (size_t i = 0; i < sub->size(); ++i) {
                    const Item* child = sub->at(i);
                    if (!child) continue;
                    renderItem(child);
                }
                ImGui::Unindent(10.0f);
            }
            break;
        }
    }
}

// ---------------------------------------------------------------------------
// MenuState field mapping helpers — map (category, type, localIndex) → field.
// Category: 0=self, 1=weapons, 2=world, 3=player.
// ---------------------------------------------------------------------------

static bool& getToggleRef(MenuState& ms, int catIdx, int idx) {
    switch (catIdx) {
        case 0: return idx == 0 ? ms.godmode_enabled : ms.no_ragdoll_enabled;
        case 1: return idx == 0 ? ms.infinite_ammo_enabled : (idx == 1 ? ms.no_recoil_enabled : ms.rapid_fire_enabled);
        case 2: return ms.freeze_time_enabled;
        case 3: return ms.spectate_enabled;
        default: return ms.godmode_enabled;
    }
}

static float getNumericRef(const MenuState& ms, int catIdx, int idx) {
    switch (catIdx) {
        case 0:
            if (idx == 0) return ms.run_speed_multiplier;
            if (idx == 1) return ms.swim_speed_multiplier;
            if (idx == 2) return ms.health;
            return ms.armor;
        case 1:
            if (idx == 0) return ms.weapon_damage_multiplier;
            if (idx == 1) return ms.reload_speed_multiplier;
            return static_cast<float>(ms.ammo_count);
        case 2:
            if (idx == 0) return ms.gravity_scale;
            return ms.time_factor;
        case 3:
            if (idx == 0) return static_cast<float>(ms.wanted_level);
            if (idx == 1) return ms.move_speed_multiplier;
            return ms.jump_force_multiplier;
        default: return 1.0f;
    }
}

static void setNumericRef(MenuState& ms, int catIdx, int idx, float val) {
    switch (catIdx) {
        case 0:
            if (idx == 0) ms.run_speed_multiplier      = val;
            else if (idx == 1) ms.swim_speed_multiplier = val;
            else if (idx == 2) ms.health                = val;
            else ms.armor                                = val;
            break;
        case 1:
            if (idx == 0) ms.weapon_damage_multiplier  = val;
            else if (idx == 1) ms.reload_speed_multiplier = val;
            else ms.ammo_count                         = static_cast<int>(val);
            break;
        case 2:
            if (idx == 0) ms.gravity_scale             = val;
            else ms.time_factor                        = val;
            break;
        case 3:
            if (idx == 0) { ms.wanted_level           = static_cast<int>(val); }
            else if (idx == 1) ms.move_speed_multiplier = val;
            else ms.jump_force_multiplier              = val;
            break;
    }
}

int MenuRenderer::getStateFieldIndex(int catIdx, MenuItemType type, int localIdx) const {
    // Returns a flat index into MenuState fields (0-20), or -1 for actions.
    static const int toggleOff[] = { 0, 6, 12, 17 };
    static const int rangeOff[]  = { 2, 9, 13, 16 };
    if (type == MenuItemType::Toggle)
        return toggleOff[std::min(3, std::max(0, catIdx))] + localIdx;
    if (type == MenuItemType::IntRange || type == MenuItemType::FloatRange)
        return rangeOff[std::min(3, std::max(0, catIdx))] + localIdx;
    return -1;
}

// ---------------------------------------------------------------------------
// loadConfig — read persisted values from ConfigManager into runtime state.
// ---------------------------------------------------------------------------

void MenuRenderer::loadConfig() {
    if (!config_) return;

    // UI scale (percentage).
    ui_scale_pct_ = config_->get_int("ui_scale", 100);

    // Current theme name.
    current_theme_ = config_->get_string("theme", "Nova Dark");

    // MenuState persistence keys — load each persisted field.
    menu_state_.godmode_enabled            = config_->get_bool("menu.godmode_enabled", false);
    menu_state_.no_ragdoll_enabled         = config_->get_bool("menu.no_ragdoll_enabled", false);
    menu_state_.run_speed_multiplier       = static_cast<float>(config_->get_float("menu.run_speed_multiplier", 1.0));
    menu_state_.swim_speed_multiplier      = static_cast<float>(config_->get_float("menu.swim_speed_multiplier", 1.0));
    menu_state_.health                     = static_cast<float>(config_->get_float("menu.health", 200.0));
    menu_state_.armor                      = static_cast<float>(config_->get_float("menu.armor", 0.0));
    menu_state_.infinite_ammo_enabled      = config_->get_bool("menu.infinite_ammo_enabled", false);
    menu_state_.no_recoil_enabled          = config_->get_bool("menu.no_recoil_enabled", false);
    menu_state_.rapid_fire_enabled         = config_->get_bool("menu.rapid_fire_enabled", false);
    menu_state_.weapon_damage_multiplier   = static_cast<float>(config_->get_float("menu.weapon_damage_multiplier", 1.0));
    menu_state_.reload_speed_multiplier    = static_cast<float>(config_->get_float("menu.reload_speed_multiplier", 1.0));
    menu_state_.ammo_count                 = config_->get_int("menu.ammo_count", 500);
    menu_state_.freeze_time_enabled        = config_->get_bool("menu.freeze_time_enabled", false);
    menu_state_.gravity_scale              = static_cast<float>(config_->get_float("menu.gravity_scale", 1.0));
    menu_state_.time_factor                = static_cast<float>(config_->get_float("menu.time_factor", 1.0));
    menu_state_.weather_index              = config_->get_int("menu.weather_index", 0);
    menu_state_.wanted_level               = config_->get_int("menu.wanted_level", 0);
    menu_state_.spectate_enabled           = config_->get_bool("menu.spectate_enabled", false);
    menu_state_.spectate_target            = config_->get_int("menu.spectate_target", 0);
    menu_state_.move_speed_multiplier      = static_cast<float>(config_->get_float("menu.move_speed_multiplier", 1.0));
    menu_state_.jump_force_multiplier      = static_cast<float>(config_->get_float("menu.jump_force_multiplier", 1.0));

    // Apply loaded UI scale to the current font.
    applyUIScale();
}

// ---------------------------------------------------------------------------
// saveConfig — write runtime state back to ConfigManager for persistence.
// ---------------------------------------------------------------------------

void MenuRenderer::saveConfig() const {
    if (!config_) return;

    // UI settings (non-menu-state).
    config_->set_int("ui_scale", ui_scale_pct_);
    config_->set_string("theme", current_theme_);

    // MenuState fields — persist all toggle/stepper values.
    config_->set_bool("menu.godmode_enabled", menu_state_.godmode_enabled);
    config_->set_bool("menu.no_ragdoll_enabled", menu_state_.no_ragdoll_enabled);
    config_->set_float("menu.run_speed_multiplier", static_cast<double>(menu_state_.run_speed_multiplier));
    config_->set_float("menu.swim_speed_multiplier", static_cast<double>(menu_state_.swim_speed_multiplier));
    config_->set_float("menu.health", static_cast<double>(menu_state_.health));
    config_->set_float("menu.armor", static_cast<double>(menu_state_.armor));
    config_->set_bool("menu.infinite_ammo_enabled", menu_state_.infinite_ammo_enabled);
    config_->set_bool("menu.no_recoil_enabled", menu_state_.no_recoil_enabled);
    config_->set_bool("menu.rapid_fire_enabled", menu_state_.rapid_fire_enabled);
    config_->set_float("menu.weapon_damage_multiplier", static_cast<double>(menu_state_.weapon_damage_multiplier));
    config_->set_float("menu.reload_speed_multiplier", static_cast<double>(menu_state_.reload_speed_multiplier));
    config_->set_int("menu.ammo_count", menu_state_.ammo_count);
    config_->set_bool("menu.freeze_time_enabled", menu_state_.freeze_time_enabled);
    config_->set_float("menu.gravity_scale", static_cast<double>(menu_state_.gravity_scale));
    config_->set_float("menu.time_factor", static_cast<double>(menu_state_.time_factor));
    config_->set_int("menu.weather_index", menu_state_.weather_index);
    config_->set_int("menu.wanted_level", menu_state_.wanted_level);
    config_->set_bool("menu.spectate_enabled", menu_state_.spectate_enabled);
    config_->set_int("menu.spectate_target", menu_state_.spectate_target);
    config_->set_float("menu.move_speed_multiplier", static_cast<double>(menu_state_.move_speed_multiplier));
    config_->set_float("menu.jump_force_multiplier", static_cast<double>(menu_state_.jump_force_multiplier));

    // Persist to disk via ConfigManager.
    config_->save();
}

// ---------------------------------------------------------------------------
// resetToDefaults — reset all runtime state and notify via notification.
// ---------------------------------------------------------------------------

void MenuRenderer::resetToDefaults() {
    menu_state_.reset();

    if (config_) {
        config_->reset_to_defaults();
    }

    // Show a confirmation notification via the real toast system.
    notifications_.success("Settings reset to defaults");
}

// ---------------------------------------------------------------------------
// applyUIScale — update the current font size based on ui_scale_pct_.
// ---------------------------------------------------------------------------

void MenuRenderer::applyUIScale() {
    if (!config_) return;
    ImGuiIO& io = ImGui::GetIO();
    float scale = static_cast<float>(ui_scale_pct_) / 100.0f;
    // Scale all fonts in the atlas uniformly.
    for (int i = 0; i < io.Fonts->Fonts.Size; ++i) {
        io.Fonts->Fonts[i]->Scale = scale;
    }
}

// ---------------------------------------------------------------------------
// getAvailableThemes — return list of available theme presets.
// ---------------------------------------------------------------------------

const std::vector<std::string>& MenuRenderer::getAvailableThemes() {
    static const std::vector<std::string> themes = {
        "Nova Dark",
        "Midnight Blue",
        "Obsidian",
        "Aurora"
    };
    return themes;
}

// ---------------------------------------------------------------------------
// renderKeybindingEditor — keybinding management panel.
// Shows all custom bindings with ability to reassign or add new ones.
// ---------------------------------------------------------------------------

void MenuRenderer::renderKeybindingEditor(const ImVec2& winPos, float winW, float availH) {
    if (!input_mgr_) return;

    constexpr float PAD_LEFT  = 20.0f;
    constexpr float PAD_RIGHT = 20.0f;

    auto bindings = input_mgr_->getAllCustomBindings();
    int count = static_cast<int>(bindings.size());

    // Layout: editor panel below header
    constexpr float PANEL_TOP = 72.0f;
    float panelY = winPos.y + PANEL_TOP;
    float panelX = winPos.x + PAD_LEFT;
    float panelW = winW - PAD_LEFT * 2;
    float panelH = availH - PANEL_TOP;

    // Clamp to available height
    constexpr float FOOTER_MARGIN = 140.0f;
    if (panelH > availH - FOOTER_MARGIN) {
        panelH = std::max(200.0f, availH - FOOTER_MARGIN);
    }

    // Panel background
    ImGui::GetWindowDrawList()->AddRectFilled(
        ImVec2(panelX, panelY), ImVec2(panelX + panelW, panelY + panelH),
        col(0.05f, 0.08f, 0.14f, 0.90f), 10.0f);
    ImGui::GetWindowDrawList()->AddRect(
        ImVec2(panelX, panelY), ImVec2(panelX + panelW, panelY + panelH),
        col(0.141f, 0.522f, 0.980f, 0.25f), 10.0f, 0, 1.5f);

    // Top accent line
    ImGui::GetWindowDrawList()->AddLine(
        ImVec2(panelX + 16.0f, panelY),
        ImVec2(panelX + panelW - 16.0f, panelY),
        col(0.141f, 0.522f, 0.980f, 0.30f));

    // Title
    ImGui::GetWindowDrawList()->AddText(
        ImVec2(panelX + 20.0f, panelY + 16.0f), TEXT_PRIMARY, "Keybindings");

    float contentY = panelY + 48.0f;
    float contentX = panelX + 20.0f;
    float contentW = panelW - 40.0f;

    // Available height for binding rows
    float rowH = 36.0f;
    float maxRows = static_cast<float>(panelH - 80.0f) / (rowH + 8.0f);
    float availRowH = std::min(maxRows * (rowH + 8.0f), panelH - 80.0f);

    // Clip to panel bounds for rows
    ImGui::PushClipRect(
        ImVec2(contentX, contentY),
        ImVec2(contentX + contentW, contentY + availRowH + 10.0f),
        true);

    if (count == 0) {
        // Empty state
        ImVec2 emptyPos(ImVec2(contentX + contentW / 2.0f - 50.0f,
                               contentY + availRowH / 2.0f));
        ImGui::GetWindowDrawList()->AddText(emptyPos, TEXT_DIM, "No custom bindings yet");

        // Add binding button
        float btnX = contentX + contentW / 2.0f - 60.0f;
        float btnY = contentY + availRowH - 40.0f;
        bool addHovered = ImGui::IsMouseHoveringRect(
            ImVec2(btnX, btnY), ImVec2(btnX + 120.0f, btnY + 32.0f));

        ImGui::GetWindowDrawList()->AddRectFilled(
            ImVec2(btnX, btnY), ImVec2(btnX + 120.0f, btnY + 32.0f),
            addHovered ? col(0.10f, 0.25f, 0.45f) : col(0.06f, 0.14f, 0.28f), 6.0f);
        ImGui::GetWindowDrawList()->AddRect(
            ImVec2(btnX, btnY), ImVec2(btnX + 120.0f, btnY + 32.0f),
            addHovered ? col(0.141f, 0.522f, 0.980f, 0.60f) : col(0.141f, 0.522f, 0.980f, 0.30f),
            6.0f, 0, 1.0f);
        ImGui::GetWindowDrawList()->AddText(
            ImVec2(btnX + 60.0f - 25.0f, btnY + 16.0f - 7.0f),
            addHovered ? col(0.941f, 0.961f, 0.976f) : col(0.70f, 0.80f, 0.95f),
            "+ Add Binding");

        if (addHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            // Start add mode: clear input buffer and enter capture
            add_action_.clear();
            add_key_ = KeyCode::Unknown;
            add_mode_ = true;
        }
    } else {
        // Render each binding row
        for (int i = 0; i < count; ++i) {
            float rowY = contentY + i * (rowH + 8.0f);
            if (rowY > contentY + availRowH - rowH) break;

            const auto& binding = bindings[static_cast<size_t>(i)];

            // Row background
            bool rowHovered = ImGui::IsMouseHoveringRect(
                ImVec2(contentX, rowY),
                ImVec2(contentX + contentW, rowY + rowH));

            if (rowHovered) {
                ImGui::GetWindowDrawList()->AddRectFilled(
                    ImVec2(contentX, rowY), ImVec2(contentX + contentW, rowY + rowH),
                    col(0.08f, 0.16f, 0.30f, 0.50f), 4.0f);
            }

            // Action name (left side)
            ImGui::GetWindowDrawList()->AddText(
                ImVec2(contentX + 12.0f, rowY + rowH / 2.0f - 7.0f),
                TEXT_PRIMARY, binding.action.c_str());

            // " = " separator
            ImGui::GetWindowDrawList()->AddText(
                ImVec2(contentX + 140.0f, rowY + rowH / 2.0f - 7.0f),
                TEXT_SECONDARY, " = ");

            // Key display (clickable)
            float keyBtnX = contentX + 165.0f;
            float keyBtnY = rowY + (rowH - 28.0f) / 2.0f;
            float keyBtnW = 80.0f;

            // Convert KeyCode to display string
            std::string keyStr;
            if (binding.key != KeyCode::Unknown) {
                // Build a human-readable key name
                switch (binding.key) {
                    case KeyCode::A: keyStr = "A"; break;
                    case KeyCode::B: keyStr = "B"; break;
                    case KeyCode::C: keyStr = "C"; break;
                    case KeyCode::D: keyStr = "D"; break;
                    case KeyCode::E: keyStr = "E"; break;
                    case KeyCode::F: keyStr = "F"; break;
                    case KeyCode::G: keyStr = "G"; break;
                    case KeyCode::H: keyStr = "H"; break;
                    case KeyCode::I: keyStr = "I"; break;
                    case KeyCode::J: keyStr = "J"; break;
                    case KeyCode::K: keyStr = "K"; break;
                    case KeyCode::L: keyStr = "L"; break;
                    case KeyCode::M: keyStr = "M"; break;
                    case KeyCode::N: keyStr = "N"; break;
                    case KeyCode::O: keyStr = "O"; break;
                    case KeyCode::P: keyStr = "P"; break;
                    case KeyCode::Q: keyStr = "Q"; break;
                    case KeyCode::R: keyStr = "R"; break;
                    case KeyCode::S: keyStr = "S"; break;
                    case KeyCode::T: keyStr = "T"; break;
                    case KeyCode::U: keyStr = "U"; break;
                    case KeyCode::V: keyStr = "V"; break;
                    case KeyCode::W: keyStr = "W"; break;
                    case KeyCode::X: keyStr = "X"; break;
                    case KeyCode::Y: keyStr = "Y"; break;
                    case KeyCode::Z: keyStr = "Z"; break;
                    case KeyCode::D0: keyStr = "0"; break;
                    case KeyCode::D1: keyStr = "1"; break;
                    case KeyCode::D2: keyStr = "2"; break;
                    case KeyCode::D3: keyStr = "3"; break;
                    case KeyCode::D4: keyStr = "4"; break;
                    case KeyCode::D5: keyStr = "5"; break;
                    case KeyCode::D6: keyStr = "6"; break;
                    case KeyCode::D7: keyStr = "7"; break;
                    case KeyCode::D8: keyStr = "8"; break;
                    case KeyCode::D9: keyStr = "9"; break;
                    case KeyCode::F1: keyStr = "F1"; break;
                    case KeyCode::F2: keyStr = "F2"; break;
                    case KeyCode::F3: keyStr = "F3"; break;
                    case KeyCode::F4: keyStr = "F4"; break;
                    case KeyCode::F5: keyStr = "F5"; break;
                    case KeyCode::F6: keyStr = "F6"; break;
                    case KeyCode::F7: keyStr = "F7"; break;
                    case KeyCode::F8: keyStr = "F8"; break;
                    case KeyCode::F9: keyStr = "F9"; break;
                    case KeyCode::F10: keyStr = "F10"; break;
                    case KeyCode::F11: keyStr = "F11"; break;
                    case KeyCode::F12: keyStr = "F12"; break;
                    case KeyCode::ShiftLeft: keyStr = "LShift"; break;
                    case KeyCode::ShiftRight: keyStr = "RShift"; break;
                    case KeyCode::ControlLeft: keyStr = "LCtrl"; break;
                    case KeyCode::ControlRight: keyStr = "RCtrl"; break;
                    case KeyCode::AltLeft: keyStr = "LAlt"; break;
                    case KeyCode::AltRight: keyStr = "RAlt"; break;
                    case KeyCode::Space: keyStr = "Space"; break;
                    case KeyCode::Enter: keyStr = "Enter"; break;
                    case KeyCode::Escape: keyStr = "Esc"; break;
                    case KeyCode::Backspace: keyStr = "Bksp"; break;
                    case KeyCode::Tab: keyStr = "Tab"; break;
                    case KeyCode::Up: keyStr = "↑"; break;
                    case KeyCode::Down: keyStr = "↓"; break;
                    case KeyCode::Left: keyStr = "←"; break;
                    case KeyCode::Right: keyStr = "→"; break;
                    case KeyCode::Home: keyStr = "Home"; break;
                    case KeyCode::End: keyStr = "End"; break;
                    case KeyCode::PageUp: keyStr = "PgUp"; break;
                    case KeyCode::PageDown: keyStr = "PgDn"; break;
                    case KeyCode::Delete: keyStr = "Del"; break;
                    default: keyStr = "???"; break;
                }
            } else {
                keyStr = "None";
            }

            bool keyHovered = ImGui::IsMouseHoveringRect(
                ImVec2(keyBtnX, keyBtnY), ImVec2(keyBtnX + keyBtnW, keyBtnY + 28.0f));

            // Key button background
            ImU32 keyBg = keyHovered ? col(0.10f, 0.25f, 0.45f) : col(0.055f, 0.075f, 0.115f);
            ImGui::GetWindowDrawList()->AddRectFilled(
                ImVec2(keyBtnX, keyBtnY), ImVec2(keyBtnX + keyBtnW, keyBtnY + 28.0f),
                keyBg, 4.0f);
            ImGui::GetWindowDrawList()->AddRect(
                ImVec2(keyBtnX, keyBtnY), ImVec2(keyBtnX + keyBtnW, keyBtnY + 28.0f),
                keyHovered ? col(0.141f, 0.522f, 0.980f, 0.60f) : col(0.141f, 0.522f, 0.980f, 0.30f),
                4.0f, 0, 1.0f);

            // Key text
            ImGui::GetWindowDrawList()->AddText(
                ImVec2(keyBtnX + keyBtnW / 2.0f - 12.0f, keyBtnY + 9.0f),
                keyHovered ? col(0.941f, 0.961f, 0.976f) : col(0.70f, 0.80f, 0.95f),
                keyStr.c_str());

            // Click to reassign
            if (keyHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                reassign_idx_ = i;
                reassign_key_ = KeyCode::Unknown;
            }

            // Unbind button (X) on the right
            float unbtnX = contentX + contentW - 32.0f;
            float unbtnY = rowY + (rowH - 24.0f) / 2.0f;
            bool unHovered = ImGui::IsMouseHoveringRect(
                ImVec2(unbtnX, unbtnY), ImVec2(unbtnX + 24.0f, unbtnY + 24.0f));

            if (unHovered) {
                ImGui::GetWindowDrawList()->AddRectFilled(
                    ImVec2(unbtnX, unbtnY), ImVec2(unbtnX + 24.0f, unbtnY + 24.0f),
                    col(0.35f, 0.10f, 0.10f, 0.50f), 3.0f);
            }
            ImGui::GetWindowDrawList()->AddLine(
                ImVec2(unbtnX + 6.0f, unbtnY + 6.0f),
                ImVec2(unbtnX + 18.0f, unbtnY + 18.0f),
                unHovered ? col(0.90f, 0.30f, 0.30f) : col(0.45f, 0.25f, 0.25f), 1.0f);
            ImGui::GetWindowDrawList()->AddLine(
                ImVec2(unbtnX + 18.0f, unbtnY + 6.0f),
                ImVec2(unbtnX + 6.0f, unbtnY + 18.0f),
                unHovered ? col(0.90f, 0.30f, 0.30f) : col(0.45f, 0.25f, 0.25f), 1.0f);

            if (unHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                input_mgr_->unbindCustom(binding.action);
                notifications_.warning("Binding unbound: " + binding.action);
                // Refresh bindings after modification
                return;
            }
        }

        // Add binding button at bottom
        float addBtnX = contentX + contentW / 2.0f - 60.0f;
        float addBtnY = contentY + availRowH - 40.0f;
        bool addHovered = ImGui::IsMouseHoveringRect(
            ImVec2(addBtnX, addBtnY), ImVec2(addBtnX + 120.0f, addBtnY + 32.0f));

        ImGui::GetWindowDrawList()->AddRectFilled(
            ImVec2(addBtnX, addBtnY), ImVec2(addBtnX + 120.0f, addBtnY + 32.0f),
            addHovered ? col(0.10f, 0.25f, 0.45f) : col(0.06f, 0.14f, 0.28f), 6.0f);
        ImGui::GetWindowDrawList()->AddRect(
            ImVec2(addBtnX, addBtnY), ImVec2(addBtnX + 120.0f, addBtnY + 32.0f),
            addHovered ? col(0.141f, 0.522f, 0.980f, 0.60f) : col(0.141f, 0.522f, 0.980f, 0.30f),
            6.0f, 0, 1.0f);
        ImGui::GetWindowDrawList()->AddText(
            ImVec2(addBtnX + 60.0f - 25.0f, addBtnY + 16.0f - 7.0f),
            addHovered ? col(0.941f, 0.961f, 0.976f) : col(0.70f, 0.80f, 0.95f),
            "+ Add Binding");

        if (addHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            add_action_.clear();
            add_key_ = KeyCode::Unknown;
            add_mode_ = true;
        }
    }

    // --- Reassign capture overlay -------------------------------------------
    if (reassign_idx_ >= 0) {
        float overlayY = contentY + reassign_idx_ * (rowH + 8.0f);
        ImVec2 overlayPos(contentX, overlayY);

        // Pulsing border effect for capture state
        float pulse = 0.5f + 0.5f * sin(ImGui::GetTime() * 4.0f);
        ImGui::GetWindowDrawList()->AddRectFilled(
            ImVec2(contentX - 2, overlayY - 2),
            ImVec2(contentX + contentW + 2, overlayY + rowH + 2),
            col(0.141f, 0.522f, 0.980f, pulse * 0.15f), 6.0f);

        // "Press any key..." text
        std::string captureText = "Press any key...";
        ImVec2 capSize = ImVec2(ImGui::CalcTextSize(captureText.c_str()).x, 20.0f);
        ImGui::GetWindowDrawList()->AddText(
            ImVec2(contentX + contentW / 2.0f - capSize.x / 2.0f, overlayY + rowH / 2.0f - 10.0f),
            col(0.141f, 0.522f, 0.980f, 0.80f), captureText.c_str());

        // Capture the next key press
        ImGuiIO& io = ImGui::GetIO();
        for (int k = 0; k < 512; ++k) {
            if (io.KeysData[k].Down && io.KeysData[k].DownDuration < 0.05f) {
                KeyCode pressed = static_cast<KeyCode>(k);
                // Ignore modifier-only keys as standalone bindings
                if (pressed >= KeyCode::ShiftLeft && pressed <= KeyCode::AltRight) continue;

                auto currentBindings = input_mgr_->getAllCustomBindings();
                int curCount = static_cast<int>(currentBindings.size());

                if (reassign_idx_ < curCount) {
                    std::string actionName = currentBindings[static_cast<size_t>(reassign_idx_)].action;
                    // Update the binding
                    input_mgr_->unbindCustom(actionName);
                    if (input_mgr_->bindCustom(actionName, pressed)) {
                        notifications_.success("Rebound '" + actionName + "' to " + KeyCodeToString(pressed));
                    } else {
                        // Collision: key already bound elsewhere
                        input_mgr_->bindCustom(actionName, KeyCode::Unknown);
                        notifications_.error("'" + KeyCodeToString(pressed) + "' is already in use");
                    }
                }
                reassign_idx_ = -1;
                break;
            }
        }

        // Escape to cancel
        if (io.KeysData[static_cast<int>(KeyCode::Escape)].Down && io.KeysData[static_cast<int>(KeyCode::Escape)].DownDuration < 0.05f) {
            reassign_idx_ = -1;
        }
    }

    // --- Add binding mode --------------------------------------------------
    if (add_mode_) {
        float addOverlayY = contentY + availRowH - 80.0f;
        ImVec2 addOverlayPos(contentX, addOverlayY);

        // Add action name input
        ImGui::GetWindowDrawList()->AddRectFilled(
            ImVec2(addOverlayPos.x, addOverlayPos.y),
            ImVec2(addOverlayPos.x + contentW, addOverlayPos.y + 36.0f),
            col(0.055f, 0.075f, 0.115f), 4.0f);
        ImGui::GetWindowDrawList()->AddRect(
            ImVec2(addOverlayPos.x, addOverlayPos.y),
            ImVec2(addOverlayPos.x + contentW, addOverlayPos.y + 36.0f),
            col(0.141f, 0.522f, 0.980f, 0.40f), 4.0f, 0, 1.0f);

        ImGui::SetCursorPosX(addOverlayPos.x + 10.0f);
        ImGui::SetCursorPosY(addOverlayPos.y + 6.0f);
        ImGui::PushStyleColor(ImGuiCol_Text, TEXT_PRIMARY);
        ImGui::InputText("##add_action", add_action_.data(), add_action_.capacity(),
                         ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_NoHorizontalScroll);
        ImGui::PopStyleColor();

        // Key capture area below
        float keyAreaY = addOverlayPos.y + 42.0f;
        std::string keyDisplay = (add_key_ != KeyCode::Unknown) ? KeyCodeToString(add_key_) : "Press a key...";
        ImVec2 keyDispSize = ImVec2(ImGui::CalcTextSize(keyDisplay.c_str()).x, 20.0f);

        ImGui::GetWindowDrawList()->AddText(
            ImVec2(contentX + contentW / 2.0f - keyDispSize.x / 2.0f, keyAreaY),
            add_key_ != KeyCode::Unknown ? col(0.941f, 0.961f, 0.976f) : TEXT_DIM,
            keyDisplay.c_str());

        // Capture key for new binding
        ImGuiIO& io2 = ImGui::GetIO();
        if (add_key_ == KeyCode::Unknown) {
            for (int k = 0; k < 512; ++k) {
                if (io2.KeysData[k].Down && io2.KeysData[k].DownDuration < 0.05f) {
                    KeyCode pressed = static_cast<KeyCode>(k);
                    if (pressed >= KeyCode::ShiftLeft && pressed <= KeyCode::AltRight) continue;
                    add_key_ = pressed;
                    break;
                }
            }
        }

        // Confirm or cancel
        float confirmY = keyAreaY + 30.0f;
        float confirmX = contentX + contentW / 2.0f - 80.0f;
        std::string confirmText = "Confirm (Enter) / Cancel (Esc)";
        ImVec2 confirmSize = ImVec2(ImGui::CalcTextSize(confirmText.c_str()).x, 16.0f);
        ImGui::GetWindowDrawList()->AddText(
            ImVec2(contentX + contentW / 2.0f - confirmSize.x / 2.0f, confirmY),
            TEXT_SECONDARY, confirmText.c_str());

        if (add_key_ != KeyCode::Unknown && !add_action_.empty()) {
            if (io2.KeysData[static_cast<int>(KeyCode::Enter)].Down && io2.KeysData[static_cast<int>(KeyCode::Enter)].DownDuration < 0.05f) {
                if (input_mgr_->bindCustom(add_action_, add_key_)) {
                    notifications_.success("Bound '" + add_action_ + "' to " + KeyCodeToString(add_key_));
                } else {
                    notifications_.error("'" + KeyCodeToString(add_key_) + "' is already in use");
                }
                add_mode_ = false;
                add_key_ = KeyCode::Unknown;
            }
            if (io2.KeysData[static_cast<int>(KeyCode::Escape)].Down && io2.KeysData[static_cast<int>(KeyCode::Escape)].DownDuration < 0.05f) {
                add_mode_ = false;
                add_key_ = KeyCode::Unknown;
            }
        }
    }

    ImGui::PopClipRect();
}

// ---------------------------------------------------------------------------
// KeyCodeToString — human-readable key name for display purposes.
// ---------------------------------------------------------------------------

std::string KeyCodeToString(KeyCode key) {
    switch (key) {
        case KeyCode::A: return "A"; case KeyCode::B: return "B";
        case KeyCode::C: return "C"; case KeyCode::D: return "D";
        case KeyCode::E: return "E"; case KeyCode::F: return "F";
        case KeyCode::G: return "G"; case KeyCode::H: return "H";
        case KeyCode::I: return "I"; case KeyCode::J: return "J";
        case KeyCode::K: return "K"; case KeyCode::L: return "L";
        case KeyCode::M: return "M"; case KeyCode::N: return "N";
        case KeyCode::O: return "O"; case KeyCode::P: return "P";
        case KeyCode::Q: return "Q"; case KeyCode::R: return "R";
        case KeyCode::S: return "S"; case KeyCode::T: return "T";
        case KeyCode::U: return "U"; case KeyCode::V: return "V";
        case KeyCode::W: return "W"; case KeyCode::X: return "X";
        case KeyCode::Y: return "Y"; case KeyCode::Z: return "Z";
        case KeyCode::D0: return "0"; case KeyCode::D1: return "1";
        case KeyCode::D2: return "2"; case KeyCode::D3: return "3";
        case KeyCode::D4: return "4"; case KeyCode::D5: return "5";
        case KeyCode::D6: return "6"; case KeyCode::D7: return "7";
        case KeyCode::D8: return "8"; case KeyCode::D9: return "9";
        case KeyCode::F1: return "F1"; case KeyCode::F2: return "F2";
        case KeyCode::F3: return "F3"; case KeyCode::F4: return "F4";
        case KeyCode::F5: return "F5"; case KeyCode::F6: return "F6";
        case KeyCode::F7: return "F7"; case KeyCode::F8: return "F8";
        case KeyCode::F9: return "F9"; case KeyCode::F10: return "F10";
        case KeyCode::F11: return "F11"; case KeyCode::F12: return "F12";
        case KeyCode::ShiftLeft: return "LShift";
        case KeyCode::ShiftRight: return "RShift";
        case KeyCode::ControlLeft: return "LCtrl";
        case KeyCode::ControlRight: return "RCtrl";
        case KeyCode::AltLeft: return "LAlt";
        case KeyCode::AltRight: return "RAlt";
        case KeyCode::Space: return "Space";
        case KeyCode::Enter: return "Enter";
        case KeyCode::Escape: return "Esc";
        case KeyCode::Backspace: return "Bksp";
        case KeyCode::Tab: return "Tab";
        case KeyCode::Up: return "↑";
        case KeyCode::Down: return "↓";
        case KeyCode::Left: return "←";
        case KeyCode::Right: return "→";
        case KeyCode::Home: return "Home";
        case KeyCode::End: return "End";
        case KeyCode::PageUp: return "PgUp";
        case KeyCode::PageDown: return "PgDn";
        case KeyCode::Delete: return "Del";
        default: return "???";
    }
}

// ---------------------------------------------------------------------------
// getCategoryCounts — traverse the menu tree and count visible features per
// category, returning a map of category name → count.
// ---------------------------------------------------------------------------

std::unordered_map<std::string, int> MenuRenderer::getCategoryCounts() const {
    std::unordered_map<std::string, int> counts;

    auto* root = manager_ ? manager_->getRoot() : nullptr;
    if (!root) return counts;

    const std::vector<std::string>* namesPtr = &category_names_;
    if (namesPtr->empty()) {
        // Fallback: derive names from submenu labels.
        static const std::vector<std::string> fallbackNames = {
            "Self", "Weapons", "World", "Teleport", "Protections", "Vehicle"
        };
        namesPtr = &fallbackNames;
    }

    // Initialize all category counts to zero.
    for (const auto& name : *namesPtr) {
        counts[name] = 0;
    }

    for (size_t si = 0; si < root->size(); ++si) {
        const Item* smItem = root->at(si);
        if (!smItem || smItem->type() != MenuItemType::Submenu) continue;
        const Submenu* sm = static_cast<const Submenu*>(smItem);

        // Determine which category name this submenu maps to.
        std::string catName;
        const std::string& smLabel = sm->label();
        if (smLabel == "Self" || smLabel == "Player")     catName = (*namesPtr)[0];
        else if (smLabel == "Weapons" || smLabel == "Weapon") catName = (*namesPtr)[1];
        else if (smLabel == "World")                       catName = (*namesPtr)[2];
        else if (smLabel == "Teleport")                    catName = (*namesPtr)[3];
        else if (smLabel == "Protections")                 catName = (*namesPtr)[4];
        else if (smLabel == "Vehicle")                     catName = (*namesPtr)[5];
        else continue;

        int count = 0;
        for (size_t i = 0; i < sm->size(); ++i) {
            const Item* item = sm->at(i);
            if (!item) continue;
            // Only count toggles, int ranges, float ranges, and choices as features.
            // Skip submenus (navigation nodes).
            if (item->type() == MenuItemType::Submenu) continue;
            ++count;
        }
        counts[catName] = count;
    }

    return counts;
}

// ---------------------------------------------------------------------------
// showConfirmationDialog — renders a modal confirmation dialog on top of the
// menu.  Blocks ImGui until the user clicks Confirm or Cancel (or clicks
// outside the dialog area).  Uses DrawList primitives exclusively.
// ---------------------------------------------------------------------------

void MenuRenderer::showConfirmationDialog(const std::string& title,
                                          const std::string& message,
                                          const std::string& confirmText) {
    confirmation_title_   = title;
    confirmation_message_ = message;
    confirmation_confirm_text_ = confirmText.empty() ? "Confirm" : confirmText;
    show_confirmation_    = true;
}

void MenuRenderer::drawConfirmationDialog() {
    if (!show_confirmation_) return;

    // Center the dialog in the viewport.
    const auto& io = ImGui::GetIO();
    const ImVec2 vpSize = ImVec2(io.DisplaySize.x, io.DisplaySize.y);
    const ImVec2 dlgSize(420.0f, 200.0f);
    const ImVec2 dlgPos(vpSize.x / 2.0f - dlgSize.x / 2.0f,
                        vpSize.y / 2.0f - dlgSize.y / 2.0f);

    // Dimming overlay
    ImGui::GetForegroundDrawList()->AddRectFilled(
        ImVec2(0.0f, 0.0f), ImVec2(vpSize.x, vpSize.y),
        col(0.04f, 0.05f, 0.08f, 0.75f));

    // Dialog background
    ImGui::GetForegroundDrawList()->AddRectFilled(
        dlgPos, ImVec2(dlgPos.x + dlgSize.x, dlgPos.y + dlgSize.y),
        col(0.06f, 0.08f, 0.13f, 1.0f), 12.0f);

    // Dialog border
    ImGui::GetForegroundDrawList()->AddRect(
        dlgPos, ImVec2(dlgPos.x + dlgSize.x, dlgPos.y + dlgSize.y),
        col(0.20f, 0.65f, 1.00f, 0.50f), 12.0f, 0, 2.0f);

    // --- Title bar background -----------------------------------------------
    ImGui::GetForegroundDrawList()->AddRectFilled(
        ImVec2(dlgPos.x, dlgPos.y),
        ImVec2(dlgPos.x + dlgSize.x, dlgPos.y + 40.0f),
        col(0.08f, 0.12f, 0.20f, 1.0f), 12.0f);

    // --- Title text ---------------------------------------------------------
    const char* titleCStr = confirmation_title_.c_str();
    const ImVec2 titleTextSize = ImGui::CalcTextSize(titleCStr);
    ImVec2 titlePos(ImVec2(dlgPos.x + dlgSize.x / 2.0f - titleTextSize.x / 2.0f,
                           dlgPos.y + 10.0f));
    ImGui::GetForegroundDrawList()->AddText(titlePos, TEXT_PRIMARY, titleCStr);

    // --- Subtle divider under title bar -------------------------------------
    ImGui::GetForegroundDrawList()->AddLine(
        ImVec2(dlgPos.x + 16.0f, dlgPos.y + 40.0f),
        ImVec2(dlgPos.x + dlgSize.x - 16.0f, dlgPos.y + 40.0f),
        col(0.141f, 0.522f, 0.980f, 0.30f));

    // --- Message text (wrapped) ---------------------------------------------
    const char* msgCStr = confirmation_message_.c_str();
    const float msgW = dlgSize.x - 48.0f;
    const char* msgEnd = ImGui::GetFont()
                             ? ImGui::GetFont()->CalcWordWrapPositionA(1.0f, msgCStr, msgCStr + strlen(msgCStr), msgW)
                             : msgCStr + strlen(msgCStr);
    ImVec2 msgTextPos(ImVec2(dlgPos.x + 24.0f, dlgPos.y + 56.0f));
    ImGui::GetForegroundDrawList()->AddText(msgTextPos, TEXT_SECONDARY, msgCStr);

    // --- Button area --------------------------------------------------------
    constexpr float BTN_W = 120.0f;
    constexpr float BTN_H = 34.0f;
    constexpr float BTN_PAD = 16.0f;
    const float btnAreaY = dlgPos.y + dlgSize.y - BTN_H - 16.0f;
    const float totalBtnsW = BTN_W * 2.0f + BTN_PAD;
    float confirmX = dlgPos.x + (dlgSize.x - totalBtnsW) / 2.0f + BTN_W + BTN_PAD;
    float cancelX  = dlgPos.x + (dlgSize.x - totalBtnsW) / 2.0f;

    // Store button bounds for hit testing.
    static ImVec2 s_cancelBtnMin(cancelX, btnAreaY);
    static ImVec2 s_cancelBtnMax(cancelX + BTN_W, btnAreaY + BTN_H);
    static ImVec2 s_confirmBtnMin(confirmX, btnAreaY);
    static ImVec2 s_confirmBtnMax(confirmX + BTN_W, btnAreaY + BTN_H);

    // Cancel button
    bool cancelHovered = ImGui::IsMouseHoveringRect(s_cancelBtnMin, s_cancelBtnMax);
    ImU32 cancelBg = cancelHovered ? col(0.15f, 0.15f, 0.25f) : col(0.08f, 0.10f, 0.18f);
    ImGui::GetForegroundDrawList()->AddRectFilled(
        s_cancelBtnMin, s_cancelBtnMax, cancelBg, 6.0f);
    ImGui::GetForegroundDrawList()->AddRect(
        s_cancelBtnMin, s_cancelBtnMax,
        col(0.20f, 0.65f, 1.00f, cancelHovered ? 0.60f : 0.30f),
        6.0f, 0, 1.0f);

    const char* cancelText = "Cancel";
    ImVec2 cancelTextSize = ImGui::CalcTextSize(cancelText);
    ImVec2 cancelTextPos(ImVec2(cancelX + BTN_W / 2.0f - cancelTextSize.x / 2.0f,
                                btnAreaY + BTN_H / 2.0f - cancelTextSize.y / 2.0f));
    ImGui::GetForegroundDrawList()->AddText(cancelTextPos,
        cancelHovered ? TEXT_PRIMARY : TEXT_SECONDARY, cancelText);

    // Confirm button
    bool confirmHovered = ImGui::IsMouseHoveringRect(s_confirmBtnMin, s_confirmBtnMax);
    ImU32 confirmBg = confirmHovered ? col(0.141f, 0.522f, 0.980f, 0.35f) : col(0.141f, 0.522f, 0.980f, 0.15f);
    ImGui::GetForegroundDrawList()->AddRectFilled(
        s_confirmBtnMin, s_confirmBtnMax, confirmBg, 6.0f);
    ImGui::GetForegroundDrawList()->AddRect(
        s_confirmBtnMin, s_confirmBtnMax,
        col(0.20f, 0.65f, 1.00f, confirmHovered ? 0.80f : 0.50f),
        6.0f, 0, 1.5f);

    const char* confirmText = confirmation_confirm_text_.c_str();
    ImVec2 confirmTextSize = ImGui::CalcTextSize(confirmText);
    ImVec2 confirmTextPos(ImVec2(confirmX + BTN_W / 2.0f - confirmTextSize.x / 2.0f,
                                 btnAreaY + BTN_H / 2.0f - confirmTextSize.y / 2.0f));
    ImGui::GetForegroundDrawList()->AddText(confirmTextPos,
        confirmHovered ? TEXT_PRIMARY : TEXT_SECONDARY, confirmText);

    // --- Click handling -----------------------------------------------------
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        if (ImGui::IsMouseHoveringRect(s_confirmBtnMin, s_confirmBtnMax)) {
            if (confirm_callback_) confirm_callback_();
            show_confirmation_ = false;
            return;
        }
        if (ImGui::IsMouseHoveringRect(s_cancelBtnMin, s_cancelBtnMax)) {
            show_confirmation_ = false;
            return;
        }
    }
}

// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// Phase 5: Online Tab State & Feature Control Helpers
// ---------------------------------------------------------------------------

void MenuRenderer::bindOnlineErrorNotifications() {
    nova::features::OnlineState::instance().setNativeErrorCallback(
        [this](std::uint64_t hash, const std::string& reason) {
            char msg[160];
            snprintf(msg, sizeof(msg), "Native 0x%llX fallback: %s",
                     static_cast<unsigned long long>(hash), reason.c_str());
            notifications_.warning(msg);
        });
}

void MenuRenderer::syncOnlineState() {
    auto& pl = nova::features::PlayerList::instance();
    pl.refresh();
    cached_online_players_.clear();
    for (const auto& p : pl.getAllPlayers()) {
        cached_online_players_.push_back(p.name);
    }
    if (cached_online_players_.empty()) {
        selected_online_player_idx_ = 0;
    } else if (selected_online_player_idx_ >= cached_online_players_.size()) {
        selected_online_player_idx_ = cached_online_players_.size() - 1;
    }
}

bool MenuRenderer::isOnlineTabActive() const {
    if (!manager_) return false;
    const auto* sub = manager_->currentSubmenu();
    return sub && sub->label() == "Online";
}

std::vector<std::string> MenuRenderer::getOnlinePlayerNames() const {
    return cached_online_players_;
}

bool MenuRenderer::selectOnlinePlayer(std::size_t index) {
    if (index >= cached_online_players_.size()) {
        return false;
    }
    selected_online_player_idx_ = index;
    return true;
}

std::string MenuRenderer::selectedOnlinePlayerName() const {
    if (selected_online_player_idx_ < cached_online_players_.size()) {
        return cached_online_players_[selected_online_player_idx_];
    }
    return "";
}

MenuRenderer::SessionInfoDisplay MenuRenderer::getSessionInfoDisplay() const {
    const auto& sess = nova::features::OnlineState::instance().session();
    SessionInfoDisplay out;
    switch (sess.sessionType) {
        case nova::features::OnlineSession::Type::FreeMode:   out.sessionType = "Free Mode"; break;
        case nova::features::OnlineSession::Type::Mission:    out.sessionType = "Mission"; break;
        case nova::features::OnlineSession::Type::Heist:      out.sessionType = "Heist"; break;
        case nova::features::OnlineSession::Type::Race:       out.sessionType = "Race"; break;
        case nova::features::OnlineSession::Type::Deathmatch: out.sessionType = "Deathmatch"; break;
        case nova::features::OnlineSession::Type::Adversary:  out.sessionType = "Adversary"; break;
        case nova::features::OnlineSession::Type::Custom:     out.sessionType = "Custom"; break;
        default:                                              out.sessionType = "None"; break;
    }
    out.currentPlayers = sess.currentPlayers;
    out.maxPlayers = sess.maxPlayers;
    out.isHost = sess.isSessionHost;
    out.isInviteOnly = sess.isInviteOnly;
    out.isPublic = sess.isPublic;
    return out;
}

bool MenuRenderer::triggerOnlineFeature(const std::string& featureId, float deltaTime) {
    const std::string target = selectedOnlinePlayerName();
    if (featureId == "join_player") {
        nova::features::JoinPlayerFeature feat;
        feat.setEnabled(true);
        if (auto* opt = feat.option("target_player")) {
            opt->setOptions({"None", target.empty() ? "None" : target});
            opt->setChoiceIndex(target.empty() ? 0 : 1);
        }
        return feat.execute(deltaTime);
    }
    if (featureId == "invite_player") {
        nova::features::InvitePlayerFeature feat;
        feat.setEnabled(true);
        if (auto* opt = feat.option("invite_target")) {
            opt->setOptions({"None", target.empty() ? "None" : target});
            opt->setChoiceIndex(target.empty() ? 0 : 1);
        }
        return feat.execute(deltaTime);
    }
    if (featureId == "teleport_to_player") {
        nova::features::TeleportToPlayerFeature feat;
        feat.setEnabled(true);
        if (auto* opt = feat.option("tp_target")) {
            opt->setOptions({"None", target.empty() ? "None" : target});
            opt->setChoiceIndex(target.empty() ? 0 : 1);
        }
        return feat.execute(deltaTime);
    }
    if (featureId == "player_stats") {
        nova::features::PlayerStatsFeature feat;
        feat.setEnabled(true);
        return feat.execute(deltaTime);
    }
    if (featureId == "session_info") {
        nova::features::SessionInfoFeature feat;
        feat.setEnabled(true);
        return feat.execute(6.0f);
    }
    return false;
}

} // namespace nova::gui
