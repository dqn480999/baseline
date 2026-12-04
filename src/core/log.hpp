#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace baseline {

enum class Level {
    info,
    success,
    warning,
    error
};

void log(Level level, std::wstring_view message);
const std::filesystem::path& log_file();
void log_startup();

}
