#include "modules/modules.hpp"

#include <string>
#include <vector>

#include "core/download.hpp"
#include "core/log.hpp"
#include "core/outcome.hpp"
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
    const wchar_t* url;
    const wchar_t* filename;
    const wchar_t* repo;
    const wchar_t* pattern;
    const wchar_t* page;
};

const wchar_t* const mirror_base =
    L"https://github.com/dqn480999/baseline-installers/releases/latest/download/";

const std::vector<Package> catalog = {
    {L"Valve.Steam", L"Steam", L"Game platform",
     L"https://cdn.fastly.steamstatic.com/client/installer/SteamSetup.exe", L"SteamSetup.exe", L"", L"", L""},
    {L"Discord.Discord", L"Discord", L"Voice and text chat",
     L"https://discord.com/api/downloads/distributions/app/installers/latest?channel=stable&platform=win&arch=x64",
     L"DiscordSetup.exe", L"", L"", L""},
    {L"Telegram.TelegramDesktop", L"Telegram", L"Messenger", L"", L"TelegramSetup.exe",
     L"telegramdesktop/tdesktop", L"setup-win-x64", L""},
    {L"7zip.7zip", L"7-Zip", L"Archive manager", L"", L"7zip-x64.exe", L"ip7z/7zip", L"-x64.exe", L""},
    {L"RARLab.WinRAR", L"WinRAR", L"Archive manager",
     L"index:https://www.win-rar.com/download.html", L"WinRARSetup.exe", L"", L"winrar-x64-", L""},
    {L"VideoLAN.VLC", L"VLC", L"Media player",
     L"index:https://get.videolan.org/vlc/last/win64/", L"VLCSetup.exe", L"", L"win64.exe", L""},
    {L"Mozilla.Firefox", L"Firefox", L"Web browser",
     L"https://download.mozilla.org/?product=firefox-latest-ssl&os=win64&lang=en-US", L"FirefoxSetup.exe", L"", L"", L""},
    {L"Google.Chrome", L"Chrome", L"Web browser",
     L"https://dl.google.com/chrome/install/ChromeStandaloneSetup64.exe", L"ChromeStandaloneSetup64.exe", L"", L"", L""},
    {L"Git.Git", L"Git", L"Version control", L"", L"GitSetup.exe", L"git-for-windows/git", L"-64-bit.exe", L""},
    {L"Microsoft.VisualStudioCode", L"Visual Studio Code", L"Code editor",
     L"https://update.code.visualstudio.com/latest/win32-x64-user/stable", L"VSCodeSetup.exe", L"", L"", L""},
    {L"Notepad++.Notepad++", L"Notepad++", L"Text editor", L"", L"NotepadPlusPlusSetup.exe",
     L"notepad-plus-plus/notepad-plus-plus", L"Installer.x64.exe", L""},
    {L"OBSProject.OBSStudio", L"OBS Studio", L"Recording and streaming", L"", L"OBSSetup.exe",
     L"obsproject/obs-studio", L"Windows-x64-Installer.exe", L""},
    {L"Spotify.Spotify", L"Spotify", L"Music streaming",
     L"https://download.scdn.co/SpotifySetup.exe", L"SpotifySetup.exe", L"", L"", L""},
    {L"Microsoft.PowerToys", L"PowerToys", L"Windows utilities", L"", L"PowerToysSetup.exe",
     L"microsoft/PowerToys", L"PowerToysSetup-", L""},
    {L"ShareX.ShareX", L"ShareX", L"Screenshots and capture", L"", L"ShareXSetup.exe",
     L"ShareX/ShareX", L"setup-x64.exe", L""},
    {L"qBittorrent.qBittorrent", L"qBittorrent", L"BitTorrent client",
     L"https://sourceforge.net/projects/qbittorrent/files/latest/download", L"qBittorrentSetup.exe", L"", L"", L""},
    {L"REALiX.HWiNFO", L"HWiNFO", L"Hardware monitoring",
     L"https://www.sac.sk/download/utildiag/hwi_860x.exe", L"HWiNFO-x64.exe", L"", L"", L""},
    {L"CrystalDewWorld.CrystalDiskInfo", L"CrystalDiskInfo", L"Drive health",
     L"https://sourceforge.net/projects/crystaldiskinfo/files/latest/download", L"CrystalDiskInfo.zip", L"", L"", L""},
    {L"", L"TgWsProxy", L"Telegram WebSocket proxy",
     L"https://github.com/Flowseal/tg-ws-proxy/releases/latest/download/TgWsProxy_windows.exe",
     L"TgWsProxy_windows.exe", L"", L"", L""},
};

const std::vector<Package> languages = {
    {L"Python.Python.3.13", L"Python 3.13", L"Programming language",
     L"index:https://www.python.org/downloads/windows/", L"PythonSetup.exe", L"", L"-amd64.exe", L""},
    {L"OpenJS.NodeJS.LTS", L"Node.js LTS", L"JavaScript runtime",
     L"index:https://nodejs.org/dist/latest/", L"NodeSetup.msi", L"", L"x64.msi", L""},
    {L"EclipseAdoptium.Temurin.21.JDK", L"Java JDK 21", L"Java development kit",
     L"https://api.adoptium.net/v3/installer/latest/21/ga/windows/x64/jdk/hotspot/normal/eclipse?project=jdk",
     L"TemurinJDK21.msi", L"", L"", L""},
    {L"GoLang.Go", L"Go", L"Programming language",
     L"index:https://go.dev/dl/", L"GoSetup.msi", L"", L"windows-amd64.msi", L""},
    {L"Rustlang.Rustup", L"Rust", L"Programming language",
     L"https://static.rust-lang.org/rustup/dist/x86_64-pc-windows-msvc/rustup-init.exe", L"rustup-init.exe",
     L"", L"", L""},
    {L"Microsoft.DotNet.SDK.8", L".NET SDK 8", L"Programming platform",
     L"https://download.microsoft.com/download/8bdd4263-20c6-4e8b-93df-c599d1ee6900/8abaf360-f0ca-4fe5-b493-222f81155008/dotnet-sdk-8.0.428-win-x64.exe",
     L"dotnet-sdk-8.0.428-win-x64.exe", L"", L"", L"https://dotnet.microsoft.com/download/dotnet/8.0"},
    {L"PHP.PHP.8.4", L"PHP 8.4", L"Programming language",
     L"index:https://windows.php.net/downloads/releases/", L"PHP.zip", L"", L"nts-Win32-vs17-x64.zip",
     L"https://windows.php.net/download/"},
    {L"RubyInstallerTeam.RubyWithDevKit.3.3", L"Ruby 3.3", L"Programming language",
     L"", L"RubySetup.exe", L"oneclick/rubyinstaller2", L"rubyinstaller-devkit-", L""},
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

void show_download_tail(Console& console, const DownloadResult& result) {
    const auto lines = text::lines(result.output);
    const std::size_t start = lines.size() > 5 ? lines.size() - 5 : 0;
    for (std::size_t index = start; index < lines.size(); ++index) {
        if (!lines[index].empty()) {
            ui::note(console, lines[index]);
        }
    }
}

bool winget_available() {
    return winget_command() != L"winget" || command_exists(L"winget");
}

Outcome launch_installer(const std::filesystem::path& file) {
    const std::wstring extension = text::lower(file.extension().wstring());
    if (extension == L".zip") {
        const std::filesystem::path folder = paths::downloads_dir() / file.stem();
        std::error_code extract_error;
        std::filesystem::remove_all(folder, extract_error);
        std::filesystem::create_directories(folder, extract_error);
        const std::wstring script = L"$ErrorActionPreference = 'Stop'; Expand-Archive -LiteralPath \"" +
                                    file.wstring() + L"\" -DestinationPath \"" + folder.wstring() +
                                    L"\" -Force";
        bool extracted = run_powershell(script).ok() && std::filesystem::exists(folder, extract_error);
        if (!extracted && command_exists(L"tar")) {
            const std::wstring tar = L"tar.exe -xf \"" + file.wstring() + L"\" -C \"" + folder.wstring() + L"\"";
            extracted = run(tar, true).ok() && std::filesystem::exists(folder, extract_error);
        }
        if (!extracted) {
            const std::wstring dotnet =
                L"$ErrorActionPreference = 'Stop'; Add-Type -AssemblyName System.IO.Compression.FileSystem; "
                L"[IO.Compression.ZipFile]::ExtractToDirectory(\"" +
                file.wstring() + L"\", \"" + folder.wstring() + L"\")";
            extracted = run_powershell(dotnet).ok() && std::filesystem::exists(folder, extract_error);
        }
        if (!extracted) {
            return Outcome::failure(L"Cannot extract the archive");
        }
        std::error_code error;
        for (const auto& entry : std::filesystem::recursive_directory_iterator(folder, error)) {
            if (error) {
                break;
            }
            if (entry.is_regular_file(error) && text::lower(entry.path().extension().wstring()) == L".exe") {
                const std::wstring command = L"cmd.exe /c start \"\" \"" + entry.path().wstring() + L"\"";
                run(command, false);
                return Outcome::success(L"Installer started from the extracted archive");
            }
        }
        return Outcome::failure(L"No installer found in the archive");
    }
    if (extension == L".msi") {
        const std::wstring command = L"cmd.exe /c start \"\" msiexec /i \"" + file.wstring() + L"\"";
        run(command, false);
        return Outcome::success(L"MSI installer started");
    }
    const std::wstring command = L"cmd.exe /c start \"\" \"" + file.wstring() + L"\"";
    run(command, false);
    return Outcome::success(L"Installer started");
}

Outcome install_one(Console& console, const Package& package) {
    if (package.id[0] != L'\0' && winget_available()) {
        ui::note(console, L"Checking winget...");
        std::wstring arguments = L"install --id ";
        arguments += package.id;
        arguments += L" --source winget -e --silent --accept-package-agreements --accept-source-agreements";
        const ProcessResult result = run_winget(arguments);
        log(result.ok() ? Level::success : Level::warning,
            L"Install " + std::wstring(package.id) + L" exit " + std::to_wstring(result.exit_code));
        const std::wstring output = text::lower(text::from_utf8(result.output));
        const bool no_installer = output.find(L"no applicable installer") != std::wstring::npos ||
                                  output.find(L"no package found") != std::wstring::npos;
        if (result.ok() && !no_installer) {
            return Outcome::success(L"Installed with winget");
        }
        ui::warning(console, L"winget failed, trying the official download");
        show_tail(console, result);
    } else if (package.id[0] == L'\0') {
        ui::note(console, L"No winget package, using the official download");
    } else {
        ui::warning(console, L"winget is not available, using the official download");
    }

    if (package.filename[0] != L'\0') {
        ui::note(console, L"Downloading from the installer mirror...");
        const DownloadResult mirror = download_file(std::wstring(mirror_base) + package.filename, package.filename);
        if (mirror.ok) {
            ui::success(console, L"Downloaded from the mirror: " + mirror.file.wstring());
            return launch_installer(mirror.file);
        }
        ui::warning(console, L"Mirror is unavailable, trying the vendor source");
        show_download_tail(console, mirror);
    }

    ui::note(console, L"Downloading from the vendor source...");
    DownloadResult download;
    const std::wstring url = package.url;
    if (url.rfind(L"index:", 0) == 0) {
        download = download_index_asset(url.substr(6), package.pattern, package.filename);
    } else if (package.repo[0] != L'\0') {
        download = download_github_asset(package.repo, package.pattern, package.filename);
    } else if (package.url[0] != L'\0') {
        download = download_file(package.url, package.filename);
    } else if (package.page[0] != L'\0') {
        run(L"cmd.exe /c start \"\" \"" + std::wstring(package.page) + L"\"", false);
        return Outcome::failure(L"winget failed, opened the vendor page");
    } else {
        return Outcome::failure(L"No download source is configured");
    }

    if (!download.ok) {
        const auto lines = text::lines(download.output);
        for (const auto& line : lines) {
            ui::note(console, line);
        }
        if (package.page[0] != L'\0') {
            run(L"cmd.exe /c start \"\" \"" + std::wstring(package.page) + L"\"", false);
            return Outcome::failure(L"Download failed, opened the vendor page");
        }
        return Outcome::failure(download.message);
    }
    ui::success(console, L"Downloaded: " + download.file.wstring());
    return launch_installer(download.file);
}

void install_packages(Console& console, const std::vector<Package>& packages, std::wstring_view title) {
    std::vector<ui::MenuEntry> entries;
    entries.reserve(packages.size());
    for (const auto& package : packages) {
        entries.push_back({package.label, package.hint, true});
    }
    const std::vector<bool> selected = ui::multi_select(console, L"SOFTWARE", entries,
                                                        std::vector<bool>(entries.size(), false));
    if (selected.empty()) {
        return;
    }

    console.clear();
    ui::banner(console);
    ui::heading(console, title);
    int installed = 0;
    int total = 0;
    for (std::size_t index = 0; index < packages.size(); ++index) {
        if (!selected[index]) {
            continue;
        }
        ++total;
        const Package& package = packages[index];
        console.set(Color::normal);
        console.line(L"  Installing: " + std::wstring(package.label));
        console.reset();
        const Outcome outcome = install_one(console, package);
        if (outcome.ok) {
            ui::success(console, std::wstring(package.label) + L": " + outcome.message);
            ++installed;
        } else {
            ui::failure(console, std::wstring(package.label) + L": " + outcome.message);
        }
        log(outcome.ok ? Level::success : Level::warning,
            L"Package " + std::wstring(package.id) + L": " + outcome.message);
    }
    ui::footer(console, std::to_wstring(installed) + L" of " + std::to_wstring(total) + L" installers started");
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
    DownloadResult result = download_file(std::wstring(mirror_base) + filename, filename);
    if (!result.ok) {
        ui::warning(console, L"Mirror is unavailable, using the vendor URL");
        show_download_tail(console, result);
        result = download_file(url, filename);
    }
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
            {L"Install applications", L"Desktop applications and utilities", true},
            {L"Programming languages", L"Python, Node.js, Java, Go, Rust, .NET, PHP, Ruby", true},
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
                install_packages(console, catalog, L"SOFTWARE INSTALLATION");
                break;
            case 1:
                install_packages(console, languages, L"PROGRAMMING LANGUAGES");
                break;
            case 2:
                browsers(console);
                break;
            case 3:
                update_all(console);
                break;
            case 4:
                memory_diagnostic(console);
                break;
            case 5:
                run(L"control appwiz.cpl", false);
                break;
            case 6:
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
