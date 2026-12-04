#include "core/download.hpp"

#include <fstream>
#include <string>

#include "core/log.hpp"
#include "core/paths.hpp"
#include "core/process.hpp"
#include "core/text.hpp"

namespace baseline {

namespace {

std::wstring quote(const std::wstring& value) {
    return L"\"" + value + L"\"";
}

bool valid_download(const std::filesystem::path& file) {
    std::error_code error;
    if (!std::filesystem::exists(file, error) || error) {
        return false;
    }
    const auto size = std::filesystem::file_size(file, error);
    return !error && size > 1024;
}

}

DownloadResult download_file(const std::wstring& url, const std::wstring& filename) {
    DownloadResult result;
    paths::ensure();
    std::error_code error;
    std::filesystem::create_directories(paths::downloads_dir(), error);
    result.file = paths::downloads_dir() / filename;
    std::filesystem::remove(result.file, error);
    std::string curl_output;

    if (command_exists(L"curl")) {
        const std::wstring command = L"curl.exe -L --fail --retry 3 --connect-timeout 20 --silent --show-error -o " +
                                     quote(result.file.wstring()) + L" " + quote(url);
        const ProcessResult curl = run(command, true);
        curl_output = curl.output;
        result.output = curl.output;
        if (curl.ok() && valid_download(result.file)) {
            result.ok = true;
            result.message = L"Downloaded " + result.file.wstring();
            log(Level::success, L"Downloaded " + url);
            return result;
        }
        log(Level::warning, L"curl download failed, falling back to PowerShell");
    }

    std::wstring script = L"$ErrorActionPreference = 'Stop'\r\n";
    script += L"[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12\r\n";
    script += L"$ProgressPreference = 'SilentlyContinue'\r\n";
    script += L"$out = " + quote(result.file.wstring()) + L"\r\n";
    script += L"Invoke-WebRequest -Uri " + quote(url) +
              L" -OutFile $out -UseBasicParsing -Headers @{ 'User-Agent' = 'Mozilla/5.0 Baseline' }\r\n";
    const ProcessResult powershell = run_powershell(script);
    result.output = curl_output + "\n" + powershell.output;
    if (powershell.ok() && valid_download(result.file)) {
        result.ok = true;
        result.message = L"Downloaded " + result.file.wstring();
        log(Level::success, L"Downloaded " + url);
        return result;
    }

    result.message = L"Download failed: " + url;
    log(Level::error, L"Download failed: " + url);
    return result;
}

}
