#pragma once

#include <optional>
#include <string>
#include <string_view>

#include <windows.h>

namespace baseline::registry {

bool set_dword(HKEY root, std::wstring_view subkey, std::wstring_view name, DWORD value);
bool set_string(HKEY root, std::wstring_view subkey, std::wstring_view name, std::wstring_view value);
bool set_expand_string(HKEY root, std::wstring_view subkey, std::wstring_view name, std::wstring_view value);
bool remove_value(HKEY root, std::wstring_view subkey, std::wstring_view name);
bool remove_key(HKEY root, std::wstring_view subkey);
std::optional<DWORD> get_dword(HKEY root, std::wstring_view subkey, std::wstring_view name);
std::optional<std::wstring> get_string(HKEY root, std::wstring_view subkey, std::wstring_view name);
bool key_exists(HKEY root, std::wstring_view subkey);
bool any_value_contains(HKEY root, std::wstring_view subkey, std::wstring_view needle);

}
