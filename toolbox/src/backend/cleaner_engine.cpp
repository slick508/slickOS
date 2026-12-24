#include "backend/cleaner_engine.h"
#include "core/win_utils.h"

#include <shellapi.h>
#include <shlobj.h>
#include <filesystem>

namespace fs = std::filesystem;

namespace slick {

static std::vector<std::wstring> GetBrowserCacheDirs() {
    std::vector<std::wstring> dirs;
    wchar_t localApp[MAX_PATH]{};
    if (!GetEnvironmentVariableW(L"LOCALAPPDATA", localApp, MAX_PATH)) return dirs;
    std::wstring base = localApp;

    const wchar_t* chromiumRoots[] = {
        L"\\Google\\Chrome\\User Data",
        L"\\BraveSoftware\\Brave-Browser\\User Data",
        L"\\Microsoft\\Edge\\User Data"
    };
    const wchar_t* cacheSubs[] = {
        L"\\Cache\\Cache_Data",
        L"\\Code Cache",
        L"\\GPUCache",
        L"\\ShaderCache"
    };
    for (const wchar_t* root : chromiumRoots) {
        std::wstring rootPath = base + root;
        std::error_code ec;
        if (!fs::exists(rootPath, ec)) continue;
        for (auto& e : fs::directory_iterator(rootPath, fs::directory_options::skip_permission_denied, ec)) {
            if (!e.is_directory(ec)) continue;
            std::wstring prof = e.path().filename().wstring();
            if (prof == L"Default" || prof.rfind(L"Profile ", 0) == 0) {
                for (const wchar_t* sub : cacheSubs) {
                    std::wstring cp = e.path().wstring() + sub;
                    if (fs::exists(cp, ec)) dirs.push_back(cp);
                }
            }
        }
    }

    // Firefox cache2 only (never touches logins/cookies/places)
    wchar_t appData[MAX_PATH]{};
    if (GetEnvironmentVariableW(L"LOCALAPPDATA", appData, MAX_PATH)) {
        std::wstring ffRoot = std::wstring(appData) + L"\\Mozilla\\Firefox\\Profiles";
        std::error_code ec;
        if (fs::exists(ffRoot, ec)) {
            for (auto& e : fs::directory_iterator(ffRoot, fs::directory_options::skip_permission_denied, ec)) {
                if (e.is_directory(ec)) {
                    std::wstring c2 = e.path().wstring() + L"\\cache2";
                    if (fs::exists(c2, ec)) dirs.push_back(c2);
                }
            }
        }
    }
    return dirs;
}

static uint64_t GetRecycleBinSize() {
    SHQUERYRBINFO info{};
    info.cbSize = sizeof(info);
    if (SUCCEEDED(SHQueryRecycleBinW(nullptr, &info))) {
        return (uint64_t)info.i64Size;
    }
    return 0;
}

CleanerEngine::CleanerEngine() {
    m_categories = {
        { "temp", "Arquivos temporários", "%TEMP% do usuário e C:\\Windows\\Temp.", true, 0 },
        { "wu", "Cache do Windows Update", "Arquivos baixados em SoftwareDistribution\\Download.", true, 0 },
        { "browsers", "Cache de navegadores", "Apenas cache (mantém senhas, cookies e logins).", true, 0 },
        { "recycle", "Lixeira", "Itens removidos aguardando exclusão definitiva.", false, 0 },
        { "thumbs", "Cache de miniaturas", "Arquivos thumbcache_*.db do Explorador.", true, 0 },
        { "prefetch", "Prefetch", "Cache antigo em C:\\Windows\\Prefetch.", false, 0 },
    };
}

CleanerEngine::~CleanerEngine() {
    if (m_worker.joinable()) m_worker.join();
}

std::string CleanerEngine::GetStatusText() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_status;
}

uint64_t CleanerEngine::GetSelectedTotal() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    uint64_t total = 0;
    for (const auto& c : m_categories) {
        if (c.selected) total += c.bytes;
    }
    return total;
}

void CleanerEngine::StartScan() {
    if (m_busy.exchange(true)) return;
    m_cleaning.store(false);
    if (m_worker.joinable()) m_worker.join();
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_status = "Analisando espaço recuperável...";
    }

    m_worker = std::thread([this]() {
        wchar_t winDir[MAX_PATH]{}, tmpDir[MAX_PATH]{}, localApp[MAX_PATH]{};
        GetWindowsDirectoryW(winDir, MAX_PATH);
        GetTempPathW(MAX_PATH, tmpDir);
        GetEnvironmentVariableW(L"LOCALAPPDATA", localApp, MAX_PATH);

        uint64_t szTemp = GetFolderSize(tmpDir) + GetFolderSize(std::wstring(winDir) + L"\\Temp");
        uint64_t szWu = GetFolderSize(std::wstring(winDir) + L"\\SoftwareDistribution\\Download");
        uint64_t szBrowser = 0;
        for (const auto& d : GetBrowserCacheDirs()) szBrowser += GetFolderSize(d);
        uint64_t szRecycle = GetRecycleBinSize();

        uint64_t szThumbs = 0;
        std::wstring thumbDir = std::wstring(localApp) + L"\\Microsoft\\Windows\\Explorer";
        std::error_code ec;
        if (fs::exists(thumbDir, ec)) {
            for (auto& e : fs::directory_iterator(thumbDir, fs::directory_options::skip_permission_denied, ec)) {
                if (e.is_regular_file(ec) && e.path().filename().wstring().rfind(L"thumbcache_", 0) == 0) {
                    szThumbs += e.file_size(ec);
                }
            }
        }
        uint64_t szPrefetch = GetFolderSize(std::wstring(winDir) + L"\\Prefetch");

        {
            std::lock_guard<std::mutex> lock(m_mutex);
            for (auto& c : m_categories) {
                if (c.id == "temp") c.bytes = szTemp;
                else if (c.id == "wu") c.bytes = szWu;
                else if (c.id == "browsers") c.bytes = szBrowser;
                else if (c.id == "recycle") c.bytes = szRecycle;
                else if (c.id == "thumbs") c.bytes = szThumbs;
                else if (c.id == "prefetch") c.bytes = szPrefetch;
            }
            m_status = "Análise concluída.";
        }
        m_busy.store(false);
    });
}

void CleanerEngine::StartClean() {
    if (m_busy.exchange(true)) return;
    m_cleaning.store(true);
    if (m_worker.joinable()) m_worker.join();
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_status = "Limpando categorias selecionadas...";
    }

    m_worker = std::thread([this]() {
        std::vector<std::string> selected;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            for (const auto& c : m_categories) if (c.selected) selected.push_back(c.id);
        }

        wchar_t winDir[MAX_PATH]{}, tmpDir[MAX_PATH]{}, localApp[MAX_PATH]{};
        GetWindowsDirectoryW(winDir, MAX_PATH);
        GetTempPathW(MAX_PATH, tmpDir);
        GetEnvironmentVariableW(L"LOCALAPPDATA", localApp, MAX_PATH);

        uint64_t freed = 0;
        for (const auto& id : selected) {
            if (id == "temp") {
                freed += CleanFolderContents(tmpDir, true);
                freed += CleanFolderContents(std::wstring(winDir) + L"\\Temp", true);
            } else if (id == "wu") {
                ServiceStop(L"wuauserv");
                freed += CleanFolderContents(std::wstring(winDir) + L"\\SoftwareDistribution\\Download", true);
            } else if (id == "browsers") {
                for (const auto& d : GetBrowserCacheDirs()) freed += CleanFolderContents(d, true);
            } else if (id == "recycle") {
                uint64_t before = GetRecycleBinSize();
                SHEmptyRecycleBinW(nullptr, nullptr, SHERB_NOCONFIRMATION | SHERB_NOPROGRESSUI | SHERB_NOSOUND);
                freed += before;
            } else if (id == "thumbs") {
                std::wstring thumbDir = std::wstring(localApp) + L"\\Microsoft\\Windows\\Explorer";
                std::error_code ec;
                if (fs::exists(thumbDir, ec)) {
                    for (auto& e : fs::directory_iterator(thumbDir, fs::directory_options::skip_permission_denied, ec)) {
                        if (e.is_regular_file(ec) && e.path().filename().wstring().rfind(L"thumbcache_", 0) == 0) {
                            uint64_t sz = e.file_size(ec);
                            if (fs::remove(e.path(), ec)) freed += sz;
                        }
                    }
                }
            } else if (id == "prefetch") {
                freed += CleanFolderContents(std::wstring(winDir) + L"\\Prefetch", false);
            }
        }

        m_lastFreed.store(freed);
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            for (auto& c : m_categories) {
                if (c.selected) c.bytes = 0;
            }
            m_status = "Limpeza concluída: " + FormatBytes(freed) + " liberados.";
        }
        m_cleaning.store(false);
        m_busy.store(false);
    });
}

} // namespace slick
