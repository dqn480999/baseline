#include "modules/modules.hpp"

#include <string>
#include <vector>

#include "core/download.hpp"
#include "core/log.hpp"
#include "core/paths.hpp"
#include "core/process.hpp"
#include "core/text.hpp"
#include "ui/widgets.hpp"

namespace baseline::modules {

namespace {

struct Package {
    const wchar_t* id;
    const wchar_t* label;
    const wchar_t* hint;
};

const std::vector<Package> catalog = {
    {L"Valve.Steam", L"Steam", L"Game platform"},
    {L"Discord.Discord", L"Discord", L"Voice and text chat"},
    {L"Telegram.TelegramDesktop", L"Telegram", L"Messenger"},
    {L"7zip.7zip", L"7-Zip", L"Archive manager"},
    {L"RARLab.WinRAR", L"WinRAR", L"Archive manager"},
    {L"VideoLAN.VLC", L"VLC", L"Media player"},
    {L"Mozilla.Firefox", L"Firefox", L"Web browser"},
    {L"Google.Chrome", L"Chrome", L"Web browser"},
    {L"Git.Git", L"Git", L"Version control"},
    {L"Microsoft.VisualStudioCode", L"Visual Studio Code", L"Code editor"},
    {L"Notepad++.Notepad++", L"Notepad++", L"Text editor"},
    {L"OBSProject.OBSStudio", L"OBS Studio", L"Recording and streaming"},
    {L"Spotify.Spotify", L"Spotify", L"Music streaming"},
    {L"Microsoft.PowerToys", L"PowerToys", L"Windows utilities"},
    {L"ShareX.ShareX", L"ShareX", L"Screenshots and capture"},
    {L"qBittorrent.qBittorrent", L"qBittorrent", L"BitTorrent client"},
    {L"REALiX.HWiNFO", L"HWiNFO", L"Hardware monitoring"},
    {L"CrystalDewWorld.CrystalDiskInfo", L"CrystalDiskInfo", L"Drive health"},
};

std::wstring winget_command() {
    if (command_exists(L"winget")) {
        return L"winget";
    }
    wchar_t buffer[32768]{};
    const DWORD size = GetEnvironmentVariableW(L"LOCALAPPDATA", buffer, static_cast<DWORD>(std::size(buffer)));
    if (size > 0) {
        const std::filesystem::path candidate =
            std::filesystem::path(buffer) / L"Microsoft\\WindowsApps\\winget.exe";
        std::error_code error;
        if (std::filesystem::exists(candidate, error)) {
            return L"\"" + candidate.wstring() + L"\"";
        }
    }
    return L"winget";
}

bool ensure_winget(Console& console) {
    if (winget_command() != L"winget" || command_exists(L"winget")) {
        return true;
    }
    ui::failure(console, L"winget is not available. Install App Installer from the Microsoft Store.");
    return false;
}

ProcessResult run_winget(const std::wstring& arguments) {
    return run(winget_command() + L" " + arguments, true);
}

void show_tail(Console& console, const ProcessResult& result) {
    const auto lines = text::lines(result.output);
    const std::size_t start = lines.size() > 5 ? lines.size() - 5 : 0;
    for (std::size_t index = start; index < lines.size(); ++index) {
        if (!lines[index].empty()) {
            ui::note(console, lines[index]);
        }
    }
}

void install_packages(Console& console) {
    if (!ensure_winget(console)) {
        ui::pause(console);
        return;
    }

    std::vector<ui::MenuEntry> entries;
    entries.reserve(catalog.size());
    for (const auto& package : catalog) {
        entries.push_back({package.label, package.hint, true});
    }
    const std::vector<bool> selected = ui::multi_select(console, L"SOFTWARE", entries,
                                                        std::vector<bool>(entries.size(), false));
    if (selected.empty()) {
        return;
    }

    console.clear();
    ui::banner(console);
    ui::heading(console, L"SOFTWARE INSTALLATION");
    int installed = 0;
    for (std::size_t index = 0; index < catalog.size(); ++index) {
        if (!selected[index]) {
            continue;
        }
        const Package& package = catalog[index];
        console.set(Color::normal);
        console.line(L"  Installing: " + std::wstring(package.label));
        console.reset();
        std::wstring arguments = L"install --id ";
        arguments += package.id;
        arguments += L" --source winget -e --silent --accept-package-agreements --accept-source-agreements";
        const ProcessResult result = run_winget(arguments);
        log(result.ok() ? Level::success : Level::warning,
            L"Install " + std::wstring(package.id) + L" exit " + std::to_wstring(result.exit_code));
        if (result.ok()) {
            ui::success(console, std::wstring(package.label) + L" installed");
            ++installed;
        } else {
            ui::failure(console, std::wstring(package.label) + L" failed, exit code " +
                                    std::to_wstring(result.exit_code));
        }
    }
    ui::footer(console, std::to_wstring(installed) + L" packages installed");
    ui::pause(console);
}



void update_all(Console& console) {
    if (!ensure_winget(console)) {
        ui::pause(console);
        return;
    }
    console.clear();
    ui::banner(console);
    ui::heading(console, L"UPDATE ALL PACKAGES");
    ui::note(console, L"Runs winget upgrade for every package with a newer version.");
    if (!ui::confirm(console, L"Update all packages now?", false)) {
        return;
    }
    const ProcessResult result = run_winget(
        L"upgrade --all --include-unknown --silent --accept-package-agreements --accept-source-agreements");
    log(result.ok() ? Level::success : Level::warning, L"winget upgrade all exit " + std::to_wstring(result.exit_code));
    if (result.ok()) {
        ui::success(console, L"Package update finished");
    } else {
        ui::warning(console, L"Package update finished with code " + std::to_wstring(result.exit_code));
        show_tail(console, result);
    }
    ui::pause(console);
}

void download_browser(Console& console, const wchar_t* url, const wchar_t* filename, const wchar_t* label);

void install_browser(Console& console, const wchar_t* id, const wchar_t* label, const wchar_t* url,
                     const wchar_t* filename) {
    if (!ensure_winget(console)) {
        download_browser(console, url, filename, label);
        return;
    }
    console.clear();
    ui::banner(console);
    ui::heading(console, L"BROWSER INSTALLATION");
    console.line(L"  Installing: " + std::wstring(label));
    std::wstring arguments = L"install --id ";
    arguments += id;
    arguments += L" --source winget -e --silent --accept-package-agreements --accept-source-agreements";
    const ProcessResult result = run_winget(arguments);
    log(result.ok() ? Level::success : Level::warning,
        L"Install " + std::wstring(id) + L" exit " + std::to_wstring(result.exit_code));
    if (result.ok()) {
        ui::success(console, std::wstring(label) + L" installed");
        ui::pause(console);
        return;
    }
    ui::warning(console, L"winget failed, downloading the official installer");
    show_tail(console, result);
    download_browser(console, url, filename, label);
}

void download_browser(Console& console, const wchar_t* url, const wchar_t* filename, const wchar_t* label) {
    console.clear();
    ui::banner(console);
    ui::heading(console, L"BROWSER DOWNLOAD");
    console.line(L"  Downloading: " + std::wstring(label));
    const DownloadResult result = download_file(url, filename);
    if (result.ok) {
        ui::success(console, result.message);
        const std::wstring command = L"cmd.exe /c start \"\" \"" + result.file.wstring() + L"\"";
        if (!run(command, false).started) {
            ui::warning(console, L"Downloaded, but the installer could not be started");
        }
    } else {
        ui::failure(console, result.message);
        const auto lines = text::lines(result.output);
        for (const auto& line : lines) {
            ui::note(console, line);
        }
    }
    ui::pause(console);
}

void browsers(Console& console) {
    while (true) {
        const std::vector<ui::MenuEntry> entries = {
            {L"Install Firefox", L"winget, falls back to the official installer", true},
            {L"Install Chrome", L"winget, falls back to the official installer", true},
            {L"Download Firefox installer", L"Official Mozilla download", true},
            {L"Download Chrome installer", L"Official Google download", true},
            {L"Open Downloads", L"Browse downloaded installers", true},
        };
        const int choice = ui::menu(console, L"BROWSERS", entries);
        if (choice < 0) {
            return;
        }
        switch (choice) {
            case 0:
                install_browser(console, L"Mozilla.Firefox", L"Firefox",
                                L"https://download.mozilla.org/?product=firefox-latest-ssl&os=win64&lang=en-US",
                                L"FirefoxSetup.exe");
                break;
            case 1:
                install_browser(console, L"Google.Chrome", L"Chrome",
                                L"https://dl.google.com/chrome/install/ChromeStandaloneSetup64.exe",
                                L"ChromeStandaloneSetup64.exe");
                break;
            case 2:
                download_browser(console, L"https://download.mozilla.org/?product=firefox-latest-ssl&os=win64&lang=en-US",
                                 L"FirefoxSetup.exe", L"Firefox");
                break;
            case 3:
                download_browser(console, L"https://dl.google.com/chrome/install/ChromeStandaloneSetup64.exe",
                                 L"ChromeStandaloneSetup64.exe", L"Chrome");
                break;
            case 4:
                baseline::run(L"explorer.exe \"" + paths::downloads_dir().wstring() + L"\"", false);
                break;
            default:
                break;
        }
    }
}

void memory_diagnostic(Console& console) {
    console.clear();
    ui::banner(console);
    ui::heading(console, L"WINDOWS MEMORY DIAGNOSTIC");
    ui::note(console, L"The system will schedule a memory test and ask to restart.");
    if (!ui::confirm(console, L"Schedule the memory test now?", false)) {
        return;
    }
    const ProcessResult result = run(L"mdsched.exe", false);
    if (result.started) {
        ui::success(console, L"Memory diagnostic started");
    } else {
        ui::failure(console, L"Cannot start the memory diagnostic");
    }
    ui::pause(console);
}

}

void software(Console& console) {
    while (true) {
        const std::vector<ui::MenuEntry> entries = {
            {L"Install software", L"winget package catalog", true},
            {L"Browsers", L"Firefox and Chrome", true},
            {L"Update all packages", L"winget upgrade for every package", true},
            {L"Windows Memory Diagnostic", L"Schedule a RAM test", true},
            {L"Installed applications", L"Open the classic app list", true},
            {L"Check winget", L"Verify App Installer availability", true},
        };
        const int choice = ui::menu(console, L"SOFTWARE", entries);
        if (choice < 0) {
            return;
        }
        switch (choice) {
            case 0:
                install_packages(console);
                break;
            case 1:
                browsers(console);
                break;
            case 2:
                update_all(console);
                break;
            case 3:
                memory_diagnostic(console);
                break;
            case 4:
                run(L"control appwiz.cpl", false);
                break;
            case 5:
                console.clear();
                ui::banner(console);
                ui::heading(console, L"WINGET STATUS");
                if (command_exists(L"winget")) {
                    ui::success(console, L"winget is available");
                } else {
                    ui::failure(console, L"winget is not available");
                }
                ui::pause(console);
                break;
            default:
                break;
        }
    }
}

}
