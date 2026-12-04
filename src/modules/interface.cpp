#include "modules/modules.hpp"

#include <filesystem>
#include <string>
#include <vector>

#include <windows.h>

#include "core/log.hpp"
#include "core/outcome.hpp"
#include "core/process.hpp"
#include "core/registry.hpp"
#include "core/system.hpp"
#include "core/text.hpp"
#include "ui/widgets.hpp"

namespace baseline::modules {

namespace {

const wchar_t* const personalize = L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
const wchar_t* const explorer_advanced = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced";

Outcome restart_explorer() {
    const ProcessResult result = run_powershell(
        L"Stop-Process -Name explorer -Force -ErrorAction SilentlyContinue; "
        L"Start-Sleep -Milliseconds 800; Start-Process explorer");
    if (!result.ok()) {
        return Outcome::failure(L"Explorer could not be restarted");
    }
    return Outcome::success(L"Explorer restarted");
}

Outcome set_explorer_value(const wchar_t* key, const wchar_t* name, DWORD value, bool restart) {
    if (!registry::set_dword(HKEY_CURRENT_USER, key, name, value)) {
        return Outcome::failure(L"Cannot write the setting");
    }
    if (restart) {
        return restart_explorer();
    }
    return Outcome::success(L"Setting applied");
}

void show(Console& console, const std::wstring& label, const Outcome& outcome) {
    if (outcome.ok) {
        ui::success(console, label + L": " + outcome.message);
    } else {
        ui::failure(console, label + L": " + outcome.message);
    }
    log(outcome.ok ? Level::success : Level::warning, label + L": " + outcome.message);
    ui::pause(console);
}

void theme(Console& console) {
    const std::vector<ui::MenuEntry> entries = {
        {L"Dark", L"Dark applications and system", true},
        {L"Light", L"Light applications and system", true},
    };
    const int choice = ui::menu(console, L"THEME", entries);
    if (choice < 0) {
        return;
    }
    const DWORD value = choice == 0 ? 0 : 1;
    const bool apps = registry::set_dword(HKEY_CURRENT_USER, personalize, L"AppsUseLightTheme", value);
    const bool system = registry::set_dword(HKEY_CURRENT_USER, personalize, L"SystemUsesLightTheme", value);
    show(console, L"Theme", apps && system ? Outcome::success(choice == 0 ? L"dark" : L"light")
                                           : Outcome::failure(L"Cannot change the theme"));
}

void transparency(Console& console) {
    const std::vector<ui::MenuEntry> entries = {
        {L"Enable", L"Transparent taskbar and flyouts", true},
        {L"Disable", L"Opaque surfaces", true},
    };
    const int choice = ui::menu(console, L"TRANSPARENCY", entries);
    if (choice < 0) {
        return;
    }
    show(console, L"Transparency",
         set_explorer_value(personalize, L"EnableTransparency", choice == 0 ? 1 : 0, false));
}

void accent_color(Console& console) {
    const std::vector<ui::MenuEntry> entries = {
        {L"Enable", L"Use the accent color on surfaces", true},
        {L"Disable", L"Use neutral surfaces", true},
    };
    const int choice = ui::menu(console, L"ACCENT COLOR", entries);
    if (choice < 0) {
        return;
    }
    show(console, L"Accent color",
         set_explorer_value(personalize, L"ColorPrevalence", choice == 0 ? 1 : 0, false));
}

void taskbar_position(Console& console) {
    const Snapshot snapshot = collect_snapshot();
    long long build = 0;
    try {
        build = std::stoll(snapshot.build);
    } catch (...) {
        build = 0;
    }
    if (build >= 22000) {
        console.clear();
        ui::banner(console);
        ui::heading(console, L"TASKBAR POSITION");
        ui::warning(console, L"Windows 11 does not support moving the taskbar natively.");
        ui::note(console, L"Use a third-party tool for a top or side taskbar.");
        ui::pause(console);
        return;
    }
    const std::vector<ui::MenuEntry> entries = {
        {L"Bottom", L"Default", true},
        {L"Top", L"Move the taskbar to the top", true},
        {L"Left", L"Vertical taskbar on the left", true},
        {L"Right", L"Vertical taskbar on the right", true},
    };
    const int choice = ui::menu(console, L"TASKBAR POSITION", entries);
    if (choice < 0) {
        return;
    }
    std::wstring script = L"$ErrorActionPreference='Stop'\n";
    script += L"$key='HKCU:\\Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StuckRects3'\n";
    script += L"[byte[]]$settings=(Get-ItemProperty -Path $key).Settings\n";
    const int positions[] = {3, 1, 0, 2};
    script += L"$settings[12]=" + std::to_wstring(positions[choice]) + L"\n";
    script += L"Set-ItemProperty -Path $key -Name Settings -Value ([byte[]]$settings)\n";
    script += L"Stop-Process -Name explorer -Force -ErrorAction SilentlyContinue\n";
    script += L"Start-Sleep -Milliseconds 800\nStart-Process explorer\n";
    const ProcessResult result = run_powershell(script);
    show(console, L"Taskbar position",
         result.ok() ? Outcome::success(L"applied") : Outcome::failure(L"Cannot move the taskbar"));
}

void taskbar_size(Console& console) {
    const std::vector<ui::MenuEntry> entries = {
        {L"Small", L"Compact taskbar", true},
        {L"Medium", L"Default taskbar", true},
        {L"Large", L"Large taskbar", true},
    };
    const int choice = ui::menu(console, L"TASKBAR SIZE", entries);
    if (choice < 0) {
        return;
    }
    show(console, L"Taskbar size",
         set_explorer_value(explorer_advanced, L"TaskbarSi", static_cast<DWORD>(choice), true));
}

void taskbar_alignment(Console& console) {
    const std::vector<ui::MenuEntry> entries = {
        {L"Left", L"Windows 11 left alignment", true},
        {L"Center", L"Windows 11 center alignment", true},
    };
    const int choice = ui::menu(console, L"TASKBAR ALIGNMENT", entries);
    if (choice < 0) {
        return;
    }
    show(console, L"Taskbar alignment",
         set_explorer_value(explorer_advanced, L"TaskbarAl", choice == 0 ? 0 : 1, true));
}

void clock_seconds(Console& console) {
    const std::vector<ui::MenuEntry> entries = {
        {L"Show seconds", L"Add seconds to the clock", true},
        {L"Hide seconds", L"Default clock", true},
    };
    const int choice = ui::menu(console, L"CLOCK SECONDS", entries);
    if (choice < 0) {
        return;
    }
    show(console, L"Clock seconds",
         set_explorer_value(explorer_advanced, L"ShowSecondsInSystemClock", choice == 0 ? 1 : 0, true));
}

void search_box(Console& console) {
    const std::vector<ui::MenuEntry> entries = {
        {L"Hidden", L"No search box", true},
        {L"Icon", L"Search icon only", true},
        {L"Box", L"Full search box", true},
    };
    const int choice = ui::menu(console, L"SEARCH BOX", entries);
    if (choice < 0) {
        return;
    }
    show(console, L"Search box",
         set_explorer_value(explorer_advanced, L"SearchboxTaskbarMode", static_cast<DWORD>(choice), true));
}

void combine_buttons(Console& console) {
    const std::vector<ui::MenuEntry> entries = {
        {L"Always", L"Combine labels", true},
        {L"When full", L"Combine when the taskbar is full", true},
        {L"Never", L"Always show labels", true},
    };
    const int choice = ui::menu(console, L"COMBINE TASKBAR BUTTONS", entries);
    if (choice < 0) {
        return;
    }
    show(console, L"Taskbar buttons",
         set_explorer_value(explorer_advanced, L"TaskbarGlomLevel", static_cast<DWORD>(choice), true));
}

void widgets_button(Console& console) {
    const std::vector<ui::MenuEntry> entries = {
        {L"Show", L"Show the widgets button", true},
        {L"Hide", L"Hide the widgets button", true},
    };
    const int choice = ui::menu(console, L"WIDGETS BUTTON", entries);
    if (choice < 0) {
        return;
    }
    show(console, L"Widgets button",
         set_explorer_value(explorer_advanced, L"TaskbarDa", choice == 0 ? 1 : 0, true));
}

void wallpaper(Console& console) {
    const std::wstring path = ui::prompt(console, L"Full path to the wallpaper:");
    if (path.empty()) {
        return;
    }
    std::error_code error;
    if (!std::filesystem::exists(path, error)) {
        ui::failure(console, L"File not found");
        ui::pause(console);
        return;
    }
    const BOOL applied = SystemParametersInfoW(SPI_SETDESKWALLPAPER, 0, const_cast<wchar_t*>(path.c_str()),
                                               SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
    show(console, L"Wallpaper", applied ? Outcome::success(L"applied") : Outcome::failure(L"Cannot set wallpaper"));
}

}

void interface(Console& console) {
    while (true) {
        const std::vector<ui::MenuEntry> entries = {
            {L"Theme", L"Dark or light", true},
            {L"Transparency", L"Taskbar and flyout surfaces", true},
            {L"Accent color", L"Use the accent color on surfaces", true},
            {L"Taskbar position", L"Bottom, top, left, right on Windows 10", true},
            {L"Taskbar size", L"Small, medium, large", true},
            {L"Taskbar alignment", L"Left or center on Windows 11", true},
            {L"Clock seconds", L"Show seconds in the tray clock", true},
            {L"Search box", L"Hidden, icon or box", true},
            {L"Combine taskbar buttons", L"Always, when full, never", true},
            {L"Widgets button", L"Show or hide the widgets button", true},
            {L"Wallpaper", L"Set a wallpaper from a file path", true},
            {L"Restart Explorer", L"Apply taskbar changes immediately", true},
        };
        const int choice = ui::menu(console, L"INTERFACE", entries);
        if (choice < 0) {
            return;
        }
        switch (choice) {
            case 0:
                theme(console);
                break;
            case 1:
                transparency(console);
                break;
            case 2:
                accent_color(console);
                break;
            case 3:
                taskbar_position(console);
                break;
            case 4:
                taskbar_size(console);
                break;
            case 5:
                taskbar_alignment(console);
                break;
            case 6:
                clock_seconds(console);
                break;
            case 7:
                search_box(console);
                break;
            case 8:
                combine_buttons(console);
                break;
            case 9:
                widgets_button(console);
                break;
            case 10:
                wallpaper(console);
                break;
            case 11:
                show(console, L"Explorer", restart_explorer());
                break;
            default:
                break;
        }
    }
}

}
