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
DownloadResult download_github_asset(const std::wstring& repository, const std::wstring& pattern,
                                     const std::wstring& filename);
DownloadResult download_index_asset(const std::wstring& index_url, const std::wstring& pattern,
                                    const std::wstring& filename);

}
