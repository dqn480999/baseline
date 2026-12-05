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
#include "ui/widgets.hpp"

namespace baseline::modules {

namespace {

void step(Console& console, const std::wstring& label, const std::function<Outcome()>& action) {
    console.set(Color::normal);
    console.write(L"  " + label + L" ... ");
    console.reset();
    const Outcome outcome = action();
    if (outcome.ok) {
        console.set(Color::success);
        console.line(L"done");
    } else {
        console.set(Color::warning);
        console.line(L"skipped");
    }
    console.reset();
    log(outcome.ok ? Level::success : Level::warning, label + L": " + outcome.message);
}

Outcome registry_batch(const std::vector<std::function<bool()>>& operations) {
    bool ok = true;
    for (const auto& operation : operations) {
        ok = operation() && ok;
    }
    return ok ? Outcome::success(L"applied") : Outcome::failure(L"not applied");
}

}

void quick_setup(Console& console) {
    console.clear();
    ui::banner(console);
    ui::heading(console, L"QUICK SETUP");
    ui::note(console, L"Applies privacy, performance and background service changes.");
    ui::note(console, L"Applications are not removed and no software is installed.");
    ui::note(console, L"A restore point is created first.");
    if (!ui::triple_confirm(console, L"QUICK SETUP",
                            {L"This applies privacy and performance changes system-wide.",
                             L"A restore point is created first.",
                             L"You are responsible for the changes you approve."})) {
        return;
    }

    console.line();
    step(console, L"Creating a restore point", [] {
        const wchar_t* script = LR"(
$ErrorActionPreference = 'Stop'
Enable-ComputerRestore -Drive "$env:SystemDrive\" -ErrorAction SilentlyContinue
Checkpoint-Computer -Description 'Baseline Quick Setup' -RestorePointType 'MODIFY_SETTINGS'
)";
        const ProcessResult result = run_powershell(script);
        return result.ok() ? Outcome::success(L"created") : Outcome::failure(L"unavailable");
    });

    step(console, L"Disabling telemetry", [] {
        const wchar_t* names[] = {L"DiagTrack", L"dmwappushservice"};
        bool ok = true;
        for (const wchar_t* name : names) {
            if (!service::exists(name)) {
                continue;
            }
            service::stop(name);
            ok = service::set_start_type(name, SERVICE_DISABLED).ok && ok;
        }
        return ok ? Outcome::success(L"services disabled") : Outcome::failure(L"not applied");
    });

    step(console, L"Applying privacy policy", [] {
        return registry_batch({
            [] {
                return registry::set_dword(HKEY_LOCAL_MACHINE,
                                           L"SOFTWARE\\Policies\\Microsoft\\Windows\\DataCollection",
                                           L"AllowTelemetry", 0);
            },
            [] {
                return registry::set_dword(HKEY_CURRENT_USER,
                                           L"Software\\Microsoft\\Windows\\CurrentVersion\\AdvertisingInfo",
                                           L"Enabled", 0);
            },
            [] {
                return registry::set_dword(HKEY_CURRENT_USER,
                                           L"Software\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager",
                                           L"SubscribedContent-338388Enabled", 0);
            },
            [] {
                return registry::set_dword(HKEY_CURRENT_USER,
                                           L"Software\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager",
                                           L"SubscribedContent-338389Enabled", 0);
            },
            [] {
                return registry::set_dword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\System",
                                           L"EnableActivityFeed", 0);
            },
        });
    });

    step(console, L"Disabling Copilot and widgets", [] {
        return registry_batch({
            [] {
                return registry::set_dword(HKEY_CURRENT_USER,
                                           L"Software\\Policies\\Microsoft\\Windows\\WindowsCopilot",
                                           L"TurnOffWindowsCopilot", 1);
            },
            [] {
                return registry::set_dword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Dsh",
                                           L"AllowNewsAndInterests", 0);
            },
            [] {
                return registry::set_dword(HKEY_CURRENT_USER,
                                           L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced",
                                           L"TaskbarDa", 0);
            },
        });
    });

    step(console, L"Enabling Game Mode", [] {
        return registry_batch({
            [] {
                return registry::set_dword(HKEY_CURRENT_USER, L"Software\\Microsoft\\GameBar",
                                           L"AutoGameModeEnabled", 1);
            },
            [] {
                return registry::set_dword(HKEY_CURRENT_USER, L"Software\\Microsoft\\GameBar", L"AllowAutoGameMode",
                                           1);
            },
            [] {
                return registry::set_dword(HKEY_CURRENT_USER, L"System\\GameConfigStore", L"GameDVR_Enabled", 0);
            },
        });
    });

    step(console, L"Enabling GPU scheduling", [] {
        const bool ok = registry::set_dword(HKEY_LOCAL_MACHINE,
                                            L"SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers", L"HwSchMode", 2);
        return ok ? Outcome::success(L"reboot required") : Outcome::failure(L"not applied");
    });

    step(console, L"Selecting the high performance plan", [] {
        const ProcessResult result = run(L"powercfg /setactive 8c5e7fda-e8bf-4a96-9a85-a6e23a8c635c", true);
        return result.ok() ? Outcome::success(L"applied") : Outcome::failure(L"unavailable");
    });

    step(console, L"Removing startup delay", [] {
        const bool ok = registry::set_dword(HKEY_CURRENT_USER,
                                            L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Serialize",
                                            L"StartupDelayInMSec", 0);
        return ok ? Outcome::success(L"applied") : Outcome::failure(L"not applied");
    });

    step(console, L"Disabling telemetry tasks", [] {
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
foreach ($task in Get-ScheduledTask) {
    if ($names -contains $task.TaskName) {
        try { Disable-ScheduledTask -TaskName $task.TaskName -TaskPath $task.TaskPath -ErrorAction Stop | Out-Null } catch { }
    }
}
)";
        const ProcessResult result = run_powershell(script);
        return result.started && result.exit_code == 0 ? Outcome::success(L"applied")
                                                       : Outcome::failure(L"not applied");
    });

    step(console, L"Disabling Recall, background apps and ads", [] {
        return registry_batch({
            [] {
                return registry::set_dword(HKEY_LOCAL_MACHINE,
                                           L"SOFTWARE\\Policies\\Microsoft\\Windows\\WindowsAI",
                                           L"DisableAIDataAnalysis", 1);
            },
            [] {
                return registry::set_dword(HKEY_CURRENT_USER,
                                           L"Software\\Microsoft\\Windows\\CurrentVersion\\BackgroundAccessApplications",
                                           L"GlobalUserDisabled", 1);
            },
            [] {
                return registry::set_dword(HKEY_CURRENT_USER,
                                           L"Software\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager",
                                           L"SoftLandingEnabled", 0);
            },
            [] {
                return registry::set_dword(HKEY_LOCAL_MACHINE,
                                           L"SOFTWARE\\Policies\\Microsoft\\Windows\\DeliveryOptimization",
                                           L"DODownloadMode", 0);
            },
        });
    });

    ui::footer(console, L"Quick setup finished. Restart to apply every change.");
    ui::pause(console);
}

}
