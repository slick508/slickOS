#pragma once
#include "core/hw_info.h"
#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace slick {

enum class GpuProfile {
    Basico = 0,
    Casual,
    Competitivo,
    FPS,
    FPS2,
    Latencia,
    Avancado
};

struct NvidiaDebloatOptions {
    bool advancedMode = false;   // false = Seguro, true = Avançado
    bool useLocalFile = false;   // false = Baixar mais recente, true = Já tenho o instalador
    std::string localInstallerPath;
    bool removeGfe = true;       // DLSS/GFE / GeForce Experience / Telemetry
    bool removePhysx = false;
    bool removeHdAudio = true;
};

class GpuEngine {
public:
    explicit GpuEngine(const HardwareInfo& hw);
    ~GpuEngine();

    bool GetPowerSavingsDisabled() const { return m_powerSavingsOff; }
    bool GetPowerGatingDisabled() const { return m_powerGatingOff; }
    void SetPowerSavingsDisabled(bool disabled);
    void SetPowerGatingDisabled(bool disabled);

    GpuProfile GetSelectedProfile() const { return m_profile; }
    void SetSelectedProfile(GpuProfile p) { m_profile = p; }
    bool ApplyProfile(GpuProfile p);

    void StartNvidiaDebloat(const NvidiaDebloatOptions& opts);
    bool IsDebloatBusy() const { return m_debloatBusy.load(); }
    std::string GetDebloatLog() const;

    static const char* ProfileName(GpuProfile p);
    static const char* ProfileDesc(GpuProfile p);

private:
    void RefreshState();
    void AppendLog(const std::string& line);
    std::vector<std::wstring> FindDisplayClassKeys();

    HardwareInfo m_hw;
    bool m_powerSavingsOff = false;
    bool m_powerGatingOff = false;
    GpuProfile m_profile = GpuProfile::Competitivo;

    std::atomic<bool> m_debloatBusy{ false };
    mutable std::mutex m_logMutex;
    std::string m_debloatLog;
    std::thread m_worker;
};

} // namespace slick
