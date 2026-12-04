#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "core/console.hpp"

namespace baseline::ui {

struct MenuEntry {
    std::wstring label;
    std::wstring hint;
    bool enabled{true};
    wchar_t key{0};
};

void banner(Console& console);
void heading(Console& console, std::wstring_view title);
void note(Console& console, std::wstring_view text);
void success(Console& console, std::wstring_view text);
void warning(Console& console, std::wstring_view text);
void failure(Console& console, std::wstring_view text);
void footer(Console& console, std::wstring_view text);
void pause(Console& console);

int menu(Console& console, std::wstring_view title, const std::vector<MenuEntry>& entries, int initial = 0,
         std::wstring_view subtitle = {});
std::vector<bool> multi_select(Console& console, std::wstring_view title, const std::vector<MenuEntry>& entries,
                               const std::vector<bool>& selected);
bool confirm(Console& console, std::wstring_view question, bool default_yes = false);
bool consent_screen(Console& console, std::wstring_view title, const std::vector<std::wstring>& lines);
bool triple_confirm(Console& console, std::wstring_view title, const std::vector<std::wstring>& warnings);
std::wstring bar(double percent, int width = 28);
std::wstring prompt(Console& console, std::wstring_view question);

}
