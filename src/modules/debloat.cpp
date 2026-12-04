#include "modules/modules.hpp"

#include <functional>
#include <string>
#include <vector>

#include <windows.h>

#include "core/log.hpp"
#include "core/outcome.hpp"
#include "core/process.hpp"
#include "core/registry.hpp"
#include "core/service.hpp"
#include "modules/toggles.hpp"
#include "ui/widgets.hpp"

namespace baseline::modules {

namespace {

Outcome apply_registry(const std::vector<std::function<bool()>>& operations, std::wstring_view message) {
    bool ok = true;
    for (const auto& operation : operations) {
        ok = operation() && ok;
    }
    if (!ok) {
        return Outcome::failure(L"Some registry values could not be written");
    }
    return Outcome::success(std::wstring(message));
}

Outcome remove_bundled_apps() {
    const wchar_t* script = LR"(
$ErrorActionPreference = 'SilentlyContinue'
$patterns = @(
    'Microsoft.3DBuilder',
    'Microsoft.BingNews',
    'Microsoft.BingWeather',
    'Microsoft.BingSearch',
    'Microsoft.GetHelp',
    'Microsoft.Getstarted',
    'Microsoft.MicrosoftOfficeHub',
    'Microsoft.MicrosoftSolitaireCollection',
    'Microsoft.MicrosoftStickyNotes',
    'Microsoft.People',
    'Microsoft.SkypeApp',
    'Microsoft.WindowsAlarms',
    'Microsoft.WindowsFeedbackHub',
    'Microsoft.WindowsMaps',
    'Microsoft.WindowsSoundRecorder',
    'Microsoft.ZuneMusic',
    'Microsoft.ZuneVideo',
    'Microsoft.YourPhone',
    'MicrosoftTeams',
    'Clipchamp.Clipchamp'
)
$removed = 0
$packages = Get-AppxPackage -AllUsers
foreach ($package in $packages) {
    foreach ($pattern in $patterns) {
        if ($package.Name -like $pattern) {
            Remove-AppxPackage -Package $package.PackageFullName -AllUsers -ErrorAction SilentlyContinue
            $removed++
            break
        }
    }
}
$provisioned = Get-AppxProvisionedPackage -Online
foreach ($package in $provisioned) {
    foreach ($pattern in $patterns) {
        if ($package.DisplayName -like $pattern) {
            Remove-AppxProvisionedPackage -Online -PackageName $package.PackageName -ErrorAction SilentlyContinue
            break
        }
    }
}
"Removed packages: $removed"
)";
    const ProcessResult result = run_powershell(script);
    if (!result.started) {
        return Outcome::failure(L"Cannot start PowerShell");
    }
    return Outcome::success(L"Bundled applications removed");
}

Outcome disable_telemetry_services() {
    const wchar_t* names[] = {L"DiagTrack", L"dmwappushservice"};
    bool ok = true;
    int changed = 0;
    for (const wchar_t* name : names) {
        if (!service::exists(name)) {
            continue;
        }
        service::stop(name);
        ok = service::set_start_type(name, SERVICE_DISABLED).ok && ok;
        ++changed;
    }
    if (!ok) {
        return Outcome::failure(L"Some telemetry services could not be disabled");
    }
    if (changed == 0) {
        return Outcome::success(L"Telemetry services are not present");
    }
    return Outcome::success(L"Telemetry services disabled");
}

Outcome disable_telemetry_policy() {
    return apply_registry(
        {
            [] {
                return registry::set_dword(HKEY_LOCAL_MACHINE,
                                           L"SOFTWARE\\Policies\\Microsoft\\Windows\\DataCollection", L"AllowTelemetry",
                                           0);
            },
            [] {
                return registry::set_dword(HKEY_LOCAL_MACHINE,
                                           L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies\\DataCollection",
                                           L"AllowTelemetry", 0);
            },
            [] {
                return registry::set_dword(HKEY_LOCAL_MACHINE,
                                           L"SOFTWARE\\Policies\\Microsoft\\Windows\\DataCollection",
                                           L"DisableOneSettingsDownloads", 1);
            },
            [] {
                return registry::set_dword(HKEY_LOCAL_MACHINE,
                                           L"SOFTWARE\\Policies\\Microsoft\\Windows\\DataCollection",
                                           L"DoNotShowFeedbackNotifications", 1);
            },
        },
        L"Telemetry policy applied");
}

Outcome disable_ads_and_suggestions() {
    const std::wstring key = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager";
    return apply_registry(
        {
            [] { return registry::set_dword(HKEY_CURRENT_USER,
                                            L"Software\\Microsoft\\Windows\\CurrentVersion\\AdvertisingInfo", L"Enabled",
                                            0); },
            [key] { return registry::set_dword(HKEY_CURRENT_USER, key, L"SubscribedContent-338388Enabled", 0); },
            [key] { return registry::set_dword(HKEY_CURRENT_USER, key, L"SubscribedContent-338389Enabled", 0); },
            [key] { return registry::set_dword(HKEY_CURRENT_USER, key, L"SubscribedContent-338393Enabled", 0); },
            [key] { return registry::set_dword(HKEY_CURRENT_USER, key, L"SubscribedContent-353694Enabled", 0); },
            [key] { return registry::set_dword(HKEY_CURRENT_USER, key, L"SubscribedContent-353696Enabled", 0); },
            [key] { return registry::set_dword(HKEY_CURRENT_USER, key, L"SilentInstalledAppsEnabled", 0); },
            [key] { return registry::set_dword(HKEY_CURRENT_USER, key, L"SystemPaneSuggestionsEnabled", 0); },
            [key] { return registry::set_dword(HKEY_CURRENT_USER, key, L"PreInstalledAppsEnabled", 0); },
            [key] { return registry::set_dword(HKEY_CURRENT_USER, key, L"OemPreInstalledAppsEnabled", 0); },
        },
        L"Advertising and suggestions disabled");
}

Outcome disable_copilot() {
    return apply_registry(
        {
            [] {
                return registry::set_dword(HKEY_CURRENT_USER,
                                           L"Software\\Policies\\Microsoft\\Windows\\WindowsCopilot",
                                           L"TurnOffWindowsCopilot", 1);
            },
            [] {
                return registry::set_dword(HKEY_LOCAL_MACHINE,
                                           L"SOFTWARE\\Policies\\Microsoft\\Windows\\WindowsCopilot",
                                           L"TurnOffWindowsCopilot", 1);
            },
        },
        L"Copilot disabled");
}

Outcome disable_cortana() {
    return apply_registry(
        {
            [] {
                return registry::set_dword(HKEY_LOCAL_MACHINE,
                                           L"SOFTWARE\\Policies\\Microsoft\\Windows\\Windows Search", L"AllowCortana",
                                           0);
            },
        },
        L"Cortana disabled");
}

Outcome disable_activity_history() {
    return apply_registry(
        {
            [] {
                return registry::set_dword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\System",
                                           L"EnableActivityFeed", 0);
            },
            [] {
                return registry::set_dword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\System",
                                           L"PublishUserActivities", 0);
            },
            [] {
                return registry::set_dword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\System",
                                           L"UploadUserActivities", 0);
            },
        },
        L"Activity history disabled");
}

Outcome disable_start_web_results() {
    return apply_registry(
        {
            [] {
                return registry::set_dword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Search",
                                           L"BingSearchEnabled", 0);
            },
            [] {
                return registry::set_dword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Search",
                                           L"CortanaConsent", 0);
            },
            [] {
                return registry::set_dword(HKEY_CURRENT_USER,
                                           L"Software\\Policies\\Microsoft\\Windows\\Explorer",
                                           L"DisableSearchBoxSuggestions", 1);
            },
        },
        L"Start menu web results disabled");
}

Outcome disable_widgets() {
    return apply_registry(
        {
            [] {
                return registry::set_dword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Dsh",
                                           L"AllowNewsAndInterests", 0);
            },
            [] {
                return registry::set_dword(HKEY_CURRENT_USER,
                                           L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced",
                                           L"TaskbarDa", 0);
            },
        },
        L"Widgets disabled");
}

Outcome disable_feedback() {
    return apply_registry(
        {
            [] {
                return registry::set_dword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Siuf\\Rules",
                                           L"NumberOfSIUFInPeriod", 0);
            },
        },
        L"Feedback prompts disabled");
}

}

void debloat(Console& console) {
    const std::vector<Toggle> toggles = {
        {L"Remove bundled applications",
         L"Consumer apps, games and promotions",
         [] { return remove_bundled_apps(); }},
        {L"Disable telemetry services",
         L"DiagTrack and push notifications",
         [] { return disable_telemetry_services(); }},
        {L"Apply telemetry policy",
         L"Diagnostic data set to minimum",
         [] { return disable_telemetry_policy(); }},
        {L"Disable ads and suggestions",
         L"Start menu, lock screen, settings",
         [] { return disable_ads_and_suggestions(); }},
        {L"Disable Copilot",
         L"Windows Copilot integration",
         [] { return disable_copilot(); }},
        {L"Disable Cortana",
         L"Voice assistant policy",
         [] { return disable_cortana(); }},
        {L"Disable activity history",
         L"Timeline and cloud activity",
         [] { return disable_activity_history(); }},
        {L"Disable Start web results",
         L"Bing search inside the Start menu",
         [] { return disable_start_web_results(); }},
        {L"Disable widgets",
         L"News and interests panel",
         [] { return disable_widgets(); }},
        {L"Disable feedback prompts",
         L"Windows feedback requests",
         [] { return disable_feedback(); }},
    };
    run_toggles(console, L"DEBLOAT AND PRIVACY",
                L"Select the changes to apply. Nothing runs until you press Enter.", toggles);
}

}
