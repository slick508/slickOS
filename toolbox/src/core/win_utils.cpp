#include "core/win_utils.h"

#include <commdlg.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <winhttp.h>
#include <algorithm>
#include <cctype>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace slick {

std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    if (n <= 0) return L"";
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
    return w;
}

std::string WideToUtf8(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return "";
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}

void EnsureDir(const std::string& path) {
    std::error_code ec;
    fs::create_directories(Utf8ToWide(path), ec);
}

std::string GetAppDataDir() {
    std::string dir = "C:\\ProgramData\\slickOS";
    EnsureDir(dir);
    return dir;
}

std::string GetBackupDir() {
    std::string dir = GetAppDataDir() + "\\backups";
    EnsureDir(dir);
    return dir;
}

std::string GetLogDir() {
    std::string dir = GetAppDataDir() + "\\logs";
    EnsureDir(dir);
    return dir;
}

std::string GetBiosDir() {
    std::string dir = GetAppDataDir() + "\\bios";
    EnsureDir(dir);
    return dir;
}

std::string GetTempDownloadDir() {
    wchar_t tmp[MAX_PATH]{};
    GetTempPathW(MAX_PATH, tmp);
    std::string dir = WideToUtf8(tmp) + "slickOS-dl";
    EnsureDir(dir);
    return dir;
}

std::string FormatBytes(uint64_t bytes) {
    const char* units[] = { "B", "KB", "MB", "GB", "TB" };
    double val = (double)bytes;
    int idx = 0;
    while (val >= 1024.0 && idx < 4) {
        val /= 1024.0;
        idx++;
    }
    char buf[64]{};
    if (idx == 0) snprintf(buf, sizeof(buf), "%llu B", (unsigned long long)bytes);
    else if (idx == 1) snprintf(buf, sizeof(buf), "%.0f KB", val);
    else snprintf(buf, sizeof(buf), "%.2f %s", val, units[idx]);
    return buf;
}

std::string CurrentTimestamp() {
    std::time_t t = std::time(nullptr);
    std::tm tm{};
    localtime_s(&tm, &t);
    char buf[32]{};
    snprintf(buf, sizeof(buf), "%02d:%02d:%02d", tm.tm_hour, tm.tm_min, tm.tm_sec);
    return buf;
}

bool RegKeyExists(HKEY root, const wchar_t* subKey) {
    HKEY hk = nullptr;
    LONG r = RegOpenKeyExW(root, subKey, 0, KEY_READ | KEY_WOW64_64KEY, &hk);
    if (r == ERROR_SUCCESS) {
        RegCloseKey(hk);
        return true;
    }
    return false;
}

bool RegReadDword(HKEY root, const wchar_t* subKey, const wchar_t* valueName, DWORD& outVal) {
    HKEY hk = nullptr;
    if (RegOpenKeyExW(root, subKey, 0, KEY_READ | KEY_WOW64_64KEY, &hk) != ERROR_SUCCESS) return false;
    DWORD type = 0, sz = sizeof(DWORD), val = 0;
    LONG r = RegQueryValueExW(hk, valueName, nullptr, &type, reinterpret_cast<LPBYTE>(&val), &sz);
    RegCloseKey(hk);
    if (r == ERROR_SUCCESS && type == REG_DWORD) {
        outVal = val;
        return true;
    }
    return false;
}

bool RegWriteDword(HKEY root, const wchar_t* subKey, const wchar_t* valueName, DWORD val) {
    HKEY hk = nullptr;
    if (RegCreateKeyExW(root, subKey, 0, nullptr, 0, KEY_SET_VALUE | KEY_WOW64_64KEY, nullptr, &hk, nullptr) != ERROR_SUCCESS)
        return false;
    LONG r = RegSetValueExW(hk, valueName, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&val), sizeof(DWORD));
    RegCloseKey(hk);
    return r == ERROR_SUCCESS;
}

bool RegReadString(HKEY root, const wchar_t* subKey, const wchar_t* valueName, std::string& outVal) {
    HKEY hk = nullptr;
    if (RegOpenKeyExW(root, subKey, 0, KEY_READ | KEY_WOW64_64KEY, &hk) != ERROR_SUCCESS) return false;
    DWORD type = 0, sz = 0;
    LONG r = RegQueryValueExW(hk, valueName, nullptr, &type, nullptr, &sz);
    if (r != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ) || sz == 0) {
        RegCloseKey(hk);
        return false;
    }
    std::wstring buf((sz / sizeof(wchar_t)) + 1, L'\0');
    r = RegQueryValueExW(hk, valueName, nullptr, &type, reinterpret_cast<LPBYTE>(buf.data()), &sz);
    RegCloseKey(hk);
    if (r != ERROR_SUCCESS) return false;
    size_t nul = buf.find(L'\0');
    if (nul != std::wstring::npos) buf.resize(nul);
    outVal = WideToUtf8(buf);
    return true;
}

bool RegWriteString(HKEY root, const wchar_t* subKey, const wchar_t* valueName, const std::string& val) {
    HKEY hk = nullptr;
    if (RegCreateKeyExW(root, subKey, 0, nullptr, 0, KEY_SET_VALUE | KEY_WOW64_64KEY, nullptr, &hk, nullptr) != ERROR_SUCCESS)
        return false;
    std::wstring w = Utf8ToWide(val);
    LONG r = RegSetValueExW(hk, valueName, 0, REG_SZ, reinterpret_cast<const BYTE*>(w.c_str()), DWORD((w.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(hk);
    return r == ERROR_SUCCESS;
}

bool RegDeleteValueKey(HKEY root, const wchar_t* subKey, const wchar_t* valueName) {
    HKEY hk = nullptr;
    if (RegOpenKeyExW(root, subKey, 0, KEY_SET_VALUE | KEY_WOW64_64KEY, &hk) != ERROR_SUCCESS) return false;
    LONG r = RegDeleteValueW(hk, valueName);
    RegCloseKey(hk);
    return r == ERROR_SUCCESS || r == ERROR_FILE_NOT_FOUND;
}

bool RegDeleteTreeKey(HKEY root, const wchar_t* subKey) {
    LONG r = RegDeleteTreeW(root, subKey);
    return r == ERROR_SUCCESS || r == ERROR_FILE_NOT_FOUND;
}

bool ServiceExists(const wchar_t* name) {
    std::wstring key = L"SYSTEM\\CurrentControlSet\\Services\\";
    key += name;
    return RegKeyExists(HKEY_LOCAL_MACHINE, key.c_str());
}

bool ServiceGetStartType(const wchar_t* name, DWORD& outStartType) {
    std::wstring key = L"SYSTEM\\CurrentControlSet\\Services\\";
    key += name;
    return RegReadDword(HKEY_LOCAL_MACHINE, key.c_str(), L"Start", outStartType);
}

bool ServiceSetStartType(const wchar_t* name, DWORD startType) {
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (scm) {
        SC_HANDLE svc = OpenServiceW(scm, name, SERVICE_CHANGE_CONFIG);
        if (svc) {
            BOOL ok = ChangeServiceConfigW(svc, SERVICE_NO_CHANGE, startType, SERVICE_NO_CHANGE,
                nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
            CloseServiceHandle(svc);
            CloseServiceHandle(scm);
            if (ok) return true;
        } else {
            CloseServiceHandle(scm);
        }
    }
    // Fallback to direct registry write (for protected/kernel services where permitted)
    std::wstring key = L"SYSTEM\\CurrentControlSet\\Services\\";
    key += name;
    return RegWriteDword(HKEY_LOCAL_MACHINE, key.c_str(), L"Start", startType);
}

bool ServiceStop(const wchar_t* name) {
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (!scm) return false;
    SC_HANDLE svc = OpenServiceW(scm, name, SERVICE_STOP | SERVICE_QUERY_STATUS);
    if (!svc) {
        CloseServiceHandle(scm);
        return false;
    }
    SERVICE_STATUS st{};
    BOOL ok = ControlService(svc, SERVICE_CONTROL_STOP, &st);
    CloseServiceHandle(svc);
    CloseServiceHandle(scm);
    return ok != FALSE;
}

ProcessResult RunHiddenProcess(const std::wstring& exe, const std::wstring& args, DWORD timeoutMs, bool captureOutput) {
    ProcessResult res;
    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    HANDLE hRead = nullptr, hWrite = nullptr;
    if (captureOutput) {
        if (!CreatePipe(&hRead, &hWrite, &sa, 0)) return res;
        SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0);
    }

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    if (captureOutput) {
        si.dwFlags |= STARTF_USESTDHANDLES;
        si.hStdOutput = hWrite;
        si.hStdError = hWrite;
    }

    std::wstring cmdLine = L"\"" + exe + L"\"";
    if (!args.empty()) cmdLine += L" " + args;
    std::vector<wchar_t> cmdBuf(cmdLine.begin(), cmdLine.end());
    cmdBuf.push_back(L'\0');

    PROCESS_INFORMATION pi{};
    BOOL ok = CreateProcessW(nullptr, cmdBuf.data(), nullptr, nullptr, captureOutput ? TRUE : FALSE,
        CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);

    if (hWrite) CloseHandle(hWrite);

    if (!ok) {
        if (hRead) CloseHandle(hRead);
        return res;
    }

    res.started = true;
    if (captureOutput && hRead) {
        char buf[4096];
        DWORD bytesRead = 0;
        while (ReadFile(hRead, buf, sizeof(buf), &bytesRead, nullptr) && bytesRead > 0) {
            res.stdoutText.append(buf, bytesRead);
        }
        CloseHandle(hRead);
    }

    if (WaitForSingleObject(pi.hProcess, timeoutMs) == WAIT_TIMEOUT) {
        TerminateProcess(pi.hProcess, 1);
    }
    GetExitCodeProcess(pi.hProcess, &res.exitCode);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return res;
}

ProcessResult RunPowerShellHidden(const std::string& script, DWORD timeoutMs) {
    // Encode UTF-16LE base64? No, pass -NoProfile -NonInteractive -WindowStyle Hidden -ExecutionPolicy Bypass -Command
    std::wstring wScript = Utf8ToWide(script);
    // Use temp .ps1 file to avoid quoting/length issues
    std::string tempPs1 = GetTempDownloadDir() + "\\run_" + std::to_string(GetTickCount64()) + ".ps1";
    std::ofstream ofs(Utf8ToWide(tempPs1), std::ios::binary);
    if (ofs) {
        // UTF-8 BOM for PS 5.1 compatibility
        const unsigned char bom[] = { 0xEF, 0xBB, 0xBF };
        ofs.write(reinterpret_cast<const char*>(bom), 3);
        ofs.write(script.data(), script.size());
        ofs.close();
    }
    std::wstring args = L"-NoProfile -NonInteractive -WindowStyle Hidden -ExecutionPolicy Bypass -File \"" + Utf8ToWide(tempPs1) + L"\"";
    ProcessResult r = RunHiddenProcess(L"powershell.exe", args, timeoutMs, true);
    std::error_code ec;
    fs::remove(Utf8ToWide(tempPs1), ec);
    return r;
}

bool LaunchUnelevatedViaExplorer(const std::wstring& targetPath, const std::wstring& args) {
    std::wstring param = L"\"" + targetPath + L"\"";
    if (!args.empty()) param += L" " + args;
    HINSTANCE h = ShellExecuteW(nullptr, L"open", L"explorer.exe", param.c_str(), nullptr, SW_SHOWNORMAL);
    return reinterpret_cast<intptr_t>(h) > 32;
}

void OpenUrl(const std::string& url) {
    std::wstring w = Utf8ToWide(url);
    ShellExecuteW(nullptr, L"open", w.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

void OpenFolder(const std::string& path) {
    EnsureDir(path);
    std::wstring w = Utf8ToWide(path);
    ShellExecuteW(nullptr, L"open", w.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

std::string PickFileDialog(HWND owner, const wchar_t* title, const wchar_t* filter) {
    wchar_t fileBuf[MAX_PATH * 2]{};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = (DWORD)(sizeof(fileBuf) / sizeof(wchar_t));
    ofn.lpstrTitle = title;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetOpenFileNameW(&ofn)) {
        return WideToUtf8(fileBuf);
    }
    return "";
}

std::string GetSelfExePath() {
    wchar_t buf[MAX_PATH * 2]{};
    DWORD n = GetModuleFileNameW(nullptr, buf, (DWORD)(sizeof(buf) / sizeof(wchar_t)));
    return (n > 0) ? WideToUtf8(buf) : "";
}

static bool ParseUrl(const std::string& url, std::wstring& host, std::wstring& path, INTERNET_PORT& port, bool& isHttps) {
    std::wstring wurl = Utf8ToWide(url);
    URL_COMPONENTS uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t hostBuf[256]{}, pathBuf[4096]{}, extraBuf[2048]{};
    uc.lpszHostName = hostBuf;
    uc.dwHostNameLength = 256;
    uc.lpszUrlPath = pathBuf;
    uc.dwUrlPathLength = 4096;
    uc.lpszExtraInfo = extraBuf;
    uc.dwExtraInfoLength = 2048;
    if (!WinHttpCrackUrl(wurl.c_str(), (DWORD)wurl.size(), 0, &uc)) return false;
    host = hostBuf;
    path = std::wstring(pathBuf) + std::wstring(extraBuf);
    if (path.empty()) path = L"/";
    port = uc.nPort;
    isHttps = (uc.nScheme == INTERNET_SCHEME_HTTPS);
    return true;
}

bool HttpGetString(const std::string& url, std::string& outBody, const std::string& userAgent) {
    outBody.clear();
    std::wstring host, path;
    INTERNET_PORT port = 0;
    bool isHttps = true;
    if (!ParseUrl(url, host, path, port, isHttps)) return false;

    HINTERNET hSession = WinHttpOpen(Utf8ToWide(userAgent).c_str(), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) return false;
    DWORD redirect = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
    WinHttpSetOption(hSession, WINHTTP_OPTION_REDIRECT_POLICY, &redirect, sizeof(redirect));
    WinHttpSetTimeouts(hSession, 10000, 10000, 15000, 30000);

    HINTERNET hConnect = WinHttpConnect(hSession, host.c_str(), port, 0);
    if (!hConnect) { WinHttpCloseHandle(hSession); return false; }

    DWORD flags = isHttps ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (!hRequest) { WinHttpCloseHandle(hConnect); WinHttpCloseHandle(hSession); return false; }

    bool ok = false;
    if (WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(hRequest, nullptr)) {
        DWORD status = 0, stSz = sizeof(status);
        WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &stSz, nullptr);
        if (status >= 200 && status < 300) {
            DWORD avail = 0;
            while (WinHttpQueryDataAvailable(hRequest, &avail) && avail > 0) {
                std::vector<char> buf(avail);
                DWORD read = 0;
                if (!WinHttpReadData(hRequest, buf.data(), avail, &read) || read == 0) break;
                outBody.append(buf.data(), read);
            }
            ok = true;
        }
    }

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return ok;
}

bool DownloadFile(const std::string& url, const std::string& destPath, DownloadProgressFn onProgress, std::string* outError) {
    std::wstring host, path;
    INTERNET_PORT port = 0;
    bool isHttps = true;
    if (!ParseUrl(url, host, path, port, isHttps)) {
        if (outError) *outError = "URL invalida";
        return false;
    }

    HINTERNET hSession = WinHttpOpen(L"Mozilla/5.0 (Windows NT 10.0; Win64; x64) slick-toolbox/2.0",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) {
        if (outError) *outError = "Falha ao iniciar WinHTTP";
        return false;
    }
    DWORD redirect = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
    WinHttpSetOption(hSession, WINHTTP_OPTION_REDIRECT_POLICY, &redirect, sizeof(redirect));
    WinHttpSetTimeouts(hSession, 15000, 15000, 30000, 120000);

    HINTERNET hConnect = WinHttpConnect(hSession, host.c_str(), port, 0);
    if (!hConnect) {
        WinHttpCloseHandle(hSession);
        if (outError) *outError = "Falha ao conectar ao servidor";
        return false;
    }

    DWORD flags = isHttps ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (!hRequest) {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        if (outError) *outError = "Falha ao criar requisicao HTTP";
        return false;
    }

    bool ok = false;
    if (WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(hRequest, nullptr)) {
        DWORD status = 0, stSz = sizeof(status);
        WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &stSz, nullptr);
        if (status >= 200 && status < 300) {
            uint64_t total = 0;
            wchar_t lenBuf[64]{};
            DWORD lenSz = sizeof(lenBuf);
            if (WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_CONTENT_LENGTH, nullptr, lenBuf, &lenSz, nullptr)) {
                total = _wcstoui64(lenBuf, nullptr, 10);
            }

            std::wstring wDest = Utf8ToWide(destPath);
            std::error_code ec;
            fs::create_directories(fs::path(wDest).parent_path(), ec);
            std::ofstream ofs(wDest, std::ios::binary | std::ios::trunc);
            if (ofs) {
                uint64_t downloaded = 0;
                char buf[65536];
                DWORD read = 0;
                ok = true;
                while (WinHttpReadData(hRequest, buf, sizeof(buf), &read) && read > 0) {
                    ofs.write(buf, read);
                    downloaded += read;
                    if (onProgress) onProgress(downloaded, total);
                }
                ofs.close();
                if (downloaded < 4096) {
                    ok = false;
                    if (outError) *outError = "Arquivo baixado vazio ou incompleto";
                    fs::remove(wDest, ec);
                }
            } else {
                if (outError) *outError = "Falha ao gravar arquivo em disco";
            }
        } else {
            if (outError) *outError = "Servidor retornou HTTP " + std::to_string(status);
        }
    } else {
        if (outError) *outError = "Erro de rede ao baixar arquivo";
    }

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return ok;
}

bool FileExists(const std::string& path) {
    std::error_code ec;
    return fs::exists(Utf8ToWide(path), ec);
}

uint64_t GetFolderSize(const std::wstring& path) {
    uint64_t total = 0;
    std::error_code ec;
    if (!fs::exists(path, ec)) return 0;
    for (auto it = fs::recursive_directory_iterator(path, fs::directory_options::skip_permission_denied, ec);
         it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (ec) { ec.clear(); continue; }
        if (it->is_regular_file(ec)) {
            total += it->file_size(ec);
        }
    }
    return total;
}

uint64_t CleanFolderContents(const std::wstring& path, bool recursive) {
    uint64_t freed = 0;
    std::error_code ec;
    if (!fs::exists(path, ec)) return 0;
    if (recursive) {
        for (auto it = fs::recursive_directory_iterator(path, fs::directory_options::skip_permission_denied, ec);
             it != fs::recursive_directory_iterator(); it.increment(ec)) {
            if (ec) { ec.clear(); continue; }
            if (it->is_regular_file(ec)) {
                uint64_t sz = it->file_size(ec);
                if (fs::remove(it->path(), ec)) freed += sz;
            }
        }
        // Try removing empty subdirectories
        for (auto& entry : fs::directory_iterator(path, fs::directory_options::skip_permission_denied, ec)) {
            if (entry.is_directory(ec)) {
                fs::remove_all(entry.path(), ec);
            }
        }
    } else {
        for (auto& entry : fs::directory_iterator(path, fs::directory_options::skip_permission_denied, ec)) {
            if (entry.is_regular_file(ec)) {
                uint64_t sz = entry.file_size(ec);
                if (fs::remove(entry.path(), ec)) freed += sz;
            }
        }
    }
    return freed;
}

void TrimString(std::string& s) {
    while (!s.empty() && std::isspace((unsigned char)s.front())) s.erase(s.begin());
    while (!s.empty() && std::isspace((unsigned char)s.back())) s.pop_back();
}

std::string ToLowerAscii(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return s;
}

} // namespace slick
