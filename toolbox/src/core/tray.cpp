#include "core/tray.h"
#include "core/win_utils.h"

namespace slick {

bool TrayManager::Add(HWND hwnd, HICON hIcon) {
    if (m_added) return true;
    m_nid.cbSize = sizeof(NOTIFYICONDATAW);
    m_nid.hWnd = hwnd;
    m_nid.uID = 1;
    m_nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    m_nid.uCallbackMessage = WM_TRAYICON;
    m_nid.hIcon = hIcon;
    wcscpy_s(m_nid.szTip, L"slick toolbox");
    m_added = Shell_NotifyIconW(NIM_ADD, &m_nid) != FALSE;
    return m_added;
}

void TrayManager::Remove() {
    if (!m_added) return;
    Shell_NotifyIconW(NIM_DELETE, &m_nid);
    m_added = false;
}

void TrayManager::ShowContextMenu(HWND hwnd) {
    POINT pt{};
    GetCursorPos(&pt);
    HMENU hMenu = CreatePopupMenu();
    if (!hMenu) return;
    AppendMenuW(hMenu, MF_STRING, ID_TRAY_OPEN, L"Abrir slick toolbox");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, ID_TRAY_EXIT, L"Sair");
    SetForegroundWindow(hwnd);
    TrackPopupMenu(hMenu, TPM_BOTTOMALIGN | TPM_LEFTALIGN | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, nullptr);
    DestroyMenu(hMenu);
}

bool TrayManager::IsRunAtStartupEnabled() {
    std::string val;
    return RegReadString(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run", L"slick toolbox", val) && !val.empty();
}

void TrayManager::SetRunAtStartup(bool enabled) {
    if (enabled) {
        std::string self = GetSelfExePath();
        if (!self.empty()) {
            RegWriteString(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run", L"slick toolbox", "\"" + self + "\" --tray");
        }
    } else {
        RegDeleteValueKey(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run", L"slick toolbox");
    }
}

} // namespace slick
