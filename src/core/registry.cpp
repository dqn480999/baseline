#include "core/registry.hpp"

#include <algorithm>
#include <iterator>
#include <cwctype>
#include <vector>

#include "core/text.hpp"

namespace baseline::registry {

namespace {

constexpr REGSAM access_flags = KEY_SET_VALUE | KEY_WOW64_64KEY;
constexpr REGSAM read_flags = KEY_QUERY_VALUE | KEY_WOW64_64KEY;

bool set_value(HKEY root, std::wstring_view subkey, std::wstring_view name, DWORD type, const BYTE* data,
               DWORD size) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(root, std::wstring(subkey).c_str(), 0, nullptr, 0, access_flags, nullptr, &key, nullptr) !=
        ERROR_SUCCESS) {
        return false;
    }
    const LSTATUS status = RegSetValueExW(key, std::wstring(name).c_str(), 0, type, data, size);
    RegCloseKey(key);
    return status == ERROR_SUCCESS;
}

}

bool set_dword(HKEY root, std::wstring_view subkey, std::wstring_view name, DWORD value) {
    return set_value(root, subkey, name, REG_DWORD, reinterpret_cast<const BYTE*>(&value), sizeof(value));
}

bool set_string(HKEY root, std::wstring_view subkey, std::wstring_view name, std::wstring_view value) {
    const DWORD size = static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t));
    return set_value(root, subkey, name, REG_SZ, reinterpret_cast<const BYTE*>(value.data()), size);
}

bool set_expand_string(HKEY root, std::wstring_view subkey, std::wstring_view name, std::wstring_view value) {
    const DWORD size = static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t));
    return set_value(root, subkey, name, REG_EXPAND_SZ, reinterpret_cast<const BYTE*>(value.data()), size);
}

bool remove_value(HKEY root, std::wstring_view subkey, std::wstring_view name) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(root, std::wstring(subkey).c_str(), 0, access_flags, &key) != ERROR_SUCCESS) {
        return false;
    }
    const LSTATUS status = RegDeleteValueW(key, std::wstring(name).c_str());
    RegCloseKey(key);
    return status == ERROR_SUCCESS;
}

bool remove_key(HKEY root, std::wstring_view subkey) {
    const LSTATUS status = RegDeleteKeyExW(root, std::wstring(subkey).c_str(), KEY_WOW64_64KEY, 0);
    return status == ERROR_SUCCESS;
}


bool any_value_contains(HKEY root, std::wstring_view subkey, std::wstring_view needle) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(root, std::wstring(subkey).c_str(), 0, KEY_READ | KEY_WOW64_64KEY, &key) != ERROR_SUCCESS) {
        return false;
    }
    const std::wstring lowered_needle = text::lower(std::wstring(needle));
    wchar_t name[16384]{};
    BYTE data[32768]{};
    DWORD index = 0;
    bool found = false;
    while (true) {
        DWORD name_size = static_cast<DWORD>(std::size(name));
        DWORD data_size = static_cast<DWORD>(std::size(data));
        DWORD type = 0;
        const LSTATUS status = RegEnumValueW(key, index, name, &name_size, nullptr, &type, data, &data_size);
        if (status == ERROR_NO_MORE_ITEMS) {
            break;
        }
        if (status == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ) && data_size >= sizeof(wchar_t)) {
            const std::wstring value(reinterpret_cast<const wchar_t*>(data),
                                     data_size / sizeof(wchar_t));
            if (text::lower(value).find(lowered_needle) != std::wstring::npos) {
                found = true;
                break;
            }
        }
        ++index;
    }
    RegCloseKey(key);
    return found;
}

std::optional<DWORD> get_dword(HKEY root, std::wstring_view subkey, std::wstring_view name) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(root, std::wstring(subkey).c_str(), 0, read_flags, &key) != ERROR_SUCCESS) {
        return std::nullopt;
    }
    DWORD value = 0;
    DWORD size = sizeof(value);
    DWORD type = 0;
    const LSTATUS status = RegQueryValueExW(key, std::wstring(name).c_str(), nullptr, &type,
                                            reinterpret_cast<BYTE*>(&value), &size);
    RegCloseKey(key);
    if (status == ERROR_SUCCESS && type == REG_DWORD) {
        return value;
    }
    return std::nullopt;
}

std::optional<std::wstring> get_string(HKEY root, std::wstring_view subkey, std::wstring_view name) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(root, std::wstring(subkey).c_str(), 0, read_flags, &key) != ERROR_SUCCESS) {
        return std::nullopt;
    }
    DWORD size = 0;
    DWORD type = 0;
    if (RegQueryValueExW(key, std::wstring(name).c_str(), nullptr, &type, nullptr, &size) != ERROR_SUCCESS ||
        (type != REG_SZ && type != REG_EXPAND_SZ) || size < sizeof(wchar_t)) {
        RegCloseKey(key);
        return std::nullopt;
    }
    std::vector<wchar_t> buffer(size / sizeof(wchar_t) + 1, L'\0');
    const LSTATUS status = RegQueryValueExW(key, std::wstring(name).c_str(), nullptr, &type,
                                            reinterpret_cast<BYTE*>(buffer.data()), &size);
    RegCloseKey(key);
    if (status != ERROR_SUCCESS) {
        return std::nullopt;
    }
    return std::wstring(buffer.data());
}

bool key_exists(HKEY root, std::wstring_view subkey) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(root, std::wstring(subkey).c_str(), 0, KEY_READ | KEY_WOW64_64KEY, &key) != ERROR_SUCCESS) {
        return false;
    }
    RegCloseKey(key);
    return true;
}

}
