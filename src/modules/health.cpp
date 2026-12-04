#include "modules/modules.hpp"

#include <cstdio>
#include <filesystem>
#include <iterator>
#include <string>
#include <vector>

#include <windows.h>

#include "core/log.hpp"
#include "core/process.hpp"
#include "core/paths.hpp"
#include "diagnostics/health.hpp"
#include "ui/widgets.hpp"

namespace baseline::modules {

namespace {

health::Report last_report;
bool has_report = false;

std::filesystem::path report_path(const wchar_t* extension) {
    SYSTEMTIME time{};
    GetLocalTime(&time);
    wchar_t name[96]{};
    swprintf(name, std::size(name), L"health-%04u%02u%02u-%02u%02u%02u", time.wYear, time.wMonth, time.wDay,
             time.wHour, time.wMinute, time.wSecond);
    std::wstring filename = name;
    filename += L".";
    filename += extension;
    return paths::reports_dir() / filename;
}

void export_report(Console& console, const wchar_t* extension) {
    if (!has_report) {
        ui::warning(console, L"Run a health check first");
        ui::pause(console);
        return;
    }
    paths::ensure();
    const std::filesystem::path file = report_path(extension);
    const std::wstring extension_text(extension);
    if (extension_text == L"txt") {
        health::export_text(last_report, file);
    } else if (extension_text == L"json") {
        health::export_json(last_report, file);
    } else {
        health::export_html(last_report, file);
    }
    ui::success(console, L"Report saved to " + file.wstring());
    log(Level::success, L"Health report exported: " + file.wstring());
    ui::pause(console);
}

void run_group(Console& console, const std::vector<std::wstring>& groups) {
    last_report = health::run(console, groups);
    has_report = true;
}

}

void health_check(Console& console) {
    while (true) {
        const std::vector<ui::MenuEntry> entries = {
            {L"Run all checks", L"System, security, storage, network, processes, hygiene", true},
            {L"Run group", L"Choose a single category", true},
            {L"Export text report", L"Plain text summary", true},
            {L"Export JSON report", L"Machine-readable results", true},
            {L"Export HTML report", L"Colored report for sharing", true},
            {L"Open reports folder", L"Browse saved reports", true},
        };
        const int choice = ui::menu(console, L"HEALTH CHECK", entries);
        if (choice < 0) {
            return;
        }
        switch (choice) {
            case 0:
                run_group(console, {});
                break;
            case 1: {
                const std::vector<ui::MenuEntry> groups = {
                    {L"System", L"Windows, services, events", true},
                    {L"Security", L"Defender, firewall, UAC, RDP", true},
                    {L"Storage", L"Space, SMART, IO, TRIM", true},
                    {L"Network", L"Ping, DNS, HTTPS, adapters", true},
                    {L"Processes", L"Count and unwanted software", true},
                    {L"Hygiene", L"Startup entries and Recycle Bin", true},
                };
                const int group = ui::menu(console, L"HEALTH CHECK: GROUP", groups);
                if (group < 0) {
                    break;
                }
                const std::vector<std::wstring> names = {
                    L"System", L"Security", L"Storage", L"Network", L"Processes", L"Hygiene"};
                run_group(console, {names[static_cast<std::size_t>(group)]});
                break;
            }
            case 2:
                export_report(console, L"txt");
                break;
            case 3:
                export_report(console, L"json");
                break;
            case 4:
                export_report(console, L"html");
                break;
            case 5:
                paths::ensure();
                baseline::run(L"explorer.exe \"" + paths::reports_dir().wstring() + L"\"", false);
                break;
            default:
                break;
        }
    }
}

}
