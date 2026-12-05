#include "app/gui.hpp"

#include <array>
#include <string>
#include <vector>

#include <filesystem>
#include <windows.h>
#include <windowsx.h>

#include "core/paths.hpp"
#include "core/system.hpp"
#include "core/text.hpp"

namespace baseline {

namespace {

enum class Action {
    quick,
    debloat,
    deep,
    performance,
    health,
    internet,
    files,
    software,
    console,
    logs,
    exit_app
};

struct Button {
    const wchar_t *label;
    const wchar_t *hint;
    Action action;
    RECT rect;
};

struct GuiState {
    HWND window{nullptr};
    HFONT title_font{nullptr};
    HFONT body_font{nullptr};
    HFONT small_font{nullptr};
    bool accepted{false};
    int hover{-1};
    std::wstring status;
    RECT accept_rect{};
    std::vector<Button> buttons;
};

GuiState gui;

const std::array<Button, 11> button_template = {{
    {L"Quick setup", L"Privacy and performance baseline", Action::quick, {}},
    {L"Debloat", L"Applications, telemetry, suggestions", Action::debloat, {}},
    {L"Deep cleanup", L"Services, tasks, features", Action::deep, {}},
    {L"Performance", L"Power, GPU, gaming", Action::performance, {}},
    {L"Health check", L"34 read-only tests", Action::health, {}},
    {L"Internet", L"Connections, adapters, DNS", Action::internet, {}},
    {L"Files", L"Disk, duplicates, hashes", Action::files, {}},
    {L"Software", L"Applications and languages", Action::software, {}},
    {L"Console mode", L"Classic terminal interface", Action::console, {}},
    {L"Logs", L"Open the action log folder", Action::logs, {}},
    {L"Exit", L"Close the control panel", Action::exit_app, {}},
}};

void layout(RECT client) {
    gui.buttons.assign(button_template.begin(), button_template.end());
    const int columns = 2;
    const int gap = 16;
    const int margin = 40;
    const int width = (client.right - margin * 2 - gap) / columns;
    const int height = 56;
    const int top = 150;
    for (size_t index = 0; index < gui.buttons.size(); index++) {
        const int column = static_cast<int>(index % columns);
        const int row = static_cast<int>(index / columns);
        gui.buttons[index].rect.left = margin + column * (width + gap);
        gui.buttons[index].rect.top = top + row * (height + gap);
        gui.buttons[index].rect.right = gui.buttons[index].rect.left + width;
        gui.buttons[index].rect.bottom = gui.buttons[index].rect.top + height;
    }
    gui.accept_rect.left = margin;
    gui.accept_rect.top = client.bottom - 72;
    gui.accept_rect.right = margin + 30;
    gui.accept_rect.bottom = client.bottom - 44;
}

void launch(Action action) {
    const std::filesystem::path self = paths::executable();
    if (action == Action::exit_app) {
        DestroyWindow(gui.window);
        return;
    }
    if (action == Action::logs) {
        const std::wstring command = L"explorer.exe \"" + paths::logs_dir().wstring() + L"\"";
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION process{};
        std::wstring mutable_command = command;
        CreateProcessW(nullptr, mutable_command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup,
                       &process);
        if (process.hProcess != nullptr) {
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
        }
        gui.status = L"Opened the log folder";
        InvalidateRect(gui.window, nullptr, TRUE);
        return;
    }

    std::wstring command = L"\"" + self.wstring() + L"\"";
    if (action == Action::console) {
        gui.status = L"Console mode started in a new window";
    } else {
        const wchar_t *name = L"";
        switch (action) {
            case Action::quick:
                name = L"quick";
                break;
            case Action::debloat:
                name = L"debloat";
                break;
            case Action::deep:
                name = L"deep";
                break;
            case Action::performance:
                name = L"performance";
                break;
            case Action::health:
                name = L"health";
                break;
            case Action::internet:
                name = L"internet";
                break;
            case Action::files:
                name = L"files";
                break;
            case Action::software:
                name = L"software";
                break;
            default:
                break;
        }
        command += L" --module ";
        command += name;
        command += L" --accepted";
        gui.status = L"Started a module in a new console window";
    }

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    std::wstring mutable_command = command;
    CreateProcessW(nullptr, mutable_command.data(), nullptr, nullptr, FALSE, CREATE_NEW_CONSOLE, nullptr, nullptr,
                   &startup, &process);
    if (process.hProcess != nullptr) {
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    } else {
        gui.status = L"Cannot start the module";
    }
    InvalidateRect(gui.window, nullptr, TRUE);
}

void draw_button(HDC dc, const Button &button, bool hovered, bool enabled) {
    const COLORREF background = !enabled ? RGB(30, 37, 46) : (hovered ? RGB(40, 79, 91) : RGB(24, 33, 43));
    const COLORREF border = !enabled ? RGB(45, 55, 66) : (hovered ? RGB(77, 208, 225) : RGB(48, 66, 82));
    HBRUSH brush = CreateSolidBrush(background);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ old_brush = SelectObject(dc, brush);
    HGDIOBJ old_pen = SelectObject(dc, pen);
    RoundRect(dc, button.rect.left, button.rect.top, button.rect.right, button.rect.bottom, 12, 12);
    SelectObject(dc, old_brush);
    SelectObject(dc, old_pen);
    DeleteObject(brush);
    DeleteObject(pen);

    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, enabled ? RGB(235, 244, 248) : RGB(110, 122, 134));
    RECT title = button.rect;
    title.left += 18;
    title.top += 8;
    title.bottom = title.top + 24;
    DrawTextW(dc, button.label, -1, &title, DT_LEFT | DT_SINGLELINE);
    if (button.hint != nullptr) {
        SetTextColor(dc, enabled ? RGB(140, 158, 172) : RGB(85, 96, 108));
        RECT hint = button.rect;
        hint.left += 18;
        hint.top += 30;
        hint.bottom = hint.top + 20;
        DrawTextW(dc, button.hint, -1, &hint, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
}

void paint(HWND window) {
    PAINTSTRUCT paint_struct;
    HDC dc = BeginPaint(window, &paint_struct);
    RECT client;
    GetClientRect(window, &client);
    HDC memory = CreateCompatibleDC(dc);
    HBITMAP bitmap = CreateCompatibleBitmap(dc, client.right, client.bottom);
    HGDIOBJ old_bitmap = SelectObject(memory, bitmap);

    HBRUSH background = CreateSolidBrush(RGB(13, 18, 24));
    FillRect(memory, &client, background);
    DeleteObject(background);

    HBRUSH header = CreateSolidBrush(RGB(17, 24, 32));
    RECT header_rect{0, 0, client.right, 116};
    FillRect(memory, &header_rect, header);
    DeleteObject(header);

    HPEN accent = CreatePen(PS_SOLID, 2, RGB(77, 208, 225));
    HGDIOBJ old_pen = SelectObject(memory, accent);
    MoveToEx(memory, 0, 114, nullptr);
    LineTo(memory, client.right, 114);
    SelectObject(memory, old_pen);
    DeleteObject(accent);

    SetBkMode(memory, TRANSPARENT);
    SelectObject(memory, gui.title_font);
    SetTextColor(memory, RGB(236, 245, 248));
    TextOutW(memory, 40, 26, L"BASELINE", 8);
    SelectObject(memory, gui.small_font);
    SetTextColor(memory, RGB(77, 208, 225));
    TextOutW(memory, 40, 68, L"WINDOWS SETUP TOOLKIT  /  GRAPHICAL CONTROL PANEL",
             static_cast<int>(wcslen(L"WINDOWS SETUP TOOLKIT  /  GRAPHICAL CONTROL PANEL")));

    const Snapshot snapshot = collect_snapshot();
    const std::wstring status = snapshot.product_name + L" " + snapshot.build + L"   " +
                                (snapshot.administrator ? L"elevated" : L"standard") + L"   " +
                                snapshot.computer_name;
    SetTextColor(memory, RGB(145, 160, 174));
    TextOutW(memory, 40, 88, status.c_str(), static_cast<int>(status.size()));

    SelectObject(memory, gui.body_font);
    for (size_t index = 0; index < gui.buttons.size(); index++) {
        draw_button(memory, gui.buttons[index], gui.hover == static_cast<int>(index), gui.accepted);
    }

    HBRUSH box = CreateSolidBrush(gui.accepted ? RGB(77, 208, 225) : RGB(30, 38, 48));
    FillRect(memory, &gui.accept_rect, box);
    DeleteObject(box);
    SetTextColor(memory, RGB(200, 212, 222));
    SelectObject(memory, gui.small_font);
    const wchar_t *accept_text =
        L"I accept responsibility for the changes I approve. Use only on systems you own or administer.";
    TextOutW(memory, 82, client.bottom - 68, accept_text, static_cast<int>(wcslen(accept_text)));

    SelectObject(memory, gui.small_font);
    SetTextColor(memory, RGB(130, 146, 160));
    TextOutW(memory, 40, client.bottom - 30, gui.status.c_str(), static_cast<int>(gui.status.size()));

    BitBlt(dc, 0, 0, client.right, client.bottom, memory, 0, 0, SRCCOPY);
    SelectObject(memory, old_bitmap);
    DeleteObject(bitmap);
    DeleteDC(memory);
    EndPaint(window, &paint_struct);
}

LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
        case WM_CREATE: {
            gui.window = window;
            gui.title_font = CreateFontW(-38, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                         OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                         DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
            gui.body_font = CreateFontW(-20, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                        DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
            gui.small_font = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                         OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                         DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
            gui.status = L"Accept the responsibility notice to enable the modules.";
            RECT client;
            GetClientRect(window, &client);
            layout(client);
            gui.accept_rect = {40, client.bottom - 72, 70, client.bottom - 44};
            return 0;
        }
        case WM_PAINT:
            paint(window);
            return 0;
        case WM_SIZE: {
            RECT client;
            GetClientRect(window, &client);
            layout(client);
            gui.accept_rect = {40, client.bottom - 72, 70, client.bottom - 44};
            InvalidateRect(window, nullptr, TRUE);
            return 0;
        }
        case WM_MOUSEMOVE: {
            const int x = GET_X_LPARAM(lparam);
            const int y = GET_Y_LPARAM(lparam);
            int hover = -1;
            for (size_t index = 0; index < gui.buttons.size(); index++) {
                if (PtInRect(&gui.buttons[index].rect, POINT{x, y})) {
                    hover = static_cast<int>(index);
                    break;
                }
            }
            if (hover != gui.hover) {
                gui.hover = hover;
                InvalidateRect(window, nullptr, FALSE);
            }
            return 0;
        }
        case WM_LBUTTONUP: {
            const int x = GET_X_LPARAM(lparam);
            const int y = GET_Y_LPARAM(lparam);
            POINT point{x, y};
            if (PtInRect(&gui.accept_rect, point)) {
                gui.accepted = !gui.accepted;
                gui.status = gui.accepted ? L"Responsibility accepted. Modules are enabled."
                                          : L"Accept the responsibility notice to enable the modules.";
                InvalidateRect(window, nullptr, TRUE);
                return 0;
            }
            for (const auto &button : gui.buttons) {
                if (PtInRect(&button.rect, point)) {
                    if (!gui.accepted) {
                        gui.status = L"Accept the responsibility notice first.";
                        InvalidateRect(window, nullptr, TRUE);
                        return 0;
                    }
                    launch(button.action);
                    return 0;
                }
            }
            return 0;
        }
        case WM_KEYDOWN:
            if (wparam == VK_ESCAPE) {
                DestroyWindow(window);
            }
            return 0;
        case WM_DESTROY:
            if (gui.title_font != nullptr) {
                DeleteObject(gui.title_font);
            }
            if (gui.body_font != nullptr) {
                DeleteObject(gui.body_font);
            }
            if (gui.small_font != nullptr) {
                DeleteObject(gui.small_font);
            }
            PostQuitMessage(0);
            return 0;
        default:
            break;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

}

int run_gui() {
    FreeConsole();
    SetProcessDPIAware();

    WNDCLASSEXW window_class{};
    window_class.cbSize = sizeof(window_class);
    window_class.lpfnWndProc = window_proc;
    window_class.hInstance = GetModuleHandleW(nullptr);
    window_class.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    window_class.hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1));
    window_class.hbrBackground = CreateSolidBrush(RGB(13, 18, 24));
    window_class.lpszClassName = L"BaselineGuiWindow";
    RegisterClassExW(&window_class);

    RECT desired{0, 0, 940, 760};
    AdjustWindowRect(&desired, WS_OVERLAPPEDWINDOW, FALSE);
    HWND window = CreateWindowExW(0, L"BaselineGuiWindow", L"Baseline", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
                                  CW_USEDEFAULT, desired.right - desired.left, desired.bottom - desired.top,
                                  nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (window == nullptr) {
        return 1;
    }
    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);

    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return 0;
}

}
