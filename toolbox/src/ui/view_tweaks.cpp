#include "app/theme.h"
#include "app/ui_shell.h"
#include "backend/tweaks_engine.h"
#include "imgui.h"
#include <memory>

namespace slick {

TweaksEngine& GetTweaksEngine(const HardwareInfo& hw) {
    static std::unique_ptr<TweaksEngine> engine;
    if (!engine) engine = std::make_unique<TweaksEngine>(hw);
    return *engine;
}

static bool s_showDefenderConfirm = false;
static int s_selectedPresetIdx = 1; // Balanced

static TweakItem* FindTweak(TweaksEngine& engine, const char* id) {
    for (auto& item : engine.Items()) {
        if (item.id == id) return &item;
    }
    return nullptr;
}

static void RenderToggleRow(AppState& state, TweaksEngine& engine, TweakItem* item, bool withDivider) {
    if (!item) return;
    if (withDivider) PanelDivider(0.0f);

    ImGui::PushID(item->id.c_str());
    float rowH = Metrics::S(Metrics::RowH);
    float panelW = ImGui::GetWindowWidth();
    ImVec2 rowPos = ImGui::GetCursorScreenPos();

    ImGui::InvisibleButton("##row_hit", ImVec2(panelW - Metrics::S(58.0f), rowH));
    bool rowHov = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (rowHov) {
        dl->AddRectFilled(rowPos, ImVec2(rowPos.x + panelW, rowPos.y + rowH), Colors::U32(Colors::Hover, 0.5f));
    }

    float textMaxW = panelW - Metrics::S(14.0f + 14.0f + Metrics::SwitchW + 12.0f);
    DrawRowText(rowH, item->name.c_str(), item->description.c_str(), Metrics::S(14.0f), textMaxW, rowPos);

    float swX = panelW - Metrics::S(14.0f + Metrics::SwitchW);
    float swY = (rowPos.y - ImGui::GetWindowPos().y) + (rowH - Metrics::S(Metrics::SwitchH)) * 0.5f;
    ImGui::SetCursorPos(ImVec2(swX, swY));
    bool v = item->enabled;
    if (ToggleSwitch("##sw", &v)) {
        if (item->id == "defender" && v) {
            s_showDefenderConfirm = true;
        } else {
            engine.ApplyTweak(item->id, v);
            state.ShowToast(item->name + (v ? " ativado." : " desativado."), v ? ToastKind::Success : ToastKind::Info);
        }
    }

    ImGui::SetCursorScreenPos(ImVec2(rowPos.x, rowPos.y + rowH));
    ImGui::Dummy(ImVec2(0, 0));
    ImGui::PopID();
}

static void RenderWin32PriorityRow(AppState& state, TweaksEngine& engine, bool withDivider) {
    if (withDivider) PanelDivider(0.0f);

    float rowH = Metrics::S(82.0f);
    float panelW = ImGui::GetWindowWidth();
    ImVec2 rowPos = ImGui::GetCursorScreenPos();
    float localY = rowPos.y - ImGui::GetWindowPos().y;

    DrawPanelText(Fonts::Medium, ImVec2(Metrics::S(14.0f), localY + Metrics::S(10.0f)),
        Colors::U32(Colors::Text), "Prioridade Win32");
    DrawPanelText(Fonts::Small, ImVec2(Metrics::S(14.0f), localY + Metrics::S(29.0f)),
        Colors::U32(Colors::Desc), "Win32PrioritySeparation (hexadecimal)");

    DWORD cur = engine.GetWin32Priority();
    static const DWORD vals[] = { 0x2A, 0x26, 0x28, 0x2B, 0xFFFFFF11 };
    static const char* labels[] = { "2A", "26", "28", "2B", "FFFFFF11" };
    int sel = -1;
    for (int i = 0; i < 5; i++) if (cur == vals[i]) sel = i;

    float segW = panelW - Metrics::S(28.0f);
    ImGui::SetCursorPos(ImVec2(Metrics::S(14.0f), localY + Metrics::S(48.0f)));
    if (SegmentedControl("##win32_seg", labels, 5, &sel, segW, 26.0f) && sel >= 0) {
        engine.SetWin32Priority(vals[sel]);
        state.ShowToast(std::string("Win32PrioritySeparation = 0x") + labels[sel], ToastKind::Success);
    }

    ImGui::SetCursorScreenPos(ImVec2(rowPos.x, rowPos.y + rowH));
    ImGui::Dummy(ImVec2(0, 0));
}

void RenderViewTweaks(AppState& state) {
    TweaksEngine& engine = GetTweaksEngine(state.hw);

    // Single horizontal aligned header row: Segmented + Reverter + Aplicar recomendados
    float segW = Metrics::S(216.0f);
    float revW = Metrics::S(76.0f);
    float appW = Metrics::S(172.0f);
    float gap  = Metrics::S(8.0f);
    float rightW = segW + gap + revW + gap + appW;

    BeginPageHeaderTable("##tweaks_hdr", "Ajustes", "Presets e otimizações com backup reversível.", rightW);
    static const char* presetLabels[] = { "Safe", "Balanced", "Full" };
    if (SegmentedControl("##preset_seg", presetLabels, 3, &s_selectedPresetIdx, segW, 32.0f)) {
        TweakPreset p = static_cast<TweakPreset>(s_selectedPresetIdx);
        engine.ApplyPreset(p);
        state.ShowToast(std::string("Preset ") + presetLabels[s_selectedPresetIdx] + " aplicado.",
            p == TweakPreset::Full ? ToastKind::Warning : ToastKind::Success);
    }
    ImGui::SameLine(0, gap);
    if (GhostButton("Reverter", ImVec2(revW, Metrics::S(32.0f)))) {
        engine.RevertAll();
        state.ShowToast("Ajustes revertidos para o backup.", ToastKind::Info);
    }
    ImGui::SameLine(0, gap);
    if (PrimaryButton("Aplicar recomendados", ImVec2(appW, Metrics::S(32.0f)))) {
        s_selectedPresetIdx = 1;
        engine.ApplyRecommended();
        state.ShowToast("Ajustes recomendados aplicados.", ToastKind::Success);
    }
    EndPageHeaderTable();

    float availW = ImGui::GetContentRegionAvail().x;
    float colGap = Metrics::S(Metrics::ColGap);
    float colW = (availW - colGap) * 0.5f;

    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
    if (ImGui::BeginTable("##tweaks_cols", 3, ImGuiTableFlags_SizingFixedFit)) {
        ImGui::TableSetupColumn("ColL", ImGuiTableColumnFlags_WidthFixed, colW);
        ImGui::TableSetupColumn("Gap",  ImGuiTableColumnFlags_WidthFixed, colGap);
        ImGui::TableSetupColumn("ColR", ImGuiTableColumnFlags_WidthFixed, colW);
        ImGui::TableNextRow();

        // LEFT: SISTEMA + CORREÇÕES
        ImGui::TableSetColumnIndex(0);
        SectionLabel("SISTEMA", 0.0f);
        PanelBegin("##panel_sys", colW, 0.0f);
        RenderToggleRow(state, engine, FindTweak(engine, "win_base"), false);
        RenderToggleRow(state, engine, FindTweak(engine, "memory"), true);
        RenderToggleRow(state, engine, FindTweak(engine, "services"), true);
        RenderToggleRow(state, engine, FindTweak(engine, "visuals"), true);
        RenderToggleRow(state, engine, FindTweak(engine, "tasks"), true);
        PanelEnd();

        SectionLabel("CORREÇÕES", Metrics::SectionGap);
        PanelBegin("##panel_fix", colW, 0.0f);
        RenderToggleRow(state, engine, FindTweak(engine, "fix_location"), false);
        RenderToggleRow(state, engine, FindTweak(engine, "fix_vbs"), true);
        RenderToggleRow(state, engine, FindTweak(engine, "fix_notifications"), true);
        PanelEnd();

        // RIGHT: ENTRADA E REDE + AVANÇADO
        ImGui::TableSetColumnIndex(2);
        SectionLabel("ENTRADA E REDE", 0.0f);
        PanelBegin("##panel_net", colW, 0.0f);
        RenderToggleRow(state, engine, FindTweak(engine, "raw_input"), false);
        RenderToggleRow(state, engine, FindTweak(engine, "internet"), true);
        RenderToggleRow(state, engine, FindTweak(engine, "dpc"), true);
        RenderWin32PriorityRow(state, engine, true);
        PanelEnd();

        SectionLabel("AVANÇADO", Metrics::SectionGap);
        PanelBegin("##panel_adv", colW, 0.0f);
        RenderToggleRow(state, engine, FindTweak(engine, "debloat"), false);
        RenderToggleRow(state, engine, FindTweak(engine, "defender"), true);
        PanelEnd();

        ImGui::EndTable();
    }
    ImGui::PopStyleVar();

    if (s_showDefenderConfirm) {
        ImGui::OpenPopup("Desativar Windows Defender?");
        s_showDefenderConfirm = false;
    }
    ImGui::SetNextWindowSize(ImVec2(Metrics::S(420), 0), ImGuiCond_Appearing);
    if (ImGui::BeginPopupModal("Desativar Windows Defender?", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove)) {
        ImGui::PushStyleColor(ImGuiCol_Text, Colors::Amber);
        ImGui::TextWrapped("Desativar o Defender deixa o Windows sem proteção antivírus em tempo real. Reinicie o PC após aplicar.");
        ImGui::PopStyleColor();
        ImGui::Dummy(ImVec2(0, Metrics::S(10)));
        if (DangerButton("Confirmar desativação", ImVec2(Metrics::S(172), Metrics::S(32)))) {
            engine.ApplyTweak("defender", true);
            state.ShowToast("Windows Defender desativado.", ToastKind::Warning);
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine(0, Metrics::S(8));
        if (SecondaryButton("Cancelar", ImVec2(Metrics::S(96), Metrics::S(32)))) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

} // namespace slick
