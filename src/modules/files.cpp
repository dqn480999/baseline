#include "modules/modules.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <queue>
#include <string>
#include <vector>

#include <bcrypt.h>
#include <windows.h>

#include "core/log.hpp"
#include "core/paths.hpp"
#include "core/process.hpp"
#include "core/system.hpp"
#include "core/text.hpp"
#include "ui/widgets.hpp"

namespace baseline::modules {

namespace {

std::optional<std::wstring> sha256_file(const std::filesystem::path& file) {
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    DWORD object_size = 0;
    DWORD hash_size = 0;
    DWORD result_size = 0;
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) {
        return std::nullopt;
    }
    if (BCryptGetProperty(algorithm, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&object_size),
                          sizeof(object_size), &result_size, 0) != 0 ||
        BCryptGetProperty(algorithm, BCRYPT_HASH_LENGTH, reinterpret_cast<PUCHAR>(&hash_size), sizeof(hash_size),
                          &result_size, 0) != 0) {
        BCryptCloseAlgorithmProvider(algorithm, 0);
        return std::nullopt;
    }
    std::vector<UCHAR> object(object_size);
    std::vector<UCHAR> digest(hash_size);
    if (BCryptCreateHash(algorithm, &hash, object.data(), object_size, nullptr, 0, 0) != 0) {
        BCryptCloseAlgorithmProvider(algorithm, 0);
        return std::nullopt;
    }
    std::ifstream stream(file, std::ios::binary);
    if (!stream) {
        BCryptDestroyHash(hash);
        BCryptCloseAlgorithmProvider(algorithm, 0);
        return std::nullopt;
    }
    std::vector<char> buffer(1024 * 1024);
    while (stream) {
        stream.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const std::streamsize read = stream.gcount();
        if (read > 0 &&
            BCryptHashData(hash, reinterpret_cast<PUCHAR>(buffer.data()), static_cast<ULONG>(read), 0) != 0) {
            BCryptDestroyHash(hash);
            BCryptCloseAlgorithmProvider(algorithm, 0);
            return std::nullopt;
        }
    }
    BCryptFinishHash(hash, digest.data(), hash_size, 0);
    BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(algorithm, 0);
    wchar_t hex[65]{};
    for (DWORD i = 0; i < hash_size && i < 32; i++) {
        swprintf(hex + i * 2, 3, L"%02x", digest[i]);
    }
    return std::wstring(hex);
}

void disk_usage(Console& console) {
    console.clear();
    ui::banner(console);
    ui::heading(console, L"FILES: DISK USAGE");
    for (const auto& line : disk_summary()) {
        ui::note(console, line);
    }
    ui::pause(console);
}

void largest_files(Console& console) {
    console.clear();
    ui::banner(console);
    ui::heading(console, L"FILES: LARGEST FILES");
    const std::wstring input = ui::prompt(console, L"Folder (empty for Downloads):");
    const std::filesystem::path root = input.empty() ? paths::downloads_dir() : std::filesystem::path(input);
    std::error_code error;
    if (!std::filesystem::exists(root, error)) {
        ui::failure(console, L"Folder not found");
        ui::pause(console);
        return;
    }
    using Entry = std::pair<std::uintmax_t, std::filesystem::path>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> top;
    std::size_t visited = 0;
    for (std::filesystem::recursive_directory_iterator iterator(
             root, std::filesystem::directory_options::skip_permission_denied, error),
         end;
         iterator != end && !error && visited < 200000; iterator.increment(error), ++visited) {
        if (!iterator->is_regular_file(error) || error) {
            error.clear();
            continue;
        }
        const std::uintmax_t size = iterator->file_size(error);
        if (error) {
            error.clear();
            continue;
        }
        top.emplace(size, iterator->path());
        if (top.size() > 20) {
            top.pop();
        }
    }
    std::vector<Entry> entries;
    while (!top.empty()) {
        entries.push_back(top.top());
        top.pop();
    }
    std::sort(entries.begin(), entries.end(), [](const Entry& left, const Entry& right) {
        return left.first > right.first;
    });
    console.line();
    for (const auto& [size, path] : entries) {
        ui::note(console, text::format_bytes(size) + L"  " + path.wstring());
    }
    if (entries.empty()) {
        ui::warning(console, L"No files found");
    }
    ui::pause(console);
}

void duplicates(Console& console) {
    console.clear();
    ui::banner(console);
    ui::heading(console, L"FILES: DUPLICATES");
    const std::wstring input = ui::prompt(console, L"Folder (empty for Downloads):");
    const std::filesystem::path root = input.empty() ? paths::downloads_dir() : std::filesystem::path(input);
    std::error_code error;
    if (!std::filesystem::exists(root, error)) {
        ui::failure(console, L"Folder not found");
        ui::pause(console);
        return;
    }
    ui::note(console, L"Scanning by size, then SHA-256. This can take time.");
    std::map<std::uintmax_t, std::vector<std::filesystem::path>> by_size;
    std::size_t visited = 0;
    for (std::filesystem::recursive_directory_iterator iterator(
             root, std::filesystem::directory_options::skip_permission_denied, error),
         end;
         iterator != end && !error && visited < 20000; iterator.increment(error), ++visited) {
        if (!iterator->is_regular_file(error) || error) {
            error.clear();
            continue;
        }
        const auto size = iterator->file_size(error);
        if (error || size == 0) {
            error.clear();
            continue;
        }
        by_size[size].push_back(iterator->path());
    }
    int groups = 0;
    for (const auto& [size, paths] : by_size) {
        if (paths.size() < 2) {
            continue;
        }
        std::map<std::wstring, std::vector<std::filesystem::path>> by_hash;
        for (const auto& path : paths) {
            const auto digest = sha256_file(path);
            if (digest.has_value()) {
                by_hash[digest.value()].push_back(path);
            }
        }
        for (const auto& [digest, matches] : by_hash) {
            if (matches.size() < 2) {
                continue;
            }
            groups++;
            ui::note(console, L"Group " + std::to_wstring(groups) + L"  " + text::format_bytes(size));
            for (const auto& path : matches) {
                ui::note(console, L"  " + path.wstring());
            }
            if (groups >= 20) {
                break;
            }
        }
        if (groups >= 20) {
            break;
        }
    }
    if (groups == 0) {
        ui::success(console, L"No duplicate groups found");
    }
    ui::pause(console);
}

void hash_file(Console& console) {
    console.clear();
    ui::banner(console);
    ui::heading(console, L"FILES: SHA-256");
    const std::wstring input = ui::prompt(console, L"File path:");
    if (input.empty()) {
        return;
    }
    std::error_code error;
    if (!std::filesystem::is_regular_file(input, error)) {
        ui::failure(console, L"File not found");
        ui::pause(console);
        return;
    }
    const auto digest = sha256_file(input);
    if (digest.has_value()) {
        ui::success(console, digest.value());
    } else {
        ui::failure(console, L"Hash failed");
    }
    ui::pause(console);
}

void clean_temp(Console& console) {
    console.clear();
    ui::banner(console);
    ui::heading(console, L"FILES: TEMP CLEANUP");
    wchar_t temp[32768]{};
    const DWORD size = GetEnvironmentVariableW(L"TEMP", temp, static_cast<DWORD>(std::size(temp)));
    if (size == 0) {
        ui::failure(console, L"TEMP is not available");
        ui::pause(console);
        return;
    }
    ui::note(console, std::wstring(temp));
    if (!ui::confirm(console, L"Delete files from TEMP?", false)) {
        return;
    }
    std::error_code error;
    std::uintmax_t removed = 0;
    std::size_t count = 0;
    for (std::filesystem::recursive_directory_iterator iterator(
             std::filesystem::path(temp), std::filesystem::directory_options::skip_permission_denied, error),
         end;
         iterator != end && !error; iterator.increment(error)) {
        if (!iterator->is_regular_file(error) || error) {
            error.clear();
            continue;
        }
        const auto file_size = iterator->file_size(error);
        if (!std::filesystem::remove(iterator->path(), error) || error) {
            error.clear();
            continue;
        }
        removed += file_size;
        count++;
    }
    ui::success(console, std::to_wstring(count) + L" files, " + text::format_bytes(removed));
    ui::pause(console);
}

}

void files(Console& console) {
    while (true) {
        const std::vector<ui::MenuEntry> entries = {
            {L"Disk usage", L"Fixed disks and free space", true},
            {L"Largest files", L"Top 20 files in a folder", true},
            {L"Find duplicates", L"Size and SHA-256 matching", true},
            {L"File hash", L"SHA-256 of one file", true},
            {L"Clean TEMP", L"Delete files from the user TEMP folder", true},
            {L"Open Downloads", L"Browse the user Downloads folder", true},
            {L"Recycle Bin", L"Open the Recycle Bin", true},
        };
        const int choice = ui::menu(console, L"FILE MANAGER", entries);
        if (choice < 0) {
            return;
        }
        switch (choice) {
            case 0:
                disk_usage(console);
                break;
            case 1:
                largest_files(console);
                break;
            case 2:
                duplicates(console);
                break;
            case 3:
                hash_file(console);
                break;
            case 4:
                clean_temp(console);
                break;
            case 5:
                run(L"explorer.exe \"" + paths::downloads_dir().wstring() + L"\"", false);
                break;
            case 6:
                run(L"explorer.exe shell:RecycleBinFolder", false);
                break;
            default:
                break;
        }
    }
}

}
