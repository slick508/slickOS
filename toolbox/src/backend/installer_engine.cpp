#include "backend/installer_engine.h"
#include "core/win_utils.h"
#include <filesystem>

namespace fs = std::filesystem;

namespace slick {

const char* InstallerEngine::CategoryName(AppCategory c) {
    switch (c) {
        case AppCategory::All:         return "Todos";
        case AppCategory::Utilities:   return "Utilitários";
        case AppCategory::Drivers:     return "Drivers";
        case AppCategory::Platforms:   return "Plataformas";
        case AppCategory::Games:       return "Jogos";
        case AppCategory::Monitoring:  return "Monitoramento";
        case AppCategory::Web:         return "Web";
        case AppCategory::Media:       return "Mídia";
        case AppCategory::Peripherals: return "Periféricos";
    }
    return "Todos";
}

InstallerEngine::InstallerEngine() {
    m_apps = {
        // Utilitários
        { "7zip", "7-Zip", "Compactador 24.09 x64 + associações limpas.", AppCategory::Utilities, InstallMethod::Custom7Zip, "https://www.7-zip.org/a/7z2409-x64.exe", "/S" },
        { "autoruns", "Autoruns", "Gerencia inicialização e serviços (Sysinternals).", AppCategory::Utilities, InstallMethod::DirectZip, "https://download.sysinternals.com/files/Autoruns.zip", "" },
        { "everything", "Everything", "Busca instantânea de arquivos no NTFS.", AppCategory::Utilities, InstallMethod::DirectExe, "https://www.voidtools.com/Everything-1.4.1.1026.x64-Setup.exe", "/S" },
        { "geek", "Geek Uninstaller", "Desinstalador portátil leve e limpo.", AppCategory::Utilities, InstallMethod::DirectZip, "https://geekuninstaller.com/geek.zip", "" },
        { "notepadpp", "Notepad++", "Editor de texto/código rápido e leve.", AppCategory::Utilities, InstallMethod::DirectExe, "https://github.com/notepad-plus-plus/notepad-plus-plus/releases/download/v8.7.5/npp.8.7.5.Installer.x64.exe", "/S" },
        { "openshell", "Open-Shell", "Menu Iniciar clássico configurável.", AppCategory::Utilities, InstallMethod::DirectExe, "https://github.com/Open-Shell/Open-Shell-Menu/releases/download/v4.4.198/OpenShellSetup_4_4_198.exe", "/qn ADDLOCAL=StartMenu" },
        { "procexp", "Process Explorer", "Monitor avançado de processos e threads.", AppCategory::Utilities, InstallMethod::DirectZip, "https://download.sysinternals.com/files/ProcessExplorer.zip", "" },
        { "revo", "Revo Uninstaller", "Desinstalação profunda de sobras.", AppCategory::Utilities, InstallMethod::OfficialPage, "https://www.revouninstaller.com/products/revo-uninstaller-free/", "" },
        { "startallback", "StartAllBack", "Restaura barra de tarefas/menu clássico Win11.", AppCategory::Utilities, InstallMethod::OfficialPage, "https://www.startallback.com/", "" },
        { "unlocker", "Unlocker", "Libera arquivos travados por processos.", AppCategory::Utilities, InstallMethod::OfficialPage, "https://www.majorgeeks.com/files/details/unlocker.html", "" },
        { "vscode", "VS Code", "Editor de código oficial Microsoft.", AppCategory::Utilities, InstallMethod::DirectExe, "https://update.code.visualstudio.com/latest/win32-x64-user/stable", "/VERYSILENT /NORESTART /MERGETASKS=!runcode" },
        { "firemin", "Firemin", "Reduz consumo de RAM de navegadores.", AppCategory::Utilities, InstallMethod::OfficialPage, "https://www.rizonesoft.com/downloads/firemin/", "" },
        { "pbo_tuner", "PBO Tuner", "Ajuste de Curve Optimizer para Ryzen X3D.", AppCategory::Utilities, InstallMethod::OfficialPage, "https://github.com/PrimeO7/How-to-undervolt-AMD-RYZEN-5800X3D-Guide-with-PBO2-Tuner/releases", "" },

        // Drivers
        { "ddu", "DDU", "Display Driver Uninstaller (limpeza de GPU).", AppCategory::Drivers, InstallMethod::OfficialPage, "https://www.wagnardsoft.com/display-driver-uninstaller-ddu", "" },
        { "nvcleanstall", "NVCleanstall", "Instalador limpo de drivers NVIDIA.", AppCategory::Drivers, InstallMethod::OfficialPage, "https://www.techpowerup.com/nvcleanstall/", "" },
        { "radeon_slimmer", "Radeon Slimmer", "Instalador limpo de drivers AMD Radeon.", AppCategory::Drivers, InstallMethod::OfficialPage, "https://github.com/GSDragoon/RadeonSoftwareSlimmer/releases", "" },
        { "amd_chipset", "AMD Chipset", "Drivers oficiais de chipset AMD Ryzen.", AppCategory::Drivers, InstallMethod::OfficialPage, "https://www.amd.com/en/support/download/drivers.html", "" },
        { "amd_drivers", "AMD Drivers", "Drivers gráficos oficiais AMD Radeon.", AppCategory::Drivers, InstallMethod::OfficialPage, "https://www.amd.com/en/support/download/drivers.html", "" },
        { "nvidia_drivers", "NVIDIA Drivers", "Drivers gráficos oficiais NVIDIA GeForce.", AppCategory::Drivers, InstallMethod::OfficialPage, "https://www.nvidia.com/en-us/drivers/", "" },
        { "directx", "DirectX", "DirectX End-User Runtime oficial.", AppCategory::Drivers, InstallMethod::DirectExe, "https://download.microsoft.com/download/1/7/1/1718CCC4-6315-4D8E-9543-8E28A4E18C4C/dxwebsetup.exe", "/Q" },
        { "vcredist", "VC++ 2015-2022 Redist", "Visual C++ x64 + x86 + DirectX completo.", AppCategory::Drivers, InstallMethod::CustomRuntimes, "", "" },
        { "bt_driver", "Bluetooth Driver", "Central oficial de drivers Bluetooth Intel/Realtek.", AppCategory::Drivers, InstallMethod::OfficialPage, "https://www.intel.com/content/www/us/en/download-center/home.html", "" },
        { "net_driver", "Internet Driver", "Drivers Ethernet/Wi-Fi oficiais (Intel/Realtek).", AppCategory::Drivers, InstallMethod::OfficialPage, "https://www.realtek.com/Download/List?cate_id=584", "" },

        // Plataformas
        { "steam", "Steam", "Cliente oficial Valve Steam.", AppCategory::Platforms, InstallMethod::DirectExe, "https://cdn.akamai.steamstatic.com/client/installer/SteamSetup.exe", "/S" },
        { "epic", "Epic Games", "Epic Games Launcher oficial.", AppCategory::Platforms, InstallMethod::DirectMsi, "https://launcher-public-service-prod06.ol.epicgames.com/launcher/api/installer/download/EpicGamesLauncherInstaller.msi", "" },
        { "ea_app", "EA App", "Cliente oficial Electronic Arts.", AppCategory::Platforms, InstallMethod::DirectExe, "https://origin-a.akamaihd.net/EA-Desktop-Client-Download/installer-releases/EAappInstaller.exe", "/quiet" },
        { "faceit", "FACEIT", "Cliente competitivo e Anti-Cheat FACEIT.", AppCategory::Platforms, InstallMethod::OfficialPage, "https://www.faceit.com/en/client", "" },
        { "rockstar", "Rockstar Games", "Rockstar Games Launcher oficial.", AppCategory::Platforms, InstallMethod::OfficialPage, "https://socialclub.rockstargames.com/rockstar-games-launcher", "" },
        { "ubisoft", "Ubisoft Connect", "Cliente oficial Ubisoft Connect.", AppCategory::Platforms, InstallMethod::DirectExe, "https://ubistatic3-a.akamaihd.net/orbit/launcher_installer/UbisoftConnectInstaller.exe", "/S" },

        // Jogos
        { "valorant", "Valorant", "Instalador oficial Riot Games Valorant.", AppCategory::Games, InstallMethod::DirectExe, "https://valorant.secure.dyn.riotcdn.net/channels/public/x/installer/current/live.live.br.exe", "" },
        { "lol", "League of Legends", "Instalador oficial League of Legends.", AppCategory::Games, InstallMethod::OfficialPage, "https://www.leagueoflegends.com/pt-br/download/", "" },
        { "minecraft", "Minecraft", "Launcher oficial Minecraft Windows.", AppCategory::Games, InstallMethod::OfficialPage, "https://www.minecraft.net/download", "" },

        // Monitoramento & OC
        { "capframex", "CapFrameX", "Análise de FPS e 1%/0.1% lows.", AppCategory::Monitoring, InstallMethod::OfficialPage, "https://www.capframex.com/", "" },
        { "cpuz", "CPU-Z", "Informações detalhadas de CPU/RAM/BIOS.", AppCategory::Monitoring, InstallMethod::OfficialPage, "https://www.cpuid.com/softwares/cpu-z.html", "" },
        { "frameview", "FrameView", "Telemetria de latência e frame-time NVIDIA.", AppCategory::Monitoring, InstallMethod::OfficialPage, "https://www.nvidia.com/en-us/geforce/technologies/frameview/", "" },
        { "furmark", "FurMark", "Teste de estresse térmico para GPU.", AppCategory::Monitoring, InstallMethod::OfficialPage, "https://geeks3d.com/furmark/", "" },
        { "gpuz", "GPU-Z", "Telemetria e sensores detalhados da GPU.", AppCategory::Monitoring, InstallMethod::OfficialPage, "https://www.techpowerup.com/gpuz/", "" },
        { "hwinfo", "HWiNFO", "Sensores completos de temperatura e clocks.", AppCategory::Monitoring, InstallMethod::OfficialPage, "https://www.hwinfo.com/download/", "" },
        { "hwmonitor", "HWMonitor", "Monitor leve de voltagens e temperaturas.", AppCategory::Monitoring, InstallMethod::OfficialPage, "https://www.cpuid.com/softwares/hwmonitor.html", "" },
        { "latencymon", "LatencyMon", "Análise de latência DPC e drivers.", AppCategory::Monitoring, InstallMethod::OfficialPage, "https://www.resplendence.com/latencymon", "" },
        { "afterburner", "MSI Afterburner", "Overclock, fan curve e overlay RTSS.", AppCategory::Monitoring, InstallMethod::OfficialPage, "https://www.msi.com/Landing/afterburner/graphics-cards", "" },
        { "ocat", "OCAT", "Open Capture and Analytics Tool (AMD).", AppCategory::Monitoring, InstallMethod::OfficialPage, "https://github.com/GPUOpen-Tools/OCAT/releases", "" },
        { "occt", "OCCT", "Teste de estabilidade CPU, RAM e GPU.", AppCategory::Monitoring, InstallMethod::OfficialPage, "https://www.ocbase.com/download", "" },
        { "prime95", "Prime95", "Estresse extremo de estabilidade de CPU.", AppCategory::Monitoring, InstallMethod::OfficialPage, "https://www.mersenne.org/download/", "" },
        { "testmem5", "TestMem5", "Teste de estabilidade de memória RAM.", AppCategory::Monitoring, InstallMethod::OfficialPage, "https://github.com/CoolCmd/TestMem5/releases", "" },
        { "zentimings", "ZenTimings", "Timings e voltagens DDR4/DDR5 AMD Ryzen.", AppCategory::Monitoring, InstallMethod::OfficialPage, "https://zentimings.com/", "" },

        // Web
        { "brave", "Brave", "Navegador rápido com bloqueador + sem popup padrão.", AppCategory::Web, InstallMethod::CustomBrave, "https://laptop-updates.brave.com/latest/winx64", "/silent /install" },
        { "chrome", "Google Chrome", "Google Chrome Enterprise Standalone x64.", AppCategory::Web, InstallMethod::DirectMsi, "https://dl.google.com/dl/chrome/install/googlechromestandaloneenterprise64.msi", "" },
        { "firefox", "Firefox", "Mozilla Firefox oficial x64.", AppCategory::Web, InstallMethod::DirectExe, "https://download.mozilla.org/?product=firefox-latest-ssl&os=win64&lang=en-US", "/S" },
        { "discord", "Discord", "Instalação limpa sem erro Squirrel (explorer.exe).", AppCategory::Web, InstallMethod::CustomDiscord, "https://discord.com/api/downloads/distributions/app/installers/latest?channel=stable&platform=win&arch=x64", "" },
        { "teamspeak", "TeamSpeak", "Voz leve de baixa latência para jogos.", AppCategory::Web, InstallMethod::OfficialPage, "https://www.teamspeak.com/en/downloads/", "" },

        // Mídia
        { "obs", "OBS Studio", "Gravação e streaming de alta performance.", AppCategory::Media, InstallMethod::OfficialPage, "https://obsproject.com/download", "" },
        { "qbittorrent", "qBittorrent", "Cliente torrent leve e open-source.", AppCategory::Media, InstallMethod::OfficialPage, "https://www.qbittorrent.org/download", "" },
        { "spotify", "Spotify", "Streaming de música oficial.", AppCategory::Media, InstallMethod::DirectExe, "https://download.scdn.co/SpotifySetup.exe", "" },
        { "vlc", "VLC Player", "Reprodutor universal de vídeo e áudio.", AppCategory::Media, InstallMethod::OfficialPage, "https://www.videolan.org/vlc/", "" },

        // Periféricos
        { "ghub", "Logitech G HUB", "Software oficial para mouses/teclados Logitech.", AppCategory::Peripherals, InstallMethod::DirectExe, "https://download01.logi.com/web/ftp/pub/techsupport/gaming/lghub_installer.exe", "--silent" },
    };
}

InstallerEngine::~InstallerEngine() {
    if (m_worker.joinable()) m_worker.join();
}

void InstallerEngine::SetAction(const std::string& txt) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_currentAction = txt;
}

std::string InstallerEngine::GetCurrentAction() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_currentAction;
}

void InstallerEngine::ClearSelection() {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto& a : m_apps) a.selected = false;
}

int InstallerEngine::CountSelected() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    int n = 0;
    for (const auto& a : m_apps) if (a.selected) n++;
    return n;
}

void InstallerEngine::InstallSingle(const std::string& id) {
    StartBatch({ id });
}

void InstallerEngine::InstallSelected() {
    std::vector<std::string> ids;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        for (const auto& a : m_apps) if (a.selected) ids.push_back(a.id);
    }
    if (!ids.empty()) StartBatch(ids);
}

void InstallerEngine::StartBatch(const std::vector<std::string>& ids) {
    if (m_busy.exchange(true)) return;
    if (m_worker.joinable()) m_worker.join();

    m_progress.store(0.0f);
    m_worker = std::thread([this, ids]() {
        for (size_t i = 0; i < ids.size(); i++) {
            InstallerApp copy;
            {
                std::lock_guard<std::mutex> lock(m_mutex);
                for (auto& a : m_apps) {
                    if (a.id == ids[i]) {
                        a.status = "Em andamento...";
                        copy = a;
                        break;
                    }
                }
            }
            if (copy.id.empty()) continue;

            SetAction("Instalando " + copy.name + " (" + std::to_string(i + 1) + "/" + std::to_string(ids.size()) + ")");
            bool ok = ExecuteInstall(copy);
            {
                std::lock_guard<std::mutex> lock(m_mutex);
                for (auto& a : m_apps) {
                    if (a.id == ids[i]) {
                        a.status = (copy.method == InstallMethod::OfficialPage) ? "Página aberta" : (ok ? "Instalado" : "Erro");
                        if (ok) a.selected = false;
                        break;
                    }
                }
            }
            m_progress.store((float)(i + 1) / (float)ids.size());
        }
        SetAction("Fila concluída.");
        m_busy.store(false);
    });
}

bool InstallerEngine::ExecuteInstall(InstallerApp& app) {
    if (app.method == InstallMethod::OfficialPage) {
        OpenUrl(app.url);
        return true;
    }

    std::string dlDir = GetTempDownloadDir();
    auto dlProgress = [this](uint64_t done, uint64_t total) {
        if (total > 0) m_progress.store((float)done / (float)total);
    };

    if (app.method == InstallMethod::CustomRuntimes) {
        bool okAll = true;
        std::string f64 = dlDir + "\\vc_redist.x64.exe";
        if (DownloadFile("https://aka.ms/vs/17/release/vc_redist.x64.exe", f64, dlProgress)) {
            auto r = RunHiddenProcess(Utf8ToWide(f64), L"/install /quiet /norestart", 300000);
            okAll = okAll && r.started;
            std::error_code ec; fs::remove(Utf8ToWide(f64), ec);
        } else okAll = false;

        std::string f86 = dlDir + "\\vc_redist.x86.exe";
        if (DownloadFile("https://aka.ms/vs/17/release/vc_redist.x86.exe", f86, dlProgress)) {
            auto r = RunHiddenProcess(Utf8ToWide(f86), L"/install /quiet /norestart", 300000);
            okAll = okAll && r.started;
            std::error_code ec; fs::remove(Utf8ToWide(f86), ec);
        } else okAll = false;

        std::string fdx = dlDir + "\\dxwebsetup.exe";
        if (DownloadFile("https://download.microsoft.com/download/1/7/1/1718CCC4-6315-4D8E-9543-8E28A4E18C4C/dxwebsetup.exe", fdx, dlProgress)) {
            RunHiddenProcess(Utf8ToWide(fdx), L"/Q", 300000);
            std::error_code ec; fs::remove(Utf8ToWide(fdx), ec);
        }
        return okAll;
    }

    if (app.method == InstallMethod::CustomDiscord) {
        // 1. Kill Discord processes & clean SquirrelTemp to prevent InconsistentInstallerState
        RunPowerShellHidden(
            "Get-Process -Name 'Discord','DiscordSetup','Update' -ErrorAction SilentlyContinue | "
            "Where-Object { $_.Name -like 'Discord*' -or $_.Path -like '*\\Discord\\*' } | Stop-Process -Force -ErrorAction SilentlyContinue; "
            "$st = Join-Path $env:LOCALAPPDATA 'Discord\\SquirrelTemp'; "
            "if (Test-Path $st) { Remove-Item $st -Recurse -Force -ErrorAction SilentlyContinue }",
            20000);

        // 2. Download DiscordSetup.exe
        std::string setup = dlDir + "\\DiscordSetup.exe";
        if (!DownloadFile(app.url, setup, dlProgress)) return false;

        // 3. Launch unelevated via explorer.exe
        return LaunchUnelevatedViaExplorer(Utf8ToWide(setup));
    }

    if (app.method == InstallMethod::Custom7Zip) {
        std::string setup = dlDir + "\\7z2409-x64.exe";
        if (!DownloadFile(app.url, setup, dlProgress)) {
            if (!DownloadFile("https://github.com/ip7z/7zip/releases/download/24.09/7z2409-x64.exe", setup, dlProgress))
                return false;
        }
        auto pr = RunHiddenProcess(Utf8ToWide(setup), L"/S", 120000);
        std::error_code ec; fs::remove(Utf8ToWide(setup), ec);

        // Apply clean 7-Zip configuration & archive associations
        RegWriteDword(HKEY_CURRENT_USER, L"SOFTWARE\\7-Zip\\Options", L"CascadedMenu", 1);
        RegWriteDword(HKEY_CURRENT_USER, L"SOFTWARE\\7-Zip\\Options", L"MenuIcons", 1);
        RegWriteDword(HKEY_CURRENT_USER, L"SOFTWARE\\7-Zip\\Options", L"ContextMenu", 33287);
        RegWriteDword(HKEY_CURRENT_USER, L"SOFTWARE\\7-Zip\\FM", L"ShowDots", 1);
        RegWriteDword(HKEY_CURRENT_USER, L"SOFTWARE\\7-Zip\\FM", L"ShowRealFileIcons", 1);

        const wchar_t* exts[] = { L"7z", L"zip", L"rar", L"tar", L"gz", L"bz2", L"xz", L"iso", L"cab" };
        for (const wchar_t* ext : exts) {
            std::wstring extKey = std::wstring(L"SOFTWARE\\Classes\\.") + ext;
            std::wstring progId = std::wstring(L"7-Zip.") + ext;
            std::wstring clsKey = L"SOFTWARE\\Classes\\" + progId;
            RegWriteString(HKEY_LOCAL_MACHINE, extKey.c_str(), L"", WideToUtf8(progId));
            RegWriteString(HKEY_LOCAL_MACHINE, (clsKey + L"\\DefaultIcon").c_str(), L"", "\"C:\\Program Files\\7-Zip\\7z.dll\",0");
            RegWriteString(HKEY_LOCAL_MACHINE, (clsKey + L"\\shell\\open\\command").c_str(), L"", "\"C:\\Program Files\\7-Zip\\7zFM.exe\" \"%1\"");
        }
        return pr.started && pr.exitCode == 0;
    }

    if (app.method == InstallMethod::CustomBrave) {
        std::string setup = dlDir + "\\BraveBrowserSetup.exe";
        if (!DownloadFile(app.url, setup, dlProgress)) return false;
        auto pr = RunHiddenProcess(Utf8ToWide(setup), L"/silent /install", 300000);
        std::error_code ec; fs::remove(Utf8ToWide(setup), ec);
        // Disable default-browser nag dialog on every launch
        RegWriteDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\BraveSoftware\\Brave", L"DefaultBrowserSettingEnabled", 0);
        return pr.started && pr.exitCode == 0;
    }

    if (app.method == InstallMethod::DirectZip) {
        std::string zipPath = dlDir + "\\" + app.id + ".zip";
        if (!DownloadFile(app.url, zipPath, dlProgress)) return false;
        std::string dest = GetAppDataDir() + "\\tools\\" + app.id;
        EnsureDir(dest);
        RunPowerShellHidden("Expand-Archive -Path '" + zipPath + "' -DestinationPath '" + dest + "' -Force", 60000);
        std::error_code ec; fs::remove(Utf8ToWide(zipPath), ec);
        OpenFolder(dest);
        return true;
    }

    if (app.method == InstallMethod::DirectMsi) {
        std::string msiPath = dlDir + "\\" + app.id + ".msi";
        if (!DownloadFile(app.url, msiPath, dlProgress)) return false;
        std::wstring args = L"/i \"" + Utf8ToWide(msiPath) + L"\" /qn /norestart";
        auto pr = RunHiddenProcess(L"msiexec.exe", args, 300000);
        std::error_code ec; fs::remove(Utf8ToWide(msiPath), ec);
        return pr.started && pr.exitCode == 0;
    }

    // DirectExe
    std::string exePath = dlDir + "\\" + app.id + "_setup.exe";
    if (!DownloadFile(app.url, exePath, dlProgress)) return false;
    ProcessResult pr = RunHiddenProcess(Utf8ToWide(exePath), Utf8ToWide(app.silentArgs), 300000);
    std::error_code ec; fs::remove(Utf8ToWide(exePath), ec);
    return pr.started;
}

} // namespace slick
