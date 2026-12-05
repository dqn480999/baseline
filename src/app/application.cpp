#include "app/application.hpp"

#include <cwctype>
#include <exception>
#include <string>
#include <vector>

#include "core/log.hpp"
#include "core/paths.hpp"
#include "core/process.hpp"
#include "core/system.hpp"
#include "core/text.hpp"
#include "modules/modules.hpp"
#include "ui/widgets.hpp"

namespace baseline {

namespace {

struct Option {
    wchar_t key;
    const wchar_t* label;
    const wchar_t* hint;
};

const Option options[] = {
    {L'q', L"Quick setup", L"Recommended privacy and performance baseline"},
    {L'd', L"Debloat and privacy", L"Applications, telemetry, suggestions"},
    {L'c', L"Deep cleanup", L"Services, tasks and features hidden from settings"},
    {L'p', L"Performance and gaming", L"Power, GPU scheduling, Game Mode"},
    {L's', L"Software", L"Install applications with winget"},
    {L'n', L"Network", L"Zapret for Discord and YouTube"},
    {L'e', L"Internet manager", L"Connections, adapters, DNS and processes"},
    {L'f', L"File manager", L"Disk, duplicates, hashes and TEMP"},
    {L'g', L"Unwanted software guard", L"Block and remove unwanted software"},
    {L'h', L"Health check", L"System, security, storage and network tests"},
    {L'm', L"Live performance", L"CPU, memory, disk and top processes"},
    {L'v', L"Graphical mode", L"Open the control panel window"},
    {L'u', L"Interface", L"Taskbar, theme, transparency and wallpaper"},
    {L't', L"System tools", L"PowerShell, registry, services, diagnostics"},
    {L'i', L"Diagnostics and repair", L"Audit, report, system checks"},
    {L'r', L"System restore", L"Create and list restore points"},
    {L'l', L"Logs", L"Open the action log folder"},
    {L'x', L"Exit", L""},
};

void dispatch(Console& console, int id) {
    switch (id) {
        case 0:
            modules::quick_setup(console);
            break;
        case 1:
            modules::debloat(console);
            break;
        case 2:
            modules::deep_cleanup(console);
            break;
        case 3:
            modules::performance(console);
            break;
        case 4:
            modules::software(console);
            break;
        case 5:
            modules::network(console);
            break;
        case 6:
            modules::internet(console);
            break;
        case 7:
            modules::files(console);
            break;
        case 8:
            modules::guard(console);
            break;
        case 9:
            modules::health_check(console);
            break;
        case 10:
            modules::monitor(console);
            break;
        case 11:
            baseline::run(L"cmd.exe /c start \"\" \"" + paths::executable().wstring() + L"\" --gui", false);
            break;
        case 12:
            modules::interface(console);
            break;
        case 13:
            modules::tools(console);
            break;
        case 14:
            modules::diagnostics(console);
            break;
        case 15:
            modules::restore(console);
            break;
        case 16:
            baseline::run(L"explorer.exe \"" + paths::logs_dir().wstring() + L"\"", false);
            break;
        default:
            break;
    }
}

}

Application::Application(Console& console) : console_(console) {}

bool Application::disclaimer() {
    const std::vector<std::wstring> lines = {
        L"Baseline is provided as is, without any warranty.",
        L"You are solely responsible for any damage caused by the changes you approve.",
        L"Back up important data and create a restore point before making changes.",
        L"Use Baseline only on systems you own or administer.",
        L"Some actions change services, policies, files and the shell.",
        L"By continuing you accept full responsibility for the result.",
    };
    return ui::consent_screen(console_, L"DISCLAIMER", lines);
}

bool Application::consent() {
    const std::vector<std::wstring> lines = {
        L"Baseline changes Windows settings and runs system tools.",
        L"Every action is explicit, confirmed and written to a local log.",
        L"You are in control: nothing runs unless you select it.",
        L"Administrator rights are required.",
        L"Use the arrow keys and Enter to choose.",
    };
    return ui::consent_screen(console_, L"BEFORE YOU CONTINUE", lines);
}

void Application::main_loop() {
    const Snapshot snapshot = collect_snapshot();
    const std::wstring context = snapshot.computer_name + L"  |  " + snapshot.product_name + L" " +
                                 snapshot.build + L"  |  " + (snapshot.administrator ? L"elevated" : L"standard");
    std::vector<ui::MenuEntry> entries;
    entries.reserve(std::size(options));
    for (const auto& option : options) {
        entries.push_back({option.label, option.hint, true, option.key});
    }
    while (true) {
        const int chosen = ui::menu(console_, L"MAIN MENU", entries, 0, context);
        if (chosen < 0) {
            return;
        }
        if (chosen == static_cast<int>(entries.size()) - 1) {
            return;
        }
        log(Level::info, L"Menu: " + std::wstring(options[chosen].label));
        try {
            dispatch(console_, chosen);
        } catch (const std::exception& error) {
            log(Level::error, L"Module failed: " + text::from_utf8(error.what()));
            console_.clear();
            ui::banner(console_);
            ui::failure(console_, L"Operation failed: " + text::from_utf8(error.what()));
            ui::note(console_, L"The error was written to the log.");
            ui::pause(console_);
        } catch (...) {
            log(Level::error, L"Module failed with an unknown error");
            console_.clear();
            ui::banner(console_);
            ui::failure(console_, L"Operation failed with an unknown error");
            ui::pause(console_);
        }
    }
}

int Application::run() {
    console_.title(L"Baseline");
    if (!is_administrator()) {
        console_.clear();
        ui::banner(console_);
        ui::failure(console_, L"This process is not elevated.");
        if (is_user_administrator()) {
            ui::note(console_, L"Restarting with administrator rights.");
            ui::pause(console_);
            if (relaunch_elevated()) {
                return 0;
            }
            ui::failure(console_, L"Elevation was cancelled or failed.");
        } else {
            ui::note(console_, L"Sign in with an administrator account and try again.");
        }
        ui::pause(console_);
        return 1;
    }
    log_startup();
    log(Level::info, L"Elevated session confirmed");
    if (!disclaimer()) {
        log(Level::warning, L"Disclaimer declined");
        return 0;
    }
    if (!consent()) {
        log(Level::warning, L"Consent declined");
        return 0;
    }
    log(Level::success, L"Consent accepted");
    main_loop();
    log(Level::info, L"Baseline finished");
    return 0;
}

}
