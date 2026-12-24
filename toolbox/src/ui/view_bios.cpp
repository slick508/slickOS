#include "app/theme.h"
#include "app/ui_shell.h"
#include "backend/bios_engine.h"
#include "core/win_utils.h"
#include "imgui.h"
#include <memory>

namespace slick {

static BiosEngine& GetBios(const HardwareInfo& hw) {
    static std::unique_ptr<BiosEngine> engine;
    if (!engine) engine = std::make_unique<BiosEngine>(hw);
    return *engine;
}

static bool s_confirmRebootBios = false;

void RenderViewBios(AppState& state) {
    BiosEngine& bios = GetBios(state.hw);
    if (bios.IsBusy()) state.requestRedraw.store(true);

    float enterW = Metrics::S(120.0f);
    BeginPageHeaderTable("##bios_hdr", "BIOS", "Especificações UEFI / SCEWIN — faça backup antes de alterar.", enterW);
    if (PrimaryButton("Entrar BIOS", ImVec2(enterW, Metrics::S(32)))) {
        s_confirmRebootBios = true;
    }
    EndPageHeaderTable();

    float availW = ImGui::GetContentRegionAvail().x;
    float gap = Metrics::S(Metrics::CardGap);

    // 2-column grouped hardware specs panel
    float specH = Metrics::S(114.0f);
    PanelBegin("##bios_specs", availW, specH);
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 wp = ImGui::GetWindowPos();
        float half = availW * 0.5f;

        dl->AddLine(ImVec2(wp.x + half, wp.y + Metrics::S(14)), ImVec2(wp.x + half, wp.y + specH - Metrics::S(14)), Colors::U32(Colors::Divider));

        auto kv = [&](float x, int row, const char* k, const std::string& v) {
            float y = wp.y + Metrics::S(14) + row * Metrics::S(30);
            dl->AddText(Fonts::Small, Fonts::Small->LegacySize, ImVec2(x, y + Metrics::S(1)), Colors::U32(Colors::Muted), k);
            float vx = x + Metrics::S(96);
            dl->PushClipRect(ImVec2(vx, y - 2.0f), ImVec2(x + half - Metrics::S(20), y + Metrics::S(20)), true);
            dl->AddText(Fonts::Body, Fonts::Body->LegacySize, ImVec2(vx, y), Colors::U32(Colors::BodyText), v.c_str());
            dl->PopClipRect();
        };

        kv(wp.x + Metrics::S(14), 0, "CPU", state.hw.cpuShort);
        kv(wp.x + Metrics::S(14), 1, "Núcleos", std::to_string(state.hw.physicalCores) + " Cores / " + std::to_string(state.hw.logicalThreads) + " Threads");
        kv(wp.x + Metrics::S(14), 2, "Clock base", std::to_string(state.hw.baseClockMHz) + " MHz");

        kv(wp.x + half + Metrics::S(14), 0, "Placa-mãe", state.hw.moboVendor);
        kv(wp.x + half + Metrics::S(14), 1, "Modelo", state.hw.moboProduct);
        kv(wp.x + half + Metrics::S(14), 2, "Versão BIOS", state.hw.biosVersion + " (" + state.hw.biosDate + ")");
    }
    PanelEnd();

    ImGui::Dummy(ImVec2(0, gap));

    // 5 equal action buttons (no large yellow warning banner)
    float bGap = Metrics::S(8);
    float bw = (availW - bGap * 4.0f) / 5.0f;
    if (bios.IsBusy()) ImGui::BeginDisabled();
    if (SecondaryButton("Exportar", ImVec2(bw, Metrics::S(32)))) bios.ExportConfig();
    ImGui::SameLine(0, bGap);
    if (SecondaryButton("Ver Config", ImVec2(bw, Metrics::S(32)))) bios.ViewConfig();
    ImGui::SameLine(0, bGap);
    if (SecondaryButton("Abrir Pasta", ImVec2(bw, Metrics::S(32)))) bios.OpenBiosFolder();
    ImGui::SameLine(0, bGap);
    if (SecondaryButton("Auto Config", ImVec2(bw, Metrics::S(32)))) bios.AutoConfig();
    ImGui::SameLine(0, bGap);
    if (SecondaryButton("Importar", ImVec2(bw, Metrics::S(32)))) {
        std::string p = PickFileDialog(state.hwnd, L"Selecione arquivo de configuração BIOS", L"Config (*.txt;*.cfg)\0*.txt;*.cfg\0Todos (*.*)\0*.*\0");
        if (!p.empty()) bios.ImportConfig(p);
    }
    if (bios.IsBusy()) ImGui::EndDisabled();

    SectionLabel("SYSTEM LOGS", Metrics::SectionGap);
    PanelBegin("##bios_logs", availW, ImGui::GetContentRegionAvail().y);
    ImGui::SetCursorPos(ImVec2(Metrics::S(14), Metrics::S(12)));
    ImGui::PushFont(Fonts::Mono);
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::Secondary);
    ImGui::PushTextWrapPos(availW - Metrics::S(14));
    ImGui::TextUnformatted(bios.GetLogs().c_str());
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
    ImGui::PopFont();
    PanelEnd();

    if (s_confirmRebootBios) {
        ImGui::OpenPopup("Entrar na BIOS agora?");
        s_confirmRebootBios = false;
    }
    ImGui::SetNextWindowSize(ImVec2(Metrics::S(420), 0), ImGuiCond_Appearing);
    if (ImGui::BeginPopupModal("Entrar na BIOS agora?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextWrapped("O computador será reiniciado diretamente no firmware UEFI/BIOS.");
        ImGui::Dummy(ImVec2(0, Metrics::S(10)));
        if (PrimaryButton("Reiniciar para BIOS", ImVec2(Metrics::S(164), Metrics::S(32)))) {
            bios.RebootToBios();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine(0, Metrics::S(8));
        if (GhostButton("Cancelar", ImVec2(Metrics::S(92), Metrics::S(32)))) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

} // namespace slick
