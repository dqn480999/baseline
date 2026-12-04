#include "core/process.hpp"

#include <array>
#include <atomic>
#include <cstdio>
#include <fstream>
#include <string>

#include <windows.h>

#include "core/paths.hpp"
#include "core/text.hpp"

namespace baseline {

namespace {

struct DrainState {
    HANDLE pipe{nullptr};
    std::string data;
};

std::string drain_pipe(HANDLE pipe) {
    std::string data;
    std::array<char, 4096> buffer{};
    DWORD available = 0;
    while (ReadFile(pipe, buffer.data(), static_cast<DWORD>(buffer.size()), &available, nullptr) && available > 0) {
        data.append(buffer.data(), available);
    }
    return data;
}

DWORD WINAPI drain_entry(LPVOID parameter) {
    auto* state = static_cast<DrainState*>(parameter);
    state->data = drain_pipe(state->pipe);
    return 0;
}

bool valid_utf8(std::string_view value) {
    std::size_t index = 0;
    while (index < value.size()) {
        const unsigned char byte = static_cast<unsigned char>(value[index]);
        std::size_t length = 0;
        if (byte < 0x80) {
            length = 1;
        } else if ((byte & 0xE0) == 0xC0) {
            length = 2;
        } else if ((byte & 0xF0) == 0xE0) {
            length = 3;
        } else if ((byte & 0xF8) == 0xF0) {
            length = 4;
        } else {
            return false;
        }
        if (index + length > value.size()) {
            return false;
        }
        for (std::size_t offset = 1; offset < length; ++offset) {
            if ((static_cast<unsigned char>(value[index + offset]) & 0xC0) != 0x80) {
                return false;
            }
        }
        index += length;
    }
    return true;
}

std::string decode_console(const std::string& value) {
    if (value.empty() || valid_utf8(value)) {
        return value;
    }
    const int size = MultiByteToWideChar(CP_OEMCP, 0, value.data(), static_cast<int>(value.size()), nullptr, 0);
    if (size <= 0) {
        return value;
    }
    std::wstring wide(static_cast<std::size_t>(size), L'\0');
    MultiByteToWideChar(CP_OEMCP, 0, value.data(), static_cast<int>(value.size()), wide.data(), size);
    return text::to_utf8(wide);
}

}

namespace {

ProcessResult run_internal(std::wstring_view command, const wchar_t* directory, bool capture) {
    ProcessResult result;
    SECURITY_ATTRIBUTES attributes{};
    attributes.nLength = sizeof(attributes);
    attributes.bInheritHandle = TRUE;

    HANDLE pipe_read = nullptr;
    HANDLE pipe_write = nullptr;
    if (capture) {
        if (!CreatePipe(&pipe_read, &pipe_write, &attributes, 0)) {
            return result;
        }
        SetHandleInformation(pipe_read, HANDLE_FLAG_INHERIT, 0);
    }

    HANDLE null_input = INVALID_HANDLE_VALUE;
    if (capture) {
        null_input = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &attributes, OPEN_EXISTING,
                                 0, nullptr);
    }

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = capture && null_input != INVALID_HANDLE_VALUE ? null_input : GetStdHandle(STD_INPUT_HANDLE);
    startup.hStdOutput = capture ? pipe_write : GetStdHandle(STD_OUTPUT_HANDLE);
    startup.hStdError = capture ? pipe_write : GetStdHandle(STD_ERROR_HANDLE);

    PROCESS_INFORMATION process{};
    std::wstring mutable_command(command);
    const DWORD flags = capture ? CREATE_NO_WINDOW : 0;
    const BOOL created = CreateProcessW(nullptr, mutable_command.data(), nullptr, nullptr, capture ? TRUE : FALSE,
                                        flags, nullptr, directory, &startup, &process);
    if (null_input != INVALID_HANDLE_VALUE) {
        CloseHandle(null_input);
    }
    if (!created) {
        if (pipe_read != nullptr) {
            CloseHandle(pipe_read);
        }
        if (pipe_write != nullptr) {
            CloseHandle(pipe_write);
        }
        return result;
    }

    if (pipe_write != nullptr) {
        CloseHandle(pipe_write);
    }

    DrainState drain{pipe_read, {}};
    HANDLE drain_thread = nullptr;
    if (capture) {
        drain_thread = CreateThread(nullptr, 0, drain_entry, &drain, 0, nullptr);
        if (drain_thread == nullptr) {
            drain.data = drain_pipe(pipe_read);
        }
    }

    WaitForSingleObject(process.hProcess, INFINITE);

    if (capture) {
        if (drain_thread != nullptr) {
            const DWORD drained = WaitForSingleObject(drain_thread, 5000);
            if (drained == WAIT_TIMEOUT) {
                CancelSynchronousIo(drain_thread);
                if (WaitForSingleObject(drain_thread, 1000) == WAIT_TIMEOUT && pipe_read != nullptr) {
                    CloseHandle(pipe_read);
                    pipe_read = nullptr;
                    WaitForSingleObject(drain_thread, 1000);
                }
            }
            CloseHandle(drain_thread);
        }
        result.output = decode_console(drain.data);
    }

    DWORD code = 1;
    GetExitCodeProcess(process.hProcess, &code);
    result.exit_code = code;
    result.started = true;

    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    if (pipe_read != nullptr) {
        CloseHandle(pipe_read);
    }
    return result;
}

}

ProcessResult run(std::wstring_view command, bool capture) {
    return run_internal(command, nullptr, capture);
}

ProcessResult run_in(std::wstring_view command, const std::filesystem::path& directory, bool capture) {
    return run_internal(command, directory.c_str(), capture);
}

ProcessResult run_powershell(std::wstring_view script) {
    paths::ensure();
    static std::atomic<unsigned long> counter{0};
    const unsigned long identifier = counter.fetch_add(1) + 1;
    wchar_t name[64]{};
    swprintf(name, std::size(name), L"task-%lu-%lu.ps1", GetCurrentProcessId(), identifier);
    const std::filesystem::path file = paths::cache_dir() / name;

    {
        std::ofstream stream(file, std::ios::binary | std::ios::trunc);
        if (!stream) {
            ProcessResult result;
            result.output = "unable to create script";
            return result;
        }
        const unsigned char bom[] = {0xEF, 0xBB, 0xBF};
        stream.write(reinterpret_cast<const char*>(bom), sizeof(bom));
        const std::string encoded = text::to_utf8(script);
        stream.write(encoded.data(), static_cast<std::streamsize>(encoded.size()));
    }

    std::wstring command = L"powershell.exe -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File \"";
    command += file.wstring();
    command += L"\"";
    ProcessResult result = run(command, true);
    std::error_code error;
    std::filesystem::remove(file, error);
    return result;
}

bool command_exists(std::wstring_view name) {
    std::wstring command = L"where ";
    command += std::wstring(name);
    const ProcessResult result = run(command, true);
    return result.ok();
}

}
