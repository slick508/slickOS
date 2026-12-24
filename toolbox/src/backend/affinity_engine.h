#pragma once
#include "core/hw_info.h"
#include <atomic>
#include <mutex>
#include <string>
#include <thread>

namespace slick {

class AffinityEngine {
public:
    explicit AffinityEngine(const HardwareInfo& hw);
    ~AffinityEngine();

    void Initialize();
    bool IsBusy() const { return m_busy.load(); }
    int GetMappedDevices() const { return m_mappedDevices.load(); }
    std::string GetLog() const;

private:
    void Log(const std::string& msg);

    HardwareInfo m_hw;
    std::atomic<bool> m_busy{ false };
    std::atomic<int> m_mappedDevices{ 0 };
    mutable std::mutex m_mutex;
    std::string m_log;
    std::thread m_worker;
};

} // namespace slick
