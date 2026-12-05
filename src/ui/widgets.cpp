#include "ui/widgets.hpp"

#include <algorithm>
#include <array>
#include <cwctype>
#include <string>

#include "core/text.hpp"

namespace baseline::ui {

namespace {

constexpr const wchar_t* version = L"1.13.0";

void rule(Console& console) {
    console.set(Color::muted);
    console.line(L"  ------------------------------------------------------------------");
    console.reset();
}

std::wstring checkbox(bool checked) {
    return checked ? L"[x]" : L"[ ]";
}

}

void banner(Console& console) {
    console.set(Color::accent);
    console.line(L"");
    console.line(L"   ██████╗  █████╗ ███████╗███████╗██╗     ██╗███╗   ██╗███████╗");
    console.line(L"   ██╔══██╗██╔══██╗██╔════╝██╔════╝██║     ██║████╗  ██║██╔════╝");
    console.line(L"   ██████╔╝███████║███████╗█████╗  ██║     ██║██╔██╗ ██║█████╗");
    console.line(L"   ██╔══██╗██╔══██║╚════██║██╔══╝  ██║     ██║██║╚██╗██║██╔══╝");
    console.line(L"   ██████╔╝██║  ██║███████║███████╗███████╗██║██║ ╚████║███████╗");
    console.line(L"   ╚═════╝ ╚═╝  ╚═╝╚══════╝╚══════╝╚══════╝╚═╝╚═╝  ╚═══╝╚══════╝");
    console.reset();
    console.write(L"   ");
    console.write(L"\x1b[48;5;218m      \x1b[48;5;255m      \x1b[48;5;183m      \x1b[48;5;153m      \x1b[48;5;123m      \x1b[0m\r\n");
    console.set(Color::muted);
    console.line(L"   WINDOWS SETUP TOOLKIT   by daqn4809              v" + std::wstring(version));
    console.set(Color::accent);
    console.line(L"        /\\_/\\");
    console.set(Color::muted);
    console.line(L"       ( o.o )   nya~");
    console.set(Color::accent);
    console.line(L"        > ^ <");
    console.reset();
}

void heading(Console& console, std::wstring_view title) {
    console.line(L"");
    console.set(Color::strong);
    console.line(L"  " + std::wstring(title));
    console.reset();
    rule(console);
}

void note(Console& console, std::wstring_view text) {
    console.set(Color::muted);
    console.line(L"  " + std::wstring(text));
    console.reset();
}

void success(Console& console, std::wstring_view text) {
    console.set(Color::success);
    console.line(L"  [ok] " + std::wstring(text));
    console.reset();
}

void warning(Console& console, std::wstring_view text) {
    console.set(Color::warning);
    console.line(L"  [warn] " + std::wstring(text));
    console.reset();
}

void failure(Console& console, std::wstring_view text) {
    console.set(Color::danger);
    console.line(L"  [fail] " + std::wstring(text));
    console.reset();
}

void footer(Console& console, std::wstring_view text) {
    console.line(L"");
    console.set(Color::muted);
    console.line(L"  " + std::wstring(text));
    console.reset();
}

void pause(Console& console) {
    console.line(L"");
    console.set(Color::muted);
    console.write(L"  Press any key to continue ");
    console.reset();
    read_key();
    console.line(L"");
}

int menu(Console& console, std::wstring_view title, const std::vector<MenuEntry>& entries, int initial,
         std::wstring_view subtitle) {
    if (entries.empty()) {
        return -1;
    }
    int selected = initial;
    if (selected < 0 || selected >= static_cast<int>(entries.size())) {
        selected = 0;
    }
    console.hide_cursor();
    while (true) {
        console.clear();
        banner(console);
        heading(console, title);
        if (!subtitle.empty()) {
            note(console, subtitle);
            console.line();
        }
        for (std::size_t index = 0; index < entries.size(); ++index) {
            const bool active = static_cast<int>(index) == selected;
            const MenuEntry& entry = entries[index];
            if (active) {
                console.set(Color::accent);
                console.write(L"   ▸ ");
            } else {
                console.set(entry.enabled ? Color::normal : Color::muted);
                console.write(L"     ");
            }
            if (entry.key != 0) {
                console.write(L"[" + std::wstring(1, static_cast<wchar_t>(std::towupper(entry.key))) + L"] ");
            } else if (index < 9) {
                console.write(std::to_wstring(index + 1) + L". ");
            } else {
                console.write(L"   ");
            }
            console.write(entry.label);
            if (!entry.hint.empty()) {
                console.set(Color::muted);
                console.write(L"   " + entry.hint);
            }
            console.reset();
            console.line();
        }
        footer(console, L"↑/↓ move   Enter select   Esc back");
        const int key = read_key();
        if (key == 27) {
            console.show_cursor();
            return -1;
        }
        if (key >= '1' && key <= '9') {
            const int target = key - '1';
            if (target < static_cast<int>(entries.size()) && entries[target].enabled) {
                console.show_cursor();
                return target;
            }
        }
        bool matched = false;
        for (std::size_t index = 0; index < entries.size(); ++index) {
            if (entries[index].key != 0 &&
                (key == entries[index].key || key == std::towupper(entries[index].key))) {
                selected = static_cast<int>(index);
                matched = true;
                break;
            }
        }
        if (matched) {
            if (entries[selected].enabled) {
                console.show_cursor();
                return selected;
            }
        } else if (key == 1072 || key == 'k' || key == 'K') {
            selected = (selected - 1 + static_cast<int>(entries.size())) % static_cast<int>(entries.size());
        } else if (key == 1080 || key == 'j' || key == 'J') {
            selected = (selected + 1) % static_cast<int>(entries.size());
        } else if (key == 13) {
            if (entries[selected].enabled) {
                console.show_cursor();
                return selected;
            }
        }
    }
}

std::vector<bool> multi_select(Console& console, std::wstring_view title, const std::vector<MenuEntry>& entries,
                               const std::vector<bool>& selected) {
    if (entries.empty()) {
        return {};
    }
    std::vector<bool> state = selected;
    state.resize(entries.size(), false);
    const int rows = static_cast<int>(entries.size()) + 1;
    int cursor = 0;
    console.hide_cursor();
    while (true) {
        console.clear();
        banner(console);
        heading(console, title);
        for (std::size_t index = 0; index < entries.size(); ++index) {
            const bool active = static_cast<int>(index) == cursor;
            console.set(active ? Color::accent : Color::normal);
            console.write(active ? L"   ▸ " : L"     ");
            if (index < 9) {
                console.write(std::to_wstring(index + 1) + L". ");
            } else {
                console.write(L"   ");
            }
            console.write(checkbox(state[index]) + L" " + entries[index].label);
            if (!entries[index].hint.empty()) {
                console.set(Color::muted);
                console.write(L"   " + entries[index].hint);
            }
            console.reset();
            console.line();
        }
        const int selected_count = static_cast<int>(std::count(state.begin(), state.end(), true));
        console.line();
        const bool continue_active = cursor == static_cast<int>(entries.size());
        console.set(continue_active ? Color::accent : Color::success);
        console.write(continue_active ? L"   ▸ " : L"     ");
        console.write(L"[ Continue with " + std::to_wstring(selected_count) + L" selected ]");
        console.reset();
        console.line();
        footer(console, L"↑/↓ move   Enter toggle or apply   Space toggle   A all   Esc cancel");
        const int key = read_key();
        if (key >= '1' && key <= '9') {
            const int target = key - '1';
            if (target < static_cast<int>(entries.size())) {
                state[target] = !state[target];
                cursor = target;
            }
        } else if (key == 1072 || key == 'k' || key == 'K') {
            cursor = (cursor - 1 + rows) % rows;
        } else if (key == 1080 || key == 'j' || key == 'J') {
            cursor = (cursor + 1) % rows;
        } else if (key == 32) {
            if (cursor < static_cast<int>(entries.size())) {
                state[cursor] = !state[cursor];
            } else if (selected_count > 0) {
                console.show_cursor();
                return state;
            }
        } else if (key == 'a' || key == 'A') {
            const bool target = !std::all_of(state.begin(), state.end(), [](bool value) { return value; });
            std::fill(state.begin(), state.end(), target);
        } else if (key == 13) {
            if (cursor < static_cast<int>(entries.size())) {
                state[cursor] = !state[cursor];
                continue;
            }
            if (selected_count == 0) {
                console.line();
                warning(console, L"Nothing is selected. Use Enter or Space on an item first.");
                pause(console);
                continue;
            }
            console.show_cursor();
            return state;
        } else if (key == 27) {
            console.show_cursor();
            return {};
        }
    }
}

bool confirm(Console& console, std::wstring_view question, bool default_yes) {
    console.line(L"");
    console.set(Color::strong);
    console.write(L"  " + std::wstring(question) + (default_yes ? L" [Y/n] " : L" [y/N] "));
    console.reset();
    const int key = read_key();
    console.line();
    if (key == 13) {
        return default_yes;
    }
    return key == 'y' || key == 'Y';
}

std::wstring prompt(Console& console, std::wstring_view question) {
    console.line(L"");
    console.set(Color::strong);
    console.write(L"  " + std::wstring(question) + L" ");
    console.reset();
    std::wstring value;
    while (true) {
        const int key = read_key();
        if (key == 13) {
            break;
        }
        if (key == 27) {
            value.clear();
            break;
        }
        if (key == 8) {
            if (!value.empty()) {
                value.pop_back();
                console.write(L"\b \b");
            }
            continue;
        }
        if (key >= 32 && key < 127) {
            value.push_back(static_cast<wchar_t>(key));
            console.write(std::wstring(1, static_cast<wchar_t>(key)));
        }
    }
    console.line();
    return value;
}


bool consent_screen(Console& console, std::wstring_view title, const std::vector<std::wstring>& lines) {
    int selected = 0;
    console.hide_cursor();
    while (true) {
        console.clear();
        banner(console);
        heading(console, title);
        for (const auto& line : lines) {
            note(console, line);
        }
        console.line();
        for (int index = 0; index < 2; ++index) {
            const bool active = index == selected;
            console.set(active ? Color::accent : Color::muted);
            console.write(active ? L"   ▸ " : L"     ");
            console.write(index == 0 ? L"[ Accept and continue ]" : L"[ Decline and exit ]");
            console.reset();
            console.line();
        }
        footer(console, L"←/→ or ↑/↓ move   Enter confirm   Esc decline");
        const int key = read_key();
        if (key == 27 || key == 'n' || key == 'N') {
            console.show_cursor();
            return false;
        }
        if (key == 'y' || key == 'Y') {
            console.show_cursor();
            return true;
        }
        if (key == 1075 || key == 1077 || key == 1072 || key == 1080 || key == 'j' || key == 'k' ||
            key == 'J' || key == 'K') {
            selected = 1 - selected;
        } else if (key == 13) {
            console.show_cursor();
            return selected == 0;
        }
    }
}


bool triple_confirm(Console& console, std::wstring_view title, const std::vector<std::wstring>& warnings) {
    console.clear();
    banner(console);
    heading(console, title);
    for (const auto& warning : warnings) {
        console.set(Color::danger);
        console.line(L"  " + warning);
        console.reset();
    }
    console.line();
    if (!confirm(console, L"Step 1 of 3: continue?", false)) {
        return false;
    }
    const std::wstring answer = prompt(console, L"Step 2 of 3: type CONFIRM to proceed:");
    if (text::lower(text::trim(answer)) != L"confirm") {
        console.set(Color::danger);
        console.line(L"  Confirmation text did not match. Nothing was changed.");
        console.reset();
        pause(console);
        return false;
    }
    if (!confirm(console, L"Step 3 of 3: apply the changes now?", false)) {
        return false;
    }
    return true;
}

std::wstring bar(double percent, int width) {
    if (width < 4) {
        width = 4;
    }
    double value = percent;
    if (value < 0.0) {
        value = 0.0;
    }
    if (value > 100.0) {
        value = 100.0;
    }
    const int filled = static_cast<int>((value / 100.0) * static_cast<double>(width));
    std::wstring result;
    for (int index = 0; index < width; ++index) {
        result += index < filled ? L"█" : L"░";
    }
    return result;
}

}
