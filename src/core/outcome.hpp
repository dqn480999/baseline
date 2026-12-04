#pragma once

#include <string>
#include <utility>

namespace baseline {

struct Outcome {
    bool ok{false};
    std::wstring message;

    static Outcome success(std::wstring text) {
        return {true, std::move(text)};
    }

    static Outcome failure(std::wstring text) {
        return {false, std::move(text)};
    }
};

}
