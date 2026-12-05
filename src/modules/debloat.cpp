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
#include "core/text.hpp"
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
    'Microsoft.Microsoft3DViewer',
    'Microsoft.MixedReality.Portal',
    'Microsoft.OneConnect',
    'Microsoft.Print3D',
    'Microsoft.Wallet',
    'Microsoft.OutlookForWindows',
    'Microsoft.Copilot',
    'Microsoft.PowerAutomateDesktop',
    'Microsoft.Todos',
    'Microsoft.BingFinance',
    'Microsoft.BingSports',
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


Outcome remove_one_drive() {
    const wchar_t* script = LR"(
$ErrorActionPreference = 'SilentlyContinue'
Get-Process OneDrive | Stop-Process -Force
$setup = Join-Path $env:SystemRoot 'SysWOW64\OneDriveSetup.exe'
if (-not (Test-Path $setup)) { $setup = Join-Path $env:SystemRoot 'System32\OneDriveSetup.exe' }
if (Test-Path $setup) { Start-Process -FilePath $setup -ArgumentList '/uninstall' -Wait -NoNewWindow }
Remove-Item -Path 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run' -Name 'OneDrive' -ErrorAction SilentlyContinue
'OneDrive removed'
)";
    const ProcessResult result = run_powershell(script);
    if (!result.ok()) {
        return Outcome::failure(L"OneDrive could not be removed");
    }
    return Outcome::success(L"OneDrive removed");
}

Outcome remove_extra_apps() {
    const wchar_t* script = LR"(
$ErrorActionPreference = 'SilentlyContinue'
$patterns = @(
    'Microsoft.Microsoft3DViewer',
    'Microsoft.MixedReality.Portal',
    'Microsoft.OneConnect',
    'Microsoft.Print3D',
    'Microsoft.Wallet',
    'Microsoft.OutlookForWindows',
    'Microsoft.Copilot',
    'Microsoft.PowerAutomateDesktop',
    'Microsoft.Todos',
    'Microsoft.BingFinance',
    'Microsoft.BingSports',
    'Microsoft.549981C3F5F10'
)
$removed = 0
foreach ($package in Get-AppxPackage -AllUsers) {
    foreach ($pattern in $patterns) {
        if ($package.Name -like $pattern) {
            Remove-AppxPackage -Package $package.PackageFullName -AllUsers -ErrorAction SilentlyContinue
            $removed++
            break
        }
    }
}
foreach ($package in Get-AppxProvisionedPackage -Online) {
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
    if (!result.ok()) {
        return Outcome::failure(L"Additional applications could not be removed");
    }
    return Outcome::success(L"Additional consumer applications removed");
}

Outcome remove_xbox() {
    const wchar_t* script = LR"(
$ErrorActionPreference = 'SilentlyContinue'
$patterns = @(
    'Microsoft.XboxApp',
    'Microsoft.XboxGamingOverlay',
    'Microsoft.XboxSpeechToTextOverlay',
    'Microsoft.Xbox.TCUI',
    'Microsoft.GamingApp'
)
$removed = 0
foreach ($package in Get-AppxPackage -AllUsers) {
    foreach ($pattern in $patterns) {
        if ($package.Name -like $pattern) {
            Remove-AppxPackage -Package $package.PackageFullName -AllUsers -ErrorAction SilentlyContinue
            $removed++
            break
        }
    }
}
foreach ($package in Get-AppxProvisionedPackage -Online) {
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
    if (!result.ok()) {
        return Outcome::failure(L"Xbox components could not be removed");
    }
    return Outcome::success(L"Xbox components removed");
}

Outcome disable_telemetry_tasks() {
    const wchar_t* script = LR"(
$ErrorActionPreference = 'SilentlyContinue'
$names = @(
    'Microsoft Compatibility Appraiser',
    'ProgramDataUpdater',
    'Proxy',
    'Consolidator',
    'UsbCeip',
    'DmClient',
    'DmClientOnScenarioDownload',
    'QueueReporting'
)
$count = 0
foreach ($task in Get-ScheduledTask) {
    if ($names -contains $task.TaskName) {
        try {
            Disable-ScheduledTask -TaskName $task.TaskName -TaskPath $task.TaskPath -ErrorAction Stop | Out-Null
            $count++
        } catch {
        }
    }
}
"Disabled tasks: $count"
)";
    const ProcessResult result = run_powershell(script);
    if (!result.started) {
        return Outcome::failure(L"PowerShell is unavailable");
    }
    const auto lines = text::lines(result.output);
    if (result.exit_code != 0) {
        return Outcome::failure(L"Some telemetry tasks could not be disabled");
    }
    return Outcome::success(lines.empty() ? L"Telemetry tasks disabled" : lines.back());
}

Outcome disable_consumer_features() {
    return apply_registry(
        {
            [] {
                return registry::set_dword(HKEY_LOCAL_MACHINE,
                                           L"SOFTWARE\\Policies\\Microsoft\\Windows\\CloudContent",
                                           L"DisableWindowsConsumerFeatures", 1);
            },
            [] {
                return registry::set_dword(HKEY_LOCAL_MACHINE,
                                           L"SOFTWARE\\Policies\\Microsoft\\Windows\\CloudContent",
                                           L"DisableCloudOptimizedContent", 1);
            },
        },
        L"Consumer features disabled");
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
                                           L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies\\DataCollection",
                                           L"MaxTelemetryAllowed", 0);
            },
            [] {
                return registry::set_dword(HKEY_LOCAL_MACHINE,
                                           L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies\\DataCollection",
                                           L"AllowDeviceNameInTelemetry", 0);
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
            [key] { return registry::set_dword(HKEY_CURRENT_USER, key, L"ContentDeliveryAllowed", 0); },
            [key] { return registry::set_dword(HKEY_CURRENT_USER, key, L"FeatureManagementEnabled", 0); },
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
            [] {
                return registry::set_dword(HKEY_CURRENT_USER,
                                           L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced",
                                           L"ShowCopilotButton", 0);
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
    const std::vector<Toggle> applications = {
        {L"Remove bundled applications",
         L"News, Weather, Solitaire, Office Hub, Skype, Teams and similar",
         [] { return remove_bundled_apps(); }},
        {L"Remove additional consumer apps",
         L"3D Viewer, Print 3D, Wallet, Copilot, Todos, Outlook",
         [] { return remove_extra_apps(); }},
        {L"Remove OneDrive",
         L"Uninstall and remove the startup entry",
         [] { return remove_one_drive(); }},
        {L"Remove Xbox components",
         L"May affect Game Pass",
         [] { return remove_xbox(); }},
    };

    const std::vector<Toggle> telemetry = {
        {L"Disable telemetry services",
         L"DiagTrack and push notifications",
         [] { return disable_telemetry_services(); }},
        {L"Disable telemetry tasks",
         L"Compatibility Appraiser and CEIP",
         [] { return disable_telemetry_tasks(); }},
        {L"Disable consumer features",
         L"Cloud content and automatic app suggestions",
         [] { return disable_consumer_features(); }},
        {L"Apply telemetry policy",
         L"Diagnostic data set to minimum",
         [] { return disable_telemetry_policy(); }},
        {L"Disable ads and suggestions",
         L"Start menu, lock screen, settings",
         [] { return disable_ads_and_suggestions(); }},
    };

    const std::vector<Toggle> privacy = {
        {L"Disable Copilot",
         L"Windows Copilot integration",
         [] { return disable_copilot(); }},
        {L"Disable Cortana",
         L"Cortana voice policy",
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

    while (true) {
        const std::vector<ui::MenuEntry> entries = {
            {L"Applications", L"Bundled and consumer packages", true},
            {L"Telemetry and ads", L"Diagnostics, tasks, suggestions", true},
            {L"Privacy and content", L"Copilot, Cortana, activity, widgets", true},
        };
        const int choice = ui::menu(console, L"DEBLOAT AND PRIVACY", entries);
        if (choice < 0) {
            return;
        }
        switch (choice) {
            case 0:
                run_toggles(console, L"DEBLOAT: APPLICATIONS",
                            L"Select the packages to remove. Nothing runs until you press Enter.", applications, true);
                break;
            case 1:
                run_toggles(console, L"DEBLOAT: TELEMETRY AND ADS",
                            L"Select the policy changes to apply.", telemetry, true);
                break;
            case 2:
                run_toggles(console, L"DEBLOAT: PRIVACY AND CONTENT",
                            L"Select the privacy changes to apply.", privacy, true);
                break;
            default:
                break;
        }
    }
}

}
