#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace baseline {

struct ProcessResult {
    bool started{false};
    unsigned long exit_code{1};
    std::string output;

    bool ok() const {
        return started && exit_code == 0;
    }
};

ProcessResult run(std::wstring_view command, bool capture = true);
ProcessResult run_in(std::wstring_view command, const std::filesystem::path& directory, bool capture = true);
ProcessResult run_powershell(std::wstring_view script);
bool command_exists(std::wstring_view name);

}
