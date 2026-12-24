#include "backend/tweaks_engine.h"
#include "core/win_utils.h"
#include <nlohmann/json.hpp>
#include <fstream>

namespace slick {

using json = nlohmann::json;

static json& GetBackup(void* ptr) { return *reinterpret_cast<json*>(ptr); }

TweaksEngine::TweaksEngine(const HardwareInfo& hw) : m_hw(hw) {
    m_backupJsonPath = GetBackupDir() + "\\toolbox-tweaks-backup.json";
    m_backupData = new json(json::object());
    LoadBackup();

    m_items = {
        // Sistema
        { "win_base", "Windows", "Desativa telemetria, propagandas, WPBT e Copilot.", TweakCategory::System, true, false, false, false },
        { "memory", "Memória", "Desativa FTH, Fast Startup e otimiza gerenciamento NTFS.", TweakCategory::System, true, false, false, false },
        { "services", "Serviços", "Desativa serviços de telemetria e legados seguros.", TweakCategory::System, true, false, false, false },
        { "visuals", "Efeitos visuais", "Reduz animações mantendo ClearType e miniaturas.", TweakCategory::System, true, false, false, false },
        { "tasks", "Tarefas agendadas", "Desativa tarefas de CEIP, compatibilidade e feedback.", TweakCategory::System, true, false, false, false },
        // Entrada e Rede
        { "raw_input", "Raw Input", "Remove aceleração do mouse (0/0/0) e popups StickyKeys.", TweakCategory::InputNetwork, true, false, false, false },
        { "internet", "Internet", "Desativa NetworkThrottlingIndex e economia da placa.", TweakCategory::InputNetwork, true, false, false, false },
        { "win32_prio", "Prioridade do Win32", "Ajusta Win32PrioritySeparation para resposta em jogos.", TweakCategory::InputNetwork, true, false, false, true },
        { "dpc", "DPC Settings", "Desativa Power Throttling e USB Selective Suspend.", TweakCategory::InputNetwork, true, false, false, false },
        // Avançado
        { "debloat", "Debloat", "Desativa sugestões e apps promocionais (mantém arquivos).", TweakCategory::Advanced, false, false, false, false },
        { "defender", "Windows Defender", "Desativa proteção em tempo real e serviços Defender.", TweakCategory::Advanced, false, true, false, false },
        // Correções
        { "fix_location", "Localização", "Habilita o serviço/permissão de Localização do Windows.", TweakCategory::Fixes, false, false, false, false },
        { "fix_vbs", "Isolamento de Núcleo (VBS/HVCI)", "Ative para FACEIT AC e Vanguard; desative para latência máxima.", TweakCategory::Fixes, false, false, false, false },
        { "fix_notifications", "Notificações", "Ativa ou desativa notificações toast do Windows.", TweakCategory::Fixes, false, false, false, false },
    };

    RefreshStates();
}

void TweaksEngine::LoadBackup() {
    std::ifstream ifs(Utf8ToWide(m_backupJsonPath));
    if (ifs) {
        try { ifs >> GetBackup(m_backupData); } catch (...) { GetBackup(m_backupData) = json::object(); }
    }
}

void TweaksEngine::SaveBackup() {
    if (!m_backupDirty) return;
    std::ofstream ofs(Utf8ToWide(m_backupJsonPath), std::ios::trunc);
    if (ofs) ofs << GetBackup(m_backupData).dump(2);
    m_backupDirty = false;
}

void TweaksEngine::BackupIfNeeded(const std::string& key, HKEY root, const wchar_t* subKey, const wchar_t* valName, bool isDword) {
    json& b = GetBackup(m_backupData);
    if (b.contains(key)) return;
    if (isDword) {
        DWORD val = 0;
        if (RegReadDword(root, subKey, valName, val)) {
            b[key] = { { "exists", true }, { "type", "dword" }, { "value", val } };
        } else {
            b[key] = { { "exists", false }, { "type", "dword" } };
        }
    } else {
        std::string val;
        if (RegReadString(root, subKey, valName, val)) {
            b[key] = { { "exists", true }, { "type", "sz" }, { "value", val } };
        } else {
            b[key] = { { "exists", false }, { "type", "sz" } };
        }
    }
    m_backupDirty = true;
}

void TweaksEngine::RestoreKey(const std::string& key, HKEY root, const wchar_t* subKey, const wchar_t* valName, bool isDword) {
    json& b = GetBackup(m_backupData);
    if (!b.contains(key)) {
        RegDeleteValueKey(root, subKey, valName);
        return;
    }
    const auto& entry = b[key];
    if (!entry.value("exists", false)) {
        RegDeleteValueKey(root, subKey, valName);
    } else if (isDword) {
        RegWriteDword(root, subKey, valName, entry.value("value", 0u));
    } else {
        RegWriteString(root, subKey, valName, entry.value("value", std::string("")));
    }
}

void TweaksEngine::RefreshStates() {
    DWORD d = 0;
    std::string s;
    for (auto& item : m_items) {
        if (item.id == "win_base") {
            item.enabled = RegReadDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\DataCollection", L"AllowTelemetry", d) && d == 0;
        } else if (item.id == "memory") {
            item.enabled = RegReadDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\FTH", L"Enabled", d) && d == 0;
        } else if (item.id == "services") {
            DWORD st = 0;
            item.enabled = ServiceGetStartType(L"DiagTrack", st) && st == SERVICE_DISABLED;
        } else if (item.id == "visuals") {
            item.enabled = RegReadString(HKEY_CURRENT_USER, L"Control Panel\\Desktop\\WindowMetrics", L"MinAnimate", s) && s == "0";
        } else if (item.id == "tasks") {
            item.enabled = RegReadDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\WMI\\Autologger\\AutoLogger-Diagtrack-Listener", L"Start", d) && d == 0;
        } else if (item.id == "raw_input") {
            item.enabled = RegReadString(HKEY_CURRENT_USER, L"Control Panel\\Mouse", L"MouseSpeed", s) && s == "0";
        } else if (item.id == "internet") {
            item.enabled = RegReadDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile", L"NetworkThrottlingIndex", d) && d == 0xFFFFFFFF;
        } else if (item.id == "win32_prio") {
            DWORD p = GetWin32Priority();
            item.enabled = (p != 2);
        } else if (item.id == "dpc") {
            item.enabled = RegReadDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Power\\PowerThrottling", L"PowerThrottlingOff", d) && d == 1;
        } else if (item.id == "debloat") {
            item.enabled = RegReadDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\CloudContent", L"DisableWindowsConsumerFeatures", d) && d == 1;
        } else if (item.id == "defender") {
            item.enabled = RegReadDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows Defender\\Real-Time Protection", L"DisableRealtimeMonitoring", d) && d == 1;
        } else if (item.id == "fix_location") {
            item.enabled = RegReadString(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\location", L"Value", s) && s == "Allow";
        } else if (item.id == "fix_vbs") {
            bool vbs = RegReadDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\DeviceGuard", L"EnableVirtualizationBasedSecurity", d) && d == 1;
            DWORD hvci = 0;
            bool h = RegReadDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\DeviceGuard\\Scenarios\\HypervisorEnforcedCodeIntegrity", L"Enabled", hvci) && hvci == 1;
            item.enabled = vbs || h;
        } else if (item.id == "fix_notifications") {
            bool off = RegReadDword(HKEY_CURRENT_USER, L"SOFTWARE\\Policies\\Microsoft\\Windows\\Explorer", L"DisableNotificationCenter", d) && d == 1;
            item.enabled = !off;
        }
    }
}

int TweaksEngine::CountActive() const {
    int count = 0;
    for (const auto& i : m_items) {
        if (i.category != TweakCategory::Fixes && i.id != "defender" && i.enabled) count++;
    }
    return count;
}

DWORD TweaksEngine::GetWin32Priority() const {
    DWORD val = 2;
    RegReadDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\PriorityControl", L"Win32PrioritySeparation", val);
    return val;
}

bool TweaksEngine::SetWin32Priority(DWORD value) {
    BackupIfNeeded("win32_prio", HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\PriorityControl", L"Win32PrioritySeparation", true);
    bool ok = RegWriteDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\PriorityControl", L"Win32PrioritySeparation", value);
    SaveBackup();
    RefreshStates();
    return ok;
}

bool TweaksEngine::ApplyTweak(const std::string& id, bool enable) {
    if (id == "win_base") {
        if (enable) {
            BackupIfNeeded("win_telemetry", HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\DataCollection", L"AllowTelemetry", true);
            BackupIfNeeded("win_wpbt", HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Session Manager", L"DisableWpbtExecution", true);
            BackupIfNeeded("win_copilot", HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\WindowsCopilot", L"TurnOffWindowsCopilot", true);
            RegWriteDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\DataCollection", L"AllowTelemetry", 0);
            RegWriteDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\DataCollection", L"DoNotShowFeedbackNotifications", 1);
            RegWriteDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\AdvertisingInfo", L"DisabledByGroupPolicy", 1);
            RegWriteDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\System", L"EnableActivityFeed", 0);
            RegWriteDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Session Manager", L"DisableWpbtExecution", 1);
            RegWriteDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\WindowsCopilot", L"TurnOffWindowsCopilot", 1);
            RegWriteDword(HKEY_CURRENT_USER, L"SOFTWARE\\Policies\\Microsoft\\Windows\\WindowsCopilot", L"TurnOffWindowsCopilot", 1);
            RegWriteDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\WindowsAI", L"DisableAIDataAnalysis", 1);
            RegWriteDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\WindowsAI", L"AllowRecallEnablement", 0);
            RegWriteDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\DeliveryOptimization", L"DODownloadMode", 0);
        } else {
            RestoreKey("win_telemetry", HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\DataCollection", L"AllowTelemetry", true);
            RestoreKey("win_wpbt", HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Session Manager", L"DisableWpbtExecution", true);
            RestoreKey("win_copilot", HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\WindowsCopilot", L"TurnOffWindowsCopilot", true);
            RegDeleteValueKey(HKEY_CURRENT_USER, L"SOFTWARE\\Policies\\Microsoft\\Windows\\WindowsCopilot", L"TurnOffWindowsCopilot");
            RegDeleteValueKey(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\AdvertisingInfo", L"DisabledByGroupPolicy");
            RegDeleteValueKey(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\System", L"EnableActivityFeed");
            RegDeleteValueKey(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\WindowsAI", L"DisableAIDataAnalysis");
            RegDeleteValueKey(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\WindowsAI", L"AllowRecallEnablement");
        }
    } else if (id == "memory") {
        if (enable) {
            BackupIfNeeded("mem_fth", HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\FTH", L"Enabled", true);
            BackupIfNeeded("mem_hiberboot", HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Power", L"HiberbootEnabled", true);
            RegWriteDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\FTH", L"Enabled", 0);
            RegWriteDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Power", L"HiberbootEnabled", 0);
            RunHiddenProcess(L"fsutil.exe", L"behavior set disablelastaccess 1", 10000);
            RunHiddenProcess(L"fsutil.exe", L"behavior set disable8dot3 1", 10000);
        } else {
            RestoreKey("mem_fth", HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\FTH", L"Enabled", true);
            RestoreKey("mem_hiberboot", HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Power", L"HiberbootEnabled", true);
            RunHiddenProcess(L"fsutil.exe", L"behavior set disablelastaccess 2", 10000);
        }
    } else if (id == "services") {
        const wchar_t* svcs[] = { L"DiagTrack", L"dmwappushservice", L"MapsBroker", L"RetailDemo", L"RemoteRegistry", L"Fax", L"WMPNetworkSvc", L"WerSvc" };
        for (const wchar_t* s : svcs) {
            std::string bkey = "svc_" + WideToUtf8(s);
            if (enable) {
                std::wstring regPath = std::wstring(L"SYSTEM\\CurrentControlSet\\Services\\") + s;
                BackupIfNeeded(bkey, HKEY_LOCAL_MACHINE, regPath.c_str(), L"Start", true);
                ServiceSetStartType(s, SERVICE_DISABLED);
                ServiceStop(s);
            } else {
                std::wstring regPath = std::wstring(L"SYSTEM\\CurrentControlSet\\Services\\") + s;
                DWORD prev = SERVICE_DEMAND_START;
                json& b = GetBackup(m_backupData);
                if (b.contains(bkey) && b[bkey].value("exists", false)) prev = b[bkey].value("value", 3u);
                ServiceSetStartType(s, prev);
            }
        }
    } else if (id == "visuals") {
        if (enable) {
            BackupIfNeeded("vis_minanim", HKEY_CURRENT_USER, L"Control Panel\\Desktop\\WindowMetrics", L"MinAnimate", false);
            BackupIfNeeded("vis_transp", HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"EnableTransparency", true);
            RegWriteDword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\VisualEffects", L"VisualFXSetting", 3);
            RegWriteString(HKEY_CURRENT_USER, L"Control Panel\\Desktop\\WindowMetrics", L"MinAnimate", "0");
            RegWriteString(HKEY_CURRENT_USER, L"Control Panel\\Desktop", L"FontSmoothing", "2");
            RegWriteString(HKEY_CURRENT_USER, L"Control Panel\\Desktop", L"MenuShowDelay", "0");
            RegWriteDword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"EnableTransparency", 0);
            RegWriteDword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"TaskbarAnimations", 0);
            RegWriteDword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"IconsOnly", 0);
            SystemParametersInfoW(SPI_SETCLIENTAREAANIMATION, 0, nullptr, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
        } else {
            RestoreKey("vis_minanim", HKEY_CURRENT_USER, L"Control Panel\\Desktop\\WindowMetrics", L"MinAnimate", false);
            RestoreKey("vis_transp", HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"EnableTransparency", true);
            RegWriteDword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\VisualEffects", L"VisualFXSetting", 0);
            RegWriteDword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"TaskbarAnimations", 1);
            SystemParametersInfoW(SPI_SETCLIENTAREAANIMATION, 0, reinterpret_cast<PVOID>(1), SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
        }
    } else if (id == "tasks") {
        const wchar_t* tasks[] = {
            L"\\Microsoft\\Windows\\Application Experience\\Microsoft Compatibility Appraiser",
            L"\\Microsoft\\Windows\\Application Experience\\ProgramDataUpdater",
            L"\\Microsoft\\Windows\\Application Experience\\StartupAppTask",
            L"\\Microsoft\\Windows\\Customer Experience Improvement Program\\Consolidator",
            L"\\Microsoft\\Windows\\Customer Experience Improvement Program\\UsbCeip",
            L"\\Microsoft\\Windows\\Feedback\\Siuf\\DmClient",
            L"\\Microsoft\\Windows\\Windows Error Reporting\\QueueReporting"
        };
        if (enable) {
            BackupIfNeeded("etw_diag", HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\WMI\\Autologger\\AutoLogger-Diagtrack-Listener", L"Start", true);
            RegWriteDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\WMI\\Autologger\\AutoLogger-Diagtrack-Listener", L"Start", 0);
            for (const wchar_t* t : tasks) {
                RunHiddenProcess(L"schtasks.exe", std::wstring(L"/Change /TN \"") + t + L"\" /DISABLE", 10000);
            }
        } else {
            RestoreKey("etw_diag", HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\WMI\\Autologger\\AutoLogger-Diagtrack-Listener", L"Start", true);
            for (const wchar_t* t : tasks) {
                RunHiddenProcess(L"schtasks.exe", std::wstring(L"/Change /TN \"") + t + L"\" /ENABLE", 10000);
            }
        }
    } else if (id == "raw_input") {
        if (enable) {
            BackupIfNeeded("mouse_spd", HKEY_CURRENT_USER, L"Control Panel\\Mouse", L"MouseSpeed", false);
            BackupIfNeeded("mouse_t1", HKEY_CURRENT_USER, L"Control Panel\\Mouse", L"MouseThreshold1", false);
            BackupIfNeeded("mouse_t2", HKEY_CURRENT_USER, L"Control Panel\\Mouse", L"MouseThreshold2", false);
            int vals[3] = { 0, 0, 0 };
            SystemParametersInfoW(SPI_SETMOUSE, 0, vals, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
            RegWriteString(HKEY_CURRENT_USER, L"Control Panel\\Mouse", L"MouseSpeed", "0");
            RegWriteString(HKEY_CURRENT_USER, L"Control Panel\\Mouse", L"MouseThreshold1", "0");
            RegWriteString(HKEY_CURRENT_USER, L"Control Panel\\Mouse", L"MouseThreshold2", "0");
            RegWriteString(HKEY_CURRENT_USER, L"Control Panel\\Mouse", L"MouseSensitivity", "10");
            RegWriteString(HKEY_CURRENT_USER, L"Control Panel\\Accessibility\\StickyKeys", L"Flags", "506");
            RegWriteString(HKEY_CURRENT_USER, L"Control Panel\\Accessibility\\ToggleKeys", L"Flags", "58");
            RegWriteString(HKEY_CURRENT_USER, L"Control Panel\\Accessibility\\Keyboard Response", L"Flags", "122");
        } else {
            RestoreKey("mouse_spd", HKEY_CURRENT_USER, L"Control Panel\\Mouse", L"MouseSpeed", false);
            RestoreKey("mouse_t1", HKEY_CURRENT_USER, L"Control Panel\\Mouse", L"MouseThreshold1", false);
            RestoreKey("mouse_t2", HKEY_CURRENT_USER, L"Control Panel\\Mouse", L"MouseThreshold2", false);
            int vals[3] = { 6, 10, 1 };
            SystemParametersInfoW(SPI_SETMOUSE, 0, vals, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
        }
    } else if (id == "internet") {
        if (enable) {
            BackupIfNeeded("net_throttle", HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile", L"NetworkThrottlingIndex", true);
            BackupIfNeeded("net_smb", HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\LanmanServer\\Parameters", L"EnableBandwidthThrottling", true);
            RegWriteDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile", L"NetworkThrottlingIndex", 0xFFFFFFFF);
            RegWriteDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\LanmanServer\\Parameters", L"EnableBandwidthThrottling", 0);
            RunPowerShellHidden(
                "Get-NetAdapter -Physical -ErrorAction SilentlyContinue | Where-Object { $_.Status -eq 'Up' } | ForEach-Object { "
                "Disable-NetAdapterPowerManagement -Name $_.Name -ErrorAction SilentlyContinue; "
                "Set-NetAdapterAdvancedProperty -Name $_.Name -DisplayName 'Energy-Efficient Ethernet' -DisplayValue 'Disabled' -NoRestart -ErrorAction SilentlyContinue; "
                "Set-NetAdapterAdvancedProperty -Name $_.Name -DisplayName 'Green Ethernet' -DisplayValue 'Disabled' -NoRestart -ErrorAction SilentlyContinue }",
                20000);
        } else {
            RestoreKey("net_throttle", HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile", L"NetworkThrottlingIndex", true);
            RestoreKey("net_smb", HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\LanmanServer\\Parameters", L"EnableBandwidthThrottling", true);
        }
    } else if (id == "win32_prio") {
        SetWin32Priority(enable ? 0x26 : 0x02);
        return true;
    } else if (id == "dpc") {
        if (enable) {
            BackupIfNeeded("dpc_pt", HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Power\\PowerThrottling", L"PowerThrottlingOff", true);
            BackupIfNeeded("dpc_usb", HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\USB", L"DisableSelectiveSuspend", true);
            RegWriteDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Power\\PowerThrottling", L"PowerThrottlingOff", 1);
            RegWriteDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\USB", L"DisableSelectiveSuspend", 1);
            RunHiddenProcess(L"bcdedit.exe", L"/deletevalue useplatformclock", 10000);
            RunHiddenProcess(L"bcdedit.exe", L"/deletevalue disabledynamictick", 10000);
        } else {
            RestoreKey("dpc_pt", HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Power\\PowerThrottling", L"PowerThrottlingOff", true);
            RestoreKey("dpc_usb", HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\USB", L"DisableSelectiveSuspend", true);
        }
    } else if (id == "debloat") {
        if (enable) {
            BackupIfNeeded("deb_cloud", HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\CloudContent", L"DisableWindowsConsumerFeatures", true);
            RegWriteDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\CloudContent", L"DisableWindowsConsumerFeatures", 1);
            RegWriteDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\CloudContent", L"DisableSoftLanding", 1);
            RegWriteDword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager", L"SilentInstalledAppsEnabled", 0);
            RegWriteDword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager", L"SystemPaneSuggestionsEnabled", 0);
            RegWriteDword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager", L"OemPreInstalledAppsEnabled", 0);
        } else {
            RestoreKey("deb_cloud", HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\CloudContent", L"DisableWindowsConsumerFeatures", true);
            RegDeleteValueKey(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\CloudContent", L"DisableSoftLanding");
            RegWriteDword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager", L"SilentInstalledAppsEnabled", 1);
        }
    } else if (id == "defender") {
        if (enable) {
            RegWriteDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows Defender", L"DisableAntiSpyware", 1);
            RegWriteDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows Defender\\Real-Time Protection", L"DisableRealtimeMonitoring", 1);
            RegWriteDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows Defender\\Real-Time Protection", L"DisableBehaviorMonitoring", 1);
            RegWriteDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows Defender\\Real-Time Protection", L"DisableOnAccessProtection", 1);
            ServiceSetStartType(L"WinDefend", SERVICE_DISABLED);
            ServiceSetStartType(L"WdNisSvc", SERVICE_DISABLED);
        } else {
            RegDeleteValueKey(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows Defender", L"DisableAntiSpyware");
            RegDeleteValueKey(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows Defender\\Real-Time Protection", L"DisableRealtimeMonitoring");
            RegDeleteValueKey(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows Defender\\Real-Time Protection", L"DisableBehaviorMonitoring");
            RegDeleteValueKey(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows Defender\\Real-Time Protection", L"DisableOnAccessProtection");
            ServiceSetStartType(L"WinDefend", SERVICE_AUTO_START);
            ServiceSetStartType(L"WdNisSvc", SERVICE_DEMAND_START);
        }
    } else if (id == "fix_location") {
        RegWriteString(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\location", L"Value", enable ? "Allow" : "Deny");
        RegWriteString(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\location", L"Value", enable ? "Allow" : "Deny");
        RegWriteDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\LocationAndSensors", L"DisableLocation", enable ? 0 : 1);
        ServiceSetStartType(L"lfsvc", enable ? SERVICE_DEMAND_START : SERVICE_DISABLED);
    } else if (id == "fix_vbs") {
        RegWriteDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\DeviceGuard", L"EnableVirtualizationBasedSecurity", enable ? 1 : 0);
        RegWriteDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\DeviceGuard\\Scenarios\\HypervisorEnforcedCodeIntegrity", L"Enabled", enable ? 1 : 0);
    } else if (id == "fix_notifications") {
        if (enable) {
            RegDeleteValueKey(HKEY_CURRENT_USER, L"SOFTWARE\\Policies\\Microsoft\\Windows\\Explorer", L"DisableNotificationCenter");
            RegWriteDword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\PushNotifications", L"ToastEnabled", 1);
        } else {
            RegWriteDword(HKEY_CURRENT_USER, L"SOFTWARE\\Policies\\Microsoft\\Windows\\Explorer", L"DisableNotificationCenter", 1);
            RegWriteDword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\PushNotifications", L"ToastEnabled", 0);
        }
    }

    SaveBackup();
    RefreshStates();
    return true;
}

void TweaksEngine::ApplyPreset(TweakPreset preset) {
    if (preset == TweakPreset::Safe) {
        for (const char* id : { "win_base", "memory", "visuals", "raw_input" }) ApplyTweak(id, true);
        ApplyTweak("fix_vbs", true);
    } else if (preset == TweakPreset::Balanced) {
        for (const char* id : { "win_base", "memory", "services", "visuals", "tasks", "raw_input", "internet", "win32_prio", "dpc" }) ApplyTweak(id, true);
        ApplyTweak("fix_vbs", true);
    } else {
        for (const char* id : { "win_base", "memory", "services", "visuals", "tasks", "raw_input", "internet", "win32_prio", "dpc", "debloat" }) ApplyTweak(id, true);
        ApplyTweak("fix_vbs", false);
    }
}

void TweaksEngine::ApplyRecommended() {
    ApplyPreset(TweakPreset::Balanced);
}

void TweaksEngine::RevertAll() {
    for (const char* id : { "win_base", "memory", "services", "visuals", "tasks", "raw_input", "internet", "win32_prio", "dpc", "debloat" }) {
        ApplyTweak(id, false);
    }
    ApplyTweak("fix_vbs", true);
}

} // namespace slick
