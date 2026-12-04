#include "modules/modules.hpp"

#include <filesystem>
#include <string>

#include "core/log.hpp"
#include "core/paths.hpp"
#include "core/process.hpp"
#include "core/service.hpp"
#include "core/text.hpp"
#include "ui/widgets.hpp"

namespace baseline::modules {

namespace {

const wchar_t* const winws_service = L"winws2";
const wchar_t* const divert_service = L"WinDivert";

std::wstring state_line(std::wstring_view name) {
    const auto state = service::state(name);
    if (!state.has_value()) {
        return std::wstring(name) + L": not installed";
    }
    return std::wstring(name) + L": " + state.value();
}

void show_status(Console& console) {
    console.clear();
    ui::banner(console);
    ui::heading(console, L"NETWORK STATUS");
    std::error_code error;
    const bool present = std::filesystem::exists(paths::zapret_dir(), error);
    if (present) {
        ui::success(console, L"Zapret files: " + paths::zapret_dir().wstring());
    } else {
        ui::warning(console, L"Zapret is not installed");
    }
    ui::note(console, state_line(winws_service));
    ui::note(console, state_line(divert_service));
    ui::pause(console);
}


void restart_service(Console& console) {
    console.clear();
    ui::banner(console);
    ui::heading(console, L"RESTART SERVICE");
    bool any = false;
    for (const wchar_t* name : {winws_service, divert_service}) {
        if (!service::exists(name)) {
            continue;
        }
        any = true;
        service::stop(name);
        const Outcome outcome = service::start(name);
        if (outcome.ok) {
            ui::success(console, outcome.message);
        } else {
            ui::failure(console, outcome.message);
        }
    }
    if (!any) {
        ui::warning(console, L"No Zapret services are installed");
    }
    ui::pause(console);
}

void install_zapret(Console& console) {
    console.clear();
    ui::banner(console);
    ui::heading(console, L"ZAPRET INSTALLATION");
    ui::note(console, L"This downloads the latest release from Flowseal/zapret-discord-youtube.");
    ui::note(console, L"The archive is extracted to ProgramData and the service is configured separately.");
    if (!ui::confirm(console, L"Download and install the latest release?", false)) {
        return;
    }

    const wchar_t* script = LR"(
$ErrorActionPreference = 'Stop'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$api = 'https://api.github.com/repos/Flowseal/zapret-discord-youtube/releases/latest'
if (Get-Command curl.exe -ErrorAction SilentlyContinue) {
    $json = & curl.exe -s -L -H 'User-Agent: Baseline' $api
    if ($LASTEXITCODE -ne 0) { throw 'GitHub API request failed' }
    $release = $json | ConvertFrom-Json
} else {
    $release = Invoke-RestMethod -Uri $api -Headers @{ 'User-Agent' = 'Baseline' }
}
$asset = $release.assets | Where-Object { $_.name -like '*.zip' } | Select-Object -First 1
if ($null -eq $asset) { throw 'Release archive not found' }
$target = Join-Path $env:ProgramData 'Baseline\zapret'
$work = Join-Path $env:TEMP ('baseline-zapret-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $work | Out-Null
$zip = Join-Path $work 'release.zip'
if (Get-Command curl.exe -ErrorAction SilentlyContinue) {
    & curl.exe -L --fail --retry 3 --connect-timeout 20 --silent --show-error -o $zip $asset.browser_download_url
    if ($LASTEXITCODE -ne 0) { throw 'Release download failed' }
} else {
    Invoke-WebRequest -Uri $asset.browser_download_url -OutFile $zip -UseBasicParsing
}
$expanded = Join-Path $work 'expanded'
Expand-Archive -Path $zip -DestinationPath $expanded -Force
$marker = Get-ChildItem -Path $expanded -Recurse -Filter 'service.bat' | Select-Object -First 1
if ($null -eq $marker) { throw 'service.bat not found in the archive' }
$source = $marker.Directory.FullName
if (Test-Path $target) { Remove-Item -Path $target -Recurse -Force }
New-Item -ItemType Directory -Force -Path $target | Out-Null
Get-ChildItem -Path $source -Force | Copy-Item -Destination $target -Recurse -Force
Remove-Item -Path $work -Recurse -Force
'Installed ' + $release.tag_name
)";

    const ProcessResult result = run_powershell(script);
    if (!result.started) {
        ui::failure(console, L"Cannot start PowerShell");
        ui::pause(console);
        return;
    }
    const auto output = text::lines(result.output);
    if (result.ok()) {
        ui::success(console, output.empty() ? L"Zapret installed" : output.back());
        log(Level::success, L"Zapret installed");
    } else {
        ui::failure(console, L"Zapret installation failed");
        for (const auto& line : output) {
            ui::note(console, line);
        }
        log(Level::error, L"Zapret installation failed");
    }
    ui::pause(console);
}

void launch_service_tool(Console& console) {
    std::error_code error;
    if (!std::filesystem::exists(paths::zapret_dir() / L"service.bat", error)) {
        ui::failure(console, L"Zapret is not installed");
        ui::pause(console);
        return;
    }
    const std::wstring command = L"cmd.exe /c start \"\" /D \"" + paths::zapret_dir().wstring() +
                                 L"\" service.bat";
    if (run(command, false).started) {
        ui::success(console, L"Service tool opened in a new window");
    } else {
        ui::failure(console, L"Cannot open the service tool");
    }
    ui::pause(console);
}

void open_folder(Console& console) {
    const std::wstring command = L"explorer.exe \"" + paths::zapret_dir().wstring() + L"\"";
    run(command, false);
    ui::note(console, L"Folder opened");
    ui::pause(console);
}

void remove_services(Console& console) {
    console.clear();
    ui::banner(console);
    ui::heading(console, L"ZAPRET SERVICE REMOVAL");
    if (!ui::confirm(console, L"Stop and delete the Zapret services?", false)) {
        return;
    }
    const wchar_t* names[] = {winws_service, divert_service, L"winws", L"windivert", L"windivert64"};
    for (const wchar_t* name : names) {
        if (!service::exists(name)) {
            continue;
        }
        service::stop(name);
        const std::wstring command = L"sc delete " + std::wstring(name);
        const ProcessResult result = run(command, true);
        if (result.ok()) {
            ui::success(console, std::wstring(name) + L" removed");
        } else {
            ui::warning(console, std::wstring(name) + L" could not be removed");
        }
    }
    ui::pause(console);
}

}

void network(Console& console) {
    while (true) {
        const std::vector<ui::MenuEntry> entries = {
            {L"Status", L"Files and service state", true},
            {L"Restart service", L"Stop and start the installed service", true},
            {L"Install or update Zapret", L"Latest GitHub release", true},
            {L"Open service tool", L"Choose a strategy and install the service", true},
            {L"Open install folder", L"Explore the extracted files", true},
            {L"Remove services", L"Stop and delete service entries", true},
            {L"Telegram proxy", L"tg-ws-proxy prebuilt or source setup", true},
        };
        const int choice = ui::menu(console, L"NETWORK", entries);
        if (choice < 0) {
            return;
        }
        switch (choice) {
            case 0:
                show_status(console);
                break;
            case 1:
                restart_service(console);
                break;
            case 2:
                install_zapret(console);
                break;
            case 3:
                launch_service_tool(console);
                break;
            case 4:
                open_folder(console);
                break;
            case 5:
                remove_services(console);
                break;
            case 6:
                telegram_proxy(console);
                break;
            default:
                break;
        }
    }
}

}
