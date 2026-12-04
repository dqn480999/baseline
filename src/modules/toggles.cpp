#include "modules/toggles.hpp"

#include <algorithm>

#include "core/log.hpp"
#include "core/process.hpp"
#include "core/text.hpp"
#include "ui/widgets.hpp"

namespace baseline::modules {

void run_toggles(Console& console, std::wstring_view title, std::wstring_view intro,
                 const std::vector<Toggle>& toggles, bool dangerous) {
    std::vector<ui::MenuEntry> entries;
    entries.reserve(toggles.size());
    for (const auto& toggle : toggles) {
        entries.push_back({toggle.label, toggle.hint, true});
    }

    console.clear();
    ui::banner(console);
    ui::heading(console, title);
    ui::note(console, intro);
    const std::vector<bool> selected = ui::multi_select(console, title, entries, std::vector<bool>(entries.size(), false));
    if (selected.empty()) {
        return;
    }

    const bool any_selected = std::any_of(selected.begin(), selected.end(), [](bool value) { return value; });
    if (!any_selected) {
        return;
    }

    if (dangerous) {
        const std::vector<std::wstring> warnings = {
            L"This batch changes system services, policies or installed applications.",
            L"A restore point will be offered next.",
            L"You are responsible for the changes you approve.",
        };
        if (!ui::triple_confirm(console, L"DANGEROUS CHANGE", warnings)) {
            return;
        }
    }

    console.clear();
    ui::banner(console);
    ui::heading(console, title);
    if (ui::confirm(console, L"Create a restore point before applying?", true)) {
        const wchar_t* script = LR"(
$ErrorActionPreference = 'Stop'
Enable-ComputerRestore -Drive "$env:SystemDrive" -ErrorAction SilentlyContinue
Checkpoint-Computer -Description 'Baseline' -RestorePointType 'MODIFY_SETTINGS'
)";
        const ProcessResult result = run_powershell(script);
        if (result.ok()) {
            ui::success(console, L"Restore point created");
        } else {
            ui::warning(console, L"Restore point could not be created, continuing");
        }
        log(result.ok() ? Level::success : Level::warning, L"Restore point before batch");
    }
    int applied = 0;
    for (std::size_t index = 0; index < toggles.size(); ++index) {
        if (!selected[index]) {
            continue;
        }
        console.set(Color::normal);
        console.line(L"  Running: " + toggles[index].label);
        console.reset();
        const Outcome outcome = toggles[index].apply();
        log(outcome.ok ? Level::success : Level::warning, toggles[index].label + L": " + outcome.message);
        if (outcome.ok) {
            ui::success(console, outcome.message);
            ++applied;
        } else {
            ui::failure(console, outcome.message);
        }
    }
    ui::footer(console, std::to_wstring(applied) + L" of " + std::to_wstring(toggles.size()) + L" actions applied");
    ui::pause(console);
}

}
