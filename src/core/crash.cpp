#include "core/crash.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <iterator>
#include <new>

#include <windows.h>

#include "core/log.hpp"
#include "core/paths.hpp"
#include "core/text.hpp"

namespace baseline {

namespace {

LONG WINAPI write_crash_report(EXCEPTION_POINTERS* info) {
    paths::ensure();
    SYSTEMTIME time{};
    GetLocalTime(&time);
    wchar_t name[96]{};
    swprintf(name, std::size(name), L"crash-%04u%02u%02u-%02u%02u%02u.txt", time.wYear, time.wMonth, time.wDay,
             time.wHour, time.wMinute, time.wSecond);
    const std::filesystem::path file = paths::logs_dir() / name;

    wchar_t body[1024]{};
    const unsigned long code = info != nullptr && info->ExceptionRecord != nullptr
                                   ? info->ExceptionRecord->ExceptionCode
                                   : 0;
    const unsigned long long address = info != nullptr && info->ExceptionRecord != nullptr
                                           ? reinterpret_cast<unsigned long long>(
                                                 info->ExceptionRecord->ExceptionAddress)
                                           : 0;
    swprintf(body, std::size(body),
             L"Baseline crash report\r\n"
             L"Time: %04u-%02u-%02u %02u:%02u:%02u\r\n"
             L"Exception: 0x%08lX\r\n"
             L"Address: 0x%llX\r\n",
             time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond, code, address);

    HANDLE handle = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                                nullptr);
    if (handle != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        const DWORD size = static_cast<DWORD>(wcslen(body) * sizeof(wchar_t));
        WriteFile(handle, body, size, &written, nullptr);
        CloseHandle(handle);
    }
    log(Level::error, L"Unhandled exception 0x" + std::to_wstring(code));
    return EXCEPTION_EXECUTE_HANDLER;
}

void handle_terminate() {
    log(Level::error, L"Terminate handler invoked");
    TerminateProcess(GetCurrentProcess(), 1);
}

void handle_invalid_parameter(const wchar_t*, const wchar_t*, const wchar_t*, unsigned int, std::uintptr_t) {
    log(Level::error, L"Invalid CRT parameter");
}

void handle_new_failure() {
    log(Level::error, L"Out of memory");
    throw std::bad_alloc();
}

}

void install_crash_handler() {
    SetUnhandledExceptionFilter(write_crash_report);
    std::set_terminate(handle_terminate);
    std::set_new_handler(handle_new_failure);
    _set_invalid_parameter_handler(handle_invalid_parameter);
}

}
