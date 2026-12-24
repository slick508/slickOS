#include "app/theme.h"
#include "app/ui_shell.h"
#include "backend/tweaks_engine.h"
#include "imgui.h"
#include <cstdio>

namespace slick {

TweaksEngine& GetTweaksEngine(const HardwareInfo& hw);

static void MonitorCard(const char* id, const char* title, const char* bigVal, const char* subText, float pct, const ImVec4& badgeCol, const char* badgeText, float w) {
    float h = Metrics::S(102.0f);
    PanelBegin(id, w, h);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 wp = ImGui::GetWindowPos();

    dl->AddText(Fonts::Section, Fonts::Section->LegacySize, ImVec2(wp.x + Metrics::S(14), wp.y + Metrics::S(12)), Colors::U32(Colors::Muted), title);

    if (badgeText && badgeText[0]) {
        float pillW = CalcTextW(Fonts::Small, badgeText) + Metrics::S(16);
        ImGui::SetCursorPos(ImVec2(w - Metrics::S(14) - pillW, Metrics::S(10)));
        StatusPill(badgeText, badgeCol);
    }

    dl->AddText(Fonts::BigMono, Fonts::BigMono->LegacySize, ImVec2(wp.x + Metrics::S(14), wp.y + Metrics::S(32)), Colors::U32(Colors::Accent), bigVal);

    float maxSubW = w - Metrics::S(28);
    dl->PushClipRect(ImVec2(wp.x + Metrics::S(14), wp.y + Metrics::S(64)), ImVec2(wp.x + Metrics::S(14) + maxSubW, wp.y + Metrics::S(84)), true);
    dl->AddText(Fonts::Small, Fonts::Small->LegacySize, ImVec2(wp.x + Metrics::S(14), wp.y + Metrics::S(65)), Colors::U32(Colors::Desc), subText);
    dl->PopClipRect();

    if (pct >= 0.0f) {
        float barX = wp.x + Metrics::S(14);
        float barY = wp.y + h - Metrics::S(12);
        float barW = w - Metrics::S(28);
        dl->AddRectFilled(ImVec2(barX, barY), ImVec2(barX + barW, barY + Metrics::S(2.5f)), Colors::U32(Colors::Hover), 2.0f);
        float fill = barW * (pct / 100.0f);
        if (fill > 2.0f) {
            dl->AddRectFilled(ImVec2(barX, barY), ImVec2(barX + fill, barY + Metrics::S(2.5f)), Colors::U32(Colors::Accent), 2.0f);
        }
    }
    PanelEnd();
}

void RenderViewHome(AppState& state) {
    TweaksEngine& tweaks = GetTweaksEngine(state.hw);
    TelemetrySnapshot snap = state.telemetry ? state.telemetry->GetSnapshot() : TelemetrySnapshot{};

    int active = tweaks.CountActive();
    int total = 10;

    float b1W = Metrics::S(102), b2W = Metrics::S(172), gap = Metrics::S(8);
    BeginPageHeaderTable("##home_hdr", "Início", "Visão geral e telemetria em tempo real.", b1W + gap + b2W);
    if (GhostButton("Ver ajustes", ImVec2(b1W, Metrics::S(32)))) {
        state.activeTab = NavTab::Tweaks;
        state.requestRedraw.store(true);
    }
    ImGui::SameLine(0, gap);
    if (PrimaryButton("Aplicar recomendados", ImVec2(b2W, Metrics::S(32)))) {
        tweaks.ApplyRecommended();
        state.ShowToast("Ajustes recomendados aplicados.", ToastKind::Success);
    }
    EndPageHeaderTable();

    float availW = ImGui::GetContentRegionAvail().x;
    float cGap = Metrics::S(Metrics::CardGap);

    // Compact optimization status strip
    float sumH = Metrics::S(58.0f);
    PanelBegin("##home_sum", availW, sumH);
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 wp = ImGui::GetWindowPos();
        char countBuf[64];
        snprintf(countBuf, sizeof(countBuf), "%d de %d ajustes ativos", active, total);
        dl->AddText(Fonts::Heading, Fonts::Heading->LegacySize, ImVec2(wp.x + Metrics::S(14), wp.y + Metrics::S(11)), Colors::U32(Colors::Text), countBuf);
        dl->AddText(Fonts::Small, Fonts::Small->LegacySize, ImVec2(wp.x + Metrics::S(14), wp.y + Metrics::S(32)), Colors::U32(Colors::Desc),
            "Compatível com FACEIT AC, Vanguard e agendamento AMD X3D / Intel Híbrido.");

        const char* stText = active >= 8 ? "Otimizado" : (active >= 4 ? "Parcial" : "Padrão");
        ImVec4 stCol = active >= 8 ? Colors::Green : (active >= 4 ? Colors::Amber : Colors::Secondary);
        float pillW = CalcTextW(Fonts::Small, stText) + Metrics::S(16);
        ImGui::SetCursorPos(ImVec2(availW - Metrics::S(14) - pillW, (sumH - Metrics::S(22)) * 0.5f));
        StatusPill(stText, stCol);
    }
    PanelEnd();

    ImGui::Dummy(ImVec2(0, cGap));

    // 4 equal live monitors
    float cardW = (availW - cGap * 3.0f) * 0.25f;

    char cpuVal[32], cpuSub[96];
    snprintf(cpuVal, sizeof(cpuVal), "%.0f%%", snap.cpuPercent);
    snprintf(cpuSub, sizeof(cpuSub), "%s", state.hw.cpuShort.c_str());
    MonitorCard("##mon_cpu", "CPU", cpuVal, cpuSub, snap.cpuPercent, Colors::Accent, nullptr, cardW);

    ImGui::SameLine(0, cGap);
    char gpuVal[32], gpuSub[96];
    snprintf(gpuVal, sizeof(gpuVal), "%.0f%%", snap.gpuPercent);
    snprintf(gpuSub, sizeof(gpuSub), "%s", state.hw.gpuShort.c_str());
    MonitorCard("##mon_gpu", "GPU", gpuVal, gpuSub, snap.gpuPercent, Colors::Accent, nullptr, cardW);

    ImGui::SameLine(0, cGap);
    char ramVal[32], ramSub[64];
    snprintf(ramVal, sizeof(ramVal), "%.1f/%.0f GB", snap.ramUsedGB, snap.ramTotalGB);
    if (state.hw.ramSpeedMHz > 0) snprintf(ramSub, sizeof(ramSub), "%u MHz", state.hw.ramSpeedMHz);
    else snprintf(ramSub, sizeof(ramSub), "%.0f%% em uso", snap.ramPercent);
    MonitorCard("##mon_ram", "MEMÓRIA", ramVal, ramSub, snap.ramPercent, Colors::Accent, nullptr, cardW);

    ImGui::SameLine(0, cGap);
    char latVal[32];
    snprintf(latVal, sizeof(latVal), "%.2f ms", snap.timerResolutionMs);
    const char* latBadge = snap.timerResolutionMs <= 1.0f ? "Ótima" : (snap.timerResolutionMs <= 2.5f ? "Boa" : "Padrão");
    ImVec4 latCol = snap.timerResolutionMs <= 1.0f ? Colors::Green : (snap.timerResolutionMs <= 2.5f ? Colors::Amber : Colors::Secondary);
    MonitorCard("##mon_lat", "LATÊNCIA", latVal, "Timer Resolution", -1.0f, latCol, latBadge, cardW);

    // Balanced bottom 2-column panels
    float colGap = Metrics::S(Metrics::ColGap);
    float colW = (availW - colGap) * 0.5f;

    int pendingRec = 0;
    for (auto& item : tweaks.Items()) {
        if (item.recommended && !item.enabled) pendingRec++;
    }

    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
    if (ImGui::BeginTable("##home_bottom", 3, ImGuiTableFlags_SizingFixedFit)) {
        ImGui::TableSetupColumn("L", ImGuiTableColumnFlags_WidthFixed, colW);
        ImGui::TableSetupColumn("G", ImGuiTableColumnFlags_WidthFixed, colGap);
        ImGui::TableSetupColumn("R", ImGuiTableColumnFlags_WidthFixed, colW);
        ImGui::TableNextRow();

        // LEFT: SYSTEM INFO
        ImGui::TableSetColumnIndex(0);
        SectionLabel("INFORMAÇÕES DO SISTEMA", Metrics::SectionGap);
        PanelBegin("##home_sys", colW, 0.0f);
        auto sysRow = [&](const char* k, const std::string& v, bool div) {
            if (div) PanelDivider(0.0f);
            float rh = Metrics::S(42.0f);
            ImVec2 rp = ImGui::GetCursorScreenPos();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            dl->AddText(Fonts::Small, Fonts::Small->LegacySize, ImVec2(rp.x + Metrics::S(14), rp.y + (rh - Fonts::Small->LegacySize) * 0.5f), Colors::U32(Colors::Muted), k);
            float vx = rp.x + Metrics::S(96);
            float maxVw = colW - Metrics::S(110);
            dl->PushClipRect(ImVec2(vx, rp.y), ImVec2(vx + maxVw, rp.y + rh), true);
            dl->AddText(Fonts::Body, Fonts::Body->LegacySize, ImVec2(vx, rp.y + (rh - Fonts::Body->LegacySize) * 0.5f), Colors::U32(Colors::BodyText), v.c_str());
            dl->PopClipRect();
            ImGui::Dummy(ImVec2(colW, rh));
        };
        std::string ramStr = std::to_string(state.hw.ramTotalGB) + " GB";
        if (state.hw.ramSpeedMHz > 0) ramStr += " @ " + std::to_string(state.hw.ramSpeedMHz) + " MHz";
        sysRow("CPU", state.hw.cpuShort + " (" + std::to_string(state.hw.physicalCores) + "C/" + std::to_string(state.hw.logicalThreads) + "T)", false);
        sysRow("RAM", ramStr, true);
        sysRow("GPU", state.hw.gpuName, true);
        sysRow("Windows", state.hw.osName, true);
        sysRow("Placa-mãe", state.hw.moboProduct, true);
        PanelEnd();

        // RIGHT: RECOMMENDED (only if pending > 0) + QUICK SHORTCUTS
        ImGui::TableSetColumnIndex(2);
        if (pendingRec > 0) {
            SectionLabel("RECOMENDADO PARA VOCÊ", Metrics::SectionGap);
            PanelBegin("##home_rec", colW, 0.0f);
            int shown = 0;
            for (auto& item : tweaks.Items()) {
                if (!item.recommended || item.enabled || shown >= 3) continue;
                if (shown > 0) PanelDivider(0.0f);
                float rh = Metrics::S(42.0f);
                ImVec2 rp = ImGui::GetCursorScreenPos();
                ImGui::PushID(item.id.c_str());
                ImGui::GetWindowDrawList()->AddText(Fonts::Medium, Fonts::Medium->LegacySize,
                    ImVec2(rp.x + Metrics::S(14), rp.y + (rh - Fonts::Medium->LegacySize) * 0.5f), Colors::U32(Colors::Text), item.name.c_str());
                ImGui::SetCursorPos(ImVec2(colW - Metrics::S(14 + 70), (rp.y - ImGui::GetWindowPos().y) + (rh - Metrics::S(26)) * 0.5f));
                if (SecondaryButton("Ativar", ImVec2(Metrics::S(70), Metrics::S(26)))) {
                    tweaks.ApplyTweak(item.id, true);
                    state.ShowToast(item.name + " ativado.", ToastKind::Success);
                }
                ImGui::SetCursorScreenPos(ImVec2(rp.x, rp.y + rh));
                ImGui::Dummy(ImVec2(0, 0));
                ImGui::PopID();
                shown++;
            }
            PanelEnd();
        }

        SectionLabel("ATALHOS RÁPIDOS", Metrics::SectionGap);
        PanelBegin("##home_quick", colW, 0.0f);
        auto quickRow = [&](const char* id, const char* title, const char* desc, NavTab target, bool div) {
            if (div) PanelDivider(0.0f);
            float rh = Metrics::S(52.0f);
            ImVec2 rp = ImGui::GetCursorScreenPos();
            ImGui::PushID(id);
            DrawRowText(rh, title, desc, Metrics::S(14), colW - Metrics::S(106), rp);
            ImGui::SetCursorPos(ImVec2(colW - Metrics::S(14 + 70), (rp.y - ImGui::GetWindowPos().y) + (rh - Metrics::S(28)) * 0.5f));
            if (SecondaryButton("Abrir", ImVec2(Metrics::S(70), Metrics::S(28)))) {
                state.activeTab = target;
                state.requestRedraw.store(true);
            }
            ImGui::SetCursorScreenPos(ImVec2(rp.x, rp.y + rh));
            ImGui::Dummy(ImVec2(0, 0));
            ImGui::PopID();
        };
        quickRow("q_gpu", "Ajustes de GPU", "Perfis NVIDIA / AMD e debloat.", NavTab::Gpu, false);
        quickRow("q_cln", "Limpeza de Disco", "Remove caches e arquivos temporários.", NavTab::Cleaner, true);
        quickRow("q_aff", "Auto Affinity", "Mapeia interrupções PCI (GPU/NIC/USB).", NavTab::Affinity, true);
        PanelEnd();

        ImGui::EndTable();
    }
    ImGui::PopStyleVar();
}

} // namespace slick
