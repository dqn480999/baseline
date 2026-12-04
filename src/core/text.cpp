#include "core/text.hpp"

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <cwctype>
#include <sstream>

#include <windows.h>

namespace baseline::text {

static std::string convert_to_utf8(const std::wstring& value, UINT code_page) {
    if (value.empty()) {
        return {};
    }
    const int size = WideCharToMultiByte(code_page, 0, value.data(), static_cast<int>(value.size()), nullptr, 0,
                                         nullptr, nullptr);
    if (size <= 0) {
        return {};
    }
    std::string result(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(code_page, 0, value.data(), static_cast<int>(value.size()), result.data(), size, nullptr,
                        nullptr);
    return result;
}

static std::wstring convert_from_bytes(const std::string& value, UINT code_page) {
    if (value.empty()) {
        return {};
    }
    const int size = MultiByteToWideChar(code_page, 0, value.data(), static_cast<int>(value.size()), nullptr, 0);
    if (size <= 0) {
        return {};
    }
    std::wstring result(static_cast<std::size_t>(size), L'\0');
    MultiByteToWideChar(code_page, 0, value.data(), static_cast<int>(value.size()), result.data(), size);
    return result;
}

std::string to_utf8(std::wstring_view value) {
    return convert_to_utf8(std::wstring(value), CP_UTF8);
}

std::wstring from_utf8(std::string_view value) {
    return convert_from_bytes(std::string(value), CP_UTF8);
}

std::wstring from_ansi(std::string_view value) {
    return convert_from_bytes(std::string(value), CP_ACP);
}

std::wstring lower(std::wstring value) {
    std::transform(value.begin(), value.end(), value.begin(),
                   [](wchar_t character) { return static_cast<wchar_t>(std::towlower(character)); });
    return value;
}

std::wstring trim(std::wstring value) {
    const auto not_space = [](wchar_t character) { return std::iswspace(character) == 0; };
    value.erase(value.begin(), std::find_if(value.begin(), value.end(), not_space));
    value.erase(std::find_if(value.rbegin(), value.rend(), not_space).base(), value.end());
    return value;
}

std::wstring format_bytes(unsigned long long bytes) {
    const wchar_t* units[] = {L"B", L"KB", L"MB", L"GB", L"TB"};
    double value = static_cast<double>(bytes);
    std::size_t unit = 0;
    while (value >= 1024.0 && unit + 1 < std::size(units)) {
        value /= 1024.0;
        ++unit;
    }
    wchar_t number[32]{};
    swprintf(number, std::size(number), L"%.1f", value);
    return std::wstring(number) + L" " + units[unit];
}

std::wstring format_duration(unsigned long long milliseconds) {
    const unsigned long long total_seconds = milliseconds / 1000ULL;
    const unsigned long long days = total_seconds / 86400ULL;
    const unsigned long long hours = (total_seconds % 86400ULL) / 3600ULL;
    const unsigned long long minutes = (total_seconds % 3600ULL) / 60ULL;
    wchar_t buffer[64]{};
    if (days > 0) {
        swprintf(buffer, std::size(buffer), L"%llud %lluh %llum", days, hours, minutes);
    } else if (hours > 0) {
        swprintf(buffer, std::size(buffer), L"%lluh %llum", hours, minutes);
    } else {
        swprintf(buffer, std::size(buffer), L"%llum", minutes);
    }
    return buffer;
}

std::wstring timestamp() {
    SYSTEMTIME time{};
    GetLocalTime(&time);
    wchar_t buffer[32]{};
    swprintf(buffer, std::size(buffer), L"%04u-%02u-%02u %02u:%02u:%02u", time.wYear, time.wMonth, time.wDay,
             time.wHour, time.wMinute, time.wSecond);
    return buffer;
}


std::wstring json_escape(std::wstring_view value) {
    std::wstring result;
    result.reserve(value.size());
    for (const wchar_t character : value) {
        switch (character) {
            case L'"':
                result += L"\\\"";
                break;
            case L'\\':
                result += L"\\\\";
                break;
            case L'\n':
                result += L"\\n";
                break;
            case L'\r':
                result += L"\\r";
                break;
            case L'\t':
                result += L"\\t";
                break;
            default:
                if (character < 0x20) {
                    wchar_t buffer[8]{};
                    swprintf(buffer, std::size(buffer), L"\\u%04X", static_cast<unsigned>(character));
                    result += buffer;
                } else {
                    result += character;
                }
                break;
        }
    }
    return result;
}

std::vector<std::wstring> lines(std::string_view value) {
    std::vector<std::wstring> result;
    std::string current;
    for (const char character : value) {
        if (character == '\n') {
            result.push_back(trim(from_utf8(current)));
            current.clear();
        } else if (character != '\r') {
            current.push_back(character);
        }
    }
    if (!current.empty()) {
        result.push_back(trim(from_utf8(current)));
    }
    return result;
}

}
