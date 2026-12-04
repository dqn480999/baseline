#pragma once

#include <filesystem>

namespace baseline::paths {

std::filesystem::path executable();
std::filesystem::path data_dir();
std::filesystem::path logs_dir();
std::filesystem::path reports_dir();
std::filesystem::path cache_dir();
std::filesystem::path zapret_dir();
std::filesystem::path downloads_dir();
void ensure();

}
