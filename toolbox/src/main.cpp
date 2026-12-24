#include "app/app_state.h"
#include "app/theme.h"
#include "app/ui_shell.h"
#include "core/hw_info.h"
#include "core/telemetry.h"
#include "core/tray.h"

#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"

#include <d3d11.h>
#include <dwmapi.h>
#include <windowsx.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace {
ID3D11Device*            g_pd3dDevice = nullptr;
ID3D11DeviceContext*     g_pd3dDeviceContext = nullptr;
IDXGISwapChain*          g_pSwapChain = nullptr;
ID3D11RenderTargetView*  g_mainRenderTargetView = nullptr;
slick::AppState*         g_appState = nullptr;
slick::TrayManager       g_tray;
UINT                     g_resizeWidth = 0;
UINT                     g_resizeHeight = 0;

void CreateRenderTarget() {
    ID3D11Texture2D* pBackBuffer = nullptr;
    if (SUCCEEDED(g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer))) && pBackBuffer) {
        g_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &g_mainRenderTargetView);
        pBackBuffer->Release();
    }
}

void CleanupRenderTarget() {
    if (g_mainRenderTargetView) { g_mainRenderTargetView->Release(); g_mainRenderTargetView = nullptr; }
}

bool CreateDeviceD3D(HWND hWnd) {
    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 2;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL levels[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
        levels, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    if (hr == DXGI_ERROR_UNSUPPORTED) {
        hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0,
            levels, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    }
    if (FAILED(hr)) return false;
    CreateRenderTarget();
    return true;
}

void CleanupDeviceD3D() {
    CleanupRenderTarget();
    if (g_pSwapChain) { g_pSwapChain->Release(); g_pSwapChain = nullptr; }
    if (g_pd3dDeviceContext) { g_pd3dDeviceContext->Release(); g_pd3dDeviceContext = nullptr; }
    if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = nullptr; }
}

LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return TRUE;

    switch (msg) {
        case WM_NCCALCSIZE:
            if (wParam == TRUE) return 0; // Frameless client area
            break;

        case WM_NCHITTEST: {
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            ScreenToClient(hWnd, &pt);
            RECT rc{};
            GetClientRect(hWnd, &rc);
            const int edge = 6;
            if (!IsZoomed(hWnd)) {
                bool l = pt.x < edge, r = pt.x >= rc.right - edge;
                bool t = pt.y < edge, b = pt.y >= rc.bottom - edge;
                if (t && l) return HTTOPLEFT;
                if (t && r) return HTTOPRIGHT;
                if (b && l) return HTBOTTOMLEFT;
                if (b && r) return HTBOTTOMRIGHT;
                if (l) return HTLEFT;
                if (r) return HTRIGHT;
                if (t) return HTTOP;
                if (b) return HTBOTTOM;
            }
            if (pt.y >= 0 && pt.y <= 42 && !slick::IsPointInTitlebarControls((float)pt.x, (float)pt.y, (float)rc.right)) {
                return HTCAPTION;
            }
            return HTCLIENT;
        }

        case WM_GETMINMAXINFO: {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
            mmi->ptMinTrackSize.x = 960;
            mmi->ptMinTrackSize.y = 600;
            return 0;
        }

        case WM_SIZE:
            if (wParam == SIZE_MINIMIZED) return 0;
            g_resizeWidth = LOWORD(lParam);
            g_resizeHeight = HIWORD(lParam);
            if (g_appState) g_appState->requestRedraw.store(true);
            return 0;

        case WM_SYSCOMMAND:
            if ((wParam & 0xfff0) == SC_KEYMENU) return 0;
            if ((wParam & 0xfff0) == SC_MINIMIZE && g_appState && g_appState->settings.minimizeToTray) {
                ShowWindow(hWnd, SW_HIDE);
                return 0;
            }
            break;

        case WM_CLOSE:
            if (g_appState && g_appState->settings.closeToTray) {
                ShowWindow(hWnd, SW_HIDE);
                return 0;
            }
            DestroyWindow(hWnd);
            return 0;

        case slick::WM_TRAYICON:
            if (lParam == WM_LBUTTONUP || lParam == WM_LBUTTONDBLCLK) {
                ShowWindow(hWnd, SW_SHOW);
                ShowWindow(hWnd, SW_RESTORE);
                SetForegroundWindow(hWnd);
                if (g_appState) g_appState->requestRedraw.store(true);
            } else if (lParam == WM_RBUTTONUP) {
                g_tray.ShowContextMenu(hWnd);
            }
            return 0;

        case WM_COMMAND:
            if (LOWORD(wParam) == slick::ID_TRAY_OPEN) {
                ShowWindow(hWnd, SW_SHOW);
                ShowWindow(hWnd, SW_RESTORE);
                SetForegroundWindow(hWnd);
                if (g_appState) g_appState->requestRedraw.store(true);
                return 0;
            } else if (LOWORD(wParam) == slick::ID_TRAY_EXIT) {
                if (g_appState) g_appState->requestQuit.store(true);
                return 0;
            }
            break;

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}
} // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR lpCmdLine, int) {
    // Single-instance check
    HANDLE hMutex = CreateMutexW(nullptr, TRUE, L"Global\\slickOS_slick_toolbox_mutex");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND existing = FindWindowW(L"slickToolboxWndClass", L"slick toolbox");
        if (existing) {
            ShowWindow(existing, SW_SHOW);
            ShowWindow(existing, SW_RESTORE);
            SetForegroundWindow(existing);
        }
        return 0;
    }

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ImGui_ImplWin32_EnableDpiAwareness();

    bool startHidden = lpCmdLine && wcsstr(lpCmdLine, L"--tray") != nullptr;

    HICON hIconBig = (HICON)LoadImageW(hInstance, MAKEINTRESOURCEW(101), IMAGE_ICON,
        GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR);
    HICON hIconSmall = (HICON)LoadImageW(hInstance, MAKEINTRESOURCEW(101), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);
    if (!hIconBig) hIconBig = LoadIconW(hInstance, MAKEINTRESOURCEW(101));
    if (!hIconSmall) hIconSmall = hIconBig;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_CLASSDC;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hIcon = hIconBig;
    wc.hIconSm = hIconSmall;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = L"slickToolboxWndClass";
    RegisterClassExW(&wc);

    int winW = 1060, winH = 660;
    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    int posX = (screenW - winW) / 2;
    int posY = (screenH - winH) / 2;

    HWND hwnd = CreateWindowExW(
        0, wc.lpszClassName, L"slick toolbox",
        WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU,
        posX, posY, winW, winH, nullptr, nullptr, hInstance, nullptr);

    if (!hwnd) {
        if (hMutex) CloseHandle(hMutex);
        return 1;
    }

    SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(hIconBig));
    SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(hIconSmall));

    // Native DWM drop shadow & Win11 rounded corners
    MARGINS margins = { 1, 1, 1, 1 };
    DwmExtendFrameIntoClientArea(hwnd, &margins);
    DWORD cornerPref = 2; // DWMWCP_ROUND
    DwmSetWindowAttribute(hwnd, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE */, &cornerPref, sizeof(cornerPref));
    BOOL darkMode = TRUE;
    DwmSetWindowAttribute(hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &darkMode, sizeof(darkMode));

    if (!CreateDeviceD3D(hwnd)) {
        CleanupDeviceD3D();
        DestroyWindow(hwnd);
        if (hMutex) CloseHandle(hMutex);
        return 1;
    }

    slick::AppState state;
    state.hwnd = hwnd;
    state.hw = slick::DetectHardwareInfo();
    state.LoadSettings();

    ID3D11ShaderResourceView* logoSrv = nullptr;
    if (slick::LoadPngResourceToD3D11(g_pd3dDevice, 102, &logoSrv, state.logoWidth, state.logoHeight)) {
        state.logoSrv = logoSrv;
    }

    slick::TelemetryMonitor telemetry(state.hw);
    state.telemetry = &telemetry;
    telemetry.Start();
    g_appState = &state;

    g_tray.Add(hwnd, hIconSmall);

    float dpiScale = (float)GetDpiForWindow(hwnd) / 96.0f;
    if (dpiScale < 1.0f) dpiScale = 1.0f;
    if (dpiScale > 2.5f) dpiScale = 2.5f;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    slick::LoadSlickFonts(dpiScale);
    slick::ApplySlickTheme(dpiScale);

    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

    if (!startHidden) {
        ShowWindow(hwnd, SW_SHOWDEFAULT);
        UpdateWindow(hwnd);
    }

    // Smart idle frame pacing loop (~0% CPU when idle or in tray)
    bool running = true;
    ULONGLONG lastActivityTick = GetTickCount64();

    while (running && !state.requestQuit.load()) {
        bool visible = IsWindowVisible(hwnd) && !IsIconic(hwnd);
        telemetry.SetPaused(!visible || !state.IsLiveTelemetryTab());

        MSG msg;
        bool hadMsg = false;
        while (PeekMessageW(&msg, nullptr, 0U, 0U, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            hadMsg = true;
            if (msg.message == WM_QUIT) running = false;
            if (msg.message == WM_MOUSEMOVE || msg.message == WM_LBUTTONDOWN || msg.message == WM_LBUTTONUP ||
                msg.message == WM_MOUSEWHEEL || msg.message == WM_KEYDOWN || msg.message == WM_CHAR || msg.message == WM_SIZE) {
                lastActivityTick = GetTickCount64();
            }
        }
        if (!running || state.requestQuit.load()) break;

        if (!IsWindowVisible(hwnd) || IsIconic(hwnd)) {
            MsgWaitForMultipleObjects(0, nullptr, FALSE, INFINITE, QS_ALLINPUT);
            continue;
        }

        ULONGLONG nowTick = GetTickCount64();
        bool activeAnim = (nowTick - lastActivityTick) < 350 || state.requestRedraw.exchange(false);
        if (!hadMsg && !activeAnim) {
            DWORD timeout = state.IsLiveTelemetryTab() ? 1000 : 250;
            // Check toast expiration
            bool hasToast = false;
            {
                std::lock_guard<std::mutex> lock(state.toastMutex);
                hasToast = !state.toastText.empty() && ((double)nowTick / 1000.0) < state.toastExpireAt;
            }
            if (!state.IsLiveTelemetryTab() && !hasToast) timeout = 500;
            MsgWaitForMultipleObjects(0, nullptr, FALSE, timeout, QS_ALLINPUT);
            continue;
        }

        if (g_resizeWidth != 0 && g_resizeHeight != 0) {
            CleanupRenderTarget();
            g_pSwapChain->ResizeBuffers(0, g_resizeWidth, g_resizeHeight, DXGI_FORMAT_UNKNOWN, 0);
            g_resizeWidth = g_resizeHeight = 0;
            CreateRenderTarget();
        }

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        slick::RenderAppShell(state);

        ImGui::Render();
        const float clearCol[4] = { 0.035f, 0.035f, 0.043f, 1.0f };
        g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
        g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clearCol);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        g_pSwapChain->Present(1, 0);
    }

    telemetry.Stop();
    g_tray.Remove();

    if (state.logoSrv) {
        reinterpret_cast<ID3D11ShaderResourceView*>(state.logoSrv)->Release();
        state.logoSrv = nullptr;
    }

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    CleanupDeviceD3D();
    DestroyWindow(hwnd);
    UnregisterClassW(wc.lpszClassName, hInstance);

    if (hMutex) CloseHandle(hMutex);
    CoUninitialize();
    return 0;
}
