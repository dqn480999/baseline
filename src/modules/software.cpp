#include "modules/modules.hpp"

#include <string>
#include <vector>

#include "core/log.hpp"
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
    {L"HWiNFO.HWiNFO", L"HWiNFO", L"Hardware monitoring"},
    {L"CrystalDewWorld.CrystalDiskInfo", L"CrystalDiskInfo", L"Drive health"},
};

bool ensure_winget(Console& console) {
    if (command_exists(L"winget")) {
        return true;
    }
    ui::failure(console, L"winget is not available. Install App Installer from the Microsoft Store.");
    return false;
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
        std::wstring command = L"winget install --id ";
        command += package.id;
        command += L" -e --silent --disable-interactivity --accept-package-agreements --accept-source-agreements";
        const ProcessResult result = run(command, true);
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
                memory_diagnostic(console);
                break;
            case 2:
                run(L"control appwiz.cpl", false);
                break;
            case 3:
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
