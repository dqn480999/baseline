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
    {L'g', L"Unwanted software guard", L"Block and remove unwanted software"},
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
            modules::guard(console);
            break;
        case 7:
            modules::tools(console);
            break;
        case 8:
            modules::diagnostics(console);
            break;
        case 9:
            modules::restore(console);
            break;
        case 10:
            baseline::run(L"explorer.exe \"" + paths::logs_dir().wstring() + L"\"", false);
            break;
        default:
            break;
    }
}

}

Application::Application(Console& console) : console_(console) {}

bool Application::consent() {
    console_.clear();
    ui::banner(console_);
    ui::heading(console_, L"BEFORE YOU CONTINUE");
    ui::note(console_, L"Baseline changes Windows settings and runs system tools.");
    ui::note(console_, L"Every action is explicit, confirmed and written to a local log.");
    ui::note(console_, L"You are in control: nothing runs unless you select it.");
    console_.line();
    ui::warning(console_, L"Administrator rights are required.");
    ui::note(console_, L"Press Enter or Y to continue, Esc to exit.");
    console_.set(Color::strong);
    console_.write(L"  Continue? ");
    console_.reset();
    const int key = read_key();
    console_.line();
    return key == 13 || key == 'y' || key == 'Y';
}

void Application::main_loop() {
    const Snapshot snapshot = collect_snapshot();
    const std::wstring context = snapshot.computer_name + L"  |  " + snapshot.product_name + L" " +
                                 snapshot.build + L"  |  " + (snapshot.administrator ? L"elevated" : L"standard");
    while (true) {
        console_.clear();
        ui::banner(console_);
        ui::heading(console_, L"MAIN MENU");
        ui::note(console_, context);
        console_.line();
        for (const auto& option : options) {
            console_.set(Color::accent);
            console_.write(L"   [");
            console_.write(std::wstring(1, static_cast<wchar_t>(std::towupper(option.key))));
            console_.write(L"]  ");
            console_.set(Color::normal);
            console_.write(option.label);
            if (option.hint[0] != L'\0') {
                console_.set(Color::muted);
                console_.write(L"   " + std::wstring(option.hint));
            }
            console_.reset();
            console_.line();
        }
        ui::footer(console_, L"Press a highlighted key. Esc exits.");

        const int key = read_key();
        if (key == 27) {
            return;
        }
        int chosen = -1;
        for (std::size_t index = 0; index < std::size(options); ++index) {
            if (key == options[index].key || key == std::towupper(options[index].key)) {
                chosen = static_cast<int>(index);
                break;
            }
        }
        if (chosen < 0 && key >= '1' && key <= '9') {
            const int index = key - '1';
            if (index < static_cast<int>(std::size(options))) {
                chosen = index;
            }
        }
        if (chosen < 0) {
            continue;
        }
        if (chosen == static_cast<int>(std::size(options)) - 1) {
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
