#include "core/hw_info.h"
#include "core/win_utils.h"

#include <dxgi.h>
#include <set>
#include <vector>

namespace slick {

#pragma pack(push, 1)
struct RawSMBIOSData {
    BYTE Used20CallingMethod;
    BYTE SMBIOSMajorVersion;
    BYTE SMBIOSMinorVersion;
    BYTE DmiRevision;
    DWORD Length;
    BYTE SMBIOSTableData[1];
};
struct SmbiosHeader {
    BYTE Type;
    BYTE Length;
    WORD Handle;
};
#pragma pack(pop)

static void ParseSmbios(HardwareInfo& info) {
    DWORD size = GetSystemFirmwareTable('RSMB', 0, nullptr, 0);
    if (size < sizeof(RawSMBIOSData)) return;
    std::vector<BYTE> buf(size);
    if (GetSystemFirmwareTable('RSMB', 0, buf.data(), size) != size) return;

    auto* raw = reinterpret_cast<const RawSMBIOSData*>(buf.data());
    const BYTE* p = raw->SMBIOSTableData;
    const BYTE* end = p + raw->Length;

    uint32_t maxSpeed = 0;
    while (p + sizeof(SmbiosHeader) <= end) {
        auto* h = reinterpret_cast<const SmbiosHeader*>(p);
        if (h->Type == 127 || h->Length < 4 || p + h->Length > end) break;

        if (h->Type == 3 && h->Length >= 6) { // Chassis enclosure
            BYTE chassis = p[5] & 0x7F;
            switch (chassis) {
                case 8: case 9: case 10: case 11: case 12:
                case 14: case 18: case 21: case 30: case 31: case 32:
                    info.isLaptop = true;
                    break;
                default: break;
            }
        } else if (h->Type == 17 && h->Length >= 0x17) { // Memory device
            WORD sizeField = *reinterpret_cast<const WORD*>(p + 0x0C);
            if (sizeField != 0 && sizeField != 0xFFFF) {
                WORD speed = *reinterpret_cast<const WORD*>(p + 0x15);
                if (h->Length >= 0x22) {
                    DWORD confSpeed = *reinterpret_cast<const WORD*>(p + 0x20);
                    if (confSpeed > speed && confSpeed < 20000) speed = (WORD)confSpeed;
                }
                if (speed > maxSpeed && speed < 20000) maxSpeed = speed;
            }
        }

        const BYTE* next = p + h->Length;
        while (next + 1 < end && !(next[0] == 0 && next[1] == 0)) next++;
        p = next + 2;
    }
    info.ramSpeedMHz = maxSpeed;
}

static void ParseCpuTopology(HardwareInfo& info) {
    DWORD len = 0;
    GetLogicalProcessorInformationEx(RelationAll, nullptr, &len);
    if (len == 0) return;
    std::vector<BYTE> buf(len);
    if (!GetLogicalProcessorInformationEx(RelationAll, reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buf.data()), &len))
        return;

    std::set<BYTE> effClasses;
    uint32_t cores = 0;
    uint32_t threads = 0;
    uint32_t l3Caches = 0;
    std::vector<BYTE> coreEff;

    BYTE* p = buf.data();
    BYTE* end = p + len;
    while (p < end) {
        auto* e = reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(p);
        if (e->Size == 0) break;
        if (e->Relationship == RelationProcessorCore) {
            cores++;
            coreEff.push_back(e->Processor.EfficiencyClass);
            effClasses.insert(e->Processor.EfficiencyClass);
            if (e->Processor.Flags & LTP_PC_SMT) info.hasSmt = true;
            for (WORD g = 0; g < e->Processor.GroupCount; g++) {
                KAFFINITY mask = e->Processor.GroupMask[g].Mask;
                while (mask) { threads += (mask & 1) ? 1 : 0; mask >>= 1; }
            }
        } else if (e->Relationship == RelationCache && e->Cache.Level == 3) {
            l3Caches++;
        }
        p += e->Size;
    }

    info.physicalCores = cores;
    info.logicalThreads = threads > 0 ? threads : cores;
    info.ccdCount = l3Caches > 0 ? l3Caches : 1;

    if (effClasses.size() > 1) {
        BYTE maxEff = *effClasses.rbegin();
        uint32_t pCores = 0, eCores = 0;
        for (BYTE c : coreEff) {
            if (c == maxEff) pCores++;
            else eCores++;
        }
        info.pCoreCount = pCores;
        info.eCoreCount = eCores;
    } else {
        info.pCoreCount = cores;
        info.eCoreCount = 0;
    }
}

static std::string ShortenCpuName(const std::string& raw) {
    std::string s = raw;
    for (const char* rem : { "(R)", "(TM)", "CPU", "Processor", "8-Core", "12-Core", "16-Core", "6-Core", "24-Core", "14-Core" }) {
        size_t pos;
        while ((pos = s.find(rem)) != std::string::npos) s.erase(pos, strlen(rem));
    }
    size_t at = s.find('@');
    if (at != std::string::npos) s.resize(at);
    // Collapse multiple spaces
    std::string out;
    bool prevSpace = false;
    for (char c : s) {
        if (c == ' ') {
            if (!prevSpace && !out.empty()) out += c;
            prevSpace = true;
        } else {
            out += c;
            prevSpace = false;
        }
    }
    TrimString(out);
    return out.empty() ? raw : out;
}

static std::string ShortenGpuName(const std::string& raw) {
    std::string s = raw;
    for (const char* rem : { "NVIDIA ", "AMD ", "Intel(R) ", "Corporation " }) {
        size_t pos = s.find(rem);
        if (pos == 0) s.erase(0, strlen(rem));
    }
    TrimString(s);
    return s.empty() ? raw : s;
}

HardwareInfo DetectHardwareInfo() {
    HardwareInfo info;

    // CPU name & base clock
    std::string cpuName;
    if (RegReadString(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString", cpuName)) {
        TrimString(cpuName);
        info.cpuName = cpuName;
        info.cpuShort = ShortenCpuName(cpuName);
    }
    DWORD mhz = 0;
    if (RegReadDword(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"~MHz", mhz)) {
        info.baseClockMHz = mhz;
    }
    std::string lowerCpu = ToLowerAscii(info.cpuName);
    if (lowerCpu.find("7900x3d") != std::string::npos || lowerCpu.find("7950x3d") != std::string::npos ||
        lowerCpu.find("9900x3d") != std::string::npos || lowerCpu.find("9950x3d") != std::string::npos) {
        info.isDualCcdX3D = true;
    }

    ParseCpuTopology(info);
    if (info.logicalThreads == 0) {
        SYSTEM_INFO si{};
        GetSystemInfo(&si);
        info.logicalThreads = si.dwNumberOfProcessors;
        info.physicalCores = si.dwNumberOfProcessors;
        info.pCoreCount = info.physicalCores;
    }

    // RAM total
    MEMORYSTATUSEX ms{};
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms)) {
        info.ramTotalBytes = ms.ullTotalPhys;
        info.ramTotalGB = (uint32_t)((ms.ullTotalPhys + (512ULL * 1024 * 1024)) / (1024ULL * 1024 * 1024));
    }

    // SMBIOS (RAM MHz + chassis laptop check)
    ParseSmbios(info);
    SYSTEM_POWER_STATUS sps{};
    if (GetSystemPowerStatus(&sps)) {
        if (sps.BatteryFlag != 128 && sps.BatteryFlag != 255) {
            // Has battery present
            info.isLaptop = true;
        }
    }

    // GPU via DXGI (pick adapter with largest dedicated VRAM)
    IDXGIFactory1* factory = nullptr;
    if (SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&factory))) && factory) {
        SIZE_T bestVram = 0;
        for (UINT i = 0; ; i++) {
            IDXGIAdapter1* adapter = nullptr;
            if (FAILED(factory->EnumAdapters1(i, &adapter)) || !adapter) break;
            DXGI_ADAPTER_DESC1 desc{};
            if (SUCCEEDED(adapter->GetDesc1(&desc))) {
                if (!(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) && desc.DedicatedVideoMemory >= bestVram) {
                    bestVram = desc.DedicatedVideoMemory;
                    info.gpuName = WideToUtf8(desc.Description);
                    info.gpuShort = ShortenGpuName(info.gpuName);
                    info.gpuVramGB = (uint32_t)((desc.DedicatedVideoMemory + (512ULL * 1024 * 1024)) / (1024ULL * 1024 * 1024));
                    if (desc.VendorId == 0x10DE) info.gpuVendor = GpuVendor::Nvidia;
                    else if (desc.VendorId == 0x1002) info.gpuVendor = GpuVendor::Amd;
                    else if (desc.VendorId == 0x8086) info.gpuVendor = GpuVendor::Intel;
                    else info.gpuVendor = GpuVendor::Unknown;
                }
            }
            adapter->Release();
        }
        factory->Release();
    }

    // OS Info
    std::string productName, buildStr, displayVer;
    RegReadString(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"ProductName", productName);
    RegReadString(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"CurrentBuildNumber", buildStr);
    RegReadString(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"DisplayVersion", displayVer);
    if (!buildStr.empty()) {
        info.osBuild = (uint32_t)std::strtoul(buildStr.c_str(), nullptr, 10);
        if (info.osBuild >= 22000 && productName.find("Windows 10") != std::string::npos) {
            size_t p = productName.find("Windows 10");
            productName.replace(p, 10, "Windows 11");
        }
    }
    info.osName = productName;
    if (!displayVer.empty()) info.osName += " " + displayVer;
    if (!buildStr.empty()) info.osName += " (" + buildStr + ")";

    // Mobo & BIOS
    RegReadString(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\BIOS", L"BaseBoardManufacturer", info.moboVendor);
    RegReadString(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\BIOS", L"BaseBoardProduct", info.moboProduct);
    RegReadString(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\BIOS", L"BIOSVendor", info.biosVendor);
    RegReadString(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\BIOS", L"BIOSVersion", info.biosVersion);
    RegReadString(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\BIOS", L"BIOSReleaseDate", info.biosDate);

    return info;
}

} // namespace slick
