#include <exception>
#include <string>

#include <windows.h>

#include "app/application.hpp"
#include "app/gui.hpp"
#include "app/selftest.hpp"
#include "core/console.hpp"
#include "core/crash.hpp"
#include "core/download.hpp"
#include "core/paths.hpp"
#include "core/process.hpp"
#include "core/registry.hpp"
#include "core/system.hpp"
#include "core/text.hpp"
#include "modules/modules.hpp"
#include "ui/widgets.hpp"

namespace {

int check_environment() {
    baseline::Console console;
    baseline::ui::banner(console);
    baseline::ui::heading(console, L"ENVIRONMENT CHECK");
    const baseline::Snapshot snapshot = baseline::collect_snapshot();
    baseline::ui::note(console, L"Elevated process: " + std::wstring(snapshot.administrator ? L"yes" : L"no"));
    baseline::ui::note(console, L"Administrator account: " +
                                    std::wstring(snapshot.user_administrator ? L"yes" : L"no"));
    baseline::ui::note(console, L"Windows: " + snapshot.product_name + L" " + snapshot.build);
    baseline::ui::note(console, L"PowerShell: " + std::wstring(baseline::command_exists(L"powershell") ? L"yes" : L"no"));
    baseline::ui::note(console, L"winget: " + std::wstring(baseline::command_exists(L"winget") ? L"yes" : L"no"));
    baseline::ui::note(console, L"Logs: " + baseline::paths::logs_dir().wstring());
    return 0;
}

}

int main(int argc, char** argv) {
    baseline::install_crash_handler();
    const auto palette = baseline::registry::get_dword(HKEY_CURRENT_USER, L"Software\\Baseline", L"Palette");
    if (palette.has_value() && palette.value() <= 3) {
        baseline::set_palette(static_cast<baseline::Palette>(palette.value()));
    }
    try {
        bool gui_mode = false;
        bool accepted = false;
        std::string module;
        for (int i = 1; i < argc; i++) {
            const std::string argument = argv[i];
            if (argument == "--gui") {
                gui_mode = true;
            } else if (argument == "--accepted") {
                accepted = true;
            } else if (argument == "--module" && i + 1 < argc) {
                module = argv[++i];
            }
        }
        if (gui_mode) {
            return baseline::run_gui();
        }
        if (!module.empty()) {
            if (!accepted) {
                baseline::Console console;
                console.line(L"Module launch requires --accepted");
                return 2;
            }
            baseline::Console console;
            console.title(L"Baseline");
            if (module == "quick") {
                baseline::modules::quick_setup(console);
            } else if (module == "debloat") {
                baseline::modules::debloat(console);
            } else if (module == "deep") {
                baseline::modules::deep_cleanup(console);
            } else if (module == "performance") {
                baseline::modules::performance(console);
            } else if (module == "health") {
                baseline::modules::health_check(console);
            } else if (module == "internet") {
                baseline::modules::internet(console);
            } else if (module == "files") {
                baseline::modules::files(console);
            } else if (module == "software") {
                baseline::modules::software(console);
            } else {
                console.line(L"Unknown module: " + baseline::text::from_utf8(module));
                return 2;
            }
            return 0;
        }
        if (argc > 1) {
            const std::string flag = argv[1];
            if (flag == "--download-test") {
                baseline::Console console;
                if (argc < 3) {
                    console.line(L"usage: baseline.exe --download-test <url>");
                    return 2;
                }
                const baseline::DownloadResult result =
                    baseline::download_file(baseline::text::from_utf8(argv[2]), L"baseline-download-test.bin");
                if (result.ok) {
                    console.line(L"OK: " + result.file.wstring());
                    return 0;
                }
                console.line(L"FAILED: " + result.message);
                for (const auto& line : baseline::text::lines(result.output)) {
                    console.line(line);
                }
                return 1;
            }
            if (flag == "--winget-test") {
                baseline::Console console;
                const auto print = [&console](const std::wstring& command) {
                    console.line(L"> " + command);
                    const baseline::ProcessResult result = baseline::run(command, true);
                    for (const auto& line : baseline::text::lines(result.output)) {
                        console.line(L"  " + line);
                    }
                };
                print(L"where winget");
                print(L"winget --version");
                print(L"winget source list");
                return 0;
            }
            if (flag == "--self-test") {
                return baseline::run_self_test();
            }
            if (flag == "--guard") {
                return baseline::modules::guard_silent();
            }
            if (flag == "--check") {
                return check_environment();
            }
            if (flag == "--version") {
                baseline::Console console;
                console.line(L"Baseline 1.13.0 by daqn4809");
                return 0;
            }
        }
        baseline::Console console;
        baseline::Application application(console);
        return application.run();
    } catch (const std::exception& error) {
        const std::wstring message = L"Baseline stopped: " + baseline::text::from_utf8(error.what());
        MessageBoxW(nullptr, message.c_str(), L"Baseline", MB_OK | MB_ICONERROR);
        return 1;
    } catch (...) {
        MessageBoxW(nullptr, L"Baseline stopped with an unknown error.", L"Baseline", MB_OK | MB_ICONERROR);
        return 1;
    }
}
