#include "core/telemetry.h"

#include <windows.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <algorithm>
#include <chrono>
#include <vector>

namespace slick {

using NtQueryTimerResolutionFn = LONG(NTAPI*)(PULONG MinimumResolution, PULONG MaximumResolution, PULONG CurrentResolution);

// Minimal dynamic NVML types (zero SDK dependency)
using nvmlInitFn = int(*)();
using nvmlShutdownFn = int(*)();
using nvmlDeviceGetHandleByIndexFn = int(*)(unsigned int, void**);
struct NvmlUtilization { unsigned int gpu; unsigned int memory; };
using nvmlDeviceGetUtilizationRatesFn = int(*)(void*, NvmlUtilization*);

static uint64_t FileTimeToU64(const FILETIME& ft) {
    return (static_cast<uint64_t>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
}

TelemetryMonitor::TelemetryMonitor(const HardwareInfo& hw) : m_hw(hw) {
    m_snapshot.ramTotalGB = (float)hw.ramTotalBytes / (1024.0f * 1024.0f * 1024.0f);
    m_snapshot.cpuGHz = (float)hw.baseClockMHz / 1000.0f;
}

TelemetryMonitor::~TelemetryMonitor() {
    Stop();
}

void TelemetryMonitor::Start() {
    if (m_running.exchange(true)) return;
    m_thread = std::thread(&TelemetryMonitor::WorkerLoop, this);
}

void TelemetryMonitor::Stop() {
    if (!m_running.exchange(false)) return;
    if (m_thread.joinable()) m_thread.join();
}

void TelemetryMonitor::SetPaused(bool paused) {
    m_paused.store(paused);
}

TelemetrySnapshot TelemetryMonitor::GetSnapshot() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_snapshot;
}

void TelemetryMonitor::WorkerLoop() {
    // Load NtQueryTimerResolution
    HMODULE hNt = GetModuleHandleW(L"ntdll.dll");
    auto pNtQueryTimerRes = hNt ? reinterpret_cast<NtQueryTimerResolutionFn>(GetProcAddress(hNt, "NtQueryTimerResolution")) : nullptr;

    // Optional NVML for accurate NVIDIA GPU utilization
    HMODULE hNvml = nullptr;
    void* nvmlDev = nullptr;
    nvmlDeviceGetUtilizationRatesFn pNvmlUtil = nullptr;
    nvmlShutdownFn pNvmlShutdown = nullptr;
    if (m_hw.gpuVendor == GpuVendor::Nvidia) {
        hNvml = LoadLibraryW(L"nvml.dll");
        if (hNvml) {
            auto pInit = reinterpret_cast<nvmlInitFn>(GetProcAddress(hNvml, "nvmlInit_v2"));
            if (!pInit) pInit = reinterpret_cast<nvmlInitFn>(GetProcAddress(hNvml, "nvmlInit"));
            auto pGetHandle = reinterpret_cast<nvmlDeviceGetHandleByIndexFn>(GetProcAddress(hNvml, "nvmlDeviceGetHandleByIndex_v2"));
            if (!pGetHandle) pGetHandle = reinterpret_cast<nvmlDeviceGetHandleByIndexFn>(GetProcAddress(hNvml, "nvmlDeviceGetHandleByIndex"));
            pNvmlUtil = reinterpret_cast<nvmlDeviceGetUtilizationRatesFn>(GetProcAddress(hNvml, "nvmlDeviceGetUtilizationRates"));
            pNvmlShutdown = reinterpret_cast<nvmlShutdownFn>(GetProcAddress(hNvml, "nvmlShutdown"));
            if (pInit && pGetHandle && pNvmlUtil && pInit() == 0) {
                pGetHandle(0, &nvmlDev);
            }
        }
    }

    // PDH query for CPU frequency % & fallback GPU usage
    PDH_HQUERY hQuery = nullptr;
    PDH_HCOUNTER hCpuPerf = nullptr;
    PDH_HCOUNTER hGpuEng = nullptr;
    if (PdhOpenQueryW(nullptr, 0, &hQuery) == ERROR_SUCCESS) {
        PdhAddEnglishCounterW(hQuery, L"\\Processor Information(_Total)\\% Processor Performance", 0, &hCpuPerf);
        if (!nvmlDev) {
            PdhAddEnglishCounterW(hQuery, L"\\GPU Engine(*engtype_3D)\\Utilization Percentage", 0, &hGpuEng);
        }
        PdhCollectQueryData(hQuery);
    }

    FILETIME prevIdle{}, prevKernel{}, prevUser{};
    GetSystemTimes(&prevIdle, &prevKernel, &prevUser);

    while (m_running.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
        if (!m_running.load()) break;
        if (m_paused.load()) continue;

        TelemetrySnapshot snap;
        snap.valid = true;

        // 1. CPU % via GetSystemTimes
        FILETIME idle{}, kernel{}, user{};
        if (GetSystemTimes(&idle, &kernel, &user)) {
            uint64_t dIdle = FileTimeToU64(idle) - FileTimeToU64(prevIdle);
            uint64_t dKernel = FileTimeToU64(kernel) - FileTimeToU64(prevKernel);
            uint64_t dUser = FileTimeToU64(user) - FileTimeToU64(prevUser);
            uint64_t total = dKernel + dUser;
            if (total > 0) {
                snap.cpuPercent = std::clamp(100.0f * (1.0f - (float)dIdle / (float)total), 0.0f, 100.0f);
            }
            prevIdle = idle; prevKernel = kernel; prevUser = user;
        }

        // 2. RAM
        MEMORYSTATUSEX ms{};
        ms.dwLength = sizeof(ms);
        if (GlobalMemoryStatusEx(&ms)) {
            uint64_t used = ms.ullTotalPhys - ms.ullAvailPhys;
            snap.ramUsedGB = (float)used / (1024.0f * 1024.0f * 1024.0f);
            snap.ramTotalGB = (float)ms.ullTotalPhys / (1024.0f * 1024.0f * 1024.0f);
            snap.ramPercent = (float)ms.dwMemoryLoad;
        }

        // 3. PDH collect (CPU GHz + GPU fallback)
        snap.cpuGHz = (float)m_hw.baseClockMHz / 1000.0f;
        if (hQuery && PdhCollectQueryData(hQuery) == ERROR_SUCCESS) {
            if (hCpuPerf) {
                PDH_FMT_COUNTERVALUE cv{};
                if (PdhGetFormattedCounterValue(hCpuPerf, PDH_FMT_DOUBLE, nullptr, &cv) == ERROR_SUCCESS && cv.doubleValue > 10.0) {
                    snap.cpuGHz = (float)((m_hw.baseClockMHz * (cv.doubleValue / 100.0)) / 1000.0);
                }
            }
            if (hGpuEng) {
                DWORD bufSize = 0, itemCount = 0;
                PDH_STATUS st = PdhGetFormattedCounterArrayW(hGpuEng, PDH_FMT_DOUBLE, &bufSize, &itemCount, nullptr);
                if (st == PDH_MORE_DATA && bufSize > 0) {
                    std::vector<BYTE> arrBuf(bufSize);
                    auto* items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(arrBuf.data());
                    if (PdhGetFormattedCounterArrayW(hGpuEng, PDH_FMT_DOUBLE, &bufSize, &itemCount, items) == ERROR_SUCCESS) {
                        double sum = 0.0;
                        for (DWORD i = 0; i < itemCount; i++) {
                            if (items[i].FmtValue.CStatus == ERROR_SUCCESS || items[i].FmtValue.CStatus == PDH_CSTATUS_VALID_DATA)
                                sum += items[i].FmtValue.doubleValue;
                        }
                        snap.gpuPercent = std::clamp((float)sum, 0.0f, 100.0f);
                    }
                }
            }
        }

        // 4. NVML override if available
        if (nvmlDev && pNvmlUtil) {
            NvmlUtilization util{};
            if (pNvmlUtil(nvmlDev, &util) == 0) {
                snap.gpuPercent = std::clamp((float)util.gpu, 0.0f, 100.0f);
            }
        }

        // 5. Timer resolution (100ns units -> ms)
        if (pNtQueryTimerRes) {
            ULONG minRes = 0, maxRes = 0, curRes = 0;
            if (pNtQueryTimerRes(&minRes, &maxRes, &curRes) == 0) {
                snap.timerResolutionMs = (float)curRes / 10000.0f;
            }
        }

        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_snapshot = snap;
        }
    }

    if (hQuery) PdhCloseQuery(hQuery);
    if (pNvmlShutdown && nvmlDev) pNvmlShutdown();
    if (hNvml) FreeLibrary(hNvml);
}

} // namespace slick
