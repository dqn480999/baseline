#pragma once

#include <string>
#include <string_view>

#include <windows.h>

namespace baseline {

enum class Palette {
    pastel,
    cyber,
    mono,
    warm
};

void set_palette(Palette palette);
Palette palette();

enum class Color {
    normal,
    accent,
    muted,
    success,
    warning,
    danger,
    strong
};

class Console {
public:
    Console();
    ~Console();

    Console(const Console&) = delete;
    Console& operator=(const Console&) = delete;

    void clear() const;
    [[nodiscard]] int width() const;
    [[nodiscard]] int height() const;
    void write(std::wstring_view value) const;
    void line(std::wstring_view value = L"") const;
    void set(Color color) const;
    void reset() const;
    void hide_cursor() const;
    void show_cursor() const;
    void title(std::wstring_view value) const;

private:
    HANDLE output_{INVALID_HANDLE_VALUE};
    HANDLE input_{INVALID_HANDLE_VALUE};
    DWORD original_output_mode_{0};
    DWORD original_input_mode_{0};
};

int read_key();

}
