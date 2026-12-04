#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace baseline::text {

std::string to_utf8(std::wstring_view value);
std::wstring from_utf8(std::string_view value);
std::wstring from_ansi(std::string_view value);
std::wstring lower(std::wstring value);
std::wstring trim(std::wstring value);
std::wstring format_bytes(unsigned long long bytes);
std::wstring format_duration(unsigned long long milliseconds);
std::wstring timestamp();
std::wstring json_escape(std::wstring_view value);
std::vector<std::wstring> lines(std::string_view value);

}
