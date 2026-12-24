#include "app/theme.h"
#include "app/ui_shell.h"
#include "core/win_utils.h"
#include "imgui.h"

namespace slick {

void RenderViewSettings(AppState& state) {
    BeginPageHeaderTable("##set_hdr", "Configurações", "Comportamento da janela, inicialização e bandeja do sistema.", 0.0f);
    EndPageHeaderTable();

    float availW = ImGui::GetContentRegionAvail().x;
    bool changed = false;

    SectionLabel("PREFERÊNCIAS", 0.0f);
    PanelBegin("##set_panel", availW, 0.0f);
    auto settingRow = [&](const char* id, const char* title, const char* desc, bool* val, bool div) {
        if (div) PanelDivider(0.0f);
        float rh = Metrics::S(Metrics::RowH);
        ImVec2 rp = ImGui::GetCursorScreenPos();
        DrawRowText(rh, title, desc, Metrics::S(14), availW - Metrics::S(80), rp);
        ImGui::PushID(id);
        ImGui::SetCursorPos(ImVec2(availW - Metrics::S(14 + Metrics::SwitchW), (rp.y - ImGui::GetWindowPos().y) + (rh - Metrics::S(Metrics::SwitchH)) * 0.5f));
        if (ToggleSwitch("##sw", val)) changed = true;
        ImGui::SetCursorScreenPos(ImVec2(rp.x, rp.y + rh));
        ImGui::Dummy(ImVec2(0, 0));
        ImGui::PopID();
    };

    settingRow("startup", "Iniciar com o Windows", "Inicia o slick toolbox automaticamente minimizado na bandeja.", &state.settings.startWithWindows, false);
    settingRow("min_tray", "Minimizar para a bandeja", "Ao minimizar, oculta o app na área de notificação.", &state.settings.minimizeToTray, true);
    settingRow("close_tray", "Fechar para a bandeja", "Ao clicar em fechar (X), mantém o app em segundo plano.", &state.settings.closeToTray, true);
    PanelEnd();

    if (changed) {
        state.SaveSettings();
        state.ShowToast("Configurações salvas.", ToastKind::Success);
    }

    SectionLabel("SOBRE", Metrics::SectionGap);
    float abH = Metrics::S(76.0f);
    PanelBegin("##set_about", availW, abH);
    DrawRowText(abH, "slick toolbox  v2.0.0", "Nativo C++20 / DirectX 11 / Dear ImGui — zero Electron e zero Winget.", Metrics::S(16), availW - Metrics::S(340), ImGui::GetWindowPos());
    ImGui::SetCursorPos(ImVec2(availW - Metrics::S(16 + 142 + 8 + 142), (abH - Metrics::S(32)) * 0.5f));
    if (SecondaryButton("Abrir pasta slickOS", ImVec2(Metrics::S(142), Metrics::S(32)))) {
        OpenFolder(GetAppDataDir());
    }
    ImGui::SameLine(0, Metrics::S(8));
    if (DangerButton("Encerrar aplicativo", ImVec2(Metrics::S(142), Metrics::S(32)))) {
        state.requestQuit.store(true);
    }
    PanelEnd();
}

} // namespace slick
