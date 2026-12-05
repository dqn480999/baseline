#include "modules/modules.hpp"

#include <functional>
#include <initializer_list>
#include <iterator>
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

Outcome registry_batch(const std::vector<std::function<bool()>>& operations, std::wstring_view message) {
    bool ok = true;
    for (const auto& operation : operations) {
        ok = operation() && ok;
    }
    if (!ok) {
        return Outcome::failure(L"Some values could not be written");
    }
    return Outcome::success(std::wstring(message));
}

Outcome disable_services(std::initializer_list<const wchar_t*> names, std::wstring_view message) {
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
        return Outcome::failure(L"Some services could not be disabled");
    }
    if (changed == 0) {
        return Outcome::success(L"Services are not present");
    }
    return Outcome::success(std::wstring(message));
}

Outcome disable_error_reporting() {
    disable_services({L"WerSvc"}, L"Windows Error Reporting service");
    const bool policy = registry::set_dword(HKEY_LOCAL_MACHINE,
                                            L"SOFTWARE\\Microsoft\\Windows\\Windows Error Reporting",
                                            L"Disabled", 1);
    if (!policy) {
        return Outcome::failure(L"Error reporting policy could not be written");
    }
    return Outcome::success(L"Windows Error Reporting policy disabled");
}

Outcome disable_legacy_services() {
    return disable_services({L"RemoteRegistry", L"Fax", L"RetailDemo", L"MapsBroker"},
                            L"Legacy services disabled");
}

Outcome disable_xbox_services() {
    return disable_services({L"XblAuthManager", L"XblGameSave", L"XboxNetApiSvc", L"XboxGipSvc"},
                            L"Xbox services disabled");
}

Outcome disable_search_index() {
    return disable_services({L"WSearch"}, L"Windows Search indexing disabled");
}

Outcome disable_sysmain() {
    return disable_services({L"SysMain"}, L"SysMain disabled");
}

Outcome disable_scheduled_tasks() {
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
    if (result.exit_code != 0) {
        return Outcome::failure(L"Some telemetry tasks could not be disabled");
    }
    const auto lines = text::lines(result.output);
    return Outcome::success(lines.empty() ? L"Telemetry tasks disabled" : lines.back());
}

Outcome disable_optional_features() {
    const wchar_t* script = LR"(
$ErrorActionPreference = 'SilentlyContinue'
$features = @(
    'FaxService',
    'WorkFolders-Client',
    'Printing-XPSServices-Features',
    'Internet-Print-Client',
    'MicrosoftWindowsPowerShellV2Root',
    'WindowsMediaPlayer',
    'SMB1Protocol'
)
$count = 0
foreach ($feature in $features) {
    $state = (Get-WindowsOptionalFeature -Online -FeatureName $feature -ErrorAction SilentlyContinue).State
    if ($state -eq 'Enabled') {
        Disable-WindowsOptionalFeature -Online -FeatureName $feature -NoRestart -ErrorAction SilentlyContinue | Out-Null
        $count++
    }
}
"Disabled features: $count"
)";
    const ProcessResult result = run_powershell(script);
    if (!result.ok()) {
        return Outcome::failure(L"Optional features could not be processed");
    }
    const auto lines = text::lines(result.output);
    return Outcome::success(lines.empty() ? L"Optional features processed" : lines.back());
}

Outcome disable_background_apps() {
    return registry_batch(
        {
            [] {
                return registry::set_dword(HKEY_CURRENT_USER,
                                           L"Software\\Microsoft\\Windows\\CurrentVersion\\BackgroundAccessApplications",
                                           L"GlobalUserDisabled", 1);
            },
            [] {
                return registry::set_dword(HKEY_CURRENT_USER,
                                           L"Software\\Microsoft\\Windows\\CurrentVersion\\Search",
                                           L"BackgroundAppGlobalToggle", 0);
            },
            [] {
                return registry::set_dword(HKEY_LOCAL_MACHINE,
                                           L"SOFTWARE\\Policies\\Microsoft\\Windows\\AppPrivacy",
                                           L"LetAppsRunInBackground", 2);
            },
        },
        L"Background applications disabled");
}

Outcome disable_copilot_recall() {
    return registry_batch(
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
                return registry::set_dword(HKEY_LOCAL_MACHINE,
                                           L"SOFTWARE\\Policies\\Microsoft\\Windows\\WindowsAI",
                                           L"DisableAIDataAnalysis", 1);
            },
            [] {
                return registry::set_dword(HKEY_LOCAL_MACHINE,
                                           L"SOFTWARE\\Policies\\Microsoft\\Windows\\WindowsAI",
                                           L"AllowRecallEnablement", 0);
            },
            [] {
                return registry::set_dword(HKEY_CURRENT_USER,
                                           L"Software\\Policies\\Microsoft\\Windows\\Explorer",
                                           L"DisableSearchBoxSuggestions", 1);
            },
        },
        L"Copilot and Recall disabled");
}

Outcome disable_tips_and_ads() {
    const std::wstring content = L"Software\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager";
    return registry_batch(
        {
            [content] { return registry::set_dword(HKEY_CURRENT_USER, content, L"SoftLandingEnabled", 0); },
            [content] { return registry::set_dword(HKEY_CURRENT_USER, content, L"RotatingLockScreenEnabled", 0); },
            [content] { return registry::set_dword(HKEY_CURRENT_USER, content, L"RotatingLockScreenOverlayEnabled", 0); },
            [content] { return registry::set_dword(HKEY_CURRENT_USER, content, L"SubscribedContent-310093Enabled", 0); },
            [content] { return registry::set_dword(HKEY_CURRENT_USER, content, L"SubscribedContent-338387Enabled", 0); },
            [content] { return registry::set_dword(HKEY_CURRENT_USER, content, L"SubscribedContent-338393Enabled", 0); },
            [] {
                return registry::set_dword(HKEY_CURRENT_USER,
                                           L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced",
                                           L"ShowSyncProviderNotifications", 0);
            },
        },
        L"Tips, ads and sync notifications disabled");
}

Outcome disable_cloud_sync() {
    return registry_batch(
        {
            [] {
                return registry::set_dword(HKEY_LOCAL_MACHINE,
                                           L"SOFTWARE\\Policies\\Microsoft\\Windows\\SettingSync", L"DisableSync", 1);
            },
            [] {
                return registry::set_dword(HKEY_LOCAL_MACHINE,
                                           L"SOFTWARE\\Policies\\Microsoft\\Windows\\SettingSync", L"DisableSettingSync",
                                           2);
            },
            [] {
                return registry::set_dword(HKEY_LOCAL_MACHINE,
                                           L"SOFTWARE\\Policies\\Microsoft\\Windows\\SettingSync",
                                           L"DisableSettingSyncUserOverride", 1);
            },
            [] {
                return registry::set_dword(HKEY_LOCAL_MACHINE,
                                           L"SOFTWARE\\Policies\\Microsoft\\Windows\\CloudContent",
                                           L"DisableSoftLanding", 1);
            },
            [] {
                return registry::set_dword(HKEY_LOCAL_MACHINE,
                                           L"SOFTWARE\\Policies\\Microsoft\\Windows\\CloudContent",
                                           L"DisableWindowsSpotlightFeatures", 1);
            },
        },
        L"Setting sync and cloud content disabled");
}

Outcome disable_delivery_optimization() {
    return registry_batch(
        {
            [] {
                return registry::set_dword(HKEY_LOCAL_MACHINE,
                                           L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\DeliveryOptimization\\Config",
                                           L"DODownloadMode", 0);
            },
            [] {
                return registry::set_dword(HKEY_LOCAL_MACHINE,
                                           L"SOFTWARE\\Policies\\Microsoft\\Windows\\DeliveryOptimization",
                                           L"DODownloadMode", 0);
            },
        },
        L"Delivery Optimization peer uploads disabled");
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


Outcome disable_clipboard_sync() {
    return registry_batch(
        {
            [] {
                return registry::set_dword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Clipboard",
                                           L"EnableClipboardHistory", 0);
            },
            [] {
                return registry::set_dword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Clipboard",
                                           L"CloudClipboardAutomaticUpload", 0);
            },
            [] {
                return registry::set_dword(HKEY_LOCAL_MACHINE,
                                           L"SOFTWARE\\Policies\\Microsoft\\Windows\\System",
                                           L"AllowClipboardHistory", 0);
            },
        },
        L"Clipboard history and cloud sync disabled");
}

Outcome disable_recent_items() {
    return registry_batch(
        {
            [] {
                return registry::set_dword(HKEY_CURRENT_USER,
                                           L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced",
                                           L"Start_TrackDocs", 0);
            },
            [] {
                return registry::set_dword(HKEY_CURRENT_USER,
                                           L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced",
                                           L"Start_TrackProgs", 0);
            },
            [] {
                return registry::set_dword(HKEY_CURRENT_USER,
                                           L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced",
                                           L"ShowSyncProviderNotifications", 0);
            },
        },
        L"Recent files and jump list tracking disabled");
}

Outcome disable_speech_inking() {
    return registry_batch(
        {
            [] {
                return registry::set_dword(HKEY_CURRENT_USER,
                                           L"Software\\Microsoft\\Speech_OneCore\\Settings\\OnlineSpeechPrivacy",
                                           L"HasAccepted", 0);
            },
            [] {
                return registry::set_dword(HKEY_CURRENT_USER, L"Software\\Microsoft\\InputPersonalization",
                                           L"RestrictImplicitTextCollection", 1);
            },
            [] {
                return registry::set_dword(HKEY_CURRENT_USER, L"Software\\Microsoft\\InputPersonalization",
                                           L"RestrictImplicitInkCollection", 1);
            },
            [] {
                return registry::set_dword(HKEY_CURRENT_USER,
                                           L"Software\\Microsoft\\InputPersonalization\\TrainedDataStore",
                                           L"HarvestContacts", 0);
            },
            [] {
                return registry::set_dword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Input\\TIPC", L"Enabled", 0);
            },
        },
        L"Online speech and inking personalization disabled");
}

Outcome disable_edge_extras() {
    const std::wstring key = L"Software\\Policies\\Microsoft\\Edge";
    return registry_batch(
        {
            [key] { return registry::set_dword(HKEY_CURRENT_USER, key, L"HubsSidebarEnabled", 0); },
            [key] { return registry::set_dword(HKEY_CURRENT_USER, key, L"EdgeShoppingAssistantEnabled", 0); },
            [key] { return registry::set_dword(HKEY_CURRENT_USER, key, L"PersonalizationReportingEnabled", 0); },
            [key] { return registry::set_dword(HKEY_CURRENT_USER, key, L"ShowRecommendationsEnabled", 0); },
            [key] { return registry::set_dword(HKEY_CURRENT_USER, key, L"SpotlightExperiencesAndRecommendationsEnabled", 0); },
            [key] { return registry::set_dword(HKEY_CURRENT_USER, key, L"WebWidgetAllowed", 0); },
        },
        L"Edge sidebar, shopping and recommendations disabled");
}

}

void deep_cleanup(Console& console) {
    const std::vector<Toggle> telemetry = {
        {L"Disable telemetry services",
         L"DiagTrack and dmwappushservice",
         [] { return disable_services({L"DiagTrack", L"dmwappushservice"}, L"Telemetry services disabled"); }},
        {L"Disable telemetry tasks",
         L"Compatibility Appraiser, CEIP, feedback and error queues",
         [] { return disable_scheduled_tasks(); }},
        {L"Disable error reporting",
         L"WerSvc and Windows Error Reporting policy",
         [] { return disable_error_reporting(); }},
        {L"Disable legacy services",
         L"Remote Registry, Fax, Retail Demo, Maps Broker",
         [] { return disable_legacy_services(); }},
        {L"Disable Delivery Optimization uploads",
         L"Stop peer-to-peer update sharing",
         [] { return disable_delivery_optimization(); }},
    };

    const std::vector<Toggle> services = {
        {L"Disable Xbox services",
         L"May affect Game Pass and Xbox features",
         [] { return disable_xbox_services(); }},
        {L"Disable Search indexing",
         L"Start menu and file search become slower",
         [] { return disable_search_index(); }},
        {L"Disable SysMain",
         L"Superfetch prefetching, optional on SSDs",
         [] { return disable_sysmain(); }},
        {L"Disable optional features",
         L"Fax, Work Folders, XPS, Internet Printing, PowerShell 2.0, Media Player, SMB1",
         [] { return disable_optional_features(); }},
    };

    const std::vector<Toggle> privacy = {
        {L"Disable background apps",
         L"Background access for packaged applications",
         [] { return disable_background_apps(); }},
        {L"Disable Copilot and Recall",
         L"Recall data analysis and Windows Copilot",
         [] { return disable_copilot_recall(); }},
        {L"Disable tips and ads",
         L"Lock screen spotlight, suggestions and sync notifications",
         [] { return disable_tips_and_ads(); }},
        {L"Disable setting sync",
         L"Setting synchronization and cloud content",
         [] { return disable_cloud_sync(); }},
        {L"Remove OneDrive",
         L"Uninstall and remove the startup entry",
         [] { return remove_one_drive(); }},
        {L"Disable Edge extras",
         L"Sidebar, shopping, recommendations",
         [] { return disable_edge_extras(); }},
        {L"Disable clipboard sync",
         L"Clipboard history and cloud upload",
         [] { return disable_clipboard_sync(); }},
        {L"Disable recent items",
         L"Recent files and jump list tracking",
         [] { return disable_recent_items(); }},
        {L"Disable speech and inking personalization",
         L"Online speech and typing data collection",
         [] { return disable_speech_inking(); }},
    };

    while (true) {
        const std::vector<ui::MenuEntry> entries = {
            {L"Telemetry and reporting", L"Diagnostics, error reports, update sharing", true},
            {L"Services and features", L"Xbox, search, SysMain, optional features", true},
            {L"Privacy and content", L"Background apps, Copilot, ads, sync, OneDrive, Edge", true},
        };
        const int choice = ui::menu(console, L"DEEP CLEANUP", entries);
        if (choice < 0) {
            return;
        }
        switch (choice) {
            case 0:
                run_toggles(console, L"DEEP CLEANUP: TELEMETRY AND REPORTING",
                            L"Administrator-level diagnostics and reporting changes.", telemetry, true);
                break;
            case 1:
                run_toggles(console, L"DEEP CLEANUP: SERVICES AND FEATURES",
                            L"Services and optional features hidden from the settings interface.", services, true);
                break;
            case 2:
                run_toggles(console, L"DEEP CLEANUP: PRIVACY AND CONTENT",
                            L"Content, synchronization and bundled application policy.", privacy, true);
                break;
            default:
                break;
        }
    }
}

}
