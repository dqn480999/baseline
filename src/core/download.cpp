#include "core/download.hpp"

#include <string>
#include <vector>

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

bool contains_ci(const std::wstring& haystack, const std::wstring& needle) {
    return text::lower(haystack).find(text::lower(needle)) != std::wstring::npos;
}

std::vector<std::wstring> github_urls(const std::string& json) {
    std::vector<std::wstring> urls;
    const std::string marker = "\"browser_download_url\":";
    std::size_t position = 0;
    while ((position = json.find(marker, position)) != std::string::npos) {
        position += marker.size();
        const std::size_t start = json.find('"', position);
        if (start == std::string::npos) {
            break;
        }
        const std::size_t end = json.find('"', start + 1);
        if (end == std::string::npos) {
            break;
        }
        std::string value = json.substr(start + 1, end - start - 1);
        std::string unescaped;
        for (std::size_t index = 0; index < value.size(); ++index) {
            if (value[index] == '\\' && index + 1 < value.size() && value[index + 1] == '/') {
                unescaped += '/';
                ++index;
            } else {
                unescaped += value[index];
            }
        }
        urls.push_back(text::from_utf8(unescaped));
        position = end + 1;
    }
    return urls;
}

std::string http_get_text(const std::wstring& url) {
    if (command_exists(L"curl")) {
        const ProcessResult curl =
            run(L"curl.exe -s -L --max-time 30 -H \"User-Agent: Baseline\" " + quote(url), true);
        if (!curl.output.empty()) {
            return curl.output;
        }
    }

    std::wstring script = L"$ErrorActionPreference = 'Stop'\r\n";
    script += L"[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12\r\n";
    script += L"$client = New-Object System.Net.WebClient\r\n";
    script += L"$client.Headers.Add('User-Agent', 'Baseline')\r\n";
    script += L"$client.DownloadString(" + quote(url) + L")\r\n";
    return run_powershell(script).output;
}

bool attempt(DownloadResult& result, const ProcessResult& process, const wchar_t* method) {
    if (process.ok() && valid_download(result.file)) {
        result.ok = true;
        result.message = L"Downloaded " + result.file.wstring();
        log(Level::success, L"Downloaded via " + std::wstring(method) + L": " + result.file.wstring());
        return true;
    }
    result.output += "\n[" + text::to_utf8(std::wstring(method)) + "]\n" + process.output;
    return false;
}

}

DownloadResult download_file(const std::wstring& url, const std::wstring& filename) {
    DownloadResult result;
    paths::ensure();
    std::error_code error;
    std::filesystem::create_directories(paths::downloads_dir(), error);
    result.file = paths::downloads_dir() / filename;
    std::filesystem::remove(result.file, error);

    if (command_exists(L"curl")) {
        const std::wstring command = L"curl.exe -L --fail --retry 3 --connect-timeout 20 --max-time 600 "
                                     L"--silent --show-error -o " +
                                     quote(result.file.wstring()) + L" " + quote(url);
        if (attempt(result, run(command, true), L"curl")) {
            return result;
        }
    }

    std::wstring webclient = L"$ErrorActionPreference = 'Stop'\r\n";
    webclient += L"[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12\r\n";
    webclient += L"$client = New-Object System.Net.WebClient\r\n";
    webclient += L"$client.Headers.Add('User-Agent', 'Mozilla/5.0 Baseline')\r\n";
    webclient += L"$client.DownloadFile(" + quote(url) + L", " + quote(result.file.wstring()) + L")\r\n";
    if (attempt(result, run_powershell(webclient), L"WebClient")) {
        return result;
    }

    std::wstring bits = L"$ErrorActionPreference = 'Stop'\r\n";
    bits += L"try { Import-Module BitsTransfer -ErrorAction Stop; ";
    bits += L"Start-BitsTransfer -Source " + quote(url) + L" -Destination " + quote(result.file.wstring()) +
            L" -TransferType Download -ErrorAction Stop } catch { exit 1 }\r\n";
    if (attempt(result, run_powershell(bits), L"BITS")) {
        return result;
    }

    const std::wstring bitsadmin = L"bitsadmin.exe /transfer BaselineDownload /download /priority normal " +
                                   quote(url) + L" " + quote(result.file.wstring());
    if (attempt(result, run(bitsadmin, true), L"bitsadmin")) {
        return result;
    }

    const std::wstring certutil =
        L"certutil.exe -urlcache -split -f " + quote(url) + L" " + quote(result.file.wstring());
    if (attempt(result, run(certutil, true), L"certutil")) {
        return result;
    }

    std::wstring winhttp = L"$ErrorActionPreference = 'Stop'\r\n";
    winhttp += L"[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12\r\n";
    winhttp += L"$http = New-Object -ComObject WinHttp.WinHttpRequest.5.1\r\n";
    winhttp += L"$http.Open('GET', " + quote(url) + L", $false)\r\n";
    winhttp += L"$http.Send()\r\n";
    winhttp += L"if ($http.Status -lt 200 -or $http.Status -ge 300) { throw ('HTTP ' + $http.Status) }\r\n";
    winhttp += L"[IO.File]::WriteAllBytes(" + quote(result.file.wstring()) + L", $http.ResponseBody)\r\n";
    if (attempt(result, run_powershell(winhttp), L"WinHTTP")) {
        return result;
    }

    result.message = L"Download failed: " + url;
    log(Level::error, L"Download failed: " + url);
    return result;
}

DownloadResult download_github_asset(const std::wstring& repository, const std::wstring& pattern,
                                     const std::wstring& filename) {
    DownloadResult result;
    const std::wstring api = L"https://api.github.com/repos/" + repository + L"/releases/latest";
    const std::string json = http_get_text(api);

    std::vector<std::wstring> urls;
    if (json.find("browser_download_url") != std::string::npos) {
        urls = github_urls(json);
    } else {
        for (const auto& line : text::lines(json)) {
            if (line.rfind(L"http", 0) == 0) {
                urls.push_back(line);
            }
        }
    }
    if (urls.empty()) {
        result.message = L"No release assets found for " + repository;
        return result;
    }

    const std::wstring lowered_pattern = text::lower(pattern);
    std::wstring chosen;
    for (const auto& url : urls) {
        if (!contains_ci(url, lowered_pattern)) {
            continue;
        }
        if (chosen.empty()) {
            chosen = url;
        }
        if (contains_ci(url, L"x64") || contains_ci(url, L"64-bit")) {
            chosen = url;
            break;
        }
    }
    if (chosen.empty()) {
        result.message = L"No matching asset for " + repository;
        return result;
    }
    return download_file(chosen, filename);
}

DownloadResult download_index_asset(const std::wstring& index_url, const std::wstring& pattern,
                                    const std::wstring& filename) {
    DownloadResult result;
    const std::string html = http_get_text(index_url);
    const std::size_t scheme_end = index_url.find(L"://");
    const std::size_t host_end = scheme_end == std::wstring::npos
                                     ? std::wstring::npos
                                     : index_url.find(L'/', scheme_end + 3);
    const std::wstring origin = host_end == std::wstring::npos ? index_url : index_url.substr(0, host_end);

    std::size_t position = 0;
    while ((position = html.find("href=\"", position)) != std::string::npos) {
        position += 6;
        const std::size_t end = html.find('"', position);
        if (end == std::string::npos) {
            break;
        }
        std::string link = html.substr(position, end - position);
        std::string cleaned;
        for (std::size_t index = 0; index < link.size(); ++index) {
            if (link.compare(index, 5, "&amp;") == 0) {
                cleaned += '&';
                index += 4;
            } else {
                cleaned += link[index];
            }
        }
        std::wstring wide = text::from_utf8(cleaned);
        if (!contains_ci(wide, pattern)) {
            position = end + 1;
            continue;
        }
        if (wide.rfind(L"http", 0) != 0) {
            if (!wide.empty() && wide.front() == L'/') {
                wide = origin + wide;
            } else {
                wide = index_url + wide;
            }
        }
        return download_file(wide, filename);
    }
    result.message = L"No matching file on " + index_url;
    return result;
}

}
