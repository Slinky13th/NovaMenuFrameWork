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
#include "imgui.h"

#include <algorithm>
#include <cstring>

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

    // --- Sub-tabs: horizontal tab bar below header --------------------------
    {
        auto* sub = manager_->currentSubmenu();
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

                int currentIdx = manager_->depth() > 0 ? manager_->selectedIndex() : -1;

                for (size_t i = 0; i < tabLabels.size(); ++i) {
                    bool isActive = (manager_->depth() == 0 && static_cast<int>(i) == currentIdx);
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

                    // Click to navigate
                    if (isHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                        manager_->navigate(nova::MenuManager::Direction::Up);   // reset depth
                        manager_->navigate(nova::MenuManager::Direction::Right); // enter submenu
                    }

                    startX += maxTabWidth + 20.0f;
                }

                // Push past sub-tabs
                ImGui::Dummy(ImVec2(0, SUBTAB_H + 6));
            }
        }
    }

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

    // --- Sidebar + Content --------------------------------------------------
    {
        auto* sub = manager_->currentSubmenu();
        if (!sub) return false;

        const bool isTopLevel = (manager_->depth() == 0);

        // When inside a sub-page, hide sidebar and tab bar so content does not
        // overlap the header / "NOVAMENU" brand text.  The top header remains
        // visible on every page as requested.
        float contentTop;
        float availContentH;
        float contentX;
        float availW;

        if (isTopLevel) {
            contentTop = winPos.y + PAD_LEFT + HEADER_H + 10 + SUBTAB_H + 6 + 14 + SEARCH_H + 14;
            availContentH = availH - (HEADER_H + 10 + SUBTAB_H + 6 + 14 + SEARCH_H + 14);
            contentX = winPos.x + PAD_LEFT + SIDEBAR_W + PAD_LEFT;
            availW   = winW - PAD_LEFT - SIDEBAR_W - PAD_RIGHT;
        } else {
            // Sub-page: no sidebar, no tab bar, no search -- content starts just
            // below the header with comfortable top padding.
            constexpr float subPageTopPad = 72.0f;   // enough to clear header cleanly
            contentTop = winPos.y + PAD_LEFT + HEADER_H + subPageTopPad;
            availContentH = availH - (HEADER_H + subPageTopPad);
            contentX = winPos.x + PAD_LEFT;
            availW   = winW - PAD_LEFT - PAD_RIGHT;
        }

        // --- Left sidebar: icon-only with vertical line separator -----------
        if (isTopLevel) {
        {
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

            if (sub && sub->size() != 0) {
                for (size_t i = 0; i < sub->size(); ++i) {
                    const Item* item = sub->at(i);
                    if (!item || item->type() != MenuItemType::Submenu) continue;

                    bool isCurrent = (static_cast<int>(i) == currentIdx);
                    ImVec2 iconCenter(
                        winPos.x + PAD_LEFT + SIDEBAR_W / 2.0f - 14.0f,
                        iconYStart + i * (ICON_RADIUS * 2.0f + iconSpacing));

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
                    ImVec2 iconTextPos(ImVec2(iconCenter.x - ImGui::CalcTextSize(iconChars[i]).x / 2.0f,
                                              iconCenter.y - 7.0f));
                    ImGui::GetWindowDrawList()->AddText(iconTextPos,
                        isCurrent ? BLUE_BRIGHT : TEXT_SECONDARY, iconChars[i]);

                    // Click detection for navigation
                    ImVec2 mouse = ImGui::GetIO().MousePos;
                    float dx = mouse.x - iconCenter.x;
                    float dy = mouse.y - iconCenter.y;
                    if ((dx * dx + dy * dy) <= (ICON_RADIUS + 4.0f) * (ICON_RADIUS + 4.0f)) {
                        if (!isCurrent && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                            manager_->navigate(nova::MenuManager::Direction::Up);   // reset depth
                            manager_->navigate(nova::MenuManager::Direction::Right); // enter submenu
                            currentIdx = static_cast<int>(i);
                        }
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
    }  // end isTopLevel guard

    // --- Right content panel: two-column card grid ----------------------
    {
            // contentX and availW are set above based on depth level.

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
            };

            // Collect visible items (filtered by search), tracking category + index.
            std::vector<VisItem> visItems;
            for (size_t i = 0; i < sub->size(); ++i) {
                const Item* item = sub->at(i);
                if (!item) continue;
                // At depth > 0, skip Submenu items (they are navigation nodes).
                // At depth 0, render them as cards so the root panel is not empty.
                if (item->type() == MenuItemType::Submenu && manager_->depth() > 0) continue;

                // Search filter
                if (!search_.empty()) {
                    bool match = false;
                    std::string lowerLabel = item->label();
                    std::transform(lowerLabel.begin(), lowerLabel.end(),
                                   lowerLabel.begin(), ::tolower);
                    std::string lowerSearch = search_;
                    std::transform(lowerSearch.begin(), lowerSearch.end(),
                                   lowerSearch.begin(), ::tolower);
                    match = lowerLabel.find(lowerSearch) != std::string::npos;
                    if (!match) continue;
                }

                // Determine category index from submenu label.
                int catIdx = -1;
                if (sub && !sub->label().empty()) {
                    const auto& label = sub->label();
                    if (label == "Self" || label == "Player")       catIdx = 0;
                    else if (label == "Weapons" || label == "Weapon") catIdx = 1;
                    else if (label == "World")                       catIdx = 2;
                    else if (label == "Pedestrians" || label == "NPC") catIdx = 3;
                }

                // Hard cap: max 4 visible cards (2x2 grid) to fit within window.
                if (static_cast<int>(visItems.size()) >= cols * 2) break;

                VisItem vi{item, catIdx, static_cast<int>(i)};
                visItems.push_back(vi);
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
                        const float trackY  = sliderY + 18.0f;               // below label row

                        // Value text on right side of label row
                        char valBuf[16];
                        snprintf(valBuf, sizeof(valBuf), "%d", val);
                        const float valW = ImGui::CalcTextSize(valBuf).x;
                        ImVec2 valPos(cardX + singleCardW - 14.0f - valW, sliderY + 7.0f);
                        ImGui::GetWindowDrawList()->AddText(valPos, BLUE_BRIGHT, valBuf);

                        // Label on left side of label row
                        ImVec2 lblPos(cardX + CARD_PAD, sliderY + 7.0f);
                        ImGui::GetWindowDrawList()->AddText(lblPos, TEXT_SECONDARY, item->label().c_str());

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
                        ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(grabX, grabY), 5.5f, BLUE_BRIGHT);

                        // Interaction: detect hover and click on the slider area
                        ImVec2 mousePos = ImGui::GetIO().MousePos;
                        bool sliderHovered = (mousePos.x >= trackX && mousePos.x <= trackX + trackW &&
                                              mousePos.y >= trackY - 6.0f && mousePos.y <= trackY + trackH + 6.0f);

                        if (sliderHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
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
                        const float trackY  = sliderY + 18.0f;               // below label row

                        // Value text on right side of label row
                        char valBuf[24];
                        snprintf(valBuf, sizeof(valBuf), "%.1f", val);
                        const float valW = ImGui::CalcTextSize(valBuf).x;
                        ImVec2 valPos(cardX + singleCardW - 14.0f - valW, sliderY + 7.0f);
                        ImGui::GetWindowDrawList()->AddText(valPos, BLUE_BRIGHT, valBuf);

                        // Label on left side of label row
                        ImVec2 lblPos(cardX + CARD_PAD, sliderY + 7.0f);
                        ImGui::GetWindowDrawList()->AddText(lblPos, TEXT_SECONDARY, item->label().c_str());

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
                        ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(grabX, grabY), 5.5f, BLUE_BRIGHT);

                        // Interaction: detect hover and click on the slider area
                        ImVec2 mousePos = ImGui::GetIO().MousePos;
                        bool sliderHovered = (mousePos.x >= trackX && mousePos.x <= trackX + trackW &&
                                              mousePos.y >= trackY - 6.0f && mousePos.y <= trackY + trackH + 6.0f);

                        if (sliderHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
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
    }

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

} // namespace nova::gui
