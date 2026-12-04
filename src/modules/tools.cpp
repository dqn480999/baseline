#include "modules/modules.hpp"

#include <string>
#include <vector>

#include "core/log.hpp"
#include "core/paths.hpp"
#include "core/process.hpp"
#include "core/system.hpp"
#include "ui/widgets.hpp"

namespace baseline::modules {

namespace {

void launch(Console& console, const std::wstring& label, const std::wstring& command) {
    log(Level::info, L"Tool: " + label);
    if (run(command, false).started) {
        ui::success(console, label + L" started");
    } else {
        ui::failure(console, label + L" could not be started");
    }
    ui::pause(console);
}

void environment(Console& console) {
    console.clear();
    ui::banner(console);
    ui::heading(console, L"ENVIRONMENT");
    ui::note(console, L"Elevated process: " + std::wstring(is_administrator() ? L"yes" : L"no"));
    ui::note(console, L"Administrator account: " + std::wstring(is_user_administrator() ? L"yes" : L"no"));
    ui::note(console, L"PowerShell: " + std::wstring(command_exists(L"powershell") ? L"yes" : L"no"));
    ui::note(console, L"winget: " + std::wstring(command_exists(L"winget") ? L"yes" : L"no"));
    ui::note(console, L"Logs: " + paths::logs_dir().wstring());
    ui::pause(console);
}

}

void tools(Console& console) {
    while (true) {
        const std::vector<ui::MenuEntry> entries = {
            {L"Elevated PowerShell", L"Interactive session", true},
            {L"Elevated Command Prompt", L"Interactive session", true},
            {L"Registry Editor", L"regedit", true},
            {L"Services", L"services.msc", true},
            {L"Task Manager", L"taskmgr", true},
            {L"Disk Management", L"diskmgmt.msc", true},
            {L"System Properties", L"sysdm.cpl", true},
            {L"Environment check", L"Rights and tool availability", true},
        };
        const int choice = ui::menu(console, L"SYSTEM TOOLS", entries);
        if (choice < 0) {
            return;
        }
        switch (choice) {
            case 0:
                launch(console, L"PowerShell", L"powershell.exe -NoExit -Command Set-Location $env:USERPROFILE");
                break;
            case 1:
                launch(console, L"Command Prompt", L"cmd.exe /k cd /d %USERPROFILE%");
                break;
            case 2:
                launch(console, L"Registry Editor", L"regedit.exe");
                break;
            case 3:
                launch(console, L"Services", L"cmd.exe /c start \"\" services.msc");
                break;
            case 4:
                launch(console, L"Task Manager", L"taskmgr.exe");
                break;
            case 5:
                launch(console, L"Disk Management", L"cmd.exe /c start \"\" diskmgmt.msc");
                break;
            case 6:
                launch(console, L"System Properties", L"control.exe sysdm.cpl");
                break;
            case 7:
                environment(console);
                break;
            default:
                break;
        }
    }
}

}
