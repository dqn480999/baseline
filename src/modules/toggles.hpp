#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "core/console.hpp"
#include "core/outcome.hpp"

namespace baseline::modules {

struct Toggle {
    std::wstring label;
    std::wstring hint;
    std::function<Outcome()> apply;
};

void run_toggles(Console& console, std::wstring_view title, std::wstring_view intro,
                 const std::vector<Toggle>& toggles, bool dangerous = false);

}
