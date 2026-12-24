#pragma once
#include "core/hw_info.h"
#include <atomic>
#include <mutex>
#include <string>
#include <thread>

namespace slick {

class BiosEngine {
public:
    explicit BiosEngine(const HardwareInfo& hw);
    ~BiosEngine();

    void ExportConfig();
    void ViewConfig();
    void OpenBiosFolder();
    void AutoConfig();
    void ImportConfig(const std::string& filePath);
    void RebootToBios();

    bool IsBusy() const { return m_busy.load(); }
    std::string GetLogs() const;
    std::string FindScewin() const;

private:
    void Log(const std::string& msg);

    HardwareInfo m_hw;
    std::string m_biosDir;
    std::string m_configPath;
    std::atomic<bool> m_busy{ false };
    mutable std::mutex m_mutex;
    std::string m_logs;
    std::thread m_worker;
};

} // namespace slick
