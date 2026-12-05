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

Outcome apply_taskbar_position(int position, bool restart_explorer_now) {
    std::wstring script = L"$ErrorActionPreference='Stop'\n";
    script += L"$key='HKCU:\\Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StuckRects3'\n";
    script += L"[byte[]]$settings=(Get-ItemProperty -Path $key).Settings\n";
    const int positions[] = {3, 1, 0, 2};
    script += L"$settings[12]=" + std::to_wstring(positions[position]) + L"\n";
    script += L"Set-ItemProperty -Path $key -Name Settings -Value ([byte[]]$settings)\n";
    if (restart_explorer_now) {
        script += L"Stop-Process -Name explorer -Force -ErrorAction SilentlyContinue\n";
        script += L"Start-Sleep -Milliseconds 800\nStart-Process explorer\n";
    }
    const ProcessResult result = run_powershell(script);
    return result.ok() ? Outcome::success(L"Taskbar position applied")
                       : Outcome::failure(L"Cannot move the taskbar");
}

void taskbar_position(Console& console) {
    if (is_windows_11()) {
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
    show(console, L"Taskbar position", apply_taskbar_position(choice, true));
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
    if (!is_windows_11()) {
        console.clear();
        ui::banner(console);
        ui::heading(console, L"TASKBAR ALIGNMENT");
        ui::warning(console, L"Taskbar alignment is a Windows 11 setting.");
        ui::pause(console);
        return;
    }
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


Outcome set_string_value(const wchar_t* key, const wchar_t* name, const std::wstring& value, bool restart) {
    if (!registry::set_string(HKEY_CURRENT_USER, key, name, value)) {
        return Outcome::failure(L"Cannot write the setting");
    }
    if (restart) {
        return restart_explorer();
    }
    return Outcome::success(L"Setting applied");
}

void choose_explorer(Console& console) {
    const bool windows11 = is_windows_11();
    const std::vector<ui::MenuEntry> entries = {
        {L"Show file extensions", L"Display extensions in Explorer", true},
        {L"Hide file extensions", L"Default Windows behavior", true},
        {L"Show hidden files", L"Display hidden items", true},
        {L"Hide hidden files", L"Default Windows behavior", true},
        {L"Compact mode", L"Denser Explorer layout on Windows 11", windows11},
        {L"Normal mode", L"Default spacing", windows11},
        {L"Track recent files", L"Remember recently used items", true},
        {L"Stop tracking recent files", L"Improve privacy", true},
        {L"Classic context menu", L"Windows 11 classic right-click menu", windows11},
        {L"Modern context menu", L"Restore the Windows 11 menu", windows11},
    };
    const int choice = ui::menu(console, L"EXPLORER DETAILS", entries);
    if (choice < 0) {
        return;
    }
    switch (choice) {
        case 0:
            show(console, L"File extensions", set_explorer_value(explorer_advanced, L"HideFileExt", 0, true));
            break;
        case 1:
            show(console, L"File extensions", set_explorer_value(explorer_advanced, L"HideFileExt", 1, true));
            break;
        case 2:
            show(console, L"Hidden files", set_explorer_value(explorer_advanced, L"Hidden", 1, true));
            break;
        case 3:
            show(console, L"Hidden files", set_explorer_value(explorer_advanced, L"Hidden", 2, true));
            break;
        case 4:
            if (!windows11) {
                show(console, L"Compact mode", Outcome::failure(L"Windows 11 only"));
                break;
            }
            show(console, L"Compact mode", set_explorer_value(explorer_advanced, L"UseCompactMode", 1, true));
            break;
        case 5:
            if (!windows11) {
                show(console, L"Compact mode", Outcome::failure(L"Windows 11 only"));
                break;
            }
            show(console, L"Compact mode", set_explorer_value(explorer_advanced, L"UseCompactMode", 0, true));
            break;
        case 6:
            show(console, L"Recent files", set_explorer_value(explorer_advanced, L"Start_TrackDocs", 1, false));
            break;
        case 7:
            show(console, L"Recent files", set_explorer_value(explorer_advanced, L"Start_TrackDocs", 0, false));
            break;
        case 8: {
            if (!windows11) {
                show(console, L"Context menu", Outcome::failure(L"Windows 11 only"));
                break;
            }
            const wchar_t* key = L"Software\\Classes\\CLSID\\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}\\InprocServer32";
            if (!registry::set_string(HKEY_CURRENT_USER, key, L"", L"")) {
                show(console, L"Context menu", Outcome::failure(L"Cannot enable the classic menu"));
                break;
            }
            show(console, L"Context menu", restart_explorer());
            break;
        }
        case 9: {
            if (!windows11) {
                show(console, L"Context menu", Outcome::failure(L"Windows 11 only"));
                break;
            }
            const wchar_t* key = L"Software\\Classes\\CLSID\\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}\\InprocServer32";
            const wchar_t* parent = L"Software\\Classes\\CLSID\\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}";
            registry::remove_key(HKEY_CURRENT_USER, key);
            registry::remove_key(HKEY_CURRENT_USER, parent);
            show(console, L"Context menu", restart_explorer());
            break;
        }
        default:
            break;
    }
}

void choose_taskbar_extras(Console& console) {
    const bool windows11 = is_windows_11();
    const std::vector<ui::MenuEntry> entries = {
        {L"Show task view", L"Task view button", true},
        {L"Hide task view", L"Hide the button", true},
        {L"Show chat", L"Windows 11 chat button", windows11},
        {L"Hide chat", L"Windows 11 chat button", windows11},
        {L"Disable search highlights", L"Windows 11 search content", windows11},
        {L"Enable search highlights", L"Windows 11 search content", windows11},
    };
    const int choice = ui::menu(console, L"TASKBAR EXTRAS", entries);
    if (choice < 0) {
        return;
    }
    switch (choice) {
        case 0:
            show(console, L"Task view", set_explorer_value(explorer_advanced, L"ShowTaskViewButton", 1, true));
            break;
        case 1:
            show(console, L"Task view", set_explorer_value(explorer_advanced, L"ShowTaskViewButton", 0, true));
            break;
        case 2:
            show(console, L"Chat", set_explorer_value(explorer_advanced, L"TaskbarMn", 1, true));
            break;
        case 3:
            show(console, L"Chat", set_explorer_value(explorer_advanced, L"TaskbarMn", 0, true));
            break;
        case 4:
            show(console, L"Search highlights",
                 set_explorer_value(explorer_advanced, L"EnableDynamicContentInWSB", 0, true));
            break;
        case 5:
            show(console, L"Search highlights",
                 set_explorer_value(explorer_advanced, L"EnableDynamicContentInWSB", 1, true));
            break;
        default:
            break;
    }
}

void choose_visual_effects(Console& console) {
    const std::vector<ui::MenuEntry> entries = {
        {L"Enable animations", L"Window and menu animations", true},
        {L"Disable animations", L"Faster interface", true},
        {L"Menu delay 0 ms", L"Instant menus", true},
        {L"Menu delay 400 ms", L"Default delay", true},
        {L"Enable font smoothing", L"ClearType smoothing", true},
        {L"Disable font smoothing", L"Sharp text", true},
    };
    const int choice = ui::menu(console, L"VISUAL EFFECTS", entries);
    if (choice < 0) {
        return;
    }
    switch (choice) {
        case 0:
            show(console, L"Animations",
                 set_string_value(L"Control Panel\\Desktop\\WindowMetrics", L"MinAnimate", L"1", true));
            break;
        case 1:
            show(console, L"Animations",
                 set_string_value(L"Control Panel\\Desktop\\WindowMetrics", L"MinAnimate", L"0", true));
            break;
        case 2:
            show(console, L"Menu delay", set_string_value(L"Control Panel\\Desktop", L"MenuShowDelay", L"0", true));
            break;
        case 3:
            show(console, L"Menu delay",
                 set_string_value(L"Control Panel\\Desktop", L"MenuShowDelay", L"400", true));
            break;
        case 4:
            show(console, L"Font smoothing",
                 set_string_value(L"Control Panel\\Desktop", L"FontSmoothing", L"2", true));
            break;
        case 5:
            show(console, L"Font smoothing",
                 set_string_value(L"Control Panel\\Desktop", L"FontSmoothing", L"0", true));
            break;
        default:
            break;
    }
}

void choose_palette(Console& console) {
    const std::vector<ui::MenuEntry> entries = {
        {L"Pastel", L"Pink, lavender and mint", true},
        {L"Cyber", L"Cyan, magenta and lime", true},
        {L"Mono", L"White and gray", true},
        {L"Warm", L"Amber, rose and cream", true},
    };
    const int choice = ui::menu(console, L"APPLICATION PALETTE", entries);
    if (choice < 0) {
        return;
    }
    set_palette(static_cast<Palette>(choice));
    registry::set_dword(HKEY_CURRENT_USER, L"Software\\Baseline", L"Palette", static_cast<DWORD>(choice));
    ui::success(console, L"Palette applied");
    log(Level::success, L"Application palette changed");
    ui::pause(console);
}

void reset_interface(Console& console) {
    if (!ui::triple_confirm(console, L"RESET INTERFACE",
                            {L"Taskbar, Explorer and visual settings return to Windows defaults.",
                             L"Explorer will restart and open windows will close.",
                             L"You are responsible for the changes you approve."})) {
        return;
    }
    registry::set_dword(HKEY_CURRENT_USER, personalize, L"AppsUseLightTheme", 1);
    registry::set_dword(HKEY_CURRENT_USER, personalize, L"SystemUsesLightTheme", 1);
    registry::set_dword(HKEY_CURRENT_USER, personalize, L"EnableTransparency", 1);
    registry::set_dword(HKEY_CURRENT_USER, personalize, L"ColorPrevalence", 0);
    const bool windows11 = is_windows_11();
    registry::set_dword(HKEY_CURRENT_USER, explorer_advanced, L"TaskbarSi", 1);
    if (windows11) {
        registry::set_dword(HKEY_CURRENT_USER, explorer_advanced, L"TaskbarAl", 1);
        registry::set_dword(HKEY_CURRENT_USER, explorer_advanced, L"TaskbarMn", 0);
        registry::set_dword(HKEY_CURRENT_USER, explorer_advanced, L"UseCompactMode", 0);
    } else {
        apply_taskbar_position(0, false);
    }
    registry::set_dword(HKEY_CURRENT_USER, explorer_advanced, L"TaskbarGlomLevel", 0);
    registry::set_dword(HKEY_CURRENT_USER, explorer_advanced, L"SearchboxTaskbarMode", 1);
    registry::set_dword(HKEY_CURRENT_USER, explorer_advanced, L"ShowSecondsInSystemClock", 0);
    registry::set_dword(HKEY_CURRENT_USER, explorer_advanced, L"TaskbarDa", 1);
    registry::set_dword(HKEY_CURRENT_USER, explorer_advanced, L"ShowTaskViewButton", 1);
    registry::set_dword(HKEY_CURRENT_USER, explorer_advanced, L"HideFileExt", 1);
    registry::set_dword(HKEY_CURRENT_USER, explorer_advanced, L"Hidden", 2);
    registry::set_dword(HKEY_CURRENT_USER, explorer_advanced, L"Start_TrackDocs", 1);
    registry::set_string(HKEY_CURRENT_USER, L"Control Panel\\Desktop\\WindowMetrics", L"MinAnimate", L"1");
    registry::set_string(HKEY_CURRENT_USER, L"Control Panel\\Desktop", L"MenuShowDelay", L"400");
    registry::set_string(HKEY_CURRENT_USER, L"Control Panel\\Desktop", L"FontSmoothing", L"2");
    if (windows11) {
        registry::remove_key(HKEY_CURRENT_USER,
                             L"Software\\Classes\\CLSID\\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}\\InprocServer32");
        registry::remove_key(HKEY_CURRENT_USER,
                             L"Software\\Classes\\CLSID\\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}");
    }
    set_palette(Palette::pastel);
    registry::set_dword(HKEY_CURRENT_USER, L"Software\\Baseline", L"Palette", 0);
    show(console, L"Interface reset", restart_explorer());
}

void interface(Console& console) {
    const bool windows11 = is_windows_11();
    while (true) {
        const std::vector<ui::MenuEntry> entries = {
            {L"Theme", L"Dark or light", true},
            {L"Transparency", L"Taskbar and flyout surfaces", true},
            {L"Accent color", L"Use the accent color on surfaces", true},
            {L"Taskbar position", windows11 ? L"Not supported on Windows 11" : L"Bottom, top, left, right",
             !windows11},
            {L"Taskbar size", L"Small, medium, large", true},
            {L"Taskbar alignment", windows11 ? L"Left or center" : L"Windows 11 only", windows11},
            {L"Clock seconds", L"Show seconds in the tray clock", true},
            {L"Search box", L"Hidden, icon or box", true},
            {L"Combine taskbar buttons", L"Always, when full, never", true},
            {L"Widgets button", L"Show or hide the widgets button", true},
            {L"Wallpaper", L"Set a wallpaper from a file path", true},
            {L"Explorer details", windows11 ? L"Extensions, hidden files, compact mode, menu" :
                                              L"Extensions, hidden files, recent files",
             true},
            {L"Taskbar extras", windows11 ? L"Task view, chat, search highlights" : L"Task view", true},
            {L"Visual effects", L"Animations, menu delay, font smoothing", true},
            {L"Application palette", L"Pastel, cyber, mono or warm", true},
            {L"Reset interface", L"Restore Windows defaults", true},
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
                choose_explorer(console);
                break;
            case 11:
                choose_taskbar_extras(console);
                break;
            case 12:
                choose_visual_effects(console);
                break;
            case 13:
                choose_palette(console);
                break;
            case 14:
                reset_interface(console);
                break;
            case 15:
                wallpaper(console);
                break;
            case 16:
                show(console, L"Explorer", restart_explorer());
                break;
            default:
                break;
        }
    }
}

}
