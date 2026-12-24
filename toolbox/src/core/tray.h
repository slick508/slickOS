#pragma once
#include <windows.h>
#include <shellapi.h>

namespace slick {

constexpr UINT WM_TRAYICON = WM_APP + 1;
constexpr UINT ID_TRAY_OPEN = 2001;
constexpr UINT ID_TRAY_EXIT = 2002;

class TrayManager {
public:
    bool Add(HWND hwnd, HICON hIcon);
    void Remove();
    void ShowContextMenu(HWND hwnd);

    static bool IsRunAtStartupEnabled();
    static void SetRunAtStartup(bool enabled);

private:
    NOTIFYICONDATAW m_nid{};
    bool m_added = false;
};

} // namespace slick
