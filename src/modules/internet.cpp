#include "modules/modules.hpp"

#include <string>
#include <vector>

#include "core/log.hpp"
#include "core/process.hpp"
#include "core/text.hpp"
#include "ui/widgets.hpp"

namespace baseline::modules {

namespace {

void show_script(Console& console, const std::wstring& title, const std::wstring& script) {
    console.clear();
    ui::banner(console);
    ui::heading(console, title);
    const ProcessResult result = run_powershell(script);
    const auto lines = text::lines(result.output);
    if (lines.empty()) {
        ui::warning(console, L"No output");
    }
    for (std::size_t index = 0; index < lines.size() && index < 80; index++) {
        if (!lines[index].empty()) {
            ui::note(console, lines[index]);
        }
    }
    if (lines.size() > 80) {
        ui::note(console, L"... output truncated");
    }
    ui::pause(console);
}

void connections(Console& console) {
    const wchar_t* script = LR"(
$ErrorActionPreference = 'SilentlyContinue'
Get-NetTCPConnection | Where-Object { $_.State -ne 'Bound' } | Sort-Object State,LocalPort | ForEach-Object {
    $process = Get-Process -Id $_.OwningProcess -ErrorAction SilentlyContinue
    '{0,-11} TCP {1}:{2} -> {3}:{4}  PID {5} {6}' -f $_.State,$_.LocalAddress,$_.LocalPort,$_.RemoteAddress,$_.RemotePort,$_.OwningProcess,$process.ProcessName
}
Get-NetUDPEndpoint | Sort-Object LocalPort | ForEach-Object {
    $process = Get-Process -Id $_.OwningProcess -ErrorAction SilentlyContinue
    '{0,-11} UDP {1}:{2}  PID {3} {4}' -f 'UDP',$_.LocalAddress,$_.LocalPort,$_.OwningProcess,$process.ProcessName
}
)";
    show_script(console, L"INTERNET: CONNECTIONS", script);
}

void adapters(Console& console) {
    const wchar_t* script = LR"(
$ErrorActionPreference = 'SilentlyContinue'
Get-NetAdapter | Sort-Object Name | ForEach-Object {
    '{0,-20} {1,-12} {2}' -f $_.Name,$_.Status,$_.LinkSpeed
}
''
'Statistics:'
Get-NetAdapterStatistics | ForEach-Object {
    '{0,-20} RX {1} bytes  TX {2} bytes' -f $_.Name,$_.ReceivedBytes,$_.SentBytes
}
)";
    show_script(console, L"INTERNET: ADAPTERS", script);
}

void ping_test(Console& console) {
    console.clear();
    ui::banner(console);
    ui::heading(console, L"INTERNET: PING");
    const ProcessResult result = run(L"ping -n 4 1.1.1.1", true);
    for (const auto& line : text::lines(result.output)) {
        if (!line.empty()) {
            ui::note(console, line);
        }
    }
    ui::pause(console);
}

void dns_lookup(Console& console) {
    const std::wstring host = ui::prompt(console, L"Host name (empty for example.com):");
    const std::wstring target = host.empty() ? L"example.com" : host;
    const std::wstring script = L"Resolve-DnsName " + target + L" | Out-String -Width 200";
    show_script(console, L"INTERNET: DNS", script);
}

void kill_process(Console& console) {
    console.clear();
    ui::banner(console);
    ui::heading(console, L"INTERNET: KILL PROCESS");
    const std::wstring input = ui::prompt(console, L"PID to terminate:");
    if (input.empty()) {
        return;
    }
    int pid = 0;
    try {
        pid = std::stoi(input);
    } catch (...) {
        ui::failure(console, L"Invalid PID");
        ui::pause(console);
        return;
    }
    if (pid <= 0 || !ui::confirm(console, L"Terminate PID " + std::to_wstring(pid) + L"?", false)) {
        return;
    }
    const ProcessResult result = run(L"taskkill /PID " + std::to_wstring(pid) + L" /F", true);
    if (result.ok()) {
        ui::success(console, L"Process terminated");
    } else {
        ui::failure(console, L"taskkill failed");
    }
    log(result.ok() ? Level::success : Level::warning, L"Internet kill PID " + std::to_wstring(pid));
    ui::pause(console);
}

void flush_dns(Console& console) {
    console.clear();
    ui::banner(console);
    ui::heading(console, L"INTERNET: FLUSH DNS");
    if (!ui::confirm(console, L"Flush the DNS resolver cache?", false)) {
        return;
    }
    const ProcessResult result = run(L"ipconfig /flushdns", true);
    for (const auto& line : text::lines(result.output)) {
        if (!line.empty()) {
            ui::note(console, line);
        }
    }
    ui::pause(console);
}

}

void internet(Console& console) {
    while (true) {
        const std::vector<ui::MenuEntry> entries = {
            {L"Connections", L"TCP and UDP endpoints with PID and process", true},
            {L"Adapters", L"Status, link speed and traffic", true},
            {L"Ping test", L"Four probes to 1.1.1.1", true},
            {L"DNS lookup", L"Resolve a host name", true},
            {L"Kill process", L"Terminate by PID", true},
            {L"Flush DNS", L"Clear the resolver cache", true},
            {L"Resource Monitor", L"Open resmon", true},
            {L"Network settings", L"Open ncpa.cpl", true},
        };
        const int choice = ui::menu(console, L"INTERNET MANAGER", entries);
        if (choice < 0) {
            return;
        }
        switch (choice) {
            case 0:
                connections(console);
                break;
            case 1:
                adapters(console);
                break;
            case 2:
                ping_test(console);
                break;
            case 3:
                dns_lookup(console);
                break;
            case 4:
                kill_process(console);
                break;
            case 5:
                flush_dns(console);
                break;
            case 6:
                run(L"resmon.exe", false);
                break;
            case 7:
                run(L"control.exe ncpa.cpl", false);
                break;
            default:
                break;
        }
    }
}

}
