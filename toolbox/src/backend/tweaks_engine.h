#pragma once
#include "core/hw_info.h"
#include <windows.h>
#include <string>
#include <vector>

namespace slick {

enum class TweakCategory {
    System,
    InputNetwork,
    Advanced,
    Fixes
};

enum class TweakPreset {
    Safe,
    Balanced,
    Full
};

struct TweakItem {
    std::string id;
    std::string name;
    std::string description;
    TweakCategory category;
    bool recommended = false;
    bool isDangerous = false;
    bool enabled = false;
    bool isWin32PrioritySelector = false;
};

class TweaksEngine {
public:
    explicit TweaksEngine(const HardwareInfo& hw);

    void RefreshStates();
    std::vector<TweakItem>& Items() { return m_items; }
    const std::vector<TweakItem>& Items() const { return m_items; }

    int CountActive() const;
    int CountTotal() const { return (int)m_items.size(); }

    bool ApplyTweak(const std::string& id, bool enable);
    void ApplyPreset(TweakPreset preset);
    void ApplyRecommended();
    void RevertAll();

    DWORD GetWin32Priority() const;
    bool SetWin32Priority(DWORD value);

private:
    void BackupIfNeeded(const std::string& key, HKEY root, const wchar_t* subKey, const wchar_t* valName, bool isDword);
    void RestoreKey(const std::string& key, HKEY root, const wchar_t* subKey, const wchar_t* valName, bool isDword);
    void LoadBackup();
    void SaveBackup();

    HardwareInfo m_hw;
    std::vector<TweakItem> m_items;
    std::string m_backupJsonPath;
    bool m_backupDirty = false;
    void* m_backupData = nullptr; // opaque nlohmann::json*
};

} // namespace slick
