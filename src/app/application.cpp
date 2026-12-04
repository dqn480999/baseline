#include "app/application.hpp"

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

Application::Application(Console& console) : console_(console) {}

bool Application::consent() {
    console_.clear();
    ui::banner(console_);
    ui::heading(console_, L"BEFORE YOU CONTINUE");
    ui::note(console_, L"Baseline changes Windows settings, background services and installed software.");
    ui::note(console_, L"Every action requires confirmation and is written to a local log.");
    ui::note(console_, L"A restore point is recommended before the first run.");
    console_.line();
    ui::warning(console_, L"Administrator rights are required for every operation.");
    ui::note(console_, L"Nothing is downloaded or installed until you choose it.");
    console_.line();
    ui::note(console_, L"Type AGREE to accept and continue, or press Esc to exit.");
    const std::wstring answer = ui::prompt(console_, L"Confirmation:");
    return text::lower(answer) == L"agree";
}

void Application::main_loop() {
    const Snapshot snapshot = collect_snapshot();
    const std::wstring context = snapshot.computer_name + L"  |  " + snapshot.product_name + L" " +
                                 snapshot.build;
    while (true) {
        const std::vector<ui::MenuEntry> entries = {
            {L"Quick setup", L"Recommended privacy and performance baseline", true},
            {L"Debloat and privacy", L"Applications, telemetry, suggestions", true},
            {L"Performance and gaming", L"Power, GPU scheduling, Game Mode", true},
            {L"Software", L"Install applications with winget", true},
            {L"Network", L"Zapret for Discord and YouTube", true},
            {L"Diagnostics and repair", L"Audit, report, system checks", true},
            {L"System restore", L"Create and list restore points", true},
            {L"Open logs", L"Browse the action log", true},
            {L"Exit", L"", true},
        };
        console_.clear();
        ui::banner(console_);
        ui::heading(console_, L"MAIN MENU");
        ui::note(console_, context);
        console_.line();
        for (std::size_t index = 0; index < entries.size(); ++index) {
            console_.set(Color::muted);
            console_.write(L"   " + std::to_wstring(index + 1) + L". ");
            console_.set(Color::normal);
            console_.write(entries[index].label);
            if (!entries[index].hint.empty()) {
                console_.set(Color::muted);
                console_.write(L"   " + entries[index].hint);
            }
            console_.reset();
            console_.line();
        }
        ui::footer(console_, L"Enter a number, then press Enter. Q to quit.");

        std::wstring input;
        while (true) {
            const int key = read_key();
            if (key == 13) {
                break;
            }
            if (key == 'q' || key == 'Q' || key == 27) {
                return;
            }
            if (key >= '0' && key <= '9' && input.size() < 2) {
                input.push_back(static_cast<wchar_t>(key));
                console_.write(std::wstring(1, static_cast<wchar_t>(key)));
            } else if (key == 8 && !input.empty()) {
                input.pop_back();
                console_.write(L"\b \b");
            }
        }
        if (input.empty()) {
            continue;
        }
        int number = 0;
        for (const wchar_t digit : input) {
            number = number * 10 + static_cast<int>(digit - L'0');
        }
        const int choice = number - 1;
        if (choice < 0 || choice >= static_cast<int>(entries.size())) {
            continue;
        }
        switch (choice) {
            case 0:
                modules::quick_setup(console_);
                break;
            case 1:
                modules::debloat(console_);
                break;
            case 2:
                modules::performance(console_);
                break;
            case 3:
                modules::software(console_);
                break;
            case 4:
                modules::network(console_);
                break;
            case 5:
                modules::diagnostics(console_);
                break;
            case 6:
                modules::restore(console_);
                break;
            case 7:
                baseline::run(L"explorer.exe \"" + paths::logs_dir().wstring() + L"\"", false);
                break;
            case 8:
                return;
            default:
                break;
        }
    }
}

int Application::run() {
    console_.title(L"Baseline");
    if (!is_administrator()) {
        console_.clear();
        ui::banner(console_);
        ui::failure(console_, L"Administrator rights are required.");
        ui::note(console_, L"Restart the application and accept the elevation prompt.");
        ui::pause(console_);
        relaunch_elevated();
        return 1;
    }
    log_startup();
    log(Level::info, L"Administrator session confirmed");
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
