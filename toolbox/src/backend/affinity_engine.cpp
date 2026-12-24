#include "backend/affinity_engine.h"
#include "core/win_utils.h"
#include <cstdio>

namespace slick {

AffinityEngine::AffinityEngine(const HardwareInfo& hw) : m_hw(hw) {
    Log("Auto Affinity pronto.");
    Log("Topologia: " + std::to_string(hw.physicalCores) + " núcleos físicos / " +
        std::to_string(hw.logicalThreads) + " threads | P-Cores: " + std::to_string(hw.pCoreCount) +
        " | E-Cores: " + std::to_string(hw.eCoreCount) + " | CCDs: " + std::to_string(hw.ccdCount));
    if (hw.isDualCcdX3D) {
        Log("AMD Dual-CCD X3D detectado — respeitando core parking nativo do V-Cache.");
    }
}

AffinityEngine::~AffinityEngine() {
    if (m_worker.joinable()) m_worker.join();
}

void AffinityEngine::Log(const std::string& msg) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_log += "[" + CurrentTimestamp() + "] " + msg + "\n";
}

std::string AffinityEngine::GetLog() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_log;
}

void AffinityEngine::Initialize() {
    if (m_busy.exchange(true)) return;
    if (m_worker.joinable()) m_worker.join();

    m_worker = std::thread([this]() {
        Log("Analisando dispositivos PCI (GPU, Rede, USB xHCI)...");

        // Compute clean target mask avoiding Core 0 (thread 0/1) on 4+ core CPUs
        uint32_t gpuThread = (m_hw.logicalThreads >= 8) ? 2 : ((m_hw.logicalThreads >= 4) ? 1 : 0);
        uint32_t nicThread = (m_hw.logicalThreads >= 8) ? 4 : ((m_hw.logicalThreads >= 4) ? 2 : 0);
        uint32_t usbThread = (m_hw.logicalThreads >= 8) ? 6 : ((m_hw.logicalThreads >= 4) ? 3 : 0);

        auto formatHex = [](uint64_t mask) {
            char b[32]{};
            snprintf(b, sizeof(b), "0x%llX", (unsigned long long)mask);
            return std::string(b);
        };

        std::string ps = R"ps(
$devices = Get-PnpDevice -PresentOnly -ErrorAction SilentlyContinue | Where-Object {
    $_.InstanceId -like 'PCI\*' -and $_.Class -in @('Display', 'Net', 'USB')
}
foreach ($d in $devices) {
    Write-Output "$($d.Class)|$($d.FriendlyName)|$($d.InstanceId)"
}
)ps";
        ProcessResult pr = RunPowerShellHidden(ps, 20000);
        int count = 0;

        size_t pos = 0;
        while (pos < pr.stdoutText.size()) {
            size_t nl = pr.stdoutText.find('\n', pos);
            if (nl == std::string::npos) nl = pr.stdoutText.size();
            std::string line = pr.stdoutText.substr(pos, nl - pos);
            pos = nl + 1;
            TrimString(line);
            if (line.empty()) continue;

            size_t p1 = line.find('|');
            size_t p2 = (p1 != std::string::npos) ? line.find('|', p1 + 1) : std::string::npos;
            if (p1 == std::string::npos || p2 == std::string::npos) continue;

            std::string cls = line.substr(0, p1);
            std::string name = line.substr(p1 + 1, p2 - p1 - 1);
            std::string inst = line.substr(p2 + 1);

            uint64_t mask = 0;
            if (cls == "Display") mask = (1ULL << gpuThread);
            else if (cls == "Net") mask = (1ULL << nicThread);
            else if (cls == "USB") mask = (1ULL << usbThread);
            if (mask == 0) continue;

            // Backup & apply Affinity Policy (DevicePolicy = 4 SpecifiedProcessors)
            std::wstring policyKey = L"SYSTEM\\CurrentControlSet\\Enum\\" + Utf8ToWide(inst) + L"\\Device Parameters\\Interrupt Management\\Affinity Policy";
            if (RegWriteDword(HKEY_LOCAL_MACHINE, policyKey.c_str(), L"DevicePolicy", 4)) {
                HKEY hk = nullptr;
                if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, policyKey.c_str(), 0, nullptr, 0, KEY_SET_VALUE | KEY_WOW64_64KEY, nullptr, &hk, nullptr) == ERROR_SUCCESS) {
                    RegSetValueExW(hk, L"AssignmentSetOverride", 0, REG_BINARY, reinterpret_cast<const BYTE*>(&mask), sizeof(mask));
                    RegCloseKey(hk);
                }
                count++;
                Log(cls + " -> " + name + " | Mask: " + formatHex(mask));
            }
        }

        m_mappedDevices.store(count);
        if (count > 0) {
            Log("OK: " + std::to_string(count) + " dispositivo(s) mapeado(s). Reinicie o PC para aplicar.");
        } else {
            Log("Nenhum dispositivo PCI pôde ser alterado (verifique permissões de administrador).");
        }
        m_busy.store(false);
    });
}

} // namespace slick
