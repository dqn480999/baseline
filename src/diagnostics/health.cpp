#include "diagnostics/health.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <functional>
#include <iterator>
#include <optional>
#include <string>

#include <tlhelp32.h>
#include <windows.h>

#include "core/log.hpp"
#include "core/paths.hpp"
#include "core/process.hpp"
#include "core/registry.hpp"
#include "core/service.hpp"
#include "core/system.hpp"
#include "core/system.hpp"
#include "core/text.hpp"
#include "ui/widgets.hpp"

namespace baseline::health {

namespace {

const wchar_t* const group_system = L"System";
const wchar_t* const group_security = L"Security";
const wchar_t* const group_storage = L"Storage";
const wchar_t* const group_network = L"Network";
const wchar_t* const group_processes = L"Processes";
const wchar_t* const group_hygiene = L"Hygiene";

struct Entry {
    std::wstring group;
    std::wstring name;
    std::function<Result()> check;
};

Result make(const std::wstring& group, const std::wstring& name, Status status, const std::wstring& message,
            const std::wstring& detail = L"") {
    Result result;
    result.group = group;
    result.name = name;
    result.status = status;
    result.message = message;
    result.detail = detail;
    return result;
}

std::vector<std::wstring> powershell_lines(const std::wstring& script) {
    const ProcessResult result = run_powershell(script);
    return text::lines(result.output);
}

std::optional<long long> parse_signed(const std::wstring& value) {
    try {
        return std::stoll(value);
    } catch (...) {
        return std::nullopt;
    }
}

bool contains_ci(const std::wstring& haystack, const std::wstring& needle) {
    return text::lower(haystack).find(text::lower(needle)) != std::wstring::npos;
}

std::size_t count_registry_values(HKEY root, const std::wstring& subkey) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(root, subkey.c_str(), 0, KEY_READ | KEY_WOW64_64KEY, &key) != ERROR_SUCCESS) {
        return 0;
    }
    DWORD values = 0;
    const LSTATUS status = RegQueryInfoKeyW(key, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, &values,
                                            nullptr, nullptr, nullptr, nullptr);
    RegCloseKey(key);
    return status == ERROR_SUCCESS ? values : 0;
}

std::size_t count_files(const std::filesystem::path& directory) {
    std::error_code error;
    if (!std::filesystem::exists(directory, error)) {
        return 0;
    }
    std::size_t count = 0;
    for (const auto& entry : std::filesystem::directory_iterator(directory, error)) {
        (void)entry;
        if (error) {
            break;
        }
        ++count;
    }
    return count;
}

std::uintmax_t directory_size(const std::filesystem::path& directory, std::size_t limit = 200000) {
    std::error_code error;
    if (!std::filesystem::exists(directory, error)) {
        return 0;
    }
    std::uintmax_t total = 0;
    std::size_t visited = 0;
    for (std::filesystem::recursive_directory_iterator iterator(directory,
                                                                 std::filesystem::directory_options::skip_permission_denied,
                                                                 error),
         end;
         iterator != end && !error && visited < limit; iterator.increment(error), ++visited) {
        if (iterator->is_regular_file(error) && !error) {
            total += iterator->file_size(error);
            error.clear();
        }
    }
    return total;
}

std::wstring make_detail(const std::vector<std::wstring>& lines, std::size_t maximum = 6) {
    std::wstring detail;
    for (std::size_t index = 0; index < lines.size() && index < maximum; ++index) {
        if (lines[index].empty()) {
            continue;
        }
        if (!detail.empty()) {
            detail += L"; ";
        }
        detail += lines[index];
    }
    return detail;
}

Result check_os() {
    const Snapshot snapshot = collect_snapshot();
    long long build = 0;
    try {
        build = std::stoll(snapshot.build);
    } catch (...) {
        build = 0;
    }
    const std::wstring detail = snapshot.product_name + L" " + snapshot.build;
    if (build >= 22000) {
        return make(group_system, L"Windows version", Status::pass, L"Windows 11 or newer", detail);
    }
    if (build >= 17763) {
        return make(group_system, L"Windows version", Status::pass, L"Supported Windows 10 build", detail);
    }
    return make(group_system, L"Windows version", Status::fail, L"Outdated or unsupported Windows build", detail);
}


Result check_cpu_load() {
    const auto lines = powershell_lines(
        L"(Get-CimInstance Win32_Processor -ErrorAction SilentlyContinue | Measure-Object -Property LoadPercentage "
        L"-Average).Average");
    const auto value = lines.empty() ? std::nullopt : parse_signed(lines.front());
    if (!value.has_value()) {
        return make(group_system, L"CPU load", Status::skip, L"CPU load is unavailable");
    }
    const std::wstring detail = std::to_wstring(value.value()) + L"%";
    if (value.value() >= 90) {
        return make(group_system, L"CPU load", Status::warn, L"CPU is under heavy load", detail);
    }
    return make(group_system, L"CPU load", Status::pass, L"CPU load is normal", detail);
}

Result check_windows_update() {
    const auto state = service::state(L"wuauserv");
    if (!state.has_value()) {
        return make(group_system, L"Windows Update", Status::skip, L"Update service is not present");
    }
    if (state.value() == L"running") {
        return make(group_system, L"Windows Update", Status::pass, L"Update service is running");
    }
    return make(group_system, L"Windows Update", Status::warn, L"Update service is stopped");
}

Result check_driver_errors() {
    const auto lines = powershell_lines(
        L"(Get-PnpDevice -Status Error -ErrorAction SilentlyContinue | Measure-Object).Count");
    const auto count = lines.empty() ? std::nullopt : parse_signed(lines.front());
    if (!count.has_value()) {
        return make(group_system, L"Driver errors", Status::skip, L"Driver information is unavailable");
    }
    if (count.value() > 0) {
        return make(group_system, L"Driver errors", Status::warn, L"Devices report driver errors",
                    std::to_wstring(count.value()) + L" devices");
    }
    return make(group_system, L"Driver errors", Status::pass, L"No driver errors reported");
}

Result check_risky_ports() {
    const auto lines = powershell_lines(
        L"(Get-NetTCPConnection -State Listen -ErrorAction SilentlyContinue | Where-Object { "
        L"@(3389,445,5900) -contains $_.LocalPort } | Measure-Object).Count");
    const auto count = lines.empty() ? std::nullopt : parse_signed(lines.front());
    if (!count.has_value()) {
        return make(group_security, L"Risky listening ports", Status::skip, L"Port information is unavailable");
    }
    if (count.value() > 0) {
        return make(group_security, L"Risky listening ports", Status::warn, L"RDP, SMB or VNC is listening",
                    std::to_wstring(count.value()) + L" ports");
    }
    return make(group_security, L"Risky listening ports", Status::pass, L"No risky ports are listening");
}

Result check_memory() {
    MEMORYSTATUSEX memory{};
    memory.dwLength = sizeof(memory);
    if (!GlobalMemoryStatusEx(&memory)) {
        return make(group_system, L"Memory pressure", Status::skip, L"Cannot read memory status");
    }
    const std::wstring detail = std::to_wstring(memory.dwMemoryLoad) + L"% used";
    if (memory.dwMemoryLoad >= 95) {
        return make(group_system, L"Memory pressure", Status::fail, L"Memory is nearly exhausted", detail);
    }
    if (memory.dwMemoryLoad >= 85) {
        return make(group_system, L"Memory pressure", Status::warn, L"High memory usage", detail);
    }
    return make(group_system, L"Memory pressure", Status::pass, L"Memory usage is normal", detail);
}

Result check_uptime() {
    const Snapshot snapshot = collect_snapshot();
    const unsigned long long days = snapshot.uptime_ms / 86400000ULL;
    const std::wstring detail = text::format_duration(snapshot.uptime_ms);
    if (days >= 30) {
        return make(group_system, L"Uptime", Status::warn, L"Restart recommended", detail);
    }
    return make(group_system, L"Uptime", Status::pass, L"Uptime is normal", detail);
}

Result check_pending_reboot() {
    const std::wstring state = pending_reboot_summary();
    if (state == L"Pending") {
        return make(group_system, L"Pending reboot", Status::warn, L"Restart required to finish updates");
    }
    return make(group_system, L"Pending reboot", Status::pass, L"No pending reboot");
}

Result check_secure_boot() {
    const std::wstring state = secure_boot_summary();
    if (state == L"Enabled") {
        return make(group_system, L"Secure Boot", Status::pass, L"Secure Boot is enabled");
    }
    if (state == L"Disabled") {
        return make(group_system, L"Secure Boot", Status::warn, L"Secure Boot is disabled");
    }
    return make(group_system, L"Secure Boot", Status::skip, L"Secure Boot state is unavailable");
}

Result check_critical_services() {
    const wchar_t* names[] = {L"RpcSs", L"DcomLaunch", L"EventLog", L"BFE", L"mpssvc"};
    std::vector<std::wstring> stopped;
    for (const wchar_t* name : names) {
        const auto state = service::state(name);
        if (state.has_value() && state.value() != L"running") {
            stopped.push_back(std::wstring(name) + L": " + state.value());
        }
    }
    if (!stopped.empty()) {
        return make(group_system, L"Critical services", Status::fail, L"Essential services are not running",
                    make_detail(stopped));
    }
    return make(group_system, L"Critical services", Status::pass, L"Essential services are running");
}

Result check_time_service() {
    const auto state = service::state(L"w32time");
    if (!state.has_value()) {
        return make(group_system, L"Time synchronization", Status::skip, L"Time service is not present");
    }
    if (state.value() == L"running") {
        return make(group_system, L"Time synchronization", Status::pass, L"Time synchronization is active");
    }
    return make(group_system, L"Time synchronization", Status::warn, L"Time service is stopped");
}

Result check_recent_errors() {
    const auto lines = powershell_lines(
        L"(Get-WinEvent -FilterHashtable @{LogName='System';Level=1,2;StartTime=(Get-Date).AddHours(-24)} "
        L"-ErrorAction SilentlyContinue | Measure-Object).Count");
    const auto count = lines.empty() ? std::nullopt : parse_signed(lines.front());
    if (!count.has_value()) {
        return make(group_system, L"Recent system errors", Status::skip, L"Event log is unavailable");
    }
    const std::wstring detail = std::to_wstring(count.value()) + L" errors in 24 hours";
    if (count.value() >= 100) {
        return make(group_system, L"Recent system errors", Status::fail, L"Many system errors", detail);
    }
    if (count.value() >= 20) {
        return make(group_system, L"Recent system errors", Status::warn, L"Elevated system error count", detail);
    }
    return make(group_system, L"Recent system errors", Status::pass, L"System error count is normal", detail);
}

Result check_defender() {
    const auto lines = powershell_lines(
        L"$status = Get-MpComputerStatus -ErrorAction SilentlyContinue; if ($null -eq $status) { 'unavailable' } "
        L"else { [string]$status.RealTimeProtectionEnabled + '|' + [string]$status.AntivirusEnabled }");
    if (lines.empty() || contains_ci(lines.front(), L"unavailable")) {
        return make(group_security, L"Defender protection", Status::skip, L"Defender status is unavailable");
    }
    if (contains_ci(lines.front(), L"True|True")) {
        return make(group_security, L"Defender protection", Status::pass, L"Real-time protection is enabled");
    }
    return make(group_security, L"Defender protection", Status::warn, L"Real-time protection is disabled",
                lines.front());
}

Result check_firewall() {
    const auto lines = powershell_lines(
        L"(Get-NetFirewallProfile -ErrorAction SilentlyContinue | Where-Object { $_.Enabled -eq $false } | "
        L"Measure-Object).Count");
    const auto count = lines.empty() ? std::nullopt : parse_signed(lines.front());
    if (!count.has_value()) {
        return make(group_security, L"Firewall", Status::skip, L"Firewall status is unavailable");
    }
    if (count.value() == 0) {
        return make(group_security, L"Firewall", Status::pass, L"All profiles are enabled");
    }
    return make(group_security, L"Firewall", Status::warn, L"One or more firewall profiles are disabled",
                std::to_wstring(count.value()) + L" profiles");
}

Result check_uac() {
    const auto value = registry::get_dword(HKEY_LOCAL_MACHINE,
                                            L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies\\System",
                                            L"EnableLUA");
    if (!value.has_value()) {
        return make(group_security, L"User Account Control", Status::skip, L"UAC setting is unavailable");
    }
    if (value.value() != 0) {
        return make(group_security, L"User Account Control", Status::pass, L"UAC is enabled");
    }
    return make(group_security, L"User Account Control", Status::fail, L"UAC is disabled");
}

Result check_rdp() {
    const auto value = registry::get_dword(HKEY_LOCAL_MACHINE,
                                            L"SYSTEM\\CurrentControlSet\\Control\\Terminal Server",
                                            L"fDenyTSConnections");
    if (!value.has_value()) {
        return make(group_security, L"Remote Desktop", Status::skip, L"RDP setting is unavailable");
    }
    if (value.value() == 1) {
        return make(group_security, L"Remote Desktop", Status::pass, L"Remote Desktop is disabled");
    }
    return make(group_security, L"Remote Desktop", Status::warn, L"Remote Desktop is enabled");
}

Result check_secure_dns() {
    const auto policy = registry::get_dword(HKEY_LOCAL_MACHINE,
                                             L"SOFTWARE\\Policies\\Microsoft\\Windows\\System",
                                             L"EnableSmartScreen");
    const auto apphost = registry::get_dword(HKEY_CURRENT_USER,
                                              L"Software\\Microsoft\\Windows\\CurrentVersion\\AppHost",
                                              L"EnableWebContentEvaluation");
    const auto level = registry::get_string(HKEY_CURRENT_USER,
                                             L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer",
                                             L"SmartScreenEnabled");
    const bool enforced = (policy.has_value() && policy.value() != 0) ||
                          (apphost.has_value() && apphost.value() != 0) ||
                          (level.has_value() && (level.value() == L"RequireAdmin" || level.value() == L"Warn"));
    if (enforced) {
        return make(group_security, L"SmartScreen", Status::pass, L"SmartScreen is enforced");
    }
    return make(group_security, L"SmartScreen", Status::warn, L"SmartScreen is not enforced");
}

Result check_hosts_file() {
    std::ifstream stream(std::filesystem::path(L"C:\\Windows\\System32\\drivers\\etc\\hosts"));
    if (!stream) {
        return make(group_security, L"Hosts file", Status::skip, L"Hosts file is unavailable");
    }
    std::size_t active = 0;
    std::string line;
    while (std::getline(stream, line)) {
        const std::size_t start = line.find_first_not_of(" \t\r");
        if (start == std::string::npos || line[start] == '#') {
            continue;
        }
        ++active;
    }
    const std::wstring detail = std::to_wstring(active) + L" active entries";
    if (active > 200) {
        return make(group_security, L"Hosts file", Status::warn, L"Unusually large hosts file", detail);
    }
    return make(group_security, L"Hosts file", Status::pass, L"Hosts file looks normal", detail);
}

Result check_disk_space() {
    std::vector<std::wstring> low;
    std::vector<std::wstring> critical;
    for (const auto& line : disk_summary()) {
        const std::size_t separator = line.find(L' ');
        if (separator == std::wstring::npos) {
            continue;
        }
        const std::wstring root = line.substr(0, separator);
        ULARGE_INTEGER free_bytes{};
        ULARGE_INTEGER total_bytes{};
        if (!GetDiskFreeSpaceExW(root.c_str(), &free_bytes, &total_bytes, nullptr) || total_bytes.QuadPart == 0) {
            continue;
        }
        const unsigned long long percent = free_bytes.QuadPart * 100ULL / total_bytes.QuadPart;
        if (percent < 5) {
            critical.push_back(root + L" " + std::to_wstring(percent) + L"% free");
        } else if (percent < 10) {
            low.push_back(root + L" " + std::to_wstring(percent) + L"% free");
        }
    }
    if (!critical.empty()) {
        return make(group_storage, L"Free disk space", Status::fail, L"Critically low disk space",
                    make_detail(critical));
    }
    if (!low.empty()) {
        return make(group_storage, L"Free disk space", Status::warn, L"Low disk space", make_detail(low));
    }
    return make(group_storage, L"Free disk space", Status::pass, L"Disk space is sufficient");
}

Result check_smart() {
    const auto lines = powershell_lines(
        L"Get-PhysicalDisk -ErrorAction SilentlyContinue | ForEach-Object { $_.FriendlyName + '|' + $_.HealthStatus }");
    if (lines.empty()) {
        return make(group_storage, L"Drive health", Status::skip, L"Physical disk information is unavailable");
    }
    std::vector<std::wstring> unhealthy;
    for (const auto& line : lines) {
        if (!contains_ci(line, L"Healthy") && !line.empty()) {
            unhealthy.push_back(line);
        }
    }
    if (!unhealthy.empty()) {
        return make(group_storage, L"Drive health", Status::fail, L"A drive reports an unhealthy state",
                    make_detail(unhealthy));
    }
    return make(group_storage, L"Drive health", Status::pass, L"All physical drives report healthy");
}

Result check_read_write() {
    paths::ensure();
    const std::filesystem::path probe = paths::cache_dir() / L"health-probe.bin";
    std::vector<unsigned char> data(65536);
    for (std::size_t index = 0; index < data.size(); ++index) {
        data[index] = static_cast<unsigned char>(index & 0xFF);
    }
    {
        std::ofstream stream(probe, std::ios::binary | std::ios::trunc);
        if (!stream) {
            return make(group_storage, L"Read and write test", Status::fail, L"Cannot create a probe file");
        }
        stream.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    }
    std::vector<unsigned char> readback(data.size());
    {
        std::ifstream stream(probe, std::ios::binary);
        if (!stream) {
            return make(group_storage, L"Read and write test", Status::fail, L"Cannot reopen the probe file");
        }
        stream.read(reinterpret_cast<char*>(readback.data()), static_cast<std::streamsize>(readback.size()));
    }
    std::error_code error;
    std::filesystem::remove(probe, error);
    if (readback != data) {
        return make(group_storage, L"Read and write test", Status::fail, L"Probe data does not match");
    }
    return make(group_storage, L"Read and write test", Status::pass, L"Temporary file roundtrip is intact");
}

Result check_long_paths() {
    const auto value = registry::get_dword(HKEY_LOCAL_MACHINE,
                                            L"SYSTEM\\CurrentControlSet\\Control\\FileSystem",
                                            L"LongPathsEnabled");
    if (value.has_value() && value.value() != 0) {
        return make(group_storage, L"Long path support", Status::pass, L"Long path support is enabled");
    }
    return make(group_storage, L"Long path support", Status::warn, L"Long path support is disabled");
}

Result check_trim() {
    const ProcessResult result = baseline::run(L"fsutil behavior query DisableDeleteNotify", true);
    const std::wstring output = text::from_utf8(result.output);
    if (!result.started) {
        return make(group_storage, L"TRIM", Status::skip, L"Cannot query TRIM state");
    }
    if (contains_ci(output, L"= 0")) {
        return make(group_storage, L"TRIM", Status::pass, L"TRIM is enabled");
    }
    return make(group_storage, L"TRIM", Status::warn, L"TRIM may be disabled");
}

Result check_dirty_bit() {
    const ProcessResult result = baseline::run(L"fsutil dirty query C:", true);
    const std::wstring output = text::from_utf8(result.output);
    if (!result.started) {
        return make(group_storage, L"Dirty bit", Status::skip, L"Cannot query the volume state");
    }
    if (contains_ci(output, L"NOT Dirty")) {
        return make(group_storage, L"Dirty bit", Status::pass, L"System volume is clean");
    }
    return make(group_storage, L"Dirty bit", Status::warn, L"System volume is marked dirty", output);
}

Result check_temp_size() {
    wchar_t buffer[32768]{};
    const DWORD size = GetEnvironmentVariableW(L"TEMP", buffer, static_cast<DWORD>(std::size(buffer)));
    if (size == 0) {
        return make(group_storage, L"Temporary files", Status::skip, L"TEMP path is unavailable");
    }
    const std::uintmax_t total = directory_size(buffer);
    const std::wstring detail = text::format_bytes(total);
    if (total >= 20ULL * 1024 * 1024 * 1024) {
        return make(group_storage, L"Temporary files", Status::fail, L"Temporary files exceed 20 GB", detail);
    }
    if (total >= 5ULL * 1024 * 1024 * 1024) {
        return make(group_storage, L"Temporary files", Status::warn, L"Temporary files exceed 5 GB", detail);
    }
    return make(group_storage, L"Temporary files", Status::pass, L"Temporary files are reasonable", detail);
}

Result check_ping() {
    const ProcessResult result = baseline::run(L"ping -n 1 -w 1500 1.1.1.1", true);
    const std::wstring output = text::from_utf8(result.output);
    if (!result.started) {
        return make(group_network, L"Internet reachability", Status::skip, L"Cannot run ping");
    }
    if (contains_ci(output, L"TTL=")) {
        return make(group_network, L"Internet reachability", Status::pass, L"Ping to a public resolver succeeded");
    }
    return make(group_network, L"Internet reachability", Status::fail, L"Ping to a public resolver failed", output);
}

Result check_dns() {
    const auto lines = powershell_lines(
        L"try { ([System.Net.Dns]::GetHostAddresses('example.com') | Measure-Object).Count } catch { 0 }");
    const auto count = lines.empty() ? std::nullopt : parse_signed(lines.front());
    if (!count.has_value()) {
        return make(group_network, L"DNS resolution", Status::skip, L"DNS query is unavailable");
    }
    if (count.value() > 0) {
        return make(group_network, L"DNS resolution", Status::pass, L"Public DNS resolution works",
                    std::to_wstring(count.value()) + L" addresses");
    }
    return make(group_network, L"DNS resolution", Status::fail, L"Public DNS resolution failed");
}

Result check_http() {
    const auto lines = powershell_lines(
        L"try { $response = Invoke-WebRequest -Uri 'https://www.example.com' -Method Head -TimeoutSec 8 "
        L"-UseBasicParsing; [string]$response.StatusCode } catch { 'error' }");
    if (lines.empty() || contains_ci(lines.front(), L"error")) {
        return make(group_network, L"HTTPS reachability", Status::warn, L"HTTPS request failed");
    }
    return make(group_network, L"HTTPS reachability", Status::pass, L"HTTPS request succeeded",
                L"Status " + lines.front());
}

Result check_adapters() {
    const auto lines = powershell_lines(
        L"(Get-NetAdapter -ErrorAction SilentlyContinue | Where-Object { $_.Status -eq 'Up' } | Measure-Object).Count");
    const auto count = lines.empty() ? std::nullopt : parse_signed(lines.front());
    if (!count.has_value()) {
        return make(group_network, L"Network adapters", Status::skip, L"Adapter information is unavailable");
    }
    if (count.value() == 0) {
        return make(group_network, L"Network adapters", Status::warn, L"No active network adapters");
    }
    return make(group_network, L"Network adapters", Status::pass, L"Active adapters found",
                std::to_wstring(count.value()) + L" up");
}

Result check_listeners() {
    const auto lines = powershell_lines(
        L"(Get-NetTCPConnection -State Listen -ErrorAction SilentlyContinue | Measure-Object).Count");
    const auto count = lines.empty() ? std::nullopt : parse_signed(lines.front());
    if (!count.has_value()) {
        return make(group_network, L"Listening ports", Status::skip, L"TCP listener information is unavailable");
    }
    if (count.value() > 150) {
        return make(group_network, L"Listening ports", Status::warn, L"Large number of listening sockets",
                    std::to_wstring(count.value()) + L" sockets");
    }
    return make(group_network, L"Listening ports", Status::pass, L"Listening socket count is normal",
                std::to_wstring(count.value()) + L" sockets");
}

Result check_process_count() {
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return make(group_processes, L"Process count", Status::skip, L"Cannot enumerate processes");
    }
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    std::size_t count = 0;
    if (Process32FirstW(snapshot, &entry) == TRUE) {
        do {
            ++count;
        } while (Process32NextW(snapshot, &entry) == TRUE);
    }
    CloseHandle(snapshot);
    const std::wstring detail = std::to_wstring(count) + L" processes";
    if (count > 300) {
        return make(group_processes, L"Process count", Status::warn, L"High process count", detail);
    }
    return make(group_processes, L"Process count", Status::pass, L"Process count is normal", detail);
}

Result check_unwanted() {
    const wchar_t* processes[] = {L"360safe.exe", L"360tray.exe", L"360se.exe", L"QHSafeTray.exe"};
    std::vector<std::wstring> found;
    for (const wchar_t* name : processes) {
        if (process_running(name)) {
            found.push_back(name);
        }
    }
    const wchar_t* services[] = {L"360rp", L"360sd", L"QHSafeSrv", L"360TotalSecurity"};
    for (const wchar_t* name : services) {
        if (service::exists(name)) {
            found.push_back(std::wstring(L"service ") + name);
        }
    }
    const std::pair<HKEY, const wchar_t*> run_keys[] = {
        {HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"},
        {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run"},
    };
    for (const auto& [root, key] : run_keys) {
        if (registry::any_value_contains(root, key, L"360") ||
            registry::any_value_contains(root, key, L"QHSafe")) {
            found.push_back(std::wstring(L"startup ") + key);
        }
    }
    if (!found.empty()) {
        return make(group_processes, L"Unwanted software", Status::warn, L"Known unwanted software detected",
                    make_detail(found));
    }
    return make(group_processes, L"Unwanted software", Status::pass, L"No known unwanted software");
}

Result check_startup() {
    const wchar_t* keys[] = {
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run",
        L"SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Run",
    };
    const HKEY roots[] = {HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE, HKEY_LOCAL_MACHINE};
    std::size_t count = 0;
    for (std::size_t index = 0; index < std::size(keys); ++index) {
        count += count_registry_values(roots[index], keys[index]);
    }
    wchar_t appdata[32768]{};
    if (GetEnvironmentVariableW(L"APPDATA", appdata, static_cast<DWORD>(std::size(appdata))) > 0) {
        count += count_files(std::filesystem::path(appdata) /
                             L"Microsoft\\Windows\\Start Menu\\Programs\\Startup");
    }
    const std::wstring detail = std::to_wstring(count) + L" startup entries";
    if (count > 20) {
        return make(group_hygiene, L"Startup entries", Status::warn, L"Many startup entries", detail);
    }
    return make(group_hygiene, L"Startup entries", Status::pass, L"Startup entry count is normal", detail);
}

Result check_recycle_bin() {
    const std::uintmax_t total = directory_size(L"C:\\$Recycle.Bin");
    const std::wstring detail = text::format_bytes(total);
    if (total >= 5ULL * 1024 * 1024 * 1024) {
        return make(group_hygiene, L"Recycle Bin", Status::warn, L"Recycle Bin is large", detail);
    }
    return make(group_hygiene, L"Recycle Bin", Status::pass, L"Recycle Bin size is normal", detail);
}

std::vector<Entry> build_entries() {
    return {
        {group_system, L"Windows version", check_os},
        {group_system, L"Memory pressure", check_memory},
        {group_system, L"CPU load", check_cpu_load},
        {group_system, L"Windows Update", check_windows_update},
        {group_system, L"Driver errors", check_driver_errors},
        {group_system, L"Uptime", check_uptime},
        {group_system, L"Pending reboot", check_pending_reboot},
        {group_system, L"Secure Boot", check_secure_boot},
        {group_system, L"Critical services", check_critical_services},
        {group_system, L"Time synchronization", check_time_service},
        {group_system, L"Recent system errors", check_recent_errors},
        {group_security, L"Defender protection", check_defender},
        {group_security, L"Firewall", check_firewall},
        {group_security, L"User Account Control", check_uac},
        {group_security, L"Remote Desktop", check_rdp},
        {group_security, L"SmartScreen", check_secure_dns},
        {group_security, L"Hosts file", check_hosts_file},
        {group_security, L"Risky listening ports", check_risky_ports},
        {group_storage, L"Free disk space", check_disk_space},
        {group_storage, L"Drive health", check_smart},
        {group_storage, L"Read and write test", check_read_write},
        {group_storage, L"Long path support", check_long_paths},
        {group_storage, L"TRIM", check_trim},
        {group_storage, L"Dirty bit", check_dirty_bit},
        {group_storage, L"Temporary files", check_temp_size},
        {group_network, L"Internet reachability", check_ping},
        {group_network, L"DNS resolution", check_dns},
        {group_network, L"HTTPS reachability", check_http},
        {group_network, L"Network adapters", check_adapters},
        {group_network, L"Listening ports", check_listeners},
        {group_processes, L"Process count", check_process_count},
        {group_processes, L"Unwanted software", check_unwanted},
        {group_hygiene, L"Startup entries", check_startup},
        {group_hygiene, L"Recycle Bin", check_recycle_bin},
    };
}

Color status_color(Status status) {
    switch (status) {
        case Status::pass:
            return Color::success;
        case Status::warn:
            return Color::warning;
        case Status::fail:
            return Color::danger;
        case Status::skip:
            return Color::muted;
    }
    return Color::muted;
}

}

int Report::passed() const {
    int count = 0;
    for (const auto& result : results) {
        count += result.status == Status::pass ? 1 : 0;
    }
    return count;
}

int Report::warned() const {
    int count = 0;
    for (const auto& result : results) {
        count += result.status == Status::warn ? 1 : 0;
    }
    return count;
}

int Report::failed() const {
    int count = 0;
    for (const auto& result : results) {
        count += result.status == Status::fail ? 1 : 0;
    }
    return count;
}

int Report::skipped() const {
    int count = 0;
    for (const auto& result : results) {
        count += result.status == Status::skip ? 1 : 0;
    }
    return count;
}

int Report::score() const {
    const int value = 100 - failed() * 10 - warned() * 3;
    return value < 0 ? 0 : value;
}

std::wstring status_name(Status status) {
    switch (status) {
        case Status::pass:
            return L"PASS";
        case Status::warn:
            return L"WARN";
        case Status::fail:
            return L"FAIL";
        case Status::skip:
            return L"SKIP";
    }
    return L"SKIP";
}

Report run(Console& console, const std::vector<std::wstring>& groups) {
    Report report;
    const auto entries = build_entries();
    std::wstring current_group;

    console.clear();
    ui::banner(console);
    ui::heading(console, L"HEALTH CHECK");
    ui::note(console, L"Read-only checks. No system settings are changed.");
    console.line();

    for (const auto& entry : entries) {
        if (!groups.empty()) {
            bool selected = false;
            for (const auto& group : groups) {
                selected = selected || entry.group == group;
            }
            if (!selected) {
                continue;
            }
        }
        if (entry.group != current_group) {
            current_group = entry.group;
            console.line();
            console.set(Color::strong);
            console.line(L"  " + current_group);
            console.reset();
        }
        console.set(Color::muted);
        console.write(L"    " + entry.name + L" ... ");
        console.reset();
        const auto start = std::chrono::steady_clock::now();
        Result result = entry.check();
        const auto finish = std::chrono::steady_clock::now();
        result.duration_ms = static_cast<unsigned long long>(
            std::chrono::duration_cast<std::chrono::milliseconds>(finish - start).count());
        console.set(status_color(result.status));
        console.line(status_name(result.status) + L"  " + result.message);
        console.reset();
        if (!result.detail.empty() && result.status != Status::pass) {
            ui::note(console, result.detail);
        }
        log(result.status == Status::fail ? Level::error
                                          : result.status == Status::warn ? Level::warning : Level::info,
            L"Health " + result.group + L"/" + result.name + L": " + status_name(result.status) + L" " +
                result.message);
        report.results.push_back(result);
    }

    console.line();
    console.set(Color::accent);
    console.write(L"  ");
    console.write(ui::bar(static_cast<double>(report.score()), 30));
    console.reset();
    console.set(report.failed() > 0 ? Color::danger : report.warned() > 0 ? Color::warning : Color::success);
    console.line(L"  Score: " + std::to_wstring(report.score()) + L" / 100");
    console.reset();
    ui::note(console, L"Passed: " + std::to_wstring(report.passed()) + L"   Warnings: " +
                          std::to_wstring(report.warned()) + L"   Failed: " + std::to_wstring(report.failed()) +
                          L"   Skipped: " + std::to_wstring(report.skipped()));
    ui::note(console, L"Warnings can be addressed from Quick setup, Deep cleanup and Guard.");
    log(Level::success, L"Health check finished with score " + std::to_wstring(report.score()));
    ui::pause(console);
    return report;
}


std::vector<Fix> build_fixes(const Report& report) {
    const auto needs = [&report](const wchar_t* name) {
        for (const auto& result : report.results) {
            if (result.name == name && (result.status == Status::warn || result.status == Status::fail)) {
                return true;
            }
        }
        return false;
    };

    std::vector<Fix> fixes;
    if (needs(L"Long path support")) {
        fixes.push_back({L"Long path support", L"Enable LongPathsEnabled",
                         [] {
                             return registry::set_dword(HKEY_LOCAL_MACHINE,
                                                        L"SYSTEM\\CurrentControlSet\\Control\\FileSystem",
                                                        L"LongPathsEnabled", 1)
                                        ? Outcome::success(L"Long path support enabled")
                                        : Outcome::failure(L"Cannot enable long path support");
                         }});
    }
    if (needs(L"TRIM")) {
        fixes.push_back({L"TRIM", L"Enable TRIM for the system volume",
                         [] {
                             const ProcessResult result = baseline::run(L"fsutil behavior set DisableDeleteNotify 0", true);
                             return result.ok() ? Outcome::success(L"TRIM enabled")
                                                : Outcome::failure(L"Cannot enable TRIM");
                         }});
    }
    if (needs(L"SmartScreen")) {
        fixes.push_back({L"SmartScreen", L"Enforce SmartScreen policy",
                         [] {
                             const bool policy = registry::set_dword(
                                 HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\System",
                                 L"EnableSmartScreen", 1);
                             const bool apphost = registry::set_dword(
                                 HKEY_CURRENT_USER,
                                 L"Software\\Microsoft\\Windows\\CurrentVersion\\AppHost",
                                 L"EnableWebContentEvaluation", 1);
                             const bool level = registry::set_string(
                                 HKEY_CURRENT_USER,
                                 L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer",
                                 L"SmartScreenEnabled", L"RequireAdmin");
                             return policy && apphost && level
                                        ? Outcome::success(L"SmartScreen enforced")
                                        : Outcome::failure(L"Cannot enforce SmartScreen");
                         }});
    }
    if (needs(L"Firewall")) {
        fixes.push_back({L"Firewall", L"Enable all firewall profiles",
                         [] {
                             const ProcessResult result = run_powershell(
                                 L"Set-NetFirewallProfile -All -Enabled True");
                             return result.ok() ? Outcome::success(L"Firewall profiles enabled")
                                                : Outcome::failure(L"Cannot enable firewall profiles");
                         }});
    }
    if (needs(L"User Account Control")) {
        fixes.push_back({L"User Account Control", L"Enable UAC, reboot required",
                         [] {
                             return registry::set_dword(
                                        HKEY_LOCAL_MACHINE,
                                        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies\\System",
                                        L"EnableLUA", 1)
                                        ? Outcome::success(L"UAC enabled, reboot required")
                                        : Outcome::failure(L"Cannot enable UAC");
                         }});
    }
    if (needs(L"Time synchronization")) {
        fixes.push_back({L"Time synchronization", L"Set the time service to automatic and start it",
                         [] {
                             const bool automatic = service::set_start_type(L"w32time", SERVICE_AUTO_START).ok;
                             const bool started = service::start(L"w32time").ok;
                             return automatic && started
                                        ? Outcome::success(L"Time synchronization enabled")
                                        : Outcome::failure(L"Cannot enable time synchronization");
                         }});
    }
    if (needs(L"Critical services")) {
        fixes.push_back({L"Critical services", L"Start essential Windows services",
                         [] {
                             const wchar_t* names[] = {L"RpcSs", L"DcomLaunch", L"EventLog", L"BFE", L"mpssvc"};
                             bool ok = true;
                             for (const wchar_t* name : names) {
                                 if (!service::exists(name)) {
                                     continue;
                                 }
                                 ok = service::start(name).ok && ok;
                             }
                             return ok ? Outcome::success(L"Essential services started")
                                       : Outcome::failure(L"Some services could not be started");
                         }});
    }
    if (needs(L"Temporary files")) {
        fixes.push_back({L"Temporary files", L"Delete files from the user TEMP folder",
                         [] {
                             const ProcessResult result = run_powershell(
                                 L"$ErrorActionPreference='SilentlyContinue'; Get-ChildItem $env:TEMP -Force | "
                                 L"Remove-Item -Recurse -Force -ErrorAction SilentlyContinue");
                             return result.ok() ? Outcome::success(L"Temporary files removed")
                                                : Outcome::failure(L"Temporary files could not be removed");
                         }});
    }
    if (needs(L"Recycle Bin")) {
        fixes.push_back({L"Recycle Bin", L"Empty the Recycle Bin",
                         [] {
                             const ProcessResult result = run_powershell(
                                 L"Clear-RecycleBin -Force -ErrorAction SilentlyContinue");
                             return result.ok() ? Outcome::success(L"Recycle Bin emptied")
                                                : Outcome::failure(L"Recycle Bin could not be emptied");
                         }});
    }
    return fixes;
}

void export_text(const Report& report, const std::filesystem::path& file) {
    std::ofstream stream(file, std::ios::binary | std::ios::trunc);
    if (!stream) {
        return;
    }
    const Snapshot snapshot = collect_snapshot();
    const std::wstring header = L"Baseline health report\r\nGenerated: " + text::timestamp() + L"\r\nComputer: " +
                                snapshot.computer_name + L"\r\nUser: " + snapshot.user_name + L"\r\nWindows: " +
                                snapshot.product_name + L" " + snapshot.build + L"\r\nScore: " +
                                std::to_wstring(report.score()) + L" / 100\r\n\r\n";
    const std::string encoded = text::to_utf8(header);
    stream.write(encoded.data(), static_cast<std::streamsize>(encoded.size()));
    for (const auto& result : report.results) {
        const std::wstring line = L"[" + status_name(result.status) + L"] " + result.group + L" / " +
                                  result.name + L" - " + result.message +
                                  (result.detail.empty() ? L"" : L" (" + result.detail + L")") + L" [" +
                                  std::to_wstring(result.duration_ms) + L" ms]\r\n";
        const std::string item = text::to_utf8(line);
        stream.write(item.data(), static_cast<std::streamsize>(item.size()));
    }
}

void export_json(const Report& report, const std::filesystem::path& file) {
    std::ofstream stream(file, std::ios::binary | std::ios::trunc);
    if (!stream) {
        return;
    }
    const auto quote = [](const std::wstring& value) { return L"\"" + text::json_escape(value) + L"\""; };
    const Snapshot snapshot = collect_snapshot();
    std::wstring json = L"{\n";
    json += L"  \"generated\": " + quote(text::timestamp()) + L",\n";
    json += L"  \"computer\": " + quote(snapshot.computer_name) + L",\n";
    json += L"  \"user\": " + quote(snapshot.user_name) + L",\n";
    json += L"  \"windows\": " + quote(snapshot.product_name + L" " + snapshot.build) + L",\n";
    json += L"  \"score\": " + std::to_wstring(report.score()) + L",\n";
    json += L"  \"passed\": " + std::to_wstring(report.passed()) + L",\n";
    json += L"  \"warned\": " + std::to_wstring(report.warned()) + L",\n";
    json += L"  \"failed\": " + std::to_wstring(report.failed()) + L",\n";
    json += L"  \"results\": [\n";
    for (std::size_t index = 0; index < report.results.size(); ++index) {
        const auto& result = report.results[index];
        json += L"    {\"group\": " + quote(result.group) + L", \"name\": " + quote(result.name) + L", \"status\": " +
                quote(status_name(result.status)) + L", \"message\": " + quote(result.message) + L", \"detail\": " +
                quote(result.detail) + L", \"duration_ms\": " + std::to_wstring(result.duration_ms) + L"}";
        json += index + 1 == report.results.size() ? L"\n" : L",\n";
    }
    json += L"  ]\n}\n";
    const std::string encoded = text::to_utf8(json);
    stream.write(encoded.data(), static_cast<std::streamsize>(encoded.size()));
}


std::wstring html_escape(const std::wstring& value) {
    std::wstring result;
    result.reserve(value.size());
    for (const wchar_t character : value) {
        switch (character) {
            case L'&':
                result += L"&amp;";
                break;
            case L'<':
                result += L"&lt;";
                break;
            case L'>':
                result += L"&gt;";
                break;
            case L'"':
                result += L"&quot;";
                break;
            case L'\'':
                result += L"&#39;";
                break;
            default:
                result += character;
                break;
        }
    }
    return result;
}

void export_html(const Report& report, const std::filesystem::path& file) {
    std::ofstream stream(file, std::ios::binary | std::ios::trunc);
    if (!stream) {
        return;
    }
    std::wstring html = L"<!doctype html><html><head><meta charset=\"utf-8\"><title>Baseline Health</title>";
    html += L"<style>body{background:#11161d;color:#e8eef2;font-family:Segoe UI,sans-serif;padding:24px}"
            L"h1{color:#ff8fd8}table{border-collapse:collapse;width:100%}th,td{padding:8px 10px;border-bottom:1px solid #26303a;text-align:left}"
            L".PASS{color:#7ce7a1}.WARN{color:#ffd37a}.FAIL{color:#ff9bb3}.SKIP{color:#b9a7d6}</style></head><body>";
    const Snapshot snapshot = collect_snapshot();
    html += L"<h1>Baseline health report</h1>";
    html += L"<p>" + html_escape(snapshot.computer_name) + L" | " + html_escape(snapshot.user_name) + L" | " +
            html_escape(snapshot.product_name) + L" " + html_escape(snapshot.build) + L"</p>";
    html += L"<p>Generated " + text::timestamp() + L" | Score " + std::to_wstring(report.score()) + L" / 100 | " +
            std::to_wstring(report.passed()) + L" passed, " + std::to_wstring(report.warned()) + L" warnings, " +
            std::to_wstring(report.failed()) + L" failed</p>";
    html += L"<table><tr><th>Status</th><th>Group</th><th>Check</th><th>Message</th><th>Duration</th></tr>";
    for (const auto& result : report.results) {
        html += L"<tr><td class=\"" + status_name(result.status) + L"\">" + status_name(result.status) + L"</td><td>" +
                html_escape(result.group) + L"</td><td>" + html_escape(result.name) + L"</td><td>" +
                html_escape(result.message) + L"</td><td>" + std::to_wstring(result.duration_ms) + L" ms</td></tr>";
    }
    html += L"</table><p>Baseline by daqn4809</p></body></html>";
    const std::string encoded = text::to_utf8(html);
    stream.write(encoded.data(), static_cast<std::streamsize>(encoded.size()));
}

}
