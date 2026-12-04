#include "modules/modules.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include <psapi.h>
#include <tlhelp32.h>
#include <windows.h>

#include "core/text.hpp"
#include "ui/widgets.hpp"

namespace baseline::modules {

namespace {

struct ProcessEntry {
    std::wstring name;
    std::uint64_t working_set{0};
};

double cpu_usage(std::uint64_t& previous_idle, std::uint64_t& previous_kernel, std::uint64_t& previous_user) {
    FILETIME idle_time{};
    FILETIME kernel_time{};
    FILETIME user_time{};
    if (!GetSystemTimes(&idle_time, &kernel_time, &user_time)) {
        return 0.0;
    }
    const auto to_integer = [](const FILETIME& value) {
        ULARGE_INTEGER integer{};
        integer.LowPart = value.dwLowDateTime;
        integer.HighPart = value.dwHighDateTime;
        return integer.QuadPart;
    };
    const std::uint64_t idle = to_integer(idle_time);
    const std::uint64_t kernel = to_integer(kernel_time);
    const std::uint64_t user = to_integer(user_time);
    const std::uint64_t idle_delta = idle - previous_idle;
    const std::uint64_t total_delta = (kernel - previous_kernel) + (user - previous_user);
    previous_idle = idle;
    previous_kernel = kernel;
    previous_user = user;
    if (total_delta == 0) {
        return 0.0;
    }
    return 100.0 * static_cast<double>(total_delta - idle_delta) / static_cast<double>(total_delta);
}

std::vector<ProcessEntry> top_processes() {
    std::vector<ProcessEntry> entries;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return entries;
    }
    PROCESSENTRY32W process{};
    process.dwSize = sizeof(process);
    if (Process32FirstW(snapshot, &process) == TRUE) {
        do {
            HANDLE handle = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, process.th32ProcessID);
            if (handle == nullptr) {
                continue;
            }
            PROCESS_MEMORY_COUNTERS counters{};
            if (GetProcessMemoryInfo(handle, &counters, sizeof(counters))) {
                entries.push_back({process.szExeFile, static_cast<std::uint64_t>(counters.WorkingSetSize)});
            }
            CloseHandle(handle);
        } while (Process32NextW(snapshot, &process) == TRUE);
    }
    CloseHandle(snapshot);
    std::sort(entries.begin(), entries.end(),
              [](const ProcessEntry& left, const ProcessEntry& right) { return left.working_set > right.working_set; });
    if (entries.size() > 5) {
        entries.resize(5);
    }
    return entries;
}

}

void monitor(Console& console) {
    std::uint64_t previous_idle = 0;
    std::uint64_t previous_kernel = 0;
    std::uint64_t previous_user = 0;
    cpu_usage(previous_idle, previous_kernel, previous_user);

    console.hide_cursor();
    for (int frame = 0; frame < 20; ++frame) {
        const double cpu = cpu_usage(previous_idle, previous_kernel, previous_user);
        MEMORYSTATUSEX memory{};
        memory.dwLength = sizeof(memory);
        GlobalMemoryStatusEx(&memory);
        const double memory_percent = static_cast<double>(memory.dwMemoryLoad);
        const std::uint64_t memory_used = memory.ullTotalPhys - memory.ullAvailPhys;

        ULARGE_INTEGER free_bytes{};
        ULARGE_INTEGER total_bytes{};
        GetDiskFreeSpaceExW(L"C:\\", &free_bytes, &total_bytes, nullptr);
        const double disk_percent = total_bytes.QuadPart == 0
                                        ? 0.0
                                        : 100.0 * static_cast<double>(total_bytes.QuadPart - free_bytes.QuadPart) /
                                              static_cast<double>(total_bytes.QuadPart);

        console.clear();
        ui::banner(console);
        ui::heading(console, L"LIVE PERFORMANCE");
        console.set(Color::normal);
        console.write(L"  CPU      ");
        console.set(Color::accent);
        console.write(ui::bar(cpu, 30));
        console.reset();
        console.line(L"  " + std::to_wstring(static_cast<int>(cpu)) + L"%");

        console.set(Color::normal);
        console.write(L"  Memory   ");
        console.set(Color::accent);
        console.write(ui::bar(memory_percent, 30));
        console.reset();
        console.line(L"  " + std::to_wstring(static_cast<int>(memory_percent)) + L"%   " +
                     text::format_bytes(memory_used) + L" / " + text::format_bytes(memory.ullTotalPhys));

        console.set(Color::normal);
        console.write(L"  Disk C:  ");
        console.set(Color::accent);
        console.write(ui::bar(disk_percent, 30));
        console.reset();
        console.line(L"  " + std::to_wstring(static_cast<int>(disk_percent)) + L"% used");

        console.line();
        console.set(Color::strong);
        console.line(L"  Top processes by memory");
        console.reset();
        for (const auto& entry : top_processes()) {
            console.set(Color::muted);
            console.write(L"    " + entry.name);
            console.set(Color::normal);
            console.line(L"   " + text::format_bytes(entry.working_set));
            console.reset();
        }
        ui::footer(console, L"Refreshing every 700 ms. Esc returns to the menu.");
        Sleep(700);
        if ((GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0) {
            break;
        }
    }
    console.show_cursor();
}

}
