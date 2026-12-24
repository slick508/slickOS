#pragma once
#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace slick {

enum class AppCategory {
    All = 0,
    Utilities,
    Drivers,
    Platforms,
    Games,
    Monitoring,
    Web,
    Media,
    Peripherals
};

enum class InstallMethod {
    DirectExe,      // Direct HTTPS download + silent args
    DirectMsi,      // Direct HTTPS download + msiexec /qn
    DirectZip,      // Direct HTTPS zip -> extract to ProgramData\slickOS\tools\<id>
    OfficialPage,   // Open official vendor download portal in browser
    CustomBrave,    // Direct install + DefaultBrowserSettingEnabled=0 policy
    CustomDiscord,  // Kill + clean SquirrelTemp + download + explorer.exe launch
    Custom7Zip,     // Direct 7-Zip 24.04 + clean registry associations
    CustomRuntimes  // VC++ 2015-2022 x64 + x86 + DirectX Web Installer
};

struct InstallerApp {
    std::string id;
    std::string name;
    std::string description;
    AppCategory category;
    InstallMethod method;
    std::string url;
    std::string silentArgs;
    bool selected = false;
    std::string status; // idle, "Baixando...", "Instalado", "Erro", etc.
};

class InstallerEngine {
public:
    InstallerEngine();
    ~InstallerEngine();

    std::vector<InstallerApp>& Apps() { return m_apps; }
    std::mutex& Mutex() { return m_mutex; }

    void InstallSingle(const std::string& id);
    void InstallSelected();
    void ClearSelection();
    int CountSelected() const;

    bool IsBusy() const { return m_busy.load(); }
    float GetProgress() const { return m_progress.load(); }
    std::string GetCurrentAction() const;

    static const char* CategoryName(AppCategory c);

private:
    void StartBatch(const std::vector<std::string>& ids);
    bool ExecuteInstall(InstallerApp& app);
    void SetAction(const std::string& txt);

    std::vector<InstallerApp> m_apps;
    mutable std::mutex m_mutex;
    std::atomic<bool> m_busy{ false };
    std::atomic<float> m_progress{ 0.0f };
    std::string m_currentAction;
    std::thread m_worker;
};

} // namespace slick
