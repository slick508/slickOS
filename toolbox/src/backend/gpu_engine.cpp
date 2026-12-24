#include "backend/gpu_engine.h"
#include "core/win_utils.h"
#include <nlohmann/json.hpp>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace slick {

static const wchar_t* kDisplayClassRoot = L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}";

GpuEngine::GpuEngine(const HardwareInfo& hw) : m_hw(hw) {
    RefreshState();
}

GpuEngine::~GpuEngine() {
    if (m_worker.joinable()) m_worker.join();
}

const char* GpuEngine::ProfileName(GpuProfile p) {
    switch (p) {
        case GpuProfile::Basico:      return "Básico";
        case GpuProfile::Casual:      return "Casual";
        case GpuProfile::Competitivo: return "Competitivo";
        case GpuProfile::FPS:         return "FPS";
        case GpuProfile::FPS2:        return "FPS 2.0";
        case GpuProfile::Latencia:    return "Latência";
        case GpuProfile::Avancado:    return "Avançado";
    }
    return "Competitivo";
}

const char* GpuEngine::ProfileDesc(GpuProfile p) {
    switch (p) {
        case GpuProfile::Basico:      return "Padrões seguros do driver com estabilidade máxima.";
        case GpuProfile::Casual:      return "HAGS ativo e otimizações de janela sem forçar clocks.";
        case GpuProfile::Competitivo: return "Baixa latência, HAGS ON, GameDVR OFF e VRR/G-SYNC preservados.";
        case GpuProfile::FPS:         return "Prioridade alta de GPU e cache de shaders otimizado.";
        case GpuProfile::FPS2:        return "Tuning estendido de fila de quadros e scheduling gráfico.";
        case GpuProfile::Latencia:    return "Foco total em input lag mínimo e energia estável.";
        case GpuProfile::Avancado:    return "Combina FPS 2.0 + Latência + desativa economia dinâmica.";
    }
    return "";
}

std::vector<std::wstring> GpuEngine::FindDisplayClassKeys() {
    std::vector<std::wstring> out;
    HKEY root = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, kDisplayClassRoot, 0, KEY_READ | KEY_WOW64_64KEY, &root) != ERROR_SUCCESS)
        return out;
    wchar_t sub[64]{};
    for (DWORD i = 0; ; i++) {
        DWORD sz = 64;
        if (RegEnumKeyExW(root, i, sub, &sz, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
        if (sz == 4 && iswdigit(sub[0]) && iswdigit(sub[1]) && iswdigit(sub[2]) && iswdigit(sub[3])) {
            std::wstring full = std::wstring(kDisplayClassRoot) + L"\\" + sub;
            std::string desc;
            if (RegReadString(HKEY_LOCAL_MACHINE, full.c_str(), L"DriverDesc", desc) && !desc.empty()) {
                out.push_back(full);
            }
        }
    }
    RegCloseKey(root);
    return out;
}

void GpuEngine::RefreshState() {
    for (const auto& k : FindDisplayClassKeys()) {
        DWORD d = 0;
        if (m_hw.gpuVendor == GpuVendor::Nvidia) {
            if (RegReadDword(HKEY_LOCAL_MACHINE, k.c_str(), L"DisableDynamicPstate", d) && d == 1)
                m_powerSavingsOff = true;
            if (RegReadDword(HKEY_LOCAL_MACHINE, k.c_str(), L"RMHdcpKeyglobZero", d) && d == 1)
                m_powerGatingOff = true;
        } else if (m_hw.gpuVendor == GpuVendor::Amd) {
            if (RegReadDword(HKEY_LOCAL_MACHINE, k.c_str(), L"EnableUlps", d) && d == 0)
                m_powerSavingsOff = true;
            if (RegReadDword(HKEY_LOCAL_MACHINE, k.c_str(), L"PP_ThermalAutoThrottlingEnable", d) && d == 0)
                m_powerGatingOff = true;
        }
    }
    std::string cfg = GetAppDataDir() + "\\gpu-profile.json";
    std::ifstream ifs(Utf8ToWide(cfg));
    if (ifs) {
        try {
            nlohmann::json j;
            ifs >> j;
            int idx = j.value("profile", (int)GpuProfile::Competitivo);
            if (idx >= 0 && idx <= 6) m_profile = static_cast<GpuProfile>(idx);
        } catch (...) {}
    }
}

void GpuEngine::SetPowerSavingsDisabled(bool disabled) {
    m_powerSavingsOff = disabled;
    for (const auto& k : FindDisplayClassKeys()) {
        if (m_hw.gpuVendor == GpuVendor::Nvidia) {
            if (disabled) {
                RegWriteDword(HKEY_LOCAL_MACHINE, k.c_str(), L"DisableDynamicPstate", 1);
            } else {
                RegDeleteValueKey(HKEY_LOCAL_MACHINE, k.c_str(), L"DisableDynamicPstate");
            }
        } else if (m_hw.gpuVendor == GpuVendor::Amd) {
            RegWriteDword(HKEY_LOCAL_MACHINE, k.c_str(), L"EnableUlps", disabled ? 0 : 1);
            RegWriteDword(HKEY_LOCAL_MACHINE, k.c_str(), L"EnableUlps_NA", disabled ? 0 : 1);
        }
    }
}

void GpuEngine::SetPowerGatingDisabled(bool disabled) {
    m_powerGatingOff = disabled;
    for (const auto& k : FindDisplayClassKeys()) {
        if (m_hw.gpuVendor == GpuVendor::Nvidia) {
            if (disabled) {
                RegWriteDword(HKEY_LOCAL_MACHINE, k.c_str(), L"RMHdcpKeyglobZero", 1);
            } else {
                RegDeleteValueKey(HKEY_LOCAL_MACHINE, k.c_str(), L"RMHdcpKeyglobZero");
            }
        } else if (m_hw.gpuVendor == GpuVendor::Amd) {
            RegWriteDword(HKEY_LOCAL_MACHINE, k.c_str(), L"PP_SclkDeepSleepDisable", disabled ? 1 : 0);
            RegWriteDword(HKEY_LOCAL_MACHINE, k.c_str(), L"PP_ThermalAutoThrottlingEnable", disabled ? 0 : 1);
        }
    }
}

bool GpuEngine::ApplyProfile(GpuProfile p) {
    m_profile = p;

    // Safe universal DirectX / GraphicsDrivers settings (NEVER hardcodes PCI ID or disables G-SYNC/VRR)
    RegWriteDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers", L"HwSchMode", (p == GpuProfile::Basico) ? 1 : 2);
    RegWriteDword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\GameDVR", L"AppCaptureEnabled", 0);
    RegWriteDword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\GameDVR", L"HistoricalCaptureEnabled", 0);

    if (p == GpuProfile::Basico) {
        RegDeleteValueKey(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\DirectX\\UserGpuPreferences", L"DirectXUserGlobalSettings");
        SetPowerSavingsDisabled(false);
        SetPowerGatingDisabled(false);
    } else {
        // Win11 Optimizations for Windowed Games
        RegWriteString(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\DirectX\\UserGpuPreferences", L"DirectXUserGlobalSettings", "SwapEffectUpgradeEnable=1;");
        RegWriteDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile\\Tasks\\Games", L"GPU Priority", 8);
        RegWriteDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile\\Tasks\\Games", L"Priority", (p >= GpuProfile::Competitivo) ? 6 : 2);
        RegWriteString(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile\\Tasks\\Games", L"Scheduling Category", "High");

        if (p == GpuProfile::FPS || p == GpuProfile::FPS2 || p == GpuProfile::Avancado) {
            RegWriteDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers\\Scheduler", L"EnablePreemption", (p == GpuProfile::Avancado) ? 0 : 1);
        }
        if (p == GpuProfile::Latencia || p == GpuProfile::Avancado) {
            SetPowerSavingsDisabled(true);
            SetPowerGatingDisabled(p == GpuProfile::Avancado);
        }
        // Vendor-safe tweaks
        if (m_hw.gpuVendor == GpuVendor::Nvidia) {
            RegWriteDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\nvlddmkm\\Global\\NVTweak", L"DisplayPowerSaving", 0);
        } else if (m_hw.gpuVendor == GpuVendor::Amd) {
            for (const auto& k : FindDisplayClassKeys()) {
                RegWriteDword(HKEY_LOCAL_MACHINE, k.c_str(), L"KMD_EnableComputePreemption", 0);
                RegWriteDword(HKEY_LOCAL_MACHINE, k.c_str(), L"DisableDMACopy", (p == GpuProfile::FPS2 || p == GpuProfile::Avancado) ? 1 : 0);
            }
        }
    }

    // Persist selected profile
    std::string cfg = GetAppDataDir() + "\\gpu-profile.json";
    nlohmann::json j;
    j["profile"] = (int)p;
    j["name"] = ProfileName(p);
    std::ofstream ofs(Utf8ToWide(cfg), std::ios::trunc);
    if (ofs) ofs << j.dump(2);
    return true;
}

void GpuEngine::AppendLog(const std::string& line) {
    std::lock_guard<std::mutex> lock(m_logMutex);
    m_debloatLog += "[" + CurrentTimestamp() + "] " + line + "\n";
}

std::string GpuEngine::GetDebloatLog() const {
    std::lock_guard<std::mutex> lock(m_logMutex);
    return m_debloatLog;
}

void GpuEngine::StartNvidiaDebloat(const NvidiaDebloatOptions& opts) {
    if (m_debloatBusy.exchange(true)) return;
    if (m_worker.joinable()) m_worker.join();
    {
        std::lock_guard<std::mutex> lock(m_logMutex);
        m_debloatLog.clear();
    }

    m_worker = std::thread([this, opts]() {
        AppendLog("Iniciando Auto NVIDIA Debloat (" + std::string(opts.advancedMode ? "Avançado" : "Seguro") + ")");
        AppendLog("GPU detectada: " + m_hw.gpuName + " (" + (m_hw.isLaptop ? "Notebook" : "Desktop") + ")");

        std::string installer = opts.localInstallerPath;
        if (!opts.useLocalFile) {
            AppendLog("Abrindo página oficial de drivers NVIDIA para baixar a versão mais recente...");
            OpenUrl("https://www.nvidia.com/en-us/drivers/");
            AppendLog("Baixe o instalador oficial (.exe) e selecione 'Já tenho o instalador' para extrair e aplicar o debloat automático.");
            m_debloatBusy.store(false);
            return;
        }

        if (installer.empty() || !FileExists(installer)) {
            AppendLog("ERRO: Instalador NVIDIA não encontrado.");
            m_debloatBusy.store(false);
            return;
        }

        std::string szExe = "C:\\Program Files\\7-Zip\\7z.exe";
        if (!FileExists(szExe)) {
            AppendLog("ERRO: 7-Zip não encontrado em C:\\Program Files\\7-Zip\\7z.exe.");
            AppendLog("Instale o 7-Zip na aba Instaladores para extrair o pacote NVIDIA.");
            m_debloatBusy.store(false);
            return;
        }

        std::string extractDir = GetTempDownloadDir() + "\\nv-debloat";
        std::error_code ec;
        fs::remove_all(Utf8ToWide(extractDir), ec);
        fs::create_directories(Utf8ToWide(extractDir), ec);

        AppendLog("Extraindo instalador com 7-Zip (pode levar 30-90s)...");
        std::wstring exArgs = L"x \"" + Utf8ToWide(installer) + L"\" -o\"" + Utf8ToWide(extractDir) + L"\" -y";
        ProcessResult pr = RunHiddenProcess(Utf8ToWide(szExe), exArgs, 300000);
        if (!pr.started || pr.exitCode != 0) {
            AppendLog("ERRO: Falha na extração (código " + std::to_string(pr.exitCode) + ").");
            m_debloatBusy.store(false);
            return;
        }

        // Remove selected optional bloat folders cleanly
        std::vector<std::string> stripFolders = { "NvTelemetry", "FrameViewSDK", "PPC", "NvContainer", "NvCamera" };
        if (opts.removeGfe) {
            stripFolders.push_back("GFExperience");
            stripFolders.push_back("GFExperience.NvStreamSrv");
            stripFolders.push_back("NvApp");
            stripFolders.push_back("ShadowPlay");
            stripFolders.push_back("Update.Core");
        }
        if (opts.removePhysx) stripFolders.push_back("PhysX");
        if (opts.removeHdAudio) stripFolders.push_back("HDAudio");
        if (opts.advancedMode) {
            stripFolders.push_back("Display.Optimus");
            stripFolders.push_back("Display.Update");
            stripFolders.push_back("NVI2\\presentations");
            stripFolders.push_back("MSVCRT");
            stripFolders.push_back("NvBackend");
        }

        int removed = 0;
        for (const auto& folder : stripFolders) {
            std::wstring p = Utf8ToWide(extractDir + "\\" + folder);
            if (fs::exists(p, ec)) {
                fs::remove_all(p, ec);
                AppendLog("Removido componente: " + folder);
                removed++;
            }
        }
        AppendLog("Total de componentes removidos: " + std::to_string(removed));

        std::string setupExe = extractDir + "\\setup.exe";
        if (FileExists(setupExe)) {
            AppendLog("Iniciando setup.exe limpo do driver NVIDIA...");
            LaunchUnelevatedViaExplorer(Utf8ToWide(setupExe));
            AppendLog("Concluído! Siga a instalação limpa na janela do driver NVIDIA.");
        } else {
            AppendLog("ERRO: setup.exe não encontrado após extração.");
        }

        m_debloatBusy.store(false);
    });
}

} // namespace slick
