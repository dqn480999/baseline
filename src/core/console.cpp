#include "core/console.hpp"

#include <array>
#include <cstdio>
#include <cstdlib>

#include <conio.h>

#include "core/text.hpp"

namespace baseline {

namespace {

const wchar_t* sequence(Color color) {
    switch (color) {
        case Color::normal:
            return L"\x1b[0m";
        case Color::accent:
            return L"\x1b[38;5;218m";
        case Color::muted:
            return L"\x1b[38;5;146m";
        case Color::success:
            return L"\x1b[38;5;121m";
        case Color::warning:
            return L"\x1b[38;5;222m";
        case Color::danger:
            return L"\x1b[38;5;211m";
        case Color::strong:
            return L"\x1b[1;38;5;183m";
    }
    return L"\x1b[0m";
}

}

Console::Console() {
    output_ = GetStdHandle(STD_OUTPUT_HANDLE);
    input_ = GetStdHandle(STD_INPUT_HANDLE);
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    if (output_ != INVALID_HANDLE_VALUE) {
        GetConsoleMode(output_, &original_output_mode_);
        SetConsoleMode(output_, original_output_mode_ | ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
    if (input_ != INVALID_HANDLE_VALUE) {
        GetConsoleMode(input_, &original_input_mode_);
    }
}

Console::~Console() {
    show_cursor();
    if (output_ != INVALID_HANDLE_VALUE) {
        SetConsoleMode(output_, original_output_mode_);
    }
    if (input_ != INVALID_HANDLE_VALUE) {
        SetConsoleMode(input_, original_input_mode_);
    }
}

void Console::clear() const {
    write(L"\x1b[2J\x1b[H");
}

int Console::width() const {
    CONSOLE_SCREEN_BUFFER_INFO info{};
    if (GetConsoleScreenBufferInfo(output_, &info)) {
        return info.srWindow.Right - info.srWindow.Left + 1;
    }
    return 100;
}

int Console::height() const {
    CONSOLE_SCREEN_BUFFER_INFO info{};
    if (GetConsoleScreenBufferInfo(output_, &info)) {
        return info.srWindow.Bottom - info.srWindow.Top + 1;
    }
    return 30;
}

void Console::write(std::wstring_view value) const {
    if (value.empty() || output_ == INVALID_HANDLE_VALUE) {
        return;
    }
    std::size_t offset = 0;
    while (offset < value.size()) {
        DWORD written = 0;
        const DWORD remaining = static_cast<DWORD>(value.size() - offset);
        if (WriteConsoleW(output_, value.data() + offset, remaining, &written, nullptr) && written > 0) {
            offset += written;
            continue;
        }
        if (written > 0) {
            offset += written;
            continue;
        }
        const std::string encoded = text::to_utf8(std::wstring(value.substr(offset)));
        std::size_t file_offset = 0;
        while (file_offset < encoded.size()) {
            DWORD chunk = 0;
            const DWORD size = static_cast<DWORD>(encoded.size() - file_offset);
            if (!WriteFile(output_, encoded.data() + file_offset, size, &chunk, nullptr) || chunk == 0) {
                return;
            }
            file_offset += chunk;
        }
        return;
    }
}

void Console::line(std::wstring_view value) const {
    write(value);
    write(L"\r\n");
}

void Console::set(Color color) const {
    write(sequence(color));
}

void Console::reset() const {
    write(sequence(Color::normal));
}

void Console::hide_cursor() const {
    write(L"\x1b[?25l");
}

void Console::show_cursor() const {
    write(L"\x1b[?25h");
}

void Console::title(std::wstring_view value) const {
    SetConsoleTitleW(std::wstring(value).c_str());
}

int read_key() {
    DWORD mode = 0;
    if (!GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &mode)) {
        static thread_local bool skip_line_feed = false;
        int character = std::getchar();
        if (character == EOF) {
            return 27;
        }
        if (character == '\r') {
            skip_line_feed = true;
            return 13;
        }
        if (character == '\n') {
            if (!skip_line_feed) {
                return 13;
            }
            skip_line_feed = false;
            character = std::getchar();
            if (character == EOF) {
                return 27;
            }
        }
        skip_line_feed = false;
        return character;
    }
    const int first = _getch();
    if (first == 0 || first == 224) {
        const int second = _getch();
        return 1000 + second;
    }
    return first;
}

}
