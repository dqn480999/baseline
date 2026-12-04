#include "modules/modules.hpp"

#include <fstream>
#include <iterator>
#include <map>
#include <utility>
#include <string>
#include <vector>

#include <windows.h>

#include "core/log.hpp"
#include "core/outcome.hpp"
#include "core/paths.hpp"
#include "core/process.hpp"
#include "core/registry.hpp"
#include "core/service.hpp"
#include "core/system.hpp"
#include "core/text.hpp"
#include "ui/widgets.hpp"

namespace baseline::modules {

namespace {

const wchar_t* const ifeo_root = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options\\";
const wchar_t* const blocker_command = L"C:\\Windows\\System32\\cmd.exe /c exit";

const wchar_t* const known_processes[] = {
    L"360safe.exe",   L"360tray.exe",   L"360sd.exe",      L"360rp.exe",      L"360rps.exe",
    L"360se.exe",     L"360chrome.exe", L"360browser.exe", L"QHSafe.exe",      L"QHSafeTray.exe",
    L"360EntClient.exe",
};

const wchar_t* const known_services[] = {
    L"360rp",           L"360rps",         L"360sd",          L"360Safe",        L"360TotalSecurity",
    L"QHSafeSrv",       L"QHActiveDefense", L"360Box",         L"360Camera",      L"360FsFlt",
    L"360AntiHacker",   L"360AvFlt",        L"360SelfProtection",
};

const wchar_t* const blocked_images[] = {
    L"360safe.exe",           L"360tray.exe",        L"360sd.exe",          L"360rp.exe",
    L"360rps.exe",            L"360se.exe",          L"360chrome.exe",      L"360browser.exe",
    L"QHSafe.exe",            L"QHSafeTray.exe",     L"360EntClient.exe",   L"360safe_setup.exe",
    L"360se_setup.exe",       L"360Setup.exe",       L"360TotalSecuritySetup.exe",
    L"360zip_setup.exe",      L"360DrvMgr.exe",
};

std::vector<std::wstring> detect_lines() {
    const wchar_t* script = LR"(
$ErrorActionPreference = 'SilentlyContinue'
Get-Process | Where-Object { $_.Name -match '^(360|QHSafe)' } | ForEach-Object { 'PROCESS ' + $_.Name + '.exe' }
Get-Service | Where-Object { $_.Name -match '^(360|QHSafe)' } | ForEach-Object { 'SERVICE ' + $_.Name + ' (' + $_.Status + ')' }
$runKeys = @(
    'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run',
    'HKLM:\Software\Microsoft\Windows\CurrentVersion\Run',
    'HKLM:\Software\WOW6432Node\Microsoft\Windows\CurrentVersion\Run'
)
foreach ($key in $runKeys) {
    if (Test-Path $key) {
        (Get-Item $key).Property | ForEach-Object {
            $value = Get-ItemPropertyValue -Path $key -Name $_
            if ($value -match '360|QHSafe') { 'STARTUP ' + $_ + ' -> ' + $value }
        }
    }
}
$uninstallKeys = @(
    'HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall\*',
    'HKLM:\Software\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\*',
    'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\*'
)
Get-ItemProperty $uninstallKeys | Where-Object { $_.DisplayName -match '360|QHSafe' } | ForEach-Object {
    'UNINSTALL ' + $_.DisplayName + ' -> ' + $_.UninstallString
}
)";
    const ProcessResult result = run_powershell(script);
    return text::lines(result.output);
}

std::wstring block_state() {
    int blocked = 0;
    for (const wchar_t* image : blocked_images) {
        const std::wstring key = std::wstring(ifeo_root) + image;
        const auto debugger = registry::get_string(HKEY_LOCAL_MACHINE, key, L"Debugger");
        if (debugger.has_value()) {
            ++blocked;
        }
    }
    return std::to_wstring(blocked) + L" of " + std::to_wstring(std::size(blocked_images));
}


bool detected_any() {
    for (const wchar_t* process : known_processes) {
        if (process_running(process)) {
            return true;
        }
    }
    for (const wchar_t* name : known_services) {
        if (service::exists(name)) {
            return true;
        }
    }
    const std::pair<HKEY, const wchar_t*> run_keys[] = {
        {HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"},
        {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run"},
        {HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Run"},
    };
    for (const auto& [root, key] : run_keys) {
        if (registry::any_value_contains(root, key, L"360") ||
            registry::any_value_contains(root, key, L"QHSafe")) {
            return true;
        }
    }
    return false;
}

std::wstring guard_task_command() {
    return L"schtasks /Create /TN \"BaselineGuard\" /SC ONLOGON /RL HIGHEST /F /TR \"\\\"" +
           paths::executable().wstring() + L"\\\" --guard\"";
}

Outcome install_guard_task() {
    const ProcessResult result = run(guard_task_command(), true);
    if (!result.ok()) {
        return Outcome::failure(L"Startup guard task could not be created");
    }
    return Outcome::success(L"Startup guard installed");
}

Outcome remove_guard_task() {
    const ProcessResult result = run(L"schtasks /Delete /TN \"BaselineGuard\" /F", true);
    if (!result.ok()) {
        return Outcome::failure(L"Startup guard task is not present");
    }
    return Outcome::success(L"Startup guard removed");
}

bool guard_task_present() {
    return run(L"schtasks /Query /TN \"BaselineGuard\"", true).ok();
}

void show_status(Console& console) {
    console.clear();
    ui::banner(console);
    ui::heading(console, L"UNWANTED SOFTWARE STATUS");
    int detected = 0;
    for (const wchar_t* process : known_processes) {
        if (process_running(process)) {
            ui::warning(console, L"Process: " + std::wstring(process));
            ++detected;
        }
    }
    for (const wchar_t* name : known_services) {
        if (service::exists(name)) {
            ui::warning(console, L"Service: " + std::wstring(name));
            ++detected;
        }
    }
    for (const auto& line : detect_lines()) {
        if (line.empty()) {
            continue;
        }
        ui::warning(console, line);
        ++detected;
    }
    if (detected == 0) {
        ui::success(console, L"No known unwanted software detected");
    }
    ui::note(console, L"Execution blocks: " + block_state());
    ui::note(console, L"Startup guard: " + std::wstring(guard_task_present() ? L"installed" : L"not installed"));
    ui::pause(console);
}

Outcome remove_unwanted() {
    const wchar_t* script = LR"(
$ErrorActionPreference = 'SilentlyContinue'
Get-Process | Where-Object { $_.Name -match '^(360|QHSafe)' } | Stop-Process -Force
Get-Service | Where-Object { $_.Name -match '^(360|QHSafe)' } | ForEach-Object {
    Stop-Service -Name $_.Name -Force
    sc.exe delete $_.Name | Out-Null
}
$runKeys = @(
    'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run',
    'HKLM:\Software\Microsoft\Windows\CurrentVersion\Run',
    'HKLM:\Software\WOW6432Node\Microsoft\Windows\CurrentVersion\Run'
)
foreach ($key in $runKeys) {
    if (Test-Path $key) {
        (Get-Item $key).Property | ForEach-Object {
            $value = Get-ItemPropertyValue -Path $key -Name $_
            if ($value -match '360|QHSafe') { Remove-ItemProperty -Path $key -Name $_ }
        }
    }
}
$startup = @([Environment]::GetFolderPath('Startup'), [Environment]::GetFolderPath('CommonStartup'))
foreach ($folder in $startup) {
    Get-ChildItem -Path $folder -Filter '*360*' -ErrorAction SilentlyContinue | Remove-Item -Force
}
'Removal complete'
)";
    const ProcessResult result = run_powershell(script);
    if (!result.ok()) {
        return Outcome::failure(L"Removal script failed");
    }
    return Outcome::success(L"Processes, services and startup entries removed");
}


std::filesystem::path backup_path() {
    return paths::data_dir() / L"guard-backup.tsv";
}

std::map<std::wstring, std::wstring> load_backup() {
    std::map<std::wstring, std::wstring> backup;
    std::ifstream stream(backup_path(), std::ios::binary);
    std::string line;
    while (std::getline(stream, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        const std::size_t separator = line.find('\t');
        if (separator == std::string::npos) {
            continue;
        }
        backup[text::from_utf8(line.substr(0, separator))] = text::from_utf8(line.substr(separator + 1));
    }
    return backup;
}

void save_backup(const std::map<std::wstring, std::wstring>& backup) {
    paths::ensure();
    std::ofstream stream(backup_path(), std::ios::binary | std::ios::trunc);
    for (const auto& [image, value] : backup) {
        const std::string line = text::to_utf8(image + L"\t" + value + L"\n");
        stream.write(line.data(), static_cast<std::streamsize>(line.size()));
    }
}

Outcome block_executables() {
    std::map<std::wstring, std::wstring> backup = load_backup();
    bool ok = true;
    int blocked = 0;
    for (const wchar_t* image : blocked_images) {
        const std::wstring key = std::wstring(ifeo_root) + image;
        const auto existing = registry::get_string(HKEY_LOCAL_MACHINE, key, L"Debugger");
        if (existing.has_value() && existing.value() != blocker_command && backup.find(image) == backup.end()) {
            backup[image] = existing.value();
        }
        ok = registry::set_string(HKEY_LOCAL_MACHINE, key, L"Debugger", blocker_command) && ok;
        ++blocked;
    }
    save_backup(backup);
    if (!ok) {
        return Outcome::failure(L"Some execution blocks could not be written");
    }
    return Outcome::success(L"Execution blocks applied: " + std::to_wstring(blocked));
}

Outcome unblock_executables() {
    std::map<std::wstring, std::wstring> backup = load_backup();
    int restored = 0;
    int removed = 0;
    for (const wchar_t* image : blocked_images) {
        const std::wstring key = std::wstring(ifeo_root) + image;
        const auto original = backup.find(image);
        if (original != backup.end()) {
            registry::set_string(HKEY_LOCAL_MACHINE, key, L"Debugger", original->second);
            backup.erase(original);
            ++restored;
            continue;
        }
        if (registry::get_string(HKEY_LOCAL_MACHINE, key, L"Debugger").has_value()) {
            registry::remove_value(HKEY_LOCAL_MACHINE, key, L"Debugger");
            registry::remove_key(HKEY_LOCAL_MACHINE, key);
            ++removed;
        }
    }
    save_backup(backup);
    return Outcome::success(L"Blocks removed: " + std::to_wstring(removed) + L", restored: " +
                            std::to_wstring(restored));
}

Outcome enable_pua() {
    const ProcessResult result = run_powershell(L"Set-MpPreference -PUAProtection Enabled");
    if (!result.ok()) {
        return Outcome::failure(L"Defender PUA protection could not be enabled");
    }
    return Outcome::success(L"Defender PUA protection enabled");
}

Outcome enable_smartscreen() {
    const bool policy = registry::set_dword(HKEY_LOCAL_MACHINE,
                                            L"SOFTWARE\\Policies\\Microsoft\\Windows\\System",
                                            L"EnableSmartScreen", 1);
    const bool level = registry::set_string(HKEY_LOCAL_MACHINE,
                                            L"SOFTWARE\\Policies\\Microsoft\\Windows\\System",
                                            L"ShellSmartScreenLevel", L"Block");
    if (!policy || !level) {
        return Outcome::failure(L"SmartScreen policy could not be written");
    }
    return Outcome::success(L"SmartScreen set to block");
}

void run_action(Console& console, const std::wstring& label, const Outcome& outcome) {
    if (outcome.ok) {
        ui::success(console, label + L": " + outcome.message);
    } else {
        ui::failure(console, label + L": " + outcome.message);
    }
    log(outcome.ok ? Level::success : Level::warning, label + L": " + outcome.message);
}

}

void guard(Console& console) {
    while (true) {
        const std::vector<ui::MenuEntry> entries = {
            {L"Status", L"Detect processes, services, startup and uninstall entries", true},
            {L"Remove unwanted software", L"Stop processes and delete services and startup entries", true},
            {L"Block executables", L"Prevent known installer and product images from running", true},
            {L"Unblock executables", L"Remove the execution blocks", true},
            {L"Enable Defender PUA protection", L"Blocks potentially unwanted applications", true},
            {L"Enable SmartScreen", L"Set SmartScreen to block", true},
            {L"Installed applications", L"Open the classic uninstall list", true},
            {L"Install startup guard", L"Re-apply blocks at every sign in", true},
            {L"Remove startup guard", L"Delete the logon task", true},
        };
        const int choice = ui::menu(console, L"UNWANTED SOFTWARE GUARD", entries);
        if (choice < 0) {
            return;
        }
        console.clear();
        ui::banner(console);
        ui::heading(console, L"UNWANTED SOFTWARE GUARD");
        switch (choice) {
            case 0:
                show_status(console);
                break;
            case 1:
                if (ui::triple_confirm(console, L"REMOVE UNWANTED SOFTWARE",
                                       {L"Processes will be terminated and services deleted.",
                                        L"Startup entries will be removed.",
                                        L"You are responsible for the changes you approve."})) {
                    console.line();
                    run_action(console, L"Removal", remove_unwanted());
                    ui::pause(console);
                }
                break;
            case 2:
                if (ui::triple_confirm(console, L"BLOCK EXECUTABLES",
                                       {L"Image File Execution Options entries will be written system-wide.",
                                        L"Existing values are backed up before replacement.",
                                        L"Use Unblock to restore them."})) {
                    console.line();
                    run_action(console, L"Block", block_executables());
                    ui::pause(console);
                }
                break;
            case 3:
                if (ui::confirm(console, L"Remove all execution blocks?", false)) {
                    console.line();
                    run_action(console, L"Unblock", unblock_executables());
                    ui::pause(console);
                }
                break;
            case 4:
                console.line();
                run_action(console, L"Defender", enable_pua());
                ui::pause(console);
                break;
            case 5:
                console.line();
                run_action(console, L"SmartScreen", enable_smartscreen());
                ui::pause(console);
                break;
            case 6:
                baseline::run(L"control.exe appwiz.cpl", false);
                break;
            case 7:
                if (ui::triple_confirm(console, L"INSTALL STARTUP GUARD",
                                       {L"A logon scheduled task named BaselineGuard will be created.",
                                        L"It runs baseline.exe --guard with the highest privileges.",
                                        L"You can remove it from this screen."})) {
                    console.line();
                    run_action(console, L"Startup guard", install_guard_task());
                    ui::pause(console);
                }
                break;
            case 8:
                console.line();
                run_action(console, L"Startup guard", remove_guard_task());
                ui::pause(console);
                break;
            default:
                break;
        }
    }
}


int guard_silent() {
    log(Level::info, L"Guard task started");
    if (detected_any()) {
        remove_unwanted();
    }
    block_executables();
    log(Level::info, L"Guard task finished");
    return 0;
}

}
