#include "app/app_state.h"
#include "core/tray.h"
#include "core/win_utils.h"
#include "imgui.h"
#include <nlohmann/json.hpp>
#include <fstream>

namespace slick {

void AppState::ShowToast(const std::string& msg, ToastKind kind, double durationSec) {
    std::lock_guard<std::mutex> lock(toastMutex);
    toastText = msg;
    toastKind = kind;
    toastExpireAt = (double)GetTickCount64() / 1000.0 + durationSec;
    requestRedraw.store(true);
}

void AppState::LoadSettings() {
    std::string path = GetAppDataDir() + "\\toolbox.json";
    std::ifstream ifs(Utf8ToWide(path));
    if (ifs) {
        try {
            nlohmann::json j;
            ifs >> j;
            settings.startWithWindows = j.value("startWithWindows", false);
            settings.minimizeToTray = j.value("minimizeToTray", true);
            settings.closeToTray = j.value("closeToTray", true);
        } catch (...) {}
    }
    settings.startWithWindows = TrayManager::IsRunAtStartupEnabled();
}

void AppState::SaveSettings() const {
    std::string path = GetAppDataDir() + "\\toolbox.json";
    nlohmann::json j;
    j["startWithWindows"] = settings.startWithWindows;
    j["minimizeToTray"] = settings.minimizeToTray;
    j["closeToTray"] = settings.closeToTray;
    std::ofstream ofs(Utf8ToWide(path), std::ios::trunc);
    if (ofs) ofs << j.dump(2);
    TrayManager::SetRunAtStartup(settings.startWithWindows);
}

} // namespace slick
