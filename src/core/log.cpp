#include "core/log.hpp"

#include <cstdio>
#include <fstream>
#include <iterator>

#include <windows.h>

#include "core/paths.hpp"
#include "core/text.hpp"

namespace baseline {

static const wchar_t* level_name(Level level) {
    switch (level) {
        case Level::info:
            return L"INFO";
        case Level::success:
            return L"OK";
        case Level::warning:
            return L"WARN";
        case Level::error:
            return L"ERROR";
    }
    return L"INFO";
}

static std::filesystem::path& active_file() {
    static std::filesystem::path path;
    return path;
}

const std::filesystem::path& log_file() {
    if (active_file().empty()) {
        SYSTEMTIME time{};
        GetLocalTime(&time);
        wchar_t name[64]{};
        swprintf(name, std::size(name), L"baseline-%04u%02u%02u-%02u%02u%02u.log", time.wYear, time.wMonth,
                 time.wDay, time.wHour, time.wMinute, time.wSecond);
        active_file() = paths::logs_dir() / name;
    }
    return active_file();
}

void log(Level level, std::wstring_view message) {
    paths::ensure();
    std::ofstream stream(log_file(), std::ios::binary | std::ios::app);
    if (!stream) {
        return;
    }
    const std::wstring line = L"[" + text::timestamp() + L"] [" + level_name(level) + L"] " +
                              std::wstring(message) + L"\r\n";
    const std::string encoded = text::to_utf8(line);
    stream.write(encoded.data(), static_cast<std::streamsize>(encoded.size()));
}

void log_startup() {
    log(Level::info, L"Baseline started");
}

}
