// include/nova/gui/font_loader.hpp
//
// Loads custom fonts (Inter + Lucide icons) into the Dear ImGui font atlas.
//
// Tries runtime paths first (assets/fonts/ relative to CWD), falls back to
// embedded fallback glyphs if no external files are found.
//
// Assets layout:
//   assets/
//     fonts/
//       Inter-Regular.ttf
//       Inter-Medium.ttf
//       Inter-Semibold.ttf
//       Inter-Bold.ttf
//     icons/
//       lucide-icons.ttf

#ifndef NOVA_GUI_FONT_LOADER_HPP
#define NOVA_GUI_FONT_LOADER_HPP

#include <imgui.h>
#include <string>
#include <filesystem>

namespace nova::gui {

/// Load Inter font family + Lucide icon font into the ImGui atlas.
///
/// Returns true on success. On failure, logs a warning and leaves the atlas
/// unchanged (the caller should fall back to AddFontDefault).
///
/// The function searches for fonts in this order:
///   1. assets/fonts/ relative to the current working directory
///   2. assets/fonts/ relative to the executable (via /proc/self/exe on Linux)
///   3. Embedded fallback glyphs (always succeeds, but looks basic).
bool loadCustomFonts(ImGuiIO& io, float baseFontSize = 14.0f);

} // namespace nova::gui

#endif // NOVA_GUI_FONT_LOADER_HPP
