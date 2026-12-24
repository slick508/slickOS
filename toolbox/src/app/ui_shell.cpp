#include "app/ui_shell.h"
#include "app/theme.h"
#include "imgui.h"
#include "imgui_internal.h"

namespace slick {

static float TitlebarH() { return Metrics::S(36.0f); }
static float SidebarW()  { return Metrics::S(196.0f); }

bool IsPointInTitlebarControls(float x, float y, float winWidth) {
    if (y > TitlebarH()) return false;
    return (x >= winWidth - Metrics::S(92.0f));
}

static void RenderTitlebar(AppState& state, float winW) {
    float tbH = TitlebarH();
    float sbW = SidebarW();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(ImVec2(sbW + 1, 0), ImVec2(winW, tbH), Colors::U32(Colors::Bg));
    dl->AddLine(ImVec2(sbW, tbH), ImVec2(winW, tbH), Colors::U32(Colors::Border));

    // Clean empty titlebar — only minimize (-) and close (X) on the right
    const float btnW = Metrics::S(46.0f);
    ImVec2 minPos(winW - btnW * 2.0f, 0);
    ImVec2 clsPos(winW - btnW, 0);

    ImGui::SetCursorPos(minPos);
    ImGui::InvisibleButton("##win_min", ImVec2(btnW, tbH));
    bool minHover = ImGui::IsItemHovered();
    if (ImGui::IsItemClicked()) {
        if (state.settings.minimizeToTray) ShowWindow(state.hwnd, SW_HIDE);
        else ShowWindow(state.hwnd, SW_MINIMIZE);
    }
    if (minHover) dl->AddRectFilled(minPos, ImVec2(minPos.x + btnW, tbH), Colors::U32(Colors::Hover));
    float mx = minPos.x + btnW * 0.5f, my = tbH * 0.5f;
    dl->AddLine(ImVec2(mx - 5, my + 2), ImVec2(mx + 5, my + 2), Colors::U32(Colors::Secondary), 1.3f);

    ImGui::SetCursorPos(clsPos);
    ImGui::InvisibleButton("##win_cls", ImVec2(btnW, tbH));
    bool clsHover = ImGui::IsItemHovered();
    if (ImGui::IsItemClicked()) {
        if (state.settings.closeToTray) ShowWindow(state.hwnd, SW_HIDE);
        else state.requestQuit.store(true);
    }
    if (clsHover) dl->AddRectFilled(clsPos, ImVec2(clsPos.x + btnW, tbH), IM_COL32(215, 48, 56, 255));
    float cx = clsPos.x + btnW * 0.5f, cy = tbH * 0.5f;
    ImU32 xcol = clsHover ? Colors::U32(Colors::Accent) : Colors::U32(Colors::Secondary);
    dl->AddLine(ImVec2(cx - 4.5f, cy - 4.5f), ImVec2(cx + 4.5f, cy + 4.5f), xcol, 1.3f);
    dl->AddLine(ImVec2(cx + 4.5f, cy - 4.5f), ImVec2(cx - 4.5f, cy + 4.5f), xcol, 1.3f);
}

static void RenderSidebar(AppState& state, float winH) {
    float sbW = SidebarW();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(ImVec2(0, 0), ImVec2(sbW, winH), Colors::U32(Colors::Sidebar));
    dl->AddLine(ImVec2(sbW, 0), ImVec2(sbW, winH), Colors::U32(Colors::Border));

    // Centered SLICK emblem logo with balanced 16px top/bottom padding
    float navStartY = Metrics::S(76.0f);
    if (state.logoSrv && state.logoWidth > 0 && state.logoHeight > 0) {
        float targetW = Metrics::S(88.0f);
        float targetH = targetW * ((float)state.logoHeight / (float)state.logoWidth);
        float logoX = (sbW - targetW) * 0.5f;
        float logoY = Metrics::S(16.0f);
        ImGui::SetCursorPos(ImVec2(logoX, logoY));
        ImGui::Image(reinterpret_cast<ImTextureID>(state.logoSrv), ImVec2(targetW, targetH));
        navStartY = logoY + targetH + Metrics::S(26.0f);
    } else {
        float tw = CalcTextW(Fonts::Heading, "SLICK");
        ImGui::SetCursorPos(ImVec2((sbW - tw) * 0.5f, Metrics::S(18.0f)));
        ImGui::PushFont(Fonts::Heading);
        ImGui::TextUnformatted("SLICK");
        ImGui::PopFont();
        navStartY = Metrics::S(66.0f);
    }

    dl->AddLine(ImVec2(Metrics::S(14.0f), navStartY - Metrics::S(10.0f)),
                ImVec2(sbW - Metrics::S(14.0f), navStartY - Metrics::S(10.0f)),
                Colors::U32(Colors::Divider));

    struct NavItem { NavTab tab; const char* label; };
    static const NavItem items[] = {
        { NavTab::Home,       "Início" },
        { NavTab::Tweaks,     "Ajustes" },
        { NavTab::Cleaner,    "Limpeza" },
        { NavTab::Gpu,        "GPU" },
        { NavTab::Installers, "Instaladores" },
        { NavTab::Bios,       "BIOS" },
        { NavTab::Affinity,   "Affinity" },
        { NavTab::Settings,   "Configurações" },
    };

    float y = navStartY;
    float itemH = Metrics::S(36.0f);
    float itemStep = Metrics::S(40.0f);
    float padX = Metrics::S(10.0f);

    for (const auto& item : items) {
        bool active = (state.activeTab == item.tab);
        ImVec2 pos(padX, y);
        ImVec2 sz(sbW - padX * 2.0f, itemH);

        ImGui::SetCursorPos(pos);
        ImGui::PushID((int)item.tab);
        if (ImGui::InvisibleButton("##nav", sz)) {
            state.activeTab = item.tab;
            state.requestRedraw.store(true);
        }
        bool hov = ImGui::IsItemHovered();
        ImGui::PopID();

        if (active) {
            dl->AddRectFilled(pos, ImVec2(pos.x + sz.x, pos.y + sz.y), Colors::U32(Colors::ActiveBg), Metrics::S(6.0f));
            dl->AddRect(pos, ImVec2(pos.x + sz.x, pos.y + sz.y), Colors::U32(Colors::ActiveBorder), Metrics::S(6.0f), 0, 1.0f);
            float barPadY = Metrics::S(7.0f);
            dl->AddRectFilled(ImVec2(pos.x, pos.y + barPadY),
                              ImVec2(pos.x + Metrics::S(2.5f), pos.y + sz.y - barPadY),
                              Colors::U32(Colors::Accent), 2.0f);
        } else if (hov) {
            dl->AddRectFilled(pos, ImVec2(pos.x + sz.x, pos.y + sz.y), Colors::U32(Colors::SidebarHover), Metrics::S(6.0f));
        }

        ImU32 fg = active ? Colors::U32(Colors::Accent) : (hov ? Colors::U32(Colors::Text) : Colors::U32(Colors::Secondary));

        const char* glyph = GetNavIconUtf8(item.tab);
        if (glyph && Fonts::Icons) {
            ImVec2 gs = Fonts::Icons->CalcTextSizeA(Fonts::Icons->LegacySize, FLT_MAX, 0.0f, glyph);
            dl->AddText(Fonts::Icons, Fonts::Icons->LegacySize,
                ImVec2(pos.x + Metrics::S(12.0f), pos.y + (sz.y - gs.y) * 0.5f), fg, glyph);
        } else {
            DrawNavIconFallback(dl, item.tab, ImVec2(pos.x + Metrics::S(18.0f), pos.y + sz.y * 0.5f), Metrics::S(14.0f), fg);
        }

        ImFont* f = active ? Fonts::Medium : Fonts::Body;
        ImVec2 ts = f->CalcTextSizeA(f->LegacySize, FLT_MAX, 0.0f, item.label);
        dl->AddText(f, f->LegacySize, ImVec2(pos.x + Metrics::S(35.0f), pos.y + (sz.y - ts.y) * 0.5f), fg, item.label);

        y += itemStep;
    }
}

static void RenderToast(AppState& state, float winW, float winH) {
    std::string text;
    ToastKind kind = ToastKind::Info;
    double now = (double)GetTickCount64() / 1000.0;
    {
        std::lock_guard<std::mutex> lock(state.toastMutex);
        if (state.toastText.empty() || now >= state.toastExpireAt) return;
        text = state.toastText;
        kind = state.toastKind;
    }

    ImVec4 col = Colors::Accent;
    if (kind == ToastKind::Success) col = Colors::Green;
    else if (kind == ToastKind::Warning) col = Colors::Amber;
    else if (kind == ToastKind::Error) col = Colors::Red;

    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImVec2 ts = Fonts::Small->CalcTextSizeA(Fonts::Small->LegacySize, FLT_MAX, 0.0f, text.c_str());
    float w = ts.x + Metrics::S(34.0f);
    float h = Metrics::S(34.0f);
    ImVec2 br(winW - Metrics::S(20.0f), winH - Metrics::S(18.0f));
    ImVec2 tl(br.x - w, br.y - h);
    dl->AddRectFilled(tl, br, Colors::U32(Colors::CardAlt), Metrics::S(7.0f));
    dl->AddRect(tl, br, Colors::U32(col, 0.45f), Metrics::S(7.0f), 0, 1.0f);
    dl->AddCircleFilled(ImVec2(tl.x + Metrics::S(13.0f), tl.y + h * 0.5f), Metrics::S(3.2f), Colors::U32(col));
    dl->AddText(Fonts::Small, Fonts::Small->LegacySize, ImVec2(tl.x + Metrics::S(23.0f), tl.y + (h - ts.y) * 0.5f), Colors::U32(Colors::Text), text.c_str());
}

void RenderAppShell(AppState& state) {
    ImGuiIO& io = ImGui::GetIO();
    float winW = io.DisplaySize.x;
    float winH = io.DisplaySize.y;
    float sbW = SidebarW();
    float tbH = TitlebarH();

    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(io.DisplaySize);
    ImGui::Begin("##slick_root", nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus);

    RenderSidebar(state, winH);
    RenderTitlebar(state, winW);

    ImGui::SetCursorPos(ImVec2(sbW + 1, tbH + 1));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Metrics::S(Metrics::WindowPad), Metrics::S(18.0f)));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::Bg);
    ImGui::BeginChild("##content_area", ImVec2(winW - sbW - 1, winH - tbH - 1),
        ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_None);

    switch (state.activeTab) {
        case NavTab::Home:       RenderViewHome(state);       break;
        case NavTab::Tweaks:     RenderViewTweaks(state);     break;
        case NavTab::Cleaner:    RenderViewCleaner(state);    break;
        case NavTab::Gpu:        RenderViewGpu(state);        break;
        case NavTab::Installers: RenderViewInstallers(state); break;
        case NavTab::Bios:       RenderViewBios(state);       break;
        case NavTab::Affinity:   RenderViewAffinity(state);   break;
        case NavTab::Settings:   RenderViewSettings(state);   break;
    }

    ImGui::Dummy(ImVec2(0, 0));
    ImGui::EndChild();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();

    RenderToast(state, winW, winH);
    ImGui::End();
}

} // namespace slick
