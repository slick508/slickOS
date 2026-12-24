#pragma once
#include "core/hw_info.h"
#include "core/telemetry.h"
#include <windows.h>
#include <atomic>
#include <mutex>
#include <string>

namespace slick {

enum class NavTab {
    Home = 0,
    Tweaks,
    Cleaner,
    Gpu,
    Installers,
    Bios,
    Affinity,
    Settings
};

enum class ToastKind { Info, Success, Warning, Error };

struct ToolboxSettings {
    bool startWithWindows = false;
    bool minimizeToTray = true;
    bool closeToTray = true;
};

struct AppState {
    HWND hwnd = nullptr;
    NavTab activeTab = NavTab::Home;
    HardwareInfo hw;
    TelemetryMonitor* telemetry = nullptr;
    ToolboxSettings settings;

    // Embedded DX11 logo texture (SLICK)
    void* logoSrv = nullptr;
    int logoWidth = 0;
    int logoHeight = 0;

    std::atomic<bool> requestQuit{ false };
    std::atomic<bool> requestRedraw{ true };

    // Toast notification
    std::mutex toastMutex;
    std::string toastText;
    ToastKind toastKind = ToastKind::Info;
    double toastExpireAt = 0.0;

    void ShowToast(const std::string& msg, ToastKind kind = ToastKind::Info, double durationSec = 3.5);
    void LoadSettings();
    void SaveSettings() const;
    bool IsLiveTelemetryTab() const {
        return activeTab == NavTab::Home || activeTab == NavTab::Affinity;
    }
};

} // namespace slick
