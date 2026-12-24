#include "backend/bios_engine.h"
#include "core/win_utils.h"
#include <shellapi.h>
#include <fstream>
#include <sstream>

namespace slick {

BiosEngine::BiosEngine(const HardwareInfo& hw) : m_hw(hw) {
    m_biosDir = GetBiosDir();
    m_configPath = m_biosDir + "\\bios-config.txt";
    Log("Módulo BIOS pronto. Pasta: " + m_biosDir);
    std::string sce = FindScewin();
    if (!sce.empty()) Log("SCEWIN detectado: " + sce);
    else Log("SCEWIN_64.exe não encontrado na pasta BIOS (opcional para Exportar/Importar NVRAM).");
}

BiosEngine::~BiosEngine() {
    if (m_worker.joinable()) m_worker.join();
}

void BiosEngine::Log(const std::string& msg) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_logs += "[" + CurrentTimestamp() + "] " + msg + "\n";
}

std::string BiosEngine::GetLogs() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_logs;
}

std::string BiosEngine::FindScewin() const {
    std::string p1 = m_biosDir + "\\SCEWIN_64.exe";
    if (FileExists(p1)) return p1;
    std::string p2 = m_biosDir + "\\SCEWIN\\SCEWIN_64.exe";
    if (FileExists(p2)) return p2;
    return "";
}

void BiosEngine::ExportConfig() {
    if (m_busy.exchange(true)) return;
    if (m_worker.joinable()) m_worker.join();
    m_worker = std::thread([this]() {
        std::string sce = FindScewin();
        if (sce.empty()) {
            Log("AVISO: Coloque o SCEWIN_64.exe em " + m_biosDir + " para exportar NVRAM real.");
            // Save hardware BIOS summary snapshot
            std::string summary = m_biosDir + "\\hardware-bios-summary.txt";
            std::ofstream ofs(Utf8ToWide(summary), std::ios::trunc);
            if (ofs) {
                ofs << "CPU: " << m_hw.cpuName << "\n"
                    << "Cores/Threads: " << m_hw.physicalCores << "C / " << m_hw.logicalThreads << "T\n"
                    << "Base Clock: " << m_hw.baseClockMHz << " MHz\n"
                    << "RAM: " << m_hw.ramTotalGB << " GB @ " << m_hw.ramSpeedMHz << " MHz\n"
                    << "Motherboard: " << m_hw.moboVendor << " " << m_hw.moboProduct << "\n"
                    << "BIOS: " << m_hw.biosVendor << " " << m_hw.biosVersion << " (" << m_hw.biosDate << ")\n";
                Log("Resumo de hardware salvo em: " + summary);
            }
        } else {
            Log("Exportando configuração BIOS via SCEWIN...");
            std::wstring args = L"/o /s \"" + Utf8ToWide(m_configPath) + L"\"";
            ProcessResult r = RunHiddenProcess(Utf8ToWide(sce), args, 60000, true);
            if (r.started && r.exitCode == 0) Log("Exportação concluída: " + m_configPath);
            else Log("ERRO: SCEWIN retornou código " + std::to_string(r.exitCode));
        }
        m_busy.store(false);
    });
}

void BiosEngine::ViewConfig() {
    if (FileExists(m_configPath)) {
        ShellExecuteW(nullptr, L"open", L"notepad.exe", (L"\"" + Utf8ToWide(m_configPath) + L"\"").c_str(), nullptr, SW_SHOWNORMAL);
        Log("Abrindo " + m_configPath);
    } else {
        std::string summary = m_biosDir + "\\hardware-bios-summary.txt";
        if (FileExists(summary)) {
            ShellExecuteW(nullptr, L"open", L"notepad.exe", (L"\"" + Utf8ToWide(summary) + L"\"").c_str(), nullptr, SW_SHOWNORMAL);
            Log("Abrindo resumo de hardware.");
        } else {
            Log("Nenhum arquivo de configuração encontrado. Clique em 'Exportar' primeiro.");
        }
    }
}

void BiosEngine::OpenBiosFolder() {
    OpenFolder(m_biosDir);
    Log("Pasta aberta: " + m_biosDir);
}

void BiosEngine::AutoConfig() {
    Log("Checklist recomendado para jogos competitivos na BIOS (" + m_hw.moboProduct + "):");
    Log("  • Ativar XMP / EXPO na memória RAM (" + std::to_string(m_hw.ramSpeedMHz) + " MHz atual)");
    Log("  • Ativar Resizable BAR / Above 4G Decoding");
    Log("  • Manter TPM 2.0 e Secure Boot ON para FACEIT AC / Vanguard");
    Log("  • Desativar Spread Spectrum / Fast Boot (opcional)");
}

void BiosEngine::ImportConfig(const std::string& filePath) {
    if (filePath.empty()) return;
    std::string sce = FindScewin();
    if (sce.empty()) {
        Log("ERRO: SCEWIN_64.exe não encontrado em " + m_biosDir + ". Impossível importar NVRAM.");
        return;
    }
    if (m_busy.exchange(true)) return;
    if (m_worker.joinable()) m_worker.join();
    m_worker = std::thread([this, sce, filePath]() {
        Log("Importando configuração: " + filePath);
        std::wstring args = L"/i /s \"" + Utf8ToWide(filePath) + L"\"";
        ProcessResult r = RunHiddenProcess(Utf8ToWide(sce), args, 60000, true);
        if (r.started && r.exitCode == 0) Log("Importação concluída! Reinicie o PC para aplicar.");
        else Log("ERRO: SCEWIN retornou código " + std::to_string(r.exitCode));
        m_busy.store(false);
    });
}

void BiosEngine::RebootToBios() {
    Log("Reiniciando para o firmware UEFI/BIOS...");
    RunHiddenProcess(L"shutdown.exe", L"/r /fw /t 0", 10000);
}

} // namespace slick
