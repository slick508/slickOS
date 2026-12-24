#pragma once
#include "core/hw_info.h"
#include <atomic>
#include <mutex>
#include <thread>

namespace slick {

struct TelemetrySnapshot {
    float cpuPercent = 0.0f;
    float cpuGHz = 0.0f;
    float gpuPercent = 0.0f;
    float ramUsedGB = 0.0f;
    float ramTotalGB = 0.0f;
    float ramPercent = 0.0f;
    float timerResolutionMs = 15.625f;
    bool valid = false;
};

class TelemetryMonitor {
public:
    explicit TelemetryMonitor(const HardwareInfo& hw);
    ~TelemetryMonitor();

    void Start();
    void Stop();
    void SetPaused(bool paused);
    TelemetrySnapshot GetSnapshot() const;

private:
    void WorkerLoop();

    HardwareInfo m_hw;
    std::atomic<bool> m_running{ false };
    std::atomic<bool> m_paused{ false };
    std::thread m_thread;
    mutable std::mutex m_mutex;
    TelemetrySnapshot m_snapshot;
};

} // namespace slick
