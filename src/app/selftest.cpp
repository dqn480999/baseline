#include "app/selftest.hpp"

#include <array>
#include <filesystem>
#include <fstream>
#include <string>

#include <windows.h>

#include "core/console.hpp"
#include "core/lowlevel.hpp"
#include "core/paths.hpp"
#include "core/process.hpp"
#include "core/registry.hpp"
#include "core/text.hpp"
#include "ui/widgets.hpp"

namespace baseline {

namespace {

int failures = 0;

void check(Console& console, const std::wstring& name, bool condition, const std::wstring& detail = L"") {
    if (condition) {
        ui::success(console, name);
    } else {
        ui::failure(console, name + (detail.empty() ? L"" : L": " + detail));
        ++failures;
    }
}

}

int run_self_test() {
    Console console;
    ui::banner(console);
    ui::heading(console, L"SELF TEST");

    const std::wstring sample = L"Baseline \u041f\u0440\u0438\u0432\u0435\u0442 \u03a9";
    const std::wstring roundtrip = text::from_utf8(text::to_utf8(sample));
    check(console, L"UTF-8 roundtrip", roundtrip == sample);

    check(console, L"JSON escaping", text::json_escape(L"a\"b\\c") == L"a\\\"b\\\\c");

    paths::ensure();
    check(console, L"ProgramData layout", std::filesystem::exists(paths::logs_dir()) &&
                                              std::filesystem::exists(paths::reports_dir()) &&
                                              std::filesystem::exists(paths::cache_dir()));

    const std::filesystem::path probe = paths::cache_dir() / L"selftest.txt";
    {
        std::ofstream stream(probe, std::ios::binary | std::ios::trunc);
        stream << "baseline";
    }
    bool file_ok = false;
    if (std::filesystem::exists(probe)) {
        std::ifstream stream(probe, std::ios::binary);
        std::string content;
        stream >> content;
        file_ok = content == "baseline";
    }
    std::error_code error;
    std::filesystem::remove(probe, error);
    check(console, L"File read and write", file_ok);

    const std::wstring key = L"Software\\Baseline\\SelfTest";
    const bool written = registry::set_dword(HKEY_CURRENT_USER, key, L"Value", 42);
    const auto read = registry::get_dword(HKEY_CURRENT_USER, key, L"Value");
    registry::remove_key(HKEY_CURRENT_USER, L"Software\\Baseline\\SelfTest");
    check(console, L"Registry write and read", written && read.has_value() && read.value() == 42);

    check(console, L"Command discovery", command_exists(L"cmd"));
    const std::filesystem::path flood = paths::cache_dir() / L"flood.txt";
    {
        std::ofstream stream(flood, std::ios::binary | std::ios::trunc);
        const std::string line(120, 'x');
        for (int index = 0; index < 5000; ++index) {
            stream << line << '\n';
        }
    }
    const ProcessResult captured = run(L"cmd.exe /c type \"" + flood.wstring() + L"\"", true);
    std::filesystem::remove(flood, error);
    const std::uint64_t first_tsc = read_tsc();
    volatile unsigned long spin = 0;
    for (unsigned long index = 0; index < 100000; ++index) {
        spin += index;
    }
    const std::uint64_t second_tsc = read_tsc();
    check(console, L"RDTSC monotonic", second_tsc >= first_tsc && spin > 0);

    std::array<unsigned char, 32> wipe{};
    wipe.fill(0xA5);
    secure_wipe(wipe.data(), wipe.size());
    bool wiped = true;
    for (const unsigned char byte : wipe) {
        wiped = wiped && byte == 0;
    }
    check(console, L"Secure wipe", wiped);

    check(console, L"CPUID vendor", !cpu_info().vendor.empty());

    check(console, L"Large output capture", captured.ok() && captured.output.size() > 400000,
          std::to_wstring(captured.output.size()));



    ui::footer(console, failures == 0 ? L"All checks passed" : std::to_wstring(failures) + L" checks failed");
    return failures == 0 ? 0 : 1;
}

}
