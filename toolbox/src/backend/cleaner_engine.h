#pragma once
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace slick {

struct CleanerCategory {
    std::string id;
    std::string name;
    std::string description;
    bool selected = true;
    uint64_t bytes = 0;
};

class CleanerEngine {
public:
    CleanerEngine();
    ~CleanerEngine();

    void StartScan();
    void StartClean();
    bool IsBusy() const { return m_busy.load(); }
    bool IsCleaning() const { return m_cleaning.load(); }
    std::string GetStatusText() const;
    uint64_t GetLastFreed() const { return m_lastFreed.load(); }
    uint64_t GetSelectedTotal() const;

    std::vector<CleanerCategory>& Categories() { return m_categories; }
    std::mutex& Mutex() { return m_mutex; }

private:
    std::vector<CleanerCategory> m_categories;
    mutable std::mutex m_mutex;
    std::atomic<bool> m_busy{ false };
    std::atomic<bool> m_cleaning{ false };
    std::atomic<uint64_t> m_lastFreed{ 0 };
    std::string m_status;
    std::thread m_worker;
};

} // namespace slick
