#include "app/theme.h"
#include "app/ui_shell.h"
#include "backend/installer_engine.h"
#include "core/win_utils.h"
#include "imgui.h"
#include <memory>

namespace slick {

static InstallerEngine& GetInstaller() {
    static std::unique_ptr<InstallerEngine> engine;
    if (!engine) engine = std::make_unique<InstallerEngine>();
    return *engine;
}

static AppCategory s_activeCat = AppCategory::All;
static char s_searchBuf[128] = "";

void RenderViewInstallers(AppState& state) {
    InstallerEngine& inst = GetInstaller();
    bool busy = inst.IsBusy();
    if (busy) state.requestRedraw.store(true);
    int selCount = inst.CountSelected();

    float clrW = Metrics::S(76), batW = Metrics::S(120), gap = Metrics::S(8);
    BeginPageHeaderTable("##inst_hdr", "Instaladores", "Downloads diretos oficiais — zero Winget.", clrW + gap + batW);
    if (busy) ImGui::BeginDisabled();
    if (GhostButton("Limpar", ImVec2(clrW, Metrics::S(32)))) inst.ClearSelection();
    ImGui::SameLine(0, gap);
    std::string batchLabel = selCount > 0 ? ("Instalar (" + std::to_string(selCount) + ")") : "Instalar";
    if (PrimaryButton(batchLabel.c_str(), ImVec2(batW, Metrics::S(32))) && selCount > 0) {
        inst.InstallSelected();
        state.ShowToast("Instalando fila selecionada...", ToastKind::Info);
    }
    if (busy) ImGui::EndDisabled();
    EndPageHeaderTable();

    float availW = ImGui::GetContentRegionAvail().x;

    // Dynamic non-clipping category pills (measured with exact Fonts::Medium + 24px padding + auto wrap)
    float lineW = 0.0f;
    float pillGap = Metrics::S(6.0f);
    for (int i = 0; i <= (int)AppCategory::Peripherals; i++) {
        AppCategory c = static_cast<AppCategory>(i);
        const char* label = InstallerEngine::CategoryName(c);
        float bw = CalcTextW(Fonts::Medium, label) + Metrics::S(24.0f);
        if (i > 0 && lineW + pillGap + bw <= availW) {
            ImGui::SameLine(0, pillGap);
            lineW += pillGap + bw;
        } else {
            lineW = bw;
        }
        bool sel = (s_activeCat == c);
        if (sel ? PrimaryButton(label, ImVec2(bw, Metrics::S(28))) : SecondaryButton(label, ImVec2(bw, Metrics::S(28)))) {
            s_activeCat = c;
        }
    }

    ImGui::Dummy(ImVec2(0, Metrics::S(8)));
    ImGui::SetNextItemWidth(availW);
    ImGui::InputTextWithHint("##inst_search", "Buscar aplicativo, driver ou ferramenta...", s_searchBuf, sizeof(s_searchBuf));

    std::string action = inst.GetCurrentAction();
    if (busy || !action.empty()) {
        ImGui::Dummy(ImVec2(0, Metrics::S(6)));
        ImGui::PushFont(Fonts::Small);
        ImGui::PushStyleColor(ImGuiCol_Text, Colors::Secondary);
        ImGui::TextUnformatted(action.c_str());
        ImGui::PopStyleColor();
        ImGui::PopFont();
        if (busy) ImGui::ProgressBar(inst.GetProgress(), ImVec2(availW, Metrics::S(3)), "");
    }

    ImGui::Dummy(ImVec2(0, Metrics::S(10)));

    // 3-column compact grid
    std::string query = ToLowerAscii(s_searchBuf);
    ImGui::BeginChild("##inst_list", ImVec2(availW, ImGui::GetContentRegionAvail().y), ImGuiChildFlags_None);

    const int cols = 3;
    float colGap = Metrics::S(10);
    float cardW = (ImGui::GetContentRegionAvail().x - colGap * (cols - 1) - Metrics::S(8)) / (float)cols;
    float cardH = Metrics::S(62.0f);
    int colIdx = 0;

    std::string installNowId;
    {
        std::lock_guard<std::mutex> lock(inst.Mutex());
        for (auto& app : inst.Apps()) {
            if (s_activeCat != AppCategory::All && app.category != s_activeCat) continue;
            if (!query.empty()) {
                if (ToLowerAscii(app.name).find(query) == std::string::npos &&
                    ToLowerAscii(app.description).find(query) == std::string::npos) continue;
            }

            if (colIdx > 0) ImGui::SameLine(0, colGap);
            ImGui::PushID(app.id.c_str());
            PanelBegin("##app_card", cardW, cardH);

            ImVec2 wp = ImGui::GetWindowPos();
            ImGui::SetCursorPos(ImVec2(Metrics::S(12), (cardH - Metrics::S(20)) * 0.5f));
            ImGui::Checkbox("##sel", &app.selected);

            float rightBtnW = Metrics::S(68);
            float maxTextW = cardW - Metrics::S(38 + 12 + 8) - rightBtnW;
            DrawRowText(cardH, app.name.c_str(), app.description.c_str(), Metrics::S(38), maxTextW, wp);

            const char* btnText = (app.method == InstallMethod::OfficialPage) ? "Baixar" : "Instalar";
            bool hasStatus = !app.status.empty();
            if (hasStatus && app.status != "Erro" && app.status != "Instalado" && app.status != "Página aberta") {
                float pw = CalcTextW(Fonts::Small, app.status.c_str()) + Metrics::S(14);
                ImGui::SetCursorPos(ImVec2(cardW - Metrics::S(10) - pw, (cardH - Metrics::S(22)) * 0.5f));
                StatusPill(app.status.c_str(), Colors::Amber);
            } else {
                ImGui::SetCursorPos(ImVec2(cardW - Metrics::S(10) - rightBtnW, (cardH - Metrics::S(26)) * 0.5f));
                if (busy) ImGui::BeginDisabled();
                if (SecondaryButton(btnText, ImVec2(rightBtnW, Metrics::S(26)))) installNowId = app.id;
                if (busy) ImGui::EndDisabled();

                if (hasStatus) {
                    ImVec4 dotCol = (app.status == "Erro") ? Colors::Red : Colors::Green;
                    ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(wp.x + cardW - Metrics::S(8), wp.y + Metrics::S(8)), Metrics::S(3), Colors::U32(dotCol));
                }
            }

            PanelEnd();
            ImGui::PopID();

            colIdx++;
            if (colIdx >= cols) {
                colIdx = 0;
                ImGui::Dummy(ImVec2(0, Metrics::S(8)));
            }
        }
    }

    ImGui::EndChild();
    if (!installNowId.empty()) inst.InstallSingle(installNowId);
}

} // namespace slick
