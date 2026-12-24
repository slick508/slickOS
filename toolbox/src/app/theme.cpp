#include "app/theme.h"
#include "imgui_internal.h"
#include <d3d11.h>
#include <wincodec.h>
#include <cmath>
#include <filesystem>
#include <vector>

namespace slick {

static bool GetResourceBytes(int resId, void*& outPtr, DWORD& outSize) {
    HRSRC hRes = FindResourceW(nullptr, MAKEINTRESOURCEW(resId), RT_RCDATA);
    if (!hRes) return false;
    HGLOBAL hMem = LoadResource(nullptr, hRes);
    if (!hMem) return false;
    outSize = SizeofResource(nullptr, hRes);
    outPtr = LockResource(hMem);
    return outPtr != nullptr && outSize > 0;
}

void LoadSlickFonts(float dpiScale) {
    Metrics::DpiScale = (dpiScale >= 1.0f && dpiScale <= 2.5f) ? dpiScale : 1.0f;
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->Clear();

    ImFontGlyphRangesBuilder builder;
    builder.AddRanges(io.Fonts->GetGlyphRangesDefault());
    static const ImWchar ptbrRanges[] = {
        0x0020, 0x00FF, // Basic Latin + Latin-1 Supplement (PT-BR accents)
        0x2000, 0x206F, // General punctuation (•, –, —, …)
        0,
    };
    builder.AddRanges(ptbrRanges);
    static ImVector<ImWchar> latinRanges;
    latinRanges.clear();
    builder.BuildRanges(&latinRanges);

    auto makeCfg = []() {
        ImFontConfig cfg;
        cfg.FontDataOwnedByAtlas = false;
        cfg.OversampleH = 4;
        cfg.OversampleV = 2;
        cfg.PixelSnapH = true;
        cfg.RasterizerMultiply = 1.18f;
        return cfg;
    };

    auto loadRes = [&](int resId, float pxSize, const char* fallbackPath) -> ImFont* {
        void* ptr = nullptr;
        DWORD sz = 0;
        ImFontConfig cfg = makeCfg();
        if (GetResourceBytes(resId, ptr, sz)) {
            return io.Fonts->AddFontFromMemoryTTF(ptr, (int)sz, pxSize * Metrics::DpiScale, &cfg, latinRanges.Data);
        }
        if (fallbackPath && std::filesystem::exists(fallbackPath)) {
            ImFontConfig fcfg = makeCfg();
            fcfg.FontDataOwnedByAtlas = true;
            return io.Fonts->AddFontFromFileTTF(fallbackPath, pxSize * Metrics::DpiScale, &fcfg, latinRanges.Data);
        }
        return nullptr;
    };

    Fonts::Body    = loadRes(103, 14.5f, "C:\\Windows\\Fonts\\segoeui.ttf");
    if (!Fonts::Body) Fonts::Body = io.Fonts->AddFontDefault();
    Fonts::Small   = loadRes(103, 13.0f, "C:\\Windows\\Fonts\\segoeui.ttf");
    if (!Fonts::Small) Fonts::Small = Fonts::Body;
    Fonts::Medium  = loadRes(104, 14.5f, "C:\\Windows\\Fonts\\segoeui.ttf");
    if (!Fonts::Medium) Fonts::Medium = Fonts::Body;
    Fonts::Heading = loadRes(105, 15.5f, "C:\\Windows\\Fonts\\segoeuib.ttf");
    if (!Fonts::Heading) Fonts::Heading = Fonts::Medium;
    Fonts::Title   = loadRes(105, 24.0f, "C:\\Windows\\Fonts\\segoeuib.ttf");
    if (!Fonts::Title) Fonts::Title = Fonts::Heading;
    Fonts::Section = loadRes(105, 11.5f, "C:\\Windows\\Fonts\\segoeuib.ttf");
    if (!Fonts::Section) Fonts::Section = Fonts::Heading;
    Fonts::Mono    = loadRes(106, 14.0f, "C:\\Windows\\Fonts\\consola.ttf");
    if (!Fonts::Mono) Fonts::Mono = Fonts::Small;
    Fonts::BigMono = loadRes(106, 24.0f, "C:\\Windows\\Fonts\\consola.ttf");
    if (!Fonts::BigMono) Fonts::BigMono = Fonts::Title;

    // Segoe Fluent Icons (Win11 native) or Segoe MDL2 Assets (Win10 native)
    static const ImWchar iconRanges[] = { 0xE700, 0xF8FF, 0 };
    const char* iconFontPath = nullptr;
    if (std::filesystem::exists("C:\\Windows\\Fonts\\SegoeIcons.ttf")) iconFontPath = "C:\\Windows\\Fonts\\SegoeIcons.ttf";
    else if (std::filesystem::exists("C:\\Windows\\Fonts\\segmdl2.ttf")) iconFontPath = "C:\\Windows\\Fonts\\segmdl2.ttf";
    if (iconFontPath) {
        ImFontConfig icfg;
        icfg.OversampleH = 2;
        icfg.OversampleV = 2;
        icfg.PixelSnapH = true;
        Fonts::Icons = io.Fonts->AddFontFromFileTTF(iconFontPath, 15.0f * Metrics::DpiScale, &icfg, iconRanges);
    }

    io.FontDefault = Fonts::Body;
}

const char* GetNavIconUtf8(NavTab tab) {
    if (!Fonts::Icons) return nullptr;
    switch (tab) {
        case NavTab::Home:       return "\xEE\xA0\x8F"; // U+E80F Home
        case NavTab::Tweaks:     return "\xEE\xA7\xA9"; // U+E9E9 Equalizer/Sliders
        case NavTab::Cleaner:    return "\xEE\x9D\x8D"; // U+E74D Delete/Clean
        case NavTab::Gpu:        return "\xEE\x9F\xB4"; // U+E7F4 Display/GPU
        case NavTab::Installers: return "\xEE\xA2\x96"; // U+E896 Download
        case NavTab::Bios:       return "\xEE\xA5\x90"; // U+E950 Chip/Component
        case NavTab::Affinity:   return "\xEE\xA7\x99"; // U+E9D9 Activity/Speed
        case NavTab::Settings:   return "\xEE\x9C\x93"; // U+E713 Settings
    }
    return nullptr;
}

bool LoadPngResourceToD3D11(ID3D11Device* device, int resId, ID3D11ShaderResourceView** outSrv, int& outW, int& outH) {
    if (!device || !outSrv) return false;
    *outSrv = nullptr;
    outW = outH = 0;

    void* resPtr = nullptr;
    DWORD resSize = 0;
    if (!GetResourceBytes(resId, resPtr, resSize)) return false;

    IWICImagingFactory* factory = nullptr;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) || !factory)
        return false;

    bool ok = false;
    IWICStream* stream = nullptr;
    IWICBitmapDecoder* decoder = nullptr;
    IWICBitmapFrameDecode* frame = nullptr;
    IWICFormatConverter* converter = nullptr;

    if (SUCCEEDED(factory->CreateStream(&stream)) &&
        SUCCEEDED(stream->InitializeFromMemory(reinterpret_cast<BYTE*>(resPtr), resSize)) &&
        SUCCEEDED(factory->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnLoad, &decoder)) &&
        SUCCEEDED(decoder->GetFrame(0, &frame)) &&
        SUCCEEDED(factory->CreateFormatConverter(&converter)) &&
        SUCCEEDED(converter->Initialize(frame, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) {

        UINT w = 0, h = 0;
        if (SUCCEEDED(converter->GetSize(&w, &h)) && w > 0 && h > 0) {
            std::vector<BYTE> pixels(w * h * 4);
            if (SUCCEEDED(converter->CopyPixels(nullptr, w * 4, (UINT)pixels.size(), pixels.data()))) {
                D3D11_TEXTURE2D_DESC desc{};
                desc.Width = w; desc.Height = h; desc.MipLevels = 1; desc.ArraySize = 1;
                desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                desc.SampleDesc.Count = 1;
                desc.Usage = D3D11_USAGE_DEFAULT;
                desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

                D3D11_SUBRESOURCE_DATA init{};
                init.pSysMem = pixels.data();
                init.SysMemPitch = w * 4;

                ID3D11Texture2D* tex = nullptr;
                if (SUCCEEDED(device->CreateTexture2D(&desc, &init, &tex)) && tex) {
                    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc{};
                    srvDesc.Format = desc.Format;
                    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
                    srvDesc.Texture2D.MipLevels = 1;
                    if (SUCCEEDED(device->CreateShaderResourceView(tex, &srvDesc, outSrv))) {
                        outW = (int)w; outH = (int)h;
                        ok = true;
                    }
                    tex->Release();
                }
            }
        }
    }

    if (converter) converter->Release();
    if (frame) frame->Release();
    if (decoder) decoder->Release();
    if (stream) stream->Release();
    factory->Release();
    return ok;
}

void ApplySlickTheme(float dpiScale) {
    Metrics::DpiScale = (dpiScale >= 1.0f && dpiScale <= 2.5f) ? dpiScale : 1.0f;
    ImGuiStyle& s = ImGui::GetStyle();
    s = ImGuiStyle(); // reset cleanly before scaling

    s.WindowRounding    = 0.0f;
    s.ChildRounding     = Metrics::PanelRad;
    s.FrameRounding     = Metrics::BtnRad;
    s.PopupRounding     = 8.0f;
    s.ScrollbarRounding = 6.0f;
    s.GrabRounding      = 6.0f;
    s.TabRounding       = 6.0f;

    s.WindowBorderSize  = 0.0f;
    s.ChildBorderSize   = 1.0f;
    s.FrameBorderSize   = 1.0f;
    s.PopupBorderSize   = 1.0f;

    s.WindowPadding     = ImVec2(0, 0);
    s.FramePadding      = ImVec2(12, 6);
    s.ItemSpacing       = ImVec2(8, 8);
    s.ItemInnerSpacing  = ImVec2(8, 6);
    s.CellPadding       = ImVec2(0, 0);
    s.ScrollbarSize     = 6.0f;

    ImVec4* c = s.Colors;
    c[ImGuiCol_WindowBg]             = Colors::Bg;
    c[ImGuiCol_ChildBg]              = Colors::Panel;
    c[ImGuiCol_PopupBg]              = Colors::CardAlt;
    c[ImGuiCol_Border]               = Colors::Border;
    c[ImGuiCol_BorderShadow]         = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_FrameBg]              = Colors::CardAlt;
    c[ImGuiCol_FrameBgHovered]       = Colors::Hover;
    c[ImGuiCol_FrameBgActive]        = Colors::ActiveBg;
    c[ImGuiCol_Text]                 = Colors::Text;
    c[ImGuiCol_TextDisabled]         = Colors::Muted;
    c[ImGuiCol_Button]               = Colors::CardAlt;
    c[ImGuiCol_ButtonHovered]        = Colors::Hover;
    c[ImGuiCol_ButtonActive]         = Colors::ActiveBg;
    c[ImGuiCol_Header]               = Colors::ActiveBg;
    c[ImGuiCol_HeaderHovered]        = Colors::Hover;
    c[ImGuiCol_HeaderActive]         = Colors::ActiveBg;
    c[ImGuiCol_CheckMark]            = Colors::Accent;
    c[ImGuiCol_SliderGrab]           = Colors::Accent;
    c[ImGuiCol_SliderGrabActive]     = ImVec4(0.85f, 0.85f, 0.90f, 1.0f);
    c[ImGuiCol_Separator]            = Colors::Divider;
    c[ImGuiCol_ScrollbarBg]          = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab]        = ImVec4(0.18f, 0.18f, 0.22f, 1.0f);
    c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.26f, 0.26f, 0.32f, 1.0f);
    c[ImGuiCol_ScrollbarGrabActive]  = ImVec4(0.36f, 0.36f, 0.44f, 1.0f);
    c[ImGuiCol_ModalWindowDimBg]     = ImVec4(0.0f, 0.0f, 0.0f, 0.72f);

    if (Metrics::DpiScale > 1.01f) {
        s.ScaleAllSizes(Metrics::DpiScale);
    }
}

float CalcTextW(ImFont* font, const char* text) {
    if (!font) font = ImGui::GetFont();
    return font->CalcTextSizeA(font->LegacySize, FLT_MAX, 0.0f, text).x;
}

bool PrimaryButton(const char* label, const ImVec2& size) {
    ImGui::PushStyleColor(ImGuiCol_Button, Colors::Accent);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.90f, 0.90f, 0.92f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.80f, 0.80f, 0.84f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::AccentInk);
    ImGui::PushStyleColor(ImGuiCol_Border, Colors::Accent);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, Metrics::S(Metrics::BtnRad));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(Metrics::S(14), 0));
    ImGui::PushFont(Fonts::Medium);
    bool pressed = ImGui::Button(label, ImVec2(size.x, size.y > 0 ? size.y : Metrics::S(Metrics::BtnH)));
    ImGui::PopFont();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(5);
    return pressed;
}

bool SecondaryButton(const char* label, const ImVec2& size) {
    ImGui::PushStyleColor(ImGuiCol_Button, Colors::CardAlt);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Colors::Hover);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, Colors::ActiveBg);
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::Text);
    ImGui::PushStyleColor(ImGuiCol_Border, Colors::Border);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, Metrics::S(Metrics::BtnRad));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(Metrics::S(12), 0));
    ImGui::PushFont(Fonts::Medium);
    bool pressed = ImGui::Button(label, ImVec2(size.x, size.y > 0 ? size.y : Metrics::S(Metrics::BtnH)));
    ImGui::PopFont();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(5);
    return pressed;
}

bool GhostButton(const char* label, const ImVec2& size) {
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Colors::Hover);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, Colors::ActiveBg);
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::Secondary);
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, Metrics::S(Metrics::BtnRad));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(Metrics::S(10), 0));
    ImGui::PushFont(Fonts::Medium);
    bool pressed = ImGui::Button(label, ImVec2(size.x, size.y > 0 ? size.y : Metrics::S(Metrics::BtnH)));
    ImGui::PopFont();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(5);
    return pressed;
}

bool DangerButton(const char* label, const ImVec2& size) {
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.14f, 0.05f, 0.06f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.22f, 0.07f, 0.08f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.28f, 0.09f, 0.10f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::Red);
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.36f, 0.12f, 0.13f, 1.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, Metrics::S(Metrics::BtnRad));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(Metrics::S(12), 0));
    ImGui::PushFont(Fonts::Medium);
    bool pressed = ImGui::Button(label, ImVec2(size.x, size.y > 0 ? size.y : Metrics::S(Metrics::BtnH)));
    ImGui::PopFont();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(5);
    return pressed;
}

bool ToggleSwitch(const char* id, bool* v, bool disabled) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return false;

    const float w = Metrics::S(Metrics::SwitchW);
    const float h = Metrics::S(Metrics::SwitchH);
    const float r = h * 0.5f;

    ImVec2 p = ImGui::GetCursorScreenPos();
    if (disabled) ImGui::BeginDisabled();
    bool clicked = ImGui::InvisibleButton(id, ImVec2(w, h));
    if (clicked && !disabled) *v = !(*v);
    bool hovered = ImGui::IsItemHovered();
    if (disabled) ImGui::EndDisabled();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImU32 trackCol = *v
        ? (hovered ? IM_COL32(235, 235, 240, 255) : IM_COL32(255, 255, 255, 255))
        : (hovered ? IM_COL32(44, 44, 54, 255) : IM_COL32(34, 34, 42, 255));
    ImU32 knobCol = *v ? IM_COL32(9, 9, 11, 255) : IM_COL32(139, 139, 150, 255);
    if (disabled) {
        trackCol = IM_COL32(24, 24, 30, 180);
        knobCol = IM_COL32(90, 90, 100, 180);
    }

    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), trackCol, r);
    float knobR = r - Metrics::S(2.5f);
    float knobX = *v ? (p.x + w - r) : (p.x + r);
    dl->AddCircleFilled(ImVec2(knobX, p.y + r), knobR, knobCol, 20);
    return clicked;
}

void StatusPill(const char* text, const ImVec4& color) {
    ImVec2 ts = Fonts::Small->CalcTextSizeA(Fonts::Small->LegacySize, FLT_MAX, 0.0f, text);
    ImVec2 p = ImGui::GetCursorScreenPos();
    float padX = Metrics::S(8), padY = Metrics::S(2.5f);
    ImVec2 maxP(p.x + ts.x + padX * 2.0f, p.y + ts.y + padY * 2.0f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, maxP, Colors::U32(color, 0.12f), 999.0f);
    dl->AddRect(p, maxP, Colors::U32(color, 0.30f), 999.0f, 0, 1.0f);
    dl->AddText(Fonts::Small, Fonts::Small->LegacySize, ImVec2(p.x + padX, p.y + padY), Colors::U32(color), text);
    ImGui::Dummy(ImVec2(maxP.x - p.x, maxP.y - p.y));
}

bool SegmentedControl(const char* id, const char* const* labels, int count, int* selectedIdx, float totalWidth, float height) {
    if (count <= 0) return false;
    ImGui::PushID(id);
    float pad = Metrics::S(2.0f);
    float segW = (totalWidth - pad * 2.0f) / (float)count;
    float h = Metrics::S(height);
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    dl->AddRectFilled(p, ImVec2(p.x + totalWidth, p.y + h), Colors::U32(Colors::Panel), Metrics::S(Metrics::BtnRad));
    dl->AddRect(p, ImVec2(p.x + totalWidth, p.y + h), Colors::U32(Colors::Border), Metrics::S(Metrics::BtnRad), 0, 1.0f);

    bool changed = false;
    for (int i = 0; i < count; i++) {
        ImVec2 bp(p.x + pad + segW * i, p.y + pad);
        ImVec2 bsz(segW, h - pad * 2.0f);
        ImGui::SetCursorScreenPos(bp);
        ImGui::PushID(i);
        bool clicked = ImGui::InvisibleButton("##seg", bsz);
        bool hov = ImGui::IsItemHovered();
        ImGui::PopID();

        bool active = (*selectedIdx == i);
        if (clicked && !active) {
            *selectedIdx = i;
            changed = true;
        }
        if (active) {
            dl->AddRectFilled(bp, ImVec2(bp.x + bsz.x, bp.y + bsz.y), IM_COL32(31, 31, 39, 255), Metrics::S(4.5f));
            dl->AddRect(bp, ImVec2(bp.x + bsz.x, bp.y + bsz.y), Colors::U32(Colors::ActiveBorder), Metrics::S(4.5f), 0, 1.0f);
        } else if (hov) {
            dl->AddRectFilled(bp, ImVec2(bp.x + bsz.x, bp.y + bsz.y), Colors::U32(Colors::Hover, 0.7f), Metrics::S(4.5f));
        }

        ImFont* f = active ? Fonts::Medium : Fonts::Small;
        ImVec2 ts = f->CalcTextSizeA(f->LegacySize, FLT_MAX, 0.0f, labels[i]);
        dl->AddText(f, f->LegacySize, ImVec2(bp.x + (bsz.x - ts.x) * 0.5f, bp.y + (bsz.y - ts.y) * 0.5f),
            active ? Colors::U32(Colors::Accent) : Colors::U32(Colors::Secondary), labels[i]);
    }

    // Return exact single-item bounding box so SameLine() keeps next buttons on the same row!
    ImGui::SetCursorScreenPos(p);
    ImGui::Dummy(ImVec2(totalWidth, h));
    ImGui::PopID();
    return changed;
}

void SectionLabel(const char* upperText, float topSpacing) {
    if (topSpacing > 0.0f) ImGui::Dummy(ImVec2(0, Metrics::S(topSpacing)));
    ImGui::PushFont(Fonts::Section);
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::Muted);
    ImGui::TextUnformatted(upperText);
    ImGui::PopStyleColor();
    ImGui::PopFont();
    ImGui::Dummy(ImVec2(0, Metrics::S(4.0f)));
}

void PanelBegin(const char* id, float width, float height) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::Panel);
    ImGui::PushStyleColor(ImGuiCol_Border, Colors::Border);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, Metrics::S(Metrics::PanelRad));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGuiChildFlags flags = ImGuiChildFlags_Borders;
    if (height <= 0.0f) flags |= ImGuiChildFlags_AutoResizeY;
    ImGui::BeginChild(id, ImVec2(width, height), flags, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
}

void PanelEnd() {
    ImGui::Dummy(ImVec2(0, 0));
    ImGui::EndChild();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(2);
}

void PanelDivider(float padX) {
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = ImGui::GetWindowWidth();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddLine(ImVec2(p.x + padX, p.y), ImVec2(p.x + w - padX, p.y), Colors::U32(Colors::Divider), 1.0f);
    ImGui::Dummy(ImVec2(0, 1.0f));
}

void DrawPanelText(ImFont* font, const ImVec2& localPos, ImU32 color, const char* text, float maxWidth) {
    if (!font) font = Fonts::Body;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 wp = ImGui::GetWindowPos();
    ImVec2 sp(wp.x + localPos.x, wp.y + localPos.y);
    if (maxWidth > 0.0f) {
        dl->PushClipRect(ImVec2(sp.x, sp.y - 2.0f), ImVec2(sp.x + maxWidth, sp.y + font->LegacySize + 6.0f), true);
    }
    dl->AddText(font, font->LegacySize, sp, color, text);
    if (maxWidth > 0.0f) dl->PopClipRect();
}

void DrawRowText(float rowH, const char* title, const char* desc, float xOffset, float maxWidth, ImVec2 rowScreenPos) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float th = Fonts::Medium->LegacySize;
    float dh = (desc && desc[0]) ? Fonts::Small->LegacySize : 0.0f;
    float totalH = th + (dh > 0.0f ? (Metrics::S(3.0f) + dh) : 0.0f);
    float y = rowScreenPos.y + (rowH - totalH) * 0.5f;
    float x = rowScreenPos.x + xOffset;

    if (maxWidth > 0.0f) {
        dl->PushClipRect(ImVec2(x, rowScreenPos.y), ImVec2(x + maxWidth, rowScreenPos.y + rowH), true);
    }
    dl->AddText(Fonts::Medium, Fonts::Medium->LegacySize, ImVec2(x, y), Colors::U32(Colors::Text), title);
    if (dh > 0.0f) {
        dl->AddText(Fonts::Small, Fonts::Small->LegacySize, ImVec2(x, y + th + Metrics::S(3.0f)), Colors::U32(Colors::Desc), desc);
    }
    if (maxWidth > 0.0f) dl->PopClipRect();
}

void BeginPageHeaderTable(const char* id, const char* title, const char* subtitle, float rightColWidth) {
    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
    ImGui::BeginTable(id, 2, ImGuiTableFlags_SizingFixedFit);
    float avail = ImGui::GetContentRegionAvail().x;
    float leftW = avail - rightColWidth;
    if (leftW < 120.0f) leftW = 120.0f;
    ImGui::TableSetupColumn("Left", ImGuiTableColumnFlags_WidthFixed, leftW);
    ImGui::TableSetupColumn("Right", ImGuiTableColumnFlags_WidthFixed, rightColWidth);
    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    ImGui::PushFont(Fonts::Title);
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::Accent);
    ImGui::TextUnformatted(title);
    ImGui::PopStyleColor();
    ImGui::PopFont();
    if (subtitle && subtitle[0]) {
        ImGui::PushFont(Fonts::Small);
        ImGui::PushStyleColor(ImGuiCol_Text, Colors::Secondary);
        ImGui::TextUnformatted(subtitle);
        ImGui::PopStyleColor();
        ImGui::PopFont();
    }
    ImGui::TableSetColumnIndex(1);
    float offsetY = Metrics::S(6.0f);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + offsetY);
    ImGui::Dummy(ImVec2(0, 0));
}

void EndPageHeaderTable() {
    ImGui::EndTable();
    ImGui::PopStyleVar();
    ImGui::Dummy(ImVec2(0, Metrics::S(14.0f)));
}

void BeginCard(const char* id, const ImVec2& size, bool bordered) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::Panel);
    ImGui::PushStyleColor(ImGuiCol_Border, Colors::Border);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, Metrics::S(Metrics::PanelRad));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, bordered ? 1.0f : 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Metrics::S(Metrics::PanelPadX), Metrics::S(Metrics::PanelPadY)));
    ImGui::BeginChild(id, size, bordered ? ImGuiChildFlags_Borders : ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
}

void EndCard() {
    ImGui::Dummy(ImVec2(0, 0));
    ImGui::EndChild();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(2);
}

void DrawNavIconFallback(ImDrawList* dl, NavTab tab, const ImVec2& c, float s, ImU32 col) {
    float h = s * 0.5f;
    switch (tab) {
        case NavTab::Home:
            dl->AddLine(ImVec2(c.x, c.y - h + 1), ImVec2(c.x - h + 1, c.y - 1), col, 1.4f);
            dl->AddLine(ImVec2(c.x, c.y - h + 1), ImVec2(c.x + h - 1, c.y - 1), col, 1.4f);
            dl->AddRect(ImVec2(c.x - h + 3, c.y - 1), ImVec2(c.x + h - 3, c.y + h - 1), col, 1.0f, 0, 1.3f);
            break;
        default:
            dl->AddCircle(c, h * 0.55f, col, 12, 1.3f);
            break;
    }
}

} // namespace slick
