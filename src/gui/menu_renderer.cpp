// src/gui/menu_renderer.cpp
//
// Bridges Menu/MenuManager to Dear ImGui widgets.
//
// Renders a dark-themed overlay with:
//   - Left sidebar: category navigation (top-level submenus)
//   - Main panel: current submenu items as ImGui controls
//   - Toggle, IntRange, FloatRange, Choice, Submenu widgets
//   - Keyboard navigation via ImGui nav + InputManager bindings

#include "nova/gui/menu_renderer.hpp"
#include "nova/core/menu_manager.hpp"
#include "nova/core/menu.hpp"
#include "imgui.h"

namespace nova::gui {

void MenuRenderer::setupDarkTheme() {
    ImGuiStyle& style = ImGui::GetStyle();
    style.FrameRounding = 4.0f;
    style.GrabRounding = 2.0f;
    style.WindowRounding = 6.0f;
    style.Colors[ImGuiCol_WindowBg] = ImVec4(0.10f, 0.10f, 0.12f, 1.0f);
    style.Colors[ImGuiCol_Border] = ImVec4(0.30f, 0.30f, 0.35f, 1.0f);
    style.Colors[ImGuiCol_BorderShadow] = ImVec4(0.00f, 0.00f, 0.00f, 0.0f);
    style.Colors[ImGuiCol_FrameBg] = ImVec4(0.20f, 0.20f, 0.23f, 1.0f);
    style.Colors[ImGuiCol_FrameBgHovered] = ImVec4(0.30f, 0.30f, 0.35f, 1.0f);
    style.Colors[ImGuiCol_FrameBgActive] = ImVec4(0.35f, 0.35f, 0.40f, 1.0f);
    style.Colors[ImGuiCol_TitleBg] = ImVec4(0.15f, 0.15f, 0.18f, 1.0f);
    style.Colors[ImGuiCol_TitleBgActive] = ImVec4(0.20f, 0.20f, 0.23f, 1.0f);
    style.Colors[ImGuiCol_TitleBgCollapsed] = ImVec4(0.15f, 0.15f, 0.18f, 1.0f);
    style.Colors[ImGuiCol_MenuBarBg] = ImVec4(0.12f, 0.12f, 0.14f, 1.0f);
    style.Colors[ImGuiCol_CheckMark] = ImVec4(0.50f, 0.70f, 1.00f, 1.0f);
    style.Colors[ImGuiCol_SliderGrab] = ImVec4(0.50f, 0.70f, 1.00f, 1.0f);
    style.Colors[ImGuiCol_SliderGrabActive] = ImVec4(0.60f, 0.80f, 1.00f, 1.0f);
    style.Colors[ImGuiCol_Button] = ImVec4(0.25f, 0.25f, 0.29f, 1.0f);
    style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.35f, 0.35f, 0.40f, 1.0f);
    style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.40f, 0.40f, 0.45f, 1.0f);
    style.Colors[ImGuiCol_Header] = ImVec4(0.30f, 0.30f, 0.35f, 1.0f);
    style.Colors[ImGuiCol_HeaderHovered] = ImVec4(0.40f, 0.40f, 0.45f, 1.0f);
    style.Colors[ImGuiCol_HeaderActive] = ImVec4(0.45f, 0.45f, 0.50f, 1.0f);
    style.Colors[ImGuiCol_Separator] = ImVec4(0.30f, 0.30f, 0.35f, 1.0f);
    style.Colors[ImGuiCol_SeparatorHovered] = ImVec4(0.40f, 0.40f, 0.45f, 1.0f);
    style.Colors[ImGuiCol_SeparatorActive] = ImVec4(0.50f, 0.50f, 0.55f, 1.0f);
    style.Colors[ImGuiCol_TextSelectedBg] = ImVec4(0.30f, 0.40f, 0.60f, 0.35f);
    style.Colors[ImGuiCol_Text] = ImVec4(0.90f, 0.90f, 0.90f, 1.0f);
    style.Colors[ImGuiCol_TextDisabled] = ImVec4(0.50f, 0.50f, 0.55f, 1.0f);
    style.Colors[ImGuiCol_Tab] = ImVec4(0.20f, 0.20f, 0.23f, 1.0f);
    style.Colors[ImGuiCol_TabHovered] = ImVec4(0.35f, 0.35f, 0.40f, 1.0f);
    style.Colors[ImGuiCol_PlotLines] = ImVec4(0.60f, 0.60f, 0.60f, 1.0f);
    style.Colors[ImGuiCol_PlotLinesHovered] = ImVec4(0.80f, 0.60f, 0.60f, 1.0f);
    style.Colors[ImGuiCol_PlotHistogram] = ImVec4(0.50f, 0.70f, 1.00f, 1.0f);
    style.Colors[ImGuiCol_PlotHistogramHovered] = ImVec4(0.60f, 0.80f, 1.00f, 1.0f);
    style.Colors[ImGuiCol_Text] = ImVec4(0.90f, 0.90f, 0.90f, 1.0f);
    style.ScrollbarRounding = 4.0f;
}

bool MenuRenderer::draw() {
    if (!manager_) return false;

    bool closeRequested = false;

    // Main overlay window.
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize
        | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings;

    if (ImGui::Begin("Nova Menu", &closeRequested, flags)) {
        // Layout: left sidebar (categories) + main content panel.
        constexpr float SIDEBAR_WIDTH = 200.0f;
        constexpr float PADDING = 12.0f;

        ImVec2 avail = ImGui::GetContentRegionAvail();
        float contentWidth = avail.x - SIDEBAR_WIDTH - PADDING;

        // --- Left sidebar: category navigation ---
        ImGui::SetCursorPosX(PADDING);
        if (ImGui::BeginChild("Categories", ImVec2(SIDEBAR_WIDTH, avail.y - PADDING), true)) {
            const Submenu* sub = manager_->currentSubmenu();
            if (sub) {
                // List all items in current submenu as category buttons.
                for (size_t i = 0; i < sub->size(); ++i) {
                    const Item* item = sub->at(i);
                    if (!item) continue;

                    bool isCurrent = (manager_->selectedIndex() == i);
                    if (isCurrent) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.35f, 0.35f, 0.40f, 1.0f));
                    if (ImGui::Button(item->label().c_str(), ImVec2(-FLT_MIN, 0))) {
                        // Clicking a category item selects it directly.
                    }
                    if (isCurrent) ImGui::PopStyleColor();
                }
            }
        }
        ImGui::EndChild();

        // --- Main content panel ---
        ImGui::SameLine(0, PADDING);
        ImGui::SetCursorPosX(PADDING + SIDEBAR_WIDTH);
        if (ImGui::BeginChild("Content", ImVec2(contentWidth, avail.y - PADDING), true)) {
            renderItems();
        }
        ImGui::EndChild();
    }

    ImGui::End();
    return closeRequested;
}

void MenuRenderer::renderItems() {
    if (!manager_) return;

    const Item* current = manager_->current();
    if (!current) return;

    // Indentation based on depth.
    float indent = manager_->depth() * 16.0f;
    ImGui::Indent(indent);

    switch (current->type()) {
        case MenuItemType::Action: {
            if (ImGui::Button(current->label().c_str())) {
                const_cast<Item*>(current)->activate();
            }
            break;
        }
        case MenuItemType::Toggle: {
            auto* toggle = static_cast<const Toggle*>(current);
            bool val = const_cast<Toggle*>(toggle)->value();
            if (ImGui::Checkbox(toggle->label().c_str(), &val)) {
                const_cast<Toggle*>(toggle)->setValue(val);
            }
            break;
        }
        case MenuItemType::IntRange: {
            auto* range = static_cast<const IntRange*>(current);
            int val = range->value();
            if (ImGui::SliderInt(range->label().c_str(), &val, range->min(), range->max())) {
                const_cast<IntRange*>(range)->setValue(val);
            }
            break;
        }
        case MenuItemType::FloatRange: {
            auto* range = static_cast<const FloatRange*>(current);
            float val = range->value();
            if (ImGui::SliderFloat(range->label().c_str(), &val, range->min(), range->max())) {
                const_cast<FloatRange*>(range)->setValue(val);
            }
            break;
        }
        case MenuItemType::Choice: {
            auto* choice = static_cast<const Choice*>(current);
            int idx = const_cast<Choice*>(choice)->index();
            std::vector<const char*> items;
            for (auto& s : choice->options()) items.push_back(s.c_str());
            if (ImGui::Combo(choice->label().c_str(), &idx, items.data(), static_cast<int>(items.size()))) {
                const_cast<Choice*>(choice)->setIndex(idx);
            }
            break;
        }
        case MenuItemType::Submenu: {
            auto* sub = static_cast<const Submenu*>(current);
            if (ImGui::CollapsingHeader(sub->label().c_str())) {
                ImGui::Indent(12.0f);
                for (size_t i = 0; i < sub->size(); ++i) {
                    const Item* child = sub->at(i);
                    if (!child) continue;
                    renderItem(child);
                }
                ImGui::Unindent(12.0f);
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
            if (ImGui::Button(item->label().c_str())) {
                const_cast<Item*>(item)->activate();
            }
            break;
        }
        case MenuItemType::Toggle: {
            auto* toggle = static_cast<const Toggle*>(item);
            bool val = const_cast<Toggle*>(toggle)->value();
            if (ImGui::Checkbox(toggle->label().c_str(), &val)) {
                const_cast<Toggle*>(toggle)->setValue(val);
            }
            break;
        }
        case MenuItemType::IntRange: {
            auto* range = static_cast<const IntRange*>(item);
            int val = range->value();
            if (ImGui::SliderInt(range->label().c_str(), &val, range->min(), range->max())) {
                const_cast<IntRange*>(range)->setValue(val);
            }
            break;
        }
        case MenuItemType::FloatRange: {
            auto* range = static_cast<const FloatRange*>(item);
            float val = range->value();
            if (ImGui::SliderFloat(range->label().c_str(), &val, range->min(), range->max())) {
                const_cast<FloatRange*>(range)->setValue(val);
            }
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
                ImGui::Indent(12.0f);
                for (size_t i = 0; i < sub->size(); ++i) {
                    const Item* child = sub->at(i);
                    if (!child) continue;
                    renderItem(child);
                }
                ImGui::Unindent(12.0f);
            }
            break;
        }
    }
}

} // namespace nova::gui
