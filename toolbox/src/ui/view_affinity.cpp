#include "app/theme.h"
#include "app/ui_shell.h"
#include "backend/affinity_engine.h"
#include "imgui.h"
#include <cstdio>
#include <memory>

namespace slick {

static AffinityEngine& GetAffinity(const HardwareInfo& hw) {
    static std::unique_ptr<AffinityEngine> engine;
    if (!engine) engine = std::make_unique<AffinityEngine>(hw);
    return *engine;
}

void RenderViewAffinity(AppState& state) {
    AffinityEngine& aff = GetAffinity(state.hw);
    TelemetrySnapshot snap = state.telemetry ? state.telemetry->GetSnapshot() : TelemetrySnapshot{};
    if (aff.IsBusy()) state.requestRedraw.store(true);

    float initW = Metrics::S(124.0f);
    BeginPageHeaderTable("##aff_hdr", "Affinity", "Mapeamento de interrupções PCI (GPU, Rede, USB) evitando Core 0.", initW);
    if (aff.IsBusy()) ImGui::BeginDisabled();
    if (PrimaryButton("Initialize", ImVec2(initW, Metrics::S(32)))) {
        aff.Initialize();
        state.ShowToast("Mapeando afinidade PCI...", ToastKind::Info);
    }
    if (aff.IsBusy()) ImGui::EndDisabled();
    EndPageHeaderTable();

    float availW = ImGui::GetContentRegionAvail().x;
    float gap = Metrics::S(Metrics::CardGap);
    float cW = (availW - gap * 3.0f) * 0.25f;
    float cH = Metrics::S(84.0f);

    auto metricCard = [&](const char* id, const char* title, const char* val) {
        PanelBegin(id, cW, cH);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 wp = ImGui::GetWindowPos();
        dl->AddText(Fonts::Section, Fonts::Section->LegacySize, ImVec2(wp.x + Metrics::S(14), wp.y + Metrics::S(14)), Colors::U32(Colors::Muted), title);
        dl->AddText(Fonts::BigMono, Fonts::BigMono->LegacySize, ImVec2(wp.x + Metrics::S(14), wp.y + Metrics::S(38)), Colors::U32(Colors::Accent), val);
        PanelEnd();
    };

    char cpuBuf[32], latBuf[32], ghzBuf[32], coreBuf[32];
    snprintf(cpuBuf, sizeof(cpuBuf), "%.0f%%", snap.cpuPercent);
    snprintf(latBuf, sizeof(latBuf), "%.2f ms", snap.timerResolutionMs);
    snprintf(ghzBuf, sizeof(ghzBuf), "%.2f GHz", snap.cpuGHz);
    snprintf(coreBuf, sizeof(coreBuf), "%u / %u", state.hw.physicalCores, state.hw.logicalThreads);

    metricCard("##aff_cpu", "CPU USAGE", cpuBuf);
    ImGui::SameLine(0, gap);
    metricCard("##aff_lat", "LATENCY", latBuf);
    ImGui::SameLine(0, gap);
    metricCard("##aff_ghz", "GHZ", ghzBuf);
    ImGui::SameLine(0, gap);
    metricCard("##aff_cores", "TOTAL CORES", coreBuf);

    char hdr[96];
    snprintf(hdr, sizeof(hdr), "[LOGGER]  •  %d DISPOSITIVO(S) MAPEADO(S)", aff.GetMappedDevices());
    SectionLabel(hdr, Metrics::SectionGap);

    PanelBegin("##aff_log", availW, ImGui::GetContentRegionAvail().y);
    ImGui::SetCursorPos(ImVec2(Metrics::S(16), Metrics::S(14)));
    ImGui::PushFont(Fonts::Mono);
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::Secondary);
    ImGui::PushTextWrapPos(availW - Metrics::S(16));
    ImGui::TextUnformatted(aff.GetLog().c_str());
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
    ImGui::PopFont();
    PanelEnd();
}

} // namespace slick
