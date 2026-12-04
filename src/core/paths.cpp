#include "core/paths.hpp"

#include <cstdlib>

#include <windows.h>

namespace baseline::paths {

static std::filesystem::path environment_path(const wchar_t* name, const wchar_t* fallback) {
    wchar_t buffer[32768]{};
    const DWORD size = GetEnvironmentVariableW(name, buffer, static_cast<DWORD>(std::size(buffer)));
    if (size > 0 && size < std::size(buffer)) {
        return std::filesystem::path(buffer);
    }
    return std::filesystem::path(fallback);
}

std::filesystem::path executable() {
    wchar_t buffer[32768]{};
    const DWORD size = GetModuleFileNameW(nullptr, buffer, static_cast<DWORD>(std::size(buffer)));
    if (size > 0 && size < std::size(buffer)) {
        return std::filesystem::path(buffer);
    }
    return {};
}

std::filesystem::path data_dir() {
    return environment_path(L"ProgramData", L"C:\\ProgramData") / L"Baseline";
}

std::filesystem::path logs_dir() {
    return data_dir() / L"logs";
}

std::filesystem::path reports_dir() {
    return data_dir() / L"reports";
}

std::filesystem::path cache_dir() {
    return data_dir() / L"cache";
}

std::filesystem::path zapret_dir() {
    return data_dir() / L"zapret";
}

std::filesystem::path downloads_dir() {
    return environment_path(L"USERPROFILE", L"C:\\Users\\Public") / L"Downloads";
}

void ensure() {
    std::error_code error;
    std::filesystem::create_directories(logs_dir(), error);
    std::filesystem::create_directories(reports_dir(), error);
    std::filesystem::create_directories(cache_dir(), error);
}

}
