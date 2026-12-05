#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace baseline {

struct Snapshot {
    std::wstring product_name;
    std::wstring display_version;
    std::wstring build;
    std::wstring cpu;
    std::wstring gpu;
    std::wstring computer_name;
    std::wstring user_name;
    std::uint64_t memory_bytes{0};
    std::uint64_t uptime_ms{0};
    bool administrator{false};
    bool user_administrator{false};
};

bool is_administrator();
bool is_windows_11();
bool is_user_administrator();
bool relaunch_elevated();
Snapshot collect_snapshot();
std::wstring activation_summary();
std::wstring pending_reboot_summary();
std::wstring secure_boot_summary();
std::vector<std::wstring> disk_summary();
bool process_running(std::wstring_view name);

}
