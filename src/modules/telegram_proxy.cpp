#include "modules/modules.hpp"

#include <filesystem>
#include <string>
#include <vector>

#include <windows.h>

#include "core/download.hpp"
#include "core/log.hpp"
#include "core/outcome.hpp"
#include "core/paths.hpp"
#include "core/process.hpp"
#include "core/registry.hpp"
#include "core/text.hpp"
#include "ui/widgets.hpp"

namespace baseline::modules {

namespace {

const wchar_t* const project_page = L"https://github.com/Flowseal/tg-ws-proxy";
const wchar_t* const repository_zip = L"https://github.com/Flowseal/tg-ws-proxy/archive/refs/heads/main.zip";
const wchar_t* const python_installer =
    L"https://www.python.org/ftp/python/3.12.10/python-3.12.10-amd64.exe";
const wchar_t* const prebuilt_url =
    L"https://github.com/Flowseal/tg-ws-proxy/releases/latest/download/TgWsProxy_windows.exe";
const wchar_t* const prebuilt_win7_url =
    L"https://github.com/Flowseal/tg-ws-proxy/releases/latest/download/TgWsProxy_windows_7_64bit.exe";

std::filesystem::path install_dir() {
    return paths::data_dir() / L"tg-ws-proxy";
}

std::filesystem::path repository_dir() {
    std::error_code error;
    if (!std::filesystem::exists(install_dir(), error)) {
        return install_dir();
    }
    if (std::filesystem::exists(install_dir() / L"pyproject.toml", error)) {
        return install_dir();
    }
    const std::filesystem::path extracted = install_dir() / L"tg-ws-proxy-main";
    if (std::filesystem::exists(extracted / L"pyproject.toml", error)) {
        return extracted;
    }
    for (const auto& entry : std::filesystem::recursive_directory_iterator(install_dir(), error)) {
        if (error) {
            break;
        }
        if (entry.is_regular_file(error) && text::lower(entry.path().filename().wstring()) == L"pyproject.toml") {
            return entry.path().parent_path();
        }
    }
    return install_dir();
}

bool extract_zip(const std::filesystem::path& archive, const std::filesystem::path& destination) {
    std::error_code error;
    std::filesystem::remove_all(destination, error);
    std::filesystem::create_directories(destination, error);
    const std::wstring script = L"$ErrorActionPreference = 'Stop'; Expand-Archive -LiteralPath \"" +
                                archive.wstring() + L"\" -DestinationPath \"" + destination.wstring() +
                                L"\" -Force";
    bool extracted = run_powershell(script).ok() && std::filesystem::exists(destination, error);
    if (!extracted && command_exists(L"tar")) {
        const std::wstring tar = L"tar.exe -xf \"" + archive.wstring() + L"\" -C \"" + destination.wstring() +
                                 L"\"";
        extracted = run(tar, true).ok() && std::filesystem::exists(destination, error);
    }
    if (!extracted) {
        const std::wstring dotnet =
            L"$ErrorActionPreference = 'Stop'; Add-Type -AssemblyName System.IO.Compression.FileSystem; "
            L"[IO.Compression.ZipFile]::ExtractToDirectory(\"" +
            archive.wstring() + L"\", \"" + destination.wstring() + L"\")";
        extracted = run_powershell(dotnet).ok() && std::filesystem::exists(destination, error);
    }
    return extracted;
}

std::wstring find_python312() {
    const wchar_t* commands[] = {
        L"py -3.12 -c \"import sys; print(sys.executable)\"",
        L"python3.12 -c \"import sys; print(sys.executable)\"",
    };
    for (const wchar_t* command : commands) {
        const ProcessResult result = run(command, true);
        const auto lines = text::lines(result.output);
        for (const auto& line : lines) {
            if (line.size() > 3 && std::filesystem::exists(line)) {
                return line;
            }
        }
    }

    wchar_t program_files[32768]{};
    wchar_t local_app_data[32768]{};
    const DWORD program_size =
        GetEnvironmentVariableW(L"ProgramFiles", program_files, static_cast<DWORD>(std::size(program_files)));
    const DWORD local_size =
        GetEnvironmentVariableW(L"LOCALAPPDATA", local_app_data, static_cast<DWORD>(std::size(local_app_data)));
    std::vector<std::filesystem::path> candidates;
    if (program_size > 0) {
        candidates.push_back(std::filesystem::path(program_files) / L"Python312\\python.exe");
    }
    if (local_size > 0) {
        candidates.push_back(std::filesystem::path(local_app_data) / L"Programs\\Python\\Python312\\python.exe");
    }
    std::error_code error;
    for (const auto& candidate : candidates) {
        if (std::filesystem::exists(candidate, error)) {
            return candidate.wstring();
        }
    }
    return {};
}

Outcome install_python(Console& console) {
    const DownloadResult download = download_file(python_installer, L"python-3.12.10-amd64.exe");
    if (!download.ok) {
        return Outcome::failure(download.message);
    }
    console.line(L"  Running the Python 3.12 installer...");
    const std::wstring command = L"\"" + download.file.wstring() +
                                 L"\" /quiet InstallAllUsers=1 PrependPath=1 Include_test=0 Include_launcher=1";
    const ProcessResult result = run(command, true);
    if (!result.ok()) {
        return Outcome::failure(L"Python installer failed with code " + std::to_wstring(result.exit_code));
    }
    if (find_python312().empty()) {
        wchar_t program_files[32768]{};
        const DWORD size = GetEnvironmentVariableW(L"ProgramFiles", program_files,
                                                   static_cast<DWORD>(std::size(program_files)));
        if (size > 0) {
            const std::filesystem::path candidate =
                std::filesystem::path(program_files) / L"Python312\\python.exe";
            std::error_code error;
            if (std::filesystem::exists(candidate, error)) {
                return Outcome::success(L"Python 3.12 installed");
            }
        }
        return Outcome::failure(L"Python 3.12 was installed but py -3.12 is not available yet");
    }
    return Outcome::success(L"Python 3.12 installed");
}

Outcome prepare_source(Console& console) {
    console.clear();
    ui::banner(console);
    ui::heading(console, L"TG-WS-PROXY SOURCE SETUP");
    ui::note(console, L"Downloading the repository archive.");
    const DownloadResult archive = download_file(repository_zip, L"tg-ws-proxy.zip");
    if (!archive.ok) {
        return Outcome::failure(archive.message);
    }
    if (!extract_zip(archive.file, install_dir())) {
        return Outcome::failure(L"Cannot extract the repository archive");
    }
    const std::filesystem::path repo = repository_dir();
    if (!std::filesystem::exists(repo / L"windows.py")) {
        return Outcome::failure(L"windows.py was not found after extraction");
    }
    ui::success(console, L"Repository: " + repo.wstring());

    std::wstring python = find_python312();
    if (python.empty()) {
        ui::warning(console, L"Python 3.12 is not installed");
        if (!ui::confirm(console, L"Download and install Python 3.12 now?", false)) {
            return Outcome::failure(L"Python 3.12 is required");
        }
        const Outcome installed = install_python(console);
        if (!installed.ok) {
            return installed;
        }
        python = find_python312();
    }
    if (python.empty()) {
        return Outcome::failure(L"Python 3.12 executable was not found");
    }
    ui::success(console, L"Python: " + python);

    const std::filesystem::path venv = repo / L".venv";
    if (!std::filesystem::exists(venv / L"Scripts\\python.exe")) {
        console.line(L"  Creating the virtual environment...");
        const ProcessResult created = run_in(L"\"" + python + L"\" -m venv \"" + venv.wstring() + L"\"", repo, true);
        if (!created.ok()) {
            return Outcome::failure(L"Cannot create the virtual environment");
        }
    }
    const std::filesystem::path venv_python = venv / L"Scripts\\python.exe";
    if (!std::filesystem::exists(venv_python)) {
        return Outcome::failure(L"The virtual environment has no python.exe");
    }

    ui::note(console, L"Installing dependencies. This can take several minutes.");
    const ProcessResult upgraded = run_in(L"\"" + venv_python.wstring() + L"\" -m pip install --upgrade pip",
                                          repo, false);
    if (!upgraded.ok()) {
        return Outcome::failure(L"pip upgrade failed");
    }
    const ProcessResult dependencies = run_in(L"\"" + venv_python.wstring() + L"\" -m pip install -e .", repo, false);
    if (!dependencies.ok()) {
        return Outcome::failure(L"Dependency installation failed");
    }
    return Outcome::success(L"Source setup complete");
}

Outcome install_dependencies(Console& console) {
    const std::filesystem::path repo = repository_dir();
    const std::filesystem::path venv_python = repo / L".venv\\Scripts\\python.exe";
    if (!std::filesystem::exists(venv_python)) {
        return Outcome::failure(L"Run the source setup first");
    }
    ui::note(console, L"Installing dependencies. This can take several minutes.");
    return run_in(L"\"" + venv_python.wstring() + L"\" -m pip install -e .", repo, false).ok()
               ? Outcome::success(L"Dependencies installed")
               : Outcome::failure(L"Dependency installation failed");
}

Outcome disable_ipv6() {
    const bool registry = registry::set_dword(HKEY_LOCAL_MACHINE,
                                               L"SYSTEM\\CurrentControlSet\\Services\\Tcpip6\\Parameters",
                                               L"DisabledComponents", 0xFF);
    const ProcessResult binding = run_powershell(
        L"Get-NetAdapter -ErrorAction SilentlyContinue | Disable-NetAdapterBinding -ComponentID ms_tcpip6 "
        L"-ErrorAction SilentlyContinue");
    if (!registry) {
        return Outcome::failure(L"Cannot write the IPv6 policy");
    }
    return Outcome::success(binding.ok() ? L"IPv6 disabled on adapters; reboot recommended"
                                         : L"IPv6 policy set; reboot required");
}

Outcome run_source(Console& console) {
    (void)console;
    const std::filesystem::path repo = repository_dir();
    std::filesystem::path python = repo / L".venv\\Scripts\\pythonw.exe";
    if (!std::filesystem::exists(python)) {
        python = repo / L".venv\\Scripts\\python.exe";
    }
    if (!std::filesystem::exists(python) || !std::filesystem::exists(repo / L"windows.py")) {
        return Outcome::failure(L"Run the source setup first");
    }
    const ProcessResult result = run_in(L"\"" + python.wstring() + L"\" windows.py", repo, false);
    return result.started ? Outcome::success(L"windows.py started")
                          : Outcome::failure(L"Cannot start windows.py");
}

void install_prebuilt(Console& console, const wchar_t* url, const wchar_t* filename) {
    console.clear();
    ui::banner(console);
    ui::heading(console, L"TG-WS-PROXY PREBUILT");
    const DownloadResult download = download_file(url, filename);
    if (!download.ok) {
        ui::failure(console, download.message);
        for (const auto& line : text::lines(download.output)) {
            ui::note(console, line);
        }
        ui::pause(console);
        return;
    }
    ui::success(console, L"Downloaded: " + download.file.wstring());
    const std::wstring command = L"cmd.exe /c start \"\" \"" + download.file.wstring() + L"\"";
    run(command, false);
    ui::pause(console);
}

void show_result(Console& console, const std::wstring& label, const Outcome& outcome) {
    if (outcome.ok) {
        ui::success(console, label + L": " + outcome.message);
    } else {
        ui::failure(console, label + L": " + outcome.message);
    }
    log(outcome.ok ? Level::success : Level::warning, label + L": " + outcome.message);
    ui::pause(console);
}

}

void telegram_proxy(Console& console) {
    while (true) {
        const std::vector<ui::MenuEntry> entries = {
            {L"Install prebuilt", L"TgWsProxy_windows.exe from GitHub", true},
            {L"Install prebuilt for Windows 7", L"64-bit build", true},
            {L"Set up from source", L"Repository, Python 3.12, virtual environment, dependencies", true},
            {L"Install dependencies only", L"pip install -e . in the existing source tree", true},
            {L"Disable IPv6", L"Registry policy and adapter binding", true},
            {L"Run from source", L"Start windows.py with the virtual environment", true},
            {L"Open project page", L"github.com/Flowseal/tg-ws-proxy", true},
            {L"Open install folder", L"Explore the extracted source", true},
        };
        const int choice = ui::menu(console, L"TELEGRAM PROXY", entries);
        if (choice < 0) {
            return;
        }
        switch (choice) {
            case 0:
                install_prebuilt(console, prebuilt_url, L"TgWsProxy_windows.exe");
                break;
            case 1:
                install_prebuilt(console, prebuilt_win7_url, L"TgWsProxy_windows_7_64bit.exe");
                break;
            case 2:
                show_result(console, L"Source setup", prepare_source(console));
                break;
            case 3:
                show_result(console, L"Dependencies", install_dependencies(console));
                break;
            case 4:
                show_result(console, L"IPv6", disable_ipv6());
                break;
            case 5:
                show_result(console, L"Run", run_source(console));
                break;
            case 6:
                run(L"cmd.exe /c start \"\" \"" + std::wstring(project_page) + L"\"", false);
                break;
            case 7:
                paths::ensure();
                run(L"explorer.exe \"" + install_dir().wstring() + L"\"", false);
                break;
            default:
                break;
        }
    }
}

}
