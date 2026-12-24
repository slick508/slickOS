#pragma once
#include <windows.h>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace slick {

std::wstring Utf8ToWide(const std::string& s);
std::string WideToUtf8(const std::wstring& w);

std::string GetAppDataDir();
std::string GetBackupDir();
std::string GetLogDir();
std::string GetBiosDir();
std::string GetTempDownloadDir();
void EnsureDir(const std::string& path);

std::string FormatBytes(uint64_t bytes);
std::string CurrentTimestamp();

// Registry helpers (UTF-8 strings/paths)
bool RegKeyExists(HKEY root, const wchar_t* subKey);
bool RegReadDword(HKEY root, const wchar_t* subKey, const wchar_t* valueName, DWORD& outVal);
bool RegWriteDword(HKEY root, const wchar_t* subKey, const wchar_t* valueName, DWORD val);
bool RegReadString(HKEY root, const wchar_t* subKey, const wchar_t* valueName, std::string& outVal);
bool RegWriteString(HKEY root, const wchar_t* subKey, const wchar_t* valueName, const std::string& val);
bool RegDeleteValueKey(HKEY root, const wchar_t* subKey, const wchar_t* valueName);
bool RegDeleteTreeKey(HKEY root, const wchar_t* subKey);

// Service helpers (direct SCM API, zero cmd popups)
bool ServiceExists(const wchar_t* name);
bool ServiceGetStartType(const wchar_t* name, DWORD& outStartType);
bool ServiceSetStartType(const wchar_t* name, DWORD startType);
bool ServiceStop(const wchar_t* name);

// Hidden process execution (CREATE_NO_WINDOW)
struct ProcessResult {
    bool started = false;
    DWORD exitCode = 0;
    std::string stdoutText;
};
ProcessResult RunHiddenProcess(const std::wstring& exe, const std::wstring& args, DWORD timeoutMs = 60000, bool captureOutput = false);
ProcessResult RunPowerShellHidden(const std::string& script, DWORD timeoutMs = 60000);
bool LaunchUnelevatedViaExplorer(const std::wstring& targetPath, const std::wstring& args = L"");

// Shell / File Dialog helpers
void OpenUrl(const std::string& url);
void OpenFolder(const std::string& path);
std::string PickFileDialog(HWND owner, const wchar_t* title, const wchar_t* filter);
std::string GetSelfExePath();

// Native WinHTTP HTTPS client (TLS 1.2+, follows redirects, zero curl/powershell popups)
using DownloadProgressFn = std::function<void(uint64_t downloaded, uint64_t total)>;
bool HttpGetString(const std::string& url, std::string& outBody, const std::string& userAgent = "slick-toolbox/2.0");
bool DownloadFile(const std::string& url, const std::string& destPath, DownloadProgressFn onProgress = nullptr, std::string* outError = nullptr);

// File & path helpers
bool FileExists(const std::string& path);
uint64_t GetFolderSize(const std::wstring& path);
uint64_t CleanFolderContents(const std::wstring& path, bool recursive = true);
void TrimString(std::string& s);
std::string ToLowerAscii(std::string s);

} // namespace slick
