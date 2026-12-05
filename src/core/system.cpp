#include "core/system.hpp"

#include <array>
#include <cwchar>
#include <filesystem>
#include <utility>

#include <windows.h>
#include <shellapi.h>
#include <tlhelp32.h>

#include "core/paths.hpp"

#include "core/process.hpp"
#include "core/registry.hpp"
#include "core/text.hpp"

namespace baseline {

bool is_administrator() {
    HANDLE token = nullptr;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token) == FALSE) {
        return false;
    }
    TOKEN_ELEVATION elevation{};
    DWORD size = sizeof(elevation);
    const BOOL queried = GetTokenInformation(token, TokenElevation, &elevation, sizeof(elevation), &size);
    CloseHandle(token);
    return queried != FALSE && elevation.TokenIsElevated != 0;
}

bool is_user_administrator() {
    SID_IDENTIFIER_AUTHORITY authority = SECURITY_NT_AUTHORITY;
    PSID administrators = nullptr;
    if (AllocateAndInitializeSid(&authority, 2, SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0,
                                 0, 0, &administrators) == FALSE) {
        return false;
    }
    BOOL member = FALSE;
    const BOOL checked = CheckTokenMembership(nullptr, administrators, &member);
    FreeSid(administrators);
    return checked != FALSE && member != FALSE;
}

bool relaunch_elevated() {
    const std::filesystem::path self = paths::executable();
    if (self.empty()) {
        return false;
    }
    const HINSTANCE result = ShellExecuteW(nullptr, L"runas", self.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    return reinterpret_cast<std::intptr_t>(result) > 32;
}

bool is_windows_11() {
    const auto build = registry::get_string(HKEY_LOCAL_MACHINE,
                                             L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",
                                             L"CurrentBuildNumber");
    if (!build.has_value()) {
        return false;
    }
    try {
        return std::stoll(build.value()) >= 22000;
    } catch (...) {
        return false;
    }
}

Snapshot collect_snapshot() {
    Snapshot snapshot;
    const std::wstring version_key = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";

    snapshot.product_name = registry::get_string(HKEY_LOCAL_MACHINE, version_key, L"ProductName").value_or(L"Windows");
    snapshot.display_version =
        registry::get_string(HKEY_LOCAL_MACHINE, version_key, L"DisplayVersion").value_or(L"");
    const std::wstring build =
        registry::get_string(HKEY_LOCAL_MACHINE, version_key, L"CurrentBuildNumber").value_or(L"");
    const auto ubr = registry::get_dword(HKEY_LOCAL_MACHINE, version_key, L"UBR");
    snapshot.build = build;
    if (ubr.has_value()) {
        snapshot.build += L"." + std::to_wstring(ubr.value());
    }
    snapshot.cpu = registry::get_string(HKEY_LOCAL_MACHINE,
                                        L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",
                                        L"ProcessorNameString")
                       .value_or(L"Unknown");
    snapshot.gpu = registry::get_string(
                       HKEY_LOCAL_MACHINE,
                       L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000",
                       L"DriverDesc")
                       .value_or(L"Unknown");

    wchar_t computer_name[MAX_COMPUTERNAME_LENGTH + 1]{};
    DWORD computer_size = static_cast<DWORD>(std::size(computer_name));
    if (GetComputerNameW(computer_name, &computer_size)) {
        snapshot.computer_name = computer_name;
    }

    wchar_t user_name[256]{};
    DWORD user_size = static_cast<DWORD>(std::size(user_name));
    if (GetUserNameW(user_name, &user_size)) {
        snapshot.user_name = user_name;
    }

    MEMORYSTATUSEX memory{};
    memory.dwLength = sizeof(memory);
    if (GlobalMemoryStatusEx(&memory)) {
        snapshot.memory_bytes = memory.ullTotalPhys;
    }
    snapshot.uptime_ms = GetTickCount64();
    snapshot.administrator = is_administrator();
    snapshot.user_administrator = is_user_administrator();
    return snapshot;
}

std::wstring activation_summary() {
    const wchar_t* script = LR"(
$product = Get-CimInstance -ClassName SoftwareLicensingProduct -Filter "PartialProductKey IS NOT NULL" -ErrorAction SilentlyContinue | Select-Object -First 1
if ($null -eq $product) { "No license information"; exit }
$names = @{
    0 = "Unlicensed"
    1 = "Licensed"
    2 = "Initial grace period"
    3 = "Additional grace period"
    4 = "Non-genuine grace period"
    5 = "Notification"
    6 = "Extended grace period"
}
$edition = $product.Name
$status = $names[[int]$product.LicenseStatus]
if ($null -eq $status) { $status = "Status " + $product.LicenseStatus }
"$status | $edition"
)";
    const ProcessResult result = run_powershell(script);
    if (!result.started) {
        return L"Unavailable";
    }
    const auto output = text::lines(result.output);
    for (const auto& line : output) {
        if (!line.empty()) {
            return line;
        }
    }
    return L"Unavailable";
}

std::wstring pending_reboot_summary() {
    const std::array<std::pair<HKEY, const wchar_t*>, 3> keys = {
        std::pair{HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\PendingFileRenameOperations"},
        std::pair{HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Component Based Servicing\\RebootPending"},
        std::pair{HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\WindowsUpdate\\Auto Update\\RebootRequired"}};
    for (const auto& [root, key] : keys) {
        if (registry::key_exists(root, key)) {
            return L"Pending";
        }
    }
    return L"None";
}

bool process_running(std::wstring_view name) {
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return false;
    }
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    bool found = false;
    if (Process32FirstW(snapshot, &entry) == TRUE) {
        do {
            if (text::lower(entry.szExeFile) == text::lower(std::wstring(name))) {
                found = true;
                break;
            }
        } while (Process32NextW(snapshot, &entry) == TRUE);
    }
    CloseHandle(snapshot);
    return found;
}


std::wstring secure_boot_summary() {
    const auto value = registry::get_dword(HKEY_LOCAL_MACHINE,
                                           L"SYSTEM\\CurrentControlSet\\Control\\SecureBoot\\State",
                                           L"UEFISecureBootEnabled");
    if (!value.has_value()) {
        return L"Unavailable";
    }
    return value.value() != 0 ? L"Enabled" : L"Disabled";
}

std::vector<std::wstring> disk_summary() {
    std::vector<std::wstring> result;
    const DWORD mask = GetLogicalDrives();
    for (int index = 0; index < 26; ++index) {
        if ((mask & (1UL << index)) == 0) {
            continue;
        }
        wchar_t root[4] = {static_cast<wchar_t>(L'A' + index), L':', L'\\', L'\0'};
        if (GetDriveTypeW(root) != DRIVE_FIXED) {
            continue;
        }
        ULARGE_INTEGER free_bytes{};
        ULARGE_INTEGER total_bytes{};
        if (GetDiskFreeSpaceExW(root, &free_bytes, &total_bytes, nullptr) == FALSE) {
            continue;
        }
        const std::wstring line = std::wstring(root) + L" " + text::format_bytes(total_bytes.QuadPart) +
                                  L" total, " + text::format_bytes(free_bytes.QuadPart) + L" free";
        result.push_back(line);
    }
    return result;
}

}
