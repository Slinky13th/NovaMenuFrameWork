// src/gui/font_loader.cpp
//
// Loads Inter + Lucide icon fonts into the Dear ImGui font atlas.
// Searches runtime paths for assets, with an embedded fallback.

#include "nova/gui/font_loader.hpp"
#include <cstdio>
#include <cstring>

namespace nova::gui {

// ---------------------------------------------------------------------------
// Helper: find a font file in common asset directories.
// ---------------------------------------------------------------------------

static std::string findFont(const char* filename) {
    // Try relative to CWD first (assets/fonts/Inter-Regular.ttf).
    const char* paths[] = {
        "assets/fonts/",
        nullptr
    };

    for (int i = 0; paths[i]; ++i) {
        std::string candidate = std::string(paths[i]) + filename;
        FILE* f = fopen(candidate.c_str(), "rb");
        if (f) { fclose(f); return candidate; }
    }
    return {};
}

// ---------------------------------------------------------------------------
// Add a font to the atlas with custom configuration.
// ---------------------------------------------------------------------------

static bool addFont(ImGuiIO& io, const char* path, float sizePt,
                    ImWchar* glyphRanges = nullptr) {
    if (!path || !*path) return false;

    ImFontConfig cfg;
    cfg.FontDataOwnedByAtlas = true;
    cfg.SizePixels = sizePt * (io.FontGlobalScale > 0.0f ? io.FontGlobalScale : 1.0f);
    cfg.RasterizerMultiply = 1.0f;
    cfg.MergeMode = false;

    ImFont* font = io.Fonts->AddFontFromFileTTF(path, cfg.SizePixels, &cfg, glyphRanges);
    if (!font) {
        fprintf(stderr, "[NovaMenu] Failed to load font: %s\n", path);
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Explicit Lucide icon codepoints (individual pairs to avoid format-4 cmap
// gaps that can occur with broad sparse ranges in the Private Use Area).
// Each pair is [start, end] where start == end for a single glyph.
// ---------------------------------------------------------------------------

static ImWchar s_lucideRanges[] = {
    0xE0DE, 0xE0DE,   // gamepad (ICON_GAMEPAD)
    0xE0E8, 0xE0E8,   // globe   (ICON_GLOBE)
    0xE0F9, 0xE0F9,   // info    (ICON_INFO)
    0xE154, 0xE154,   // settings (ICON_SETTINGS)
    0xE19F, 0xE19F,   // user    (ICON_USER)
    0xE2B3, 0xE2B3,   // sword   (ICON_SWORD)
    0               // Terminator
};

// ---------------------------------------------------------------------------
// Inter font glyph range: basic Latin + Latin Extended + common symbols.
// ---------------------------------------------------------------------------

static ImWchar s_interRanges[] = {
    0x0000, 0x017F,   // Basic Latin + Latin-1 Supplement + Latin Extended-A
    0x2000, 0x206F,   // General Punctuation + Superscripts/Subscripts
    0x2190, 0x21FF,   // Arrows
    0x2300, 0x23FF,   // Miscellaneous Technical (includes arrow glyphs)
    0x2580, 0x259F,   // Block Elements (for custom UI elements)
    0x25A0, 0x25FF,   // Geometric Shapes
    0x2600, 0x27BF,   // Misc Symbols + Dingbats
    0xE000, 0xE040,   // Partial PUA for Lucide (merge with icon font)
    0               // Terminator
};

// ---------------------------------------------------------------------------
// Public API — load custom fonts.
// ---------------------------------------------------------------------------

bool loadCustomFonts(ImGuiIO& io, float baseFontSize) {
    // Inter weights.
    const char* interNames[] = {
        "Inter-Regular.ttf",
        "Inter-Medium.ttf",
        "Inter-Semibold.ttf",
        "Inter-Bold.ttf",
    };

    // Load regular font (base family).
    std::string regularPath = findFont(interNames[0]);
    if (!addFont(io, regularPath.c_str(), baseFontSize, s_interRanges)) {
        fprintf(stderr, "[NovaMenu] Could not load Inter-Regular.ttf\n");
        return false;
    }

    // Load medium weight (for sub-labels, secondary text).
    std::string mediumPath = findFont(interNames[1]);
    if (mediumPath.empty()) {
        fprintf(stderr, "[NovaMenu] Warning: Inter-Medium.ttf not found\n");
    } else {
        ImFontConfig cfg;
        cfg.FontDataOwnedByAtlas = true;
        cfg.MergeMode = true;             // merge into regular's glyph atlas
        cfg.GlyphOffset.y = -1.0f;        // slight vertical shift for visual weight
        cfg.SizePixels = baseFontSize * 0.85f;

        io.Fonts->AddFontFromFileTTF(mediumPath.c_str(), cfg.SizePixels, &cfg, s_interRanges);
    }

    // Load semibold weight (for category labels, section headers).
    std::string semiPath = findFont(interNames[2]);
    if (semiPath.empty()) {
        fprintf(stderr, "[NovaMenu] Warning: Inter-Semibold.ttf not found\n");
    } else {
        ImFontConfig cfg;
        cfg.FontDataOwnedByAtlas = true;
        cfg.MergeMode = true;
        cfg.SizePixels = baseFontSize * 1.0f;

        io.Fonts->AddFontFromFileTTF(semiPath.c_str(), cfg.SizePixels, &cfg, s_interRanges);
    }

    // Load bold weight (for major headings).
    std::string boldPath = findFont(interNames[3]);
    if (boldPath.empty()) {
        fprintf(stderr, "[NovaMenu] Warning: Inter-Bold.ttf not found\n");
    } else {
        ImFontConfig cfg;
        cfg.FontDataOwnedByAtlas = true;
        cfg.MergeMode = true;
        cfg.SizePixels = baseFontSize * 1.2f;

        io.Fonts->AddFontFromFileTTF(boldPath.c_str(), cfg.SizePixels, &cfg, s_interRanges);
    }

    // Load Lucide icon font (merge into the atlas).
    std::string lucidePath = findFont("../icons/lucide-icons.ttf");
    if (!lucidePath.empty()) {
        ImFontConfig iconCfg;
        iconCfg.FontDataOwnedByAtlas = true;
        iconCfg.MergeMode = true;
        iconCfg.GlyphMinAdvanceX = baseFontSize * 0.8f;   // uniform icon spacing
        iconCfg.GlyphMaxAdvanceX = baseFontSize * 1.2f;
        iconCfg.RasterizerMultiply = 1.1f;

        io.Fonts->AddFontFromFileTTF(lucidePath.c_str(), baseFontSize * 0.9f,
                                     &iconCfg, s_lucideRanges);
    } else {
        fprintf(stderr, "[NovaMenu] Warning: lucide-icons.ttf not found\n");
    }

    // Note: we do NOT call io.Fonts->Build() here — with modern backends
    // (SDL2 + OpenGL3) the backend sets RendererHasTextures and builds
    // the atlas automatically on the next frame.  Calling Build() before
    // that flag is set triggers an assertion in imgui_draw.cpp.

    return true;
}

} // namespace nova::gui
