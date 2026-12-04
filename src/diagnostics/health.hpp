#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "core/console.hpp"
#include "core/outcome.hpp"

namespace baseline::health {

enum class Status {
    pass,
    warn,
    fail,
    skip
};

struct Result {
    std::wstring group;
    std::wstring name;
    std::wstring message;
    std::wstring detail;
    Status status{Status::skip};
    unsigned long long duration_ms{0};
};

struct Fix {
    std::wstring name;
    std::wstring description;
    std::function<Outcome()> apply;
};

struct Report {
    std::vector<Result> results;

    [[nodiscard]] int passed() const;
    [[nodiscard]] int warned() const;
    [[nodiscard]] int failed() const;
    [[nodiscard]] int skipped() const;
    [[nodiscard]] int score() const;
};

std::wstring status_name(Status status);
std::vector<Fix> build_fixes(const Report& report);
Report run(Console& console, const std::vector<std::wstring>& groups);
void export_text(const Report& report, const std::filesystem::path& file);
void export_json(const Report& report, const std::filesystem::path& file);
void export_html(const Report& report, const std::filesystem::path& file);

}
