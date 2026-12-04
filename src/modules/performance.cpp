#include "modules/modules.hpp"

#include <string>
#include <vector>

#include <windows.h>

#include "core/outcome.hpp"
#include "core/process.hpp"
#include "core/registry.hpp"
#include "modules/toggles.hpp"
#include "ui/widgets.hpp"

namespace baseline::modules {

namespace {

Outcome apply_power_plan() {
    const ProcessResult result = run(L"powercfg /setactive 8c5e7fda-e8bf-4a96-9a85-a6e23a8c635c", true);
    if (!result.ok()) {
        return Outcome::failure(L"High performance power plan is unavailable");
    }
    return Outcome::success(L"High performance power plan enabled");
}

Outcome enable_game_mode() {
    const bool auto_game = registry::set_dword(HKEY_CURRENT_USER, L"Software\\Microsoft\\GameBar",
                                               L"AutoGameModeEnabled", 1);
    const bool allow_auto = registry::set_dword(HKEY_CURRENT_USER, L"Software\\Microsoft\\GameBar",
                                                L"AllowAutoGameMode", 1);
    if (!auto_game || !allow_auto) {
        return Outcome::failure(L"Cannot enable Game Mode");
    }
    return Outcome::success(L"Game Mode enabled");
}

Outcome enable_hags() {
    if (!registry::set_dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers",
                             L"HwSchMode", 2)) {
        return Outcome::failure(L"Cannot enable hardware accelerated GPU scheduling");
    }
    return Outcome::success(L"Hardware accelerated GPU scheduling enabled, reboot required");
}

Outcome disable_game_dvr() {
    const bool config = registry::set_dword(HKEY_CURRENT_USER, L"System\\GameConfigStore", L"GameDVR_Enabled", 0);
    const bool capture = registry::set_dword(HKEY_CURRENT_USER,
                                              L"Software\\Microsoft\\Windows\\CurrentVersion\\GameDVR",
                                              L"AppCaptureEnabled", 0);
    if (!config || !capture) {
        return Outcome::failure(L"Cannot disable Game DVR");
    }
    return Outcome::success(L"Game DVR disabled");
}

Outcome reduce_startup_delay() {
    if (!registry::set_dword(HKEY_CURRENT_USER,
                             L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Serialize",
                             L"StartupDelayInMSec", 0)) {
        return Outcome::failure(L"Cannot change startup delay");
    }
    return Outcome::success(L"Startup delay removed");
}

Outcome tune_priority() {
    if (!registry::set_dword(HKEY_LOCAL_MACHINE,
                             L"SYSTEM\\CurrentControlSet\\Control\\PriorityControl",
                             L"Win32PrioritySeparation", 26)) {
        return Outcome::failure(L"Cannot change scheduling priority");
    }
    return Outcome::success(L"Foreground scheduling preference applied");
}

Outcome disable_transparency() {
    if (!registry::set_dword(HKEY_CURRENT_USER,
                             L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                             L"EnableTransparency", 0)) {
        return Outcome::failure(L"Cannot disable transparency");
    }
    return Outcome::success(L"Transparency effects disabled");
}

Outcome disable_hibernation() {
    const ProcessResult result = run(L"powercfg /hibernate off", true);
    const bool fast_startup = registry::set_dword(HKEY_LOCAL_MACHINE,
                                                   L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Power",
                                                   L"HiberbootEnabled", 0);
    if (!result.ok() && !fast_startup) {
        return Outcome::failure(L"Cannot disable hibernation");
    }
    return Outcome::success(L"Hibernation and fast startup disabled");
}

Outcome disable_mouse_acceleration() {
    const bool speed = registry::set_string(HKEY_CURRENT_USER, L"Control Panel\\Mouse", L"MouseSpeed", L"0");
    const bool first = registry::set_string(HKEY_CURRENT_USER, L"Control Panel\\Mouse", L"MouseThreshold1", L"0");
    const bool second = registry::set_string(HKEY_CURRENT_USER, L"Control Panel\\Mouse", L"MouseThreshold2", L"0");
    if (!speed || !first || !second) {
        return Outcome::failure(L"Cannot disable mouse acceleration");
    }
    return Outcome::success(L"Mouse acceleration disabled");
}

}

void performance(Console& console) {
    const std::vector<Toggle> toggles = {
        {L"High performance power plan",
         L"Prioritises performance over power saving",
         [] { return apply_power_plan(); }},
        {L"Enable Game Mode",
         L"Automatic game priority",
         [] { return enable_game_mode(); }},
        {L"Hardware accelerated GPU scheduling",
         L"Requires a reboot",
         [] { return enable_hags(); }},
        {L"Disable Game DVR",
         L"Removes background capture overhead",
         [] { return disable_game_dvr(); }},
        {L"Remove startup delay",
         L"Faster application launch after sign in",
         [] { return reduce_startup_delay(); }},
        {L"Foreground scheduling preference",
         L"Win32PrioritySeparation 26",
         [] { return tune_priority(); }},
        {L"Disable transparency effects",
         L"Lower desktop compositor load",
         [] { return disable_transparency(); }},
        {L"Disable hibernation and fast startup",
         L"Removes hiberfil.sys and frees disk space",
         [] { return disable_hibernation(); }},
        {L"Disable mouse acceleration",
         L"Raw pointer input for games",
         [] { return disable_mouse_acceleration(); }},
    };
    run_toggles(console, L"PERFORMANCE AND GAMING",
                L"Select the changes to apply. A reboot is required for some of them.", toggles);
}

}
