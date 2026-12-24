#pragma once
#include <cstdint>
#include <string>

namespace slick {

enum class GpuVendor {
    Unknown,
    Nvidia,
    Amd,
    Intel
};

struct HardwareInfo {
    std::string cpuName = "Unknown CPU";
    std::string cpuShort = "CPU";
    uint32_t physicalCores = 0;
    uint32_t logicalThreads = 0;
    uint32_t baseClockMHz = 0;
    uint32_t pCoreCount = 0;
    uint32_t eCoreCount = 0;
    uint32_t ccdCount = 1;
    bool hasSmt = false;
    bool isDualCcdX3D = false;

    uint64_t ramTotalBytes = 0;
    uint32_t ramTotalGB = 0;
    uint32_t ramSpeedMHz = 0;

    std::string gpuName = "Unknown GPU";
    std::string gpuShort = "GPU";
    GpuVendor gpuVendor = GpuVendor::Unknown;
    uint32_t gpuVramGB = 0;

    std::string osName = "Windows";
    uint32_t osBuild = 0;

    std::string moboVendor = "Unknown";
    std::string moboProduct = "Unknown";
    std::string biosVendor = "Unknown";
    std::string biosVersion = "Unknown";
    std::string biosDate = "Unknown";

    bool isLaptop = false;
};

HardwareInfo DetectHardwareInfo();

} // namespace slick
