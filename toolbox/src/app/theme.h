#pragma once
#include "app/app_state.h"
#include "imgui.h"

struct ID3D11Device;
struct ID3D11ShaderResourceView;

namespace slick {

namespace Colors {
    inline const ImVec4 Bg           = ImVec4(0.035f, 0.035f, 0.043f, 1.0f); // #09090B
    inline const ImVec4 Sidebar      = ImVec4(0.043f, 0.043f, 0.055f, 1.0f); // #0B0B0E
    inline const ImVec4 Panel        = ImVec4(0.063f, 0.063f, 0.078f, 1.0f); // #101014
    inline const ImVec4 Card         = ImVec4(0.063f, 0.063f, 0.078f, 1.0f); // #101014
    inline const ImVec4 CardAlt      = ImVec4(0.078f, 0.078f, 0.098f, 1.0f); // #141419
    inline const ImVec4 Hover        = ImVec4(0.086f, 0.086f, 0.110f, 1.0f); // #16161C
    inline const ImVec4 SidebarHover = ImVec4(0.071f, 0.071f, 0.090f, 1.0f); // #121217
    inline const ImVec4 ActiveBg     = ImVec4(0.094f, 0.094f, 0.114f, 1.0f); // #18181D
    inline const ImVec4 ActiveBorder = ImVec4(0.149f, 0.149f, 0.180f, 1.0f); // #26262E
    inline const ImVec4 Border       = ImVec4(0.114f, 0.114f, 0.141f, 1.0f); // #1D1D24
    inline const ImVec4 Divider      = ImVec4(0.110f, 0.110f, 0.133f, 1.0f); // #1C1C22
    inline const ImVec4 Text         = ImVec4(0.957f, 0.957f, 0.961f, 1.0f); // #F4F4F5
    inline const ImVec4 BodyText     = ImVec4(0.894f, 0.894f, 0.906f, 1.0f); // #E4E4E7
    inline const ImVec4 Secondary    = ImVec4(0.631f, 0.631f, 0.667f, 1.0f); // #A1A1AA
    inline const ImVec4 Desc         = ImVec4(0.631f, 0.631f, 0.667f, 1.0f); // #A1A1AA
    inline const ImVec4 Muted        = ImVec4(0.443f, 0.443f, 0.478f, 1.0f); // #71717A
    inline const ImVec4 Accent       = ImVec4(1.000f, 1.000f, 1.000f, 1.0f); // #FFFFFF
    inline const ImVec4 AccentInk    = ImVec4(0.035f, 0.035f, 0.043f, 1.0f); // #09090B
    inline const ImVec4 Green        = ImVec4(0.133f, 0.773f, 0.369f, 1.0f); // #22C55E
    inline const ImVec4 Amber        = ImVec4(0.961f, 0.620f, 0.043f, 1.0f); // #F59E0B
    inline const ImVec4 Red          = ImVec4(0.937f, 0.267f, 0.267f, 1.0f); // #EF4444

    inline ImU32 U32(const ImVec4& c, float alphaScale = 1.0f) {
        return ImGui::ColorConvertFloat4ToU32(ImVec4(c.x, c.y, c.z, c.w * alphaScale));
    }
}

namespace Metrics {
    inline float DpiScale = 1.0f;
    inline float S(float px) { return floorf(px * DpiScale + 0.5f); }

    inline constexpr float WindowPad  = 22.0f;
    inline constexpr float PanelPadX  = 14.0f;
    inline constexpr float PanelPadY  = 12.0f;
    inline constexpr float RowH       = 52.0f;
    inline constexpr float CardGap    = 12.0f;
    inline constexpr float ColGap     = 16.0f;
    inline constexpr float SectionGap = 16.0f;
    inline constexpr float PanelRad   = 8.0f;
    inline constexpr float BtnRad     = 6.0f;
    inline constexpr float BtnH       = 32.0f;
    inline constexpr float SwitchW    = 34.0f;
    inline constexpr float SwitchH    = 18.0f;
}

struct Fonts {
    static inline ImFont* Title   = nullptr; // Inter SemiBold 22px
    static inline ImFont* Heading = nullptr; // Inter SemiBold 14.5px
    static inline ImFont* Medium  = nullptr; // Inter Medium 13.5px
    static inline ImFont* Body    = nullptr; // Inter Regular 13.5px
    static inline ImFont* Small   = nullptr; // Inter Regular 12px
    static inline ImFont* Section = nullptr; // Inter SemiBold 11px
    static inline ImFont* Mono    = nullptr; // JetBrains Mono 12.5px
    static inline ImFont* BigMono = nullptr; // JetBrains Mono 23px
    static inline ImFont* Icons   = nullptr; // Segoe Fluent Icons 14.5px
};

void ApplySlickTheme(float dpiScale = 1.0f);
void LoadSlickFonts(float dpiScale = 1.0f);

// Native WIC PNG resource loader -> DirectX 11 SRV
bool LoadPngResourceToD3D11(ID3D11Device* device, int resId, ID3D11ShaderResourceView** outSrv, int& outW, int& outH);

// Fluent icon UTF-8 codepoints (returns nullptr if SegoeIcons not available)
const char* GetNavIconUtf8(NavTab tab);

// Sleek Linear/Vercel monochrome widgets
bool PrimaryButton(const char* label, const ImVec2& size = ImVec2(0, 32.0f));
bool SecondaryButton(const char* label, const ImVec2& size = ImVec2(0, 32.0f));
bool GhostButton(const char* label, const ImVec2& size = ImVec2(0, 32.0f));
bool DangerButton(const char* label, const ImVec2& size = ImVec2(0, 32.0f));
bool ToggleSwitch(const char* id, bool* v, bool disabled = false);
void StatusPill(const char* text, const ImVec4& color);
bool SegmentedControl(const char* id, const char* const* labels, int count, int* selectedIdx, float totalWidth, float height = 32.0f);

// Crash-free layout helpers (never leave an unsubmitted SetCursorPos)
void SectionLabel(const char* upperText, float topSpacing = Metrics::SectionGap);
void PanelBegin(const char* id, float width = 0.0f, float height = 0.0f);
void PanelEnd();
void PanelDivider(float padX = 0.0f);
void DrawPanelText(ImFont* font, const ImVec2& localPos, ImU32 color, const char* text, float maxWidth = 0.0f);
void DrawRowText(float rowH, const char* title, const char* desc, float xOffset, float maxWidth, ImVec2 rowScreenPos);
float CalcTextW(ImFont* font, const char* text);

// Clean single-row header helper using table (zero SetCursorPos hazard)
void BeginPageHeaderTable(const char* id, const char* title, const char* subtitle, float rightColWidth);
void EndPageHeaderTable();

// Legacy compatibility wrapper for clean card container
void BeginCard(const char* id, const ImVec2& size = ImVec2(0, 0), bool bordered = true);
void EndCard();

void DrawNavIconFallback(ImDrawList* dl, NavTab tab, const ImVec2& center, float size, ImU32 col);

} // namespace slick
