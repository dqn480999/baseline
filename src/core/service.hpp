#pragma once

#include <optional>
#include <string>
#include <string_view>

#include <windows.h>

#include "core/outcome.hpp"

namespace baseline::service {

Outcome set_start_type(std::wstring_view name, DWORD start_type);
Outcome stop(std::wstring_view name);
Outcome start(std::wstring_view name);
std::optional<std::wstring> state(std::wstring_view name);
bool exists(std::wstring_view name);

}
