#include "modules/modules.hpp"

#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

#include "core/log.hpp"
#include "core/lowlevel.hpp"
#include "core/paths.hpp"
#include "core/process.hpp"
#include "core/system.hpp"
#include "core/text.hpp"
#include "ui/widgets.hpp"

namespace baseline::modules {

namespace {

std::wstring cpu_features(const CpuInfo& info) {
    std::wstring features;
    const auto append = [&features](bool enabled, const wchar_t* name) {
        if (!enabled) {
            return;
        }
        if (!features.empty()) {
            features += L" ";
        }
        features += name;
    };
    append(info.sse2, L"SSE2");
    append(info.avx, L"AVX");
    append(info.avx2, L"AVX2");
    append(info.aes, L"AES");
    append(info.fma, L"FMA");
    append(info.bmi1, L"BMI1");
    append(info.bmi2, L"BMI2");
    return features.empty() ? L"None" : features;
}

std::vector<std::wstring> snapshot_lines() {
    const Snapshot snapshot = collect_snapshot();
    const CpuInfo cpu = cpu_info();
    std::vector<std::wstring> lines;
    lines.push_back(L"Computer: " + snapshot.computer_name);
    lines.push_back(L"User: " + snapshot.user_name);
    lines.push_back(L"Windows: " + snapshot.product_name + L" " + snapshot.display_version + L" build " +
                    snapshot.build);
    lines.push_back(L"CPU: " + snapshot.cpu);
    lines.push_back(L"CPU vendor: " + cpu.vendor);
    lines.push_back(L"CPU features: " + cpu_features(cpu));
    lines.push_back(L"GPU: " + snapshot.gpu);
    lines.push_back(L"Memory: " + text::format_bytes(snapshot.memory_bytes));
    lines.push_back(L"Uptime: " + text::format_duration(snapshot.uptime_ms));
    lines.push_back(L"Elevated process: " + std::wstring(snapshot.administrator ? L"yes" : L"no"));
    lines.push_back(L"Administrator account: " + std::wstring(snapshot.user_administrator ? L"yes" : L"no"));
    lines.push_back(L"License: " + activation_summary());
    lines.push_back(L"Pending reboot: " + pending_reboot_summary());
    lines.push_back(L"Secure Boot: " + secure_boot_summary());
    for (const auto& disk : disk_summary()) {
        lines.push_back(L"Disk " + disk);
    }
    return lines;
}

void print_audit(Console& console) {
    console.clear();
    ui::banner(console);
    ui::heading(console, L"SYSTEM AUDIT");
    for (const auto& line : snapshot_lines()) {
        console.set(Color::muted);
        console.write(L"  ");
        console.set(Color::normal);
        console.line(line);
    }
    console.reset();
    ui::pause(console);
}

void export_report(Console& console) {
    console.clear();
    ui::banner(console);
    ui::heading(console, L"EXPORT REPORT");
    const std::vector<std::wstring> lines = snapshot_lines();
    SYSTEMTIME time{};
    GetLocalTime(&time);
    wchar_t name[96]{};
    swprintf(name, std::size(name), L"audit-%04u%02u%02u-%02u%02u%02u.txt", time.wYear, time.wMonth, time.wDay,
             time.wHour, time.wMinute, time.wSecond);

    std::ofstream stream(paths::reports_dir() / name, std::ios::binary | std::ios::trunc);
    if (!stream) {
        ui::failure(console, L"Cannot create the report file");
        ui::pause(console);
        return;
    }
    const std::wstring header = L"Baseline system report\r\nGenerated: " + text::timestamp() + L"\r\n\r\n";
    const std::string encoded_header = text::to_utf8(header);
    stream.write(encoded_header.data(), static_cast<std::streamsize>(encoded_header.size()));
    for (const auto& line : lines) {
        const std::string encoded = text::to_utf8(line + L"\r\n");
        stream.write(encoded.data(), static_cast<std::streamsize>(encoded.size()));
    }
    stream.close();
    ui::success(console, L"Report saved to " + (paths::reports_dir() / name).wstring());
    log(Level::success, L"Report exported: " + std::wstring(name));
    ui::pause(console);
}


std::wstring build_json() {
    const Snapshot snapshot = collect_snapshot();
    const auto quote = [](const std::wstring& value) { return L"\"" + text::json_escape(value) + L"\""; };
    std::wstring json = L"{\n";
    json += L"  \"generated\": " + quote(text::timestamp()) + L",\n";
    json += L"  \"computer\": " + quote(snapshot.computer_name) + L",\n";
    json += L"  \"user\": " + quote(snapshot.user_name) + L",\n";
    json += L"  \"windows\": {\"product\": " + quote(snapshot.product_name) + L", \"build\": " +
            quote(snapshot.build) + L", \"display_version\": " + quote(snapshot.display_version) + L"},\n";
    json += L"  \"cpu\": " + quote(snapshot.cpu) + L",\n";
    const CpuInfo cpu = cpu_info();
    json += L"  \"cpu_vendor\": " + quote(cpu.vendor) + L",\n";
    json += L"  \"cpu_features\": " + quote(cpu_features(cpu)) + L",\n";
    json += L"  \"gpu\": " + quote(snapshot.gpu) + L",\n";
    json += L"  \"memory_bytes\": " + std::to_wstring(snapshot.memory_bytes) + L",\n";
    json += L"  \"uptime_ms\": " + std::to_wstring(snapshot.uptime_ms) + L",\n";
    json += L"  \"elevated\": " + std::wstring(snapshot.administrator ? L"true" : L"false") + L",\n";
    json += L"  \"administrator_account\": " + std::wstring(snapshot.user_administrator ? L"true" : L"false") + L",\n";
    json += L"  \"license\": " + quote(activation_summary()) + L",\n";
    json += L"  \"pending_reboot\": " + quote(pending_reboot_summary()) + L",\n";
    json += L"  \"secure_boot\": " + quote(secure_boot_summary()) + L",\n";
    json += L"  \"disks\": [";
    const auto disks = disk_summary();
    for (std::size_t index = 0; index < disks.size(); ++index) {
        if (index > 0) {
            json += L", ";
        }
        json += quote(disks[index]);
    }
    json += L"]\n";
    json += L"}\n";
    return json;
}

void export_json(Console& console) {
    console.clear();
    ui::banner(console);
    ui::heading(console, L"EXPORT JSON REPORT");
    SYSTEMTIME time{};
    GetLocalTime(&time);
    wchar_t name[96]{};
    swprintf(name, std::size(name), L"audit-%04u%02u%02u-%02u%02u%02u.json", time.wYear, time.wMonth, time.wDay,
             time.wHour, time.wMinute, time.wSecond);
    const std::filesystem::path file = paths::reports_dir() / name;
    std::ofstream stream(file, std::ios::binary | std::ios::trunc);
    if (!stream) {
        ui::failure(console, L"Cannot create the report file");
        ui::pause(console);
        return;
    }
    const std::string encoded = text::to_utf8(build_json());
    stream.write(encoded.data(), static_cast<std::streamsize>(encoded.size()));
    stream.close();
    ui::success(console, L"Report saved to " + file.wstring());
    log(Level::success, L"JSON report exported: " + std::wstring(name));
    ui::pause(console);
}

void file_check(Console& console) {
    console.clear();
    ui::banner(console);
    ui::heading(console, L"SYSTEM FILE CHECK");
    ui::note(console, L"Runs sfc /verifyonly. The scan can take several minutes.");
    if (!ui::confirm(console, L"Run the verification now?", false)) {
        return;
    }
    const ProcessResult result = run(L"sfc /verifyonly", false);
    if (result.ok()) {
        ui::success(console, L"No integrity violations reported");
    } else {
        ui::warning(console, L"Verification finished with code " + std::to_wstring(result.exit_code));
    }
    ui::pause(console);
}

void disk_scan(Console& console) {
    console.clear();
    ui::banner(console);
    ui::heading(console, L"DISK SCAN");
    ui::note(console, L"Runs an online scan of the system volume. No changes are made.");
    if (!ui::confirm(console, L"Scan the system volume now?", false)) {
        return;
    }
    const ProcessResult result = run(L"chkdsk C: /scan", false);
    if (result.ok()) {
        ui::success(console, L"Disk scan completed");
    } else {
        ui::warning(console, L"Disk scan finished with code " + std::to_wstring(result.exit_code));
    }
    ui::pause(console);
}

void open_logs(Console& console) {
    run(L"explorer.exe \"" + paths::logs_dir().wstring() + L"\"", false);
    ui::note(console, L"Log folder opened");
    ui::pause(console);
}

}

void diagnostics(Console& console) {
    while (true) {
        const std::vector<ui::MenuEntry> entries = {
            {L"System audit", L"Hardware, Windows, license, disks", true},
            {L"Export text report", L"Save a text report to ProgramData", true},
            {L"Export JSON report", L"Machine-readable audit export", true},
            {L"System file check", L"sfc /verifyonly", true},
            {L"Disk scan", L"chkdsk /scan on the system volume", true},
            {L"Open logs", L"Browse the action log", true},
        };
        const int choice = ui::menu(console, L"DIAGNOSTICS AND REPAIR", entries);
        if (choice < 0) {
            return;
        }
        switch (choice) {
            case 0:
                print_audit(console);
                break;
            case 1:
                export_report(console);
                break;
            case 2:
                export_json(console);
                break;
            case 3:
                file_check(console);
                break;
            case 4:
                disk_scan(console);
                break;
            case 5:
                open_logs(console);
                break;
            default:
                break;
        }
    }
}

}
