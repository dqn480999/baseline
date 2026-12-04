#pragma once

#include <filesystem>
#include <string>

namespace baseline {

struct DownloadResult {
    bool ok{false};
    std::filesystem::path file;
    std::string output;
    std::wstring message;
};

DownloadResult download_file(const std::wstring& url, const std::wstring& filename);

}
