#include "app/theme.h"
#include "app/ui_shell.h"
#include "backend/gpu_engine.h"
#include "core/win_utils.h"
#include "imgui.h"
#include <memory>

namespace slick {

static GpuEngine& GetGpuEngine(const HardwareInfo& hw) {
    static std::unique_ptr<GpuEngine> engine;
    if (!engine) engine = std::make_unique<GpuEngine>(hw);
    return *engine;
}

static NvidiaDebloatOptions s_nvOpts;
static bool s_openNvModal = false;

void RenderViewGpu(AppState& state) {
    GpuEngine& gpu = GetGpuEngine(state.hw);
    bool isNv = (state.hw.gpuVendor == GpuVendor::Nvidia);
    bool isAmd = (state.hw.gpuVendor == GpuVendor::Amd);

    float nvBtnW = isNv ? Metrics::S(172.0f) : 0.0f;
    BeginPageHeaderTable("##gpu_hdr", "GPU", "Perfis de driver seguros, energia gráfica e debloat NVIDIA.", nvBtnW);
    if (isNv) {
        if (PrimaryButton("Auto NVIDIA Debloat", ImVec2(nvBtnW, Metrics::S(32)))) {
            s_openNvModal = true;
        }
    }
    EndPageHeaderTable();

    float availW = ImGui::GetContentRegionAvail().x;

    // Detected GPU strip
    float infoH = Metrics::S(64.0f);
    PanelBegin("##gpu_info", availW, infoH);
    {
        char sub[128];
        snprintf(sub, sizeof(sub), "%u GB VRAM  •  %s", state.hw.gpuVramGB, state.hw.isLaptop ? "Notebook" : "Desktop");
        DrawRowText(infoH, state.hw.gpuName.c_str(), sub, Metrics::S(16), availW - Metrics::S(120), ImGui::GetWindowPos());

        const char* vLabel = isNv ? "NVIDIA" : (isAmd ? "AMD" : "GPU");
        ImVec4 vCol = isNv ? Colors::Green : (isAmd ? Colors::Red : Colors::Secondary);
        float pillW = CalcTextW(Fonts::Small, vLabel) + Metrics::S(16);
        ImGui::SetCursorPos(ImVec2(availW - Metrics::S(16) - pillW, (infoH - Metrics::S(22)) * 0.5f));
        StatusPill(vLabel, vCol);
    }
    PanelEnd();

    // Grouped power toggles panel
    SectionLabel("ENERGIA DO DRIVER", Metrics::SectionGap);
    PanelBegin("##gpu_pwr", availW, 0.0f);
    {
        auto toggleRow = [&](const char* id, const char* title, const char* desc, bool val, bool div, auto onChange) {
            if (div) PanelDivider(0.0f);
            float rh = Metrics::S(Metrics::RowH);
            ImVec2 rp = ImGui::GetCursorScreenPos();
            DrawRowText(rh, title, desc, Metrics::S(14), availW - Metrics::S(80), rp);
            ImGui::PushID(id);
            ImGui::SetCursorPos(ImVec2(availW - Metrics::S(14 + Metrics::SwitchW), (rp.y - ImGui::GetWindowPos().y) + (rh - Metrics::S(Metrics::SwitchH)) * 0.5f));
            bool nv = val;
            if (ToggleSwitch("##sw", &nv)) onChange(nv);
            ImGui::SetCursorScreenPos(ImVec2(rp.x, rp.y + rh));
            ImGui::Dummy(ImVec2(0, 0));
            ImGui::PopID();
        };

        toggleRow("ps", "Power Savings", "Desativa redução dinâmica de clocks / ULPS.", gpu.GetPowerSavingsDisabled(), false,
            [&](bool v) { gpu.SetPowerSavingsDisabled(v); state.ShowToast(v ? "Power Savings desativado." : "Power Savings restaurado.", ToastKind::Success); });
        toggleRow("pg", "Power Gating", "Reduz transições profundas de energia da GPU.", gpu.GetPowerGatingDisabled(), true,
            [&](bool v) { gpu.SetPowerGatingDisabled(v); state.ShowToast(v ? "Power Gating desativado." : "Power Gating restaurado.", ToastKind::Success); });
    }
    PanelEnd();

    // Driver profile panel
    SectionLabel("PERFIS DE DRIVER", Metrics::SectionGap);
    float profH = Metrics::S(126.0f);
    PanelBegin("##gpu_prof", availW, profH);
    {
        static const char* profNames[] = { "Básico", "Casual", "Competitivo", "FPS", "FPS 2.0", "Latência", "Avançado" };
        int selIdx = (int)gpu.GetSelectedProfile();
        ImGui::SetCursorPos(ImVec2(Metrics::S(16), Metrics::S(18)));
        if (SegmentedControl("##gpu_prof_seg", profNames, 7, &selIdx, availW - Metrics::S(32), 34.0f)) {
            gpu.SetSelectedProfile(static_cast<GpuProfile>(selIdx));
        }

        ImGui::SetCursorPos(ImVec2(0, Metrics::S(68)));
        PanelDivider(0.0f);

        ImVec2 wp = ImGui::GetWindowPos();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddText(Fonts::Small, Fonts::Small->LegacySize, ImVec2(wp.x + Metrics::S(16), wp.y + Metrics::S(91)),
            Colors::U32(Colors::Desc), GpuEngine::ProfileDesc(gpu.GetSelectedProfile()));

        ImGui::SetCursorPos(ImVec2(availW - Metrics::S(16 + 120), Metrics::S(81)));
        if (PrimaryButton("Aplicar", ImVec2(Metrics::S(120), Metrics::S(32)))) {
            gpu.ApplyProfile(gpu.GetSelectedProfile());
            state.ShowToast(std::string("Perfil GPU '") + GpuEngine::ProfileName(gpu.GetSelectedProfile()) + "' aplicado.", ToastKind::Success);
        }
    }
    PanelEnd();

    // Modal: Auto NVIDIA Debloat
    if (s_openNvModal) {
        ImGui::OpenPopup("Auto NVIDIA Debloat");
        s_openNvModal = false;
    }
    ImGui::SetNextWindowSize(ImVec2(Metrics::S(520), Metrics::S(400)), ImGuiCond_Appearing);
    if (ImGui::BeginPopupModal("Auto NVIDIA Debloat", nullptr, ImGuiWindowFlags_NoResize)) {
        if (gpu.IsDebloatBusy()) state.requestRedraw.store(true);

        ImGui::PushFont(Fonts::Heading);
        ImGui::Text("%s  (%s)", state.hw.gpuName.c_str(), state.hw.isLaptop ? "Notebook" : "Desktop");
        ImGui::PopFont();
        ImGui::Separator();

        SectionLabel("PERFIL", 8.0f);
        static const char* modeLabels[] = { "Seguro", "Avançado" };
        int modeIdx = s_nvOpts.advancedMode ? 1 : 0;
        if (SegmentedControl("##nv_mode", modeLabels, 2, &modeIdx, Metrics::S(220), 30.0f)) s_nvOpts.advancedMode = (modeIdx == 1);

        SectionLabel("ORIGEM DO DRIVER", 10.0f);
        static const char* srcLabels[] = { "Baixar mais recente", "Já tenho o instalador" };
        int srcIdx = s_nvOpts.useLocalFile ? 1 : 0;
        if (SegmentedControl("##nv_src", srcLabels, 2, &srcIdx, Metrics::S(340), 30.0f)) s_nvOpts.useLocalFile = (srcIdx == 1);

        if (s_nvOpts.useLocalFile) {
            ImGui::Dummy(ImVec2(0, Metrics::S(4)));
            if (SecondaryButton("Selecionar instalador (.exe)", ImVec2(Metrics::S(210), Metrics::S(28)))) {
                std::string p = PickFileDialog(state.hwnd, L"Selecione o instalador NVIDIA", L"Executáveis (*.exe)\0*.exe\0");
                if (!p.empty()) s_nvOpts.localInstallerPath = p;
            }
            if (!s_nvOpts.localInstallerPath.empty()) {
                ImGui::SameLine(0, Metrics::S(8));
                ImGui::PushFont(Fonts::Small);
                ImGui::TextUnformatted(s_nvOpts.localInstallerPath.c_str());
                ImGui::PopFont();
            }
        }

        SectionLabel("REMOVER COMPONENTES", 10.0f);
        ImGui::Checkbox("DLSS / GFE", &s_nvOpts.removeGfe);
        ImGui::SameLine(0, Metrics::S(16));
        ImGui::Checkbox("PhysX", &s_nvOpts.removePhysx);
        ImGui::SameLine(0, Metrics::S(16));
        ImGui::Checkbox("HD Audio", &s_nvOpts.removeHdAudio);

        ImGui::Dummy(ImVec2(0, Metrics::S(6)));
        std::string log = gpu.GetDebloatLog();
        ImGui::PushFont(Fonts::Mono);
        ImGui::BeginChild("##nv_log", ImVec2(-1, Metrics::S(96)), ImGuiChildFlags_Borders);
        ImGui::TextWrapped("%s", log.empty() ? "Pronto para iniciar." : log.c_str());
        ImGui::EndChild();
        ImGui::PopFont();

        ImGui::Dummy(ImVec2(0, Metrics::S(8)));
        if (gpu.IsDebloatBusy()) ImGui::BeginDisabled();
        if (PrimaryButton("Instalar Driver", ImVec2(Metrics::S(148), Metrics::S(32)))) gpu.StartNvidiaDebloat(s_nvOpts);
        if (gpu.IsDebloatBusy()) ImGui::EndDisabled();
        ImGui::SameLine(0, Metrics::S(8));
        if (GhostButton("Fechar", ImVec2(Metrics::S(88), Metrics::S(32)))) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

} // namespace slick
