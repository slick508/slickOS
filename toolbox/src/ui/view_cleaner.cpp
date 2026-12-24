#include "app/theme.h"
#include "app/ui_shell.h"
#include "backend/cleaner_engine.h"
#include "core/win_utils.h"
#include "imgui.h"
#include <memory>

namespace slick {

static CleanerEngine& GetCleaner() {
    static std::unique_ptr<CleanerEngine> engine;
    if (!engine) {
        engine = std::make_unique<CleanerEngine>();
        engine->StartScan();
    }
    return *engine;
}

void RenderViewCleaner(AppState& state) {
    CleanerEngine& cleaner = GetCleaner();
    bool busy = cleaner.IsBusy();
    if (busy) state.requestRedraw.store(true);

    BeginPageHeaderTable("##clean_hdr", "Limpeza", "Libere espaço sem apagar senhas, cookies ou arquivos pessoais.", 0.0f);
    EndPageHeaderTable();

    float availW = ImGui::GetContentRegionAvail().x;
    float gap = Metrics::S(Metrics::ColGap);
    float sideW = Metrics::S(276.0f);
    float listW = availW - sideW - gap;

    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
    if (ImGui::BeginTable("##clean_cols", 3, ImGuiTableFlags_SizingFixedFit)) {
        ImGui::TableSetupColumn("List", ImGuiTableColumnFlags_WidthFixed, listW);
        ImGui::TableSetupColumn("Gap",  ImGuiTableColumnFlags_WidthFixed, gap);
        ImGui::TableSetupColumn("Side", ImGuiTableColumnFlags_WidthFixed, sideW);
        ImGui::TableNextRow();

        // LEFT: Single grouped panel with 1px horizontal dividers
        ImGui::TableSetColumnIndex(0);
        PanelBegin("##clean_panel", listW, 0.0f);
        {
            std::lock_guard<std::mutex> lock(cleaner.Mutex());
            int idx = 0;
            for (auto& cat : cleaner.Categories()) {
                if (idx > 0) PanelDivider(0.0f);
                ImGui::PushID(cat.id.c_str());
                float rowH = Metrics::S(Metrics::RowH);
                ImVec2 rp = ImGui::GetCursorScreenPos();

                ImGui::SetCursorPos(ImVec2(Metrics::S(14), (rp.y - ImGui::GetWindowPos().y) + (rowH - Metrics::S(20)) * 0.5f));
                ImGui::Checkbox("##sel", &cat.selected);

                std::string szStr = busy && !cleaner.IsCleaning() ? "..." : FormatBytes(cat.bytes);
                float szW = CalcTextW(Fonts::Mono, szStr.c_str());
                float maxTextW = listW - Metrics::S(44 + 28) - szW;
                DrawRowText(rowH, cat.name.c_str(), cat.description.c_str(), Metrics::S(44), maxTextW, rp);

                ImDrawList* dl = ImGui::GetWindowDrawList();
                dl->AddText(Fonts::Mono, Fonts::Mono->LegacySize,
                    ImVec2(rp.x + listW - Metrics::S(14) - szW, rp.y + (rowH - Fonts::Mono->LegacySize) * 0.5f),
                    Colors::U32(cat.selected ? Colors::Text : Colors::Muted), szStr.c_str());

                ImGui::SetCursorScreenPos(ImVec2(rp.x, rp.y + rowH));
                ImGui::Dummy(ImVec2(0, 0));
                ImGui::PopID();
                idx++;
            }
        }
        PanelEnd();

        // RIGHT: Summary panel
        ImGui::TableSetColumnIndex(2);
        uint64_t totalSel = cleaner.GetSelectedTotal();
        std::string totalStr = FormatBytes(totalSel);
        std::string status = cleaner.GetStatusText();

        float sumH = Metrics::S(198.0f);
        PanelBegin("##clean_sum", sideW, sumH);
        {
            ImDrawList* dl = ImGui::GetWindowDrawList();
            ImVec2 wp = ImGui::GetWindowPos();
            dl->AddText(Fonts::Section, Fonts::Section->LegacySize, ImVec2(wp.x + Metrics::S(16), wp.y + Metrics::S(16)), Colors::U32(Colors::Muted), "RECUPERÁVEL");
            dl->AddText(Fonts::BigMono, Fonts::BigMono->LegacySize, ImVec2(wp.x + Metrics::S(16), wp.y + Metrics::S(38)), Colors::U32(Colors::Text), totalStr.c_str());

            ImGui::SetCursorPos(ImVec2(Metrics::S(16), Metrics::S(76)));
            ImGui::PushFont(Fonts::Small);
            ImGui::PushStyleColor(ImGuiCol_Text, Colors::Desc);
            ImGui::PushTextWrapPos(sideW - Metrics::S(16));
            ImGui::TextUnformatted(status.c_str());
            ImGui::PopTextWrapPos();
            ImGui::PopStyleColor();
            ImGui::PopFont();

            if (busy) ImGui::BeginDisabled();
            ImGui::SetCursorPos(ImVec2(Metrics::S(16), sumH - Metrics::S(86)));
            if (SecondaryButton("Analisar de novo", ImVec2(sideW - Metrics::S(32), Metrics::S(32)))) {
                cleaner.StartScan();
            }
            ImGui::SetCursorPos(ImVec2(Metrics::S(16), sumH - Metrics::S(46)));
            std::string btnLabel = "Limpar " + totalStr;
            if (PrimaryButton(btnLabel.c_str(), ImVec2(sideW - Metrics::S(32), Metrics::S(32)))) {
                cleaner.StartClean();
                state.ShowToast("Limpeza iniciada...", ToastKind::Info);
            }
            if (busy) ImGui::EndDisabled();
        }
        PanelEnd();

        ImGui::EndTable();
    }
    ImGui::PopStyleVar();
}

} // namespace slick
