#include "modules/modules.hpp"

#include <string>
#include <vector>

#include "core/log.hpp"
#include "core/process.hpp"
#include "core/text.hpp"
#include "ui/widgets.hpp"

namespace baseline::modules {

namespace {

void create_point(Console& console) {
    console.clear();
    ui::banner(console);
    ui::heading(console, L"CREATE RESTORE POINT");
    ui::note(console, L"System Protection must be enabled. The restore point is named Baseline.");
    if (!ui::confirm(console, L"Create a restore point now?", true)) {
        return;
    }
    const wchar_t* script = LR"(
$ErrorActionPreference = 'Stop'
Enable-ComputerRestore -Drive "$env:SystemDrive\" -ErrorAction SilentlyContinue
Checkpoint-Computer -Description 'Baseline' -RestorePointType 'MODIFY_SETTINGS'
'Restore point created'
)";
    const ProcessResult result = run_powershell(script);
    const auto output = text::lines(result.output);
    if (result.ok()) {
        ui::success(console, L"Restore point created");
        log(Level::success, L"Restore point created");
    } else {
        ui::failure(console, L"Restore point could not be created");
        for (const auto& line : output) {
            ui::note(console, line);
        }
        log(Level::error, L"Restore point failed");
    }
    ui::pause(console);
}

void list_points(Console& console) {
    console.clear();
    ui::banner(console);
    ui::heading(console, L"RESTORE POINTS");
    const wchar_t* script = LR"(
$points = Get-ComputerRestorePoint -ErrorAction SilentlyContinue
if ($null -eq $points) { 'No restore points found'; exit }
foreach ($point in ($points | Select-Object -Last 12)) {
    $time = [Management.ManagementDateTimeConverter]::ToDateTime($point.CreationTime)
    '{0}  {1}' -f $time.ToString('yyyy-MM-dd HH:mm'), $point.Description
}
)";
    const ProcessResult result = run_powershell(script);
    const auto output = text::lines(result.output);
    if (output.empty()) {
        ui::note(console, L"No restore points found");
    } else {
        for (const auto& line : output) {
            ui::note(console, line);
        }
    }
    ui::pause(console);
}

}

void restore(Console& console) {
    while (true) {
        const std::vector<ui::MenuEntry> entries = {
            {L"Create restore point", L"Snapshot the current system state", true},
            {L"List restore points", L"Recent system checkpoints", true},
            {L"System protection settings", L"Open the Windows dialog", true},
        };
        const int choice = ui::menu(console, L"SYSTEM RESTORE", entries);
        if (choice < 0) {
            return;
        }
        switch (choice) {
            case 0:
                create_point(console);
                break;
            case 1:
                list_points(console);
                break;
            case 2:
                run(L"SystemPropertiesProtection.exe", false);
                break;
            default:
                break;
        }
    }
}

}
