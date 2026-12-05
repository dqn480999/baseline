#include "core/service.hpp"

#include <string>

#include "core/registry.hpp"

namespace baseline::service {

namespace {

class Manager {
public:
    Manager() : handle_(OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT)) {}
    ~Manager() {
        if (handle_ != nullptr) {
            CloseServiceHandle(handle_);
        }
    }

    Manager(const Manager&) = delete;
    Manager& operator=(const Manager&) = delete;

    [[nodiscard]] SC_HANDLE get() const {
        return handle_;
    }

private:
    SC_HANDLE handle_{nullptr};
};

class Handle {
public:
    explicit Handle(SC_HANDLE handle) : handle_(handle) {}
    ~Handle() {
        if (handle_ != nullptr) {
            CloseServiceHandle(handle_);
        }
    }

    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;

    [[nodiscard]] SC_HANDLE get() const {
        return handle_;
    }

    [[nodiscard]] bool valid() const {
        return handle_ != nullptr;
    }

private:
    SC_HANDLE handle_{nullptr};
};

}

static Outcome set_start_registry(std::wstring_view name, DWORD start_type) {
    const std::wstring key = L"SYSTEM\\CurrentControlSet\\Services\\" + std::wstring(name);
    if (!registry::key_exists(HKEY_LOCAL_MACHINE, key)) {
        return Outcome::failure(L"Service not found: " + std::wstring(name));
    }
    if (!registry::set_dword(HKEY_LOCAL_MACHINE, key, L"Start", start_type)) {
        return Outcome::failure(L"Cannot change service registry: " + std::wstring(name));
    }
    return Outcome::success(L"Service start type written to registry: " + std::wstring(name));
}

Outcome set_start_type(std::wstring_view name, DWORD start_type) {
    Manager manager;
    if (manager.get() != nullptr) {
        Handle service(OpenServiceW(manager.get(), std::wstring(name).c_str(), SERVICE_CHANGE_CONFIG));
        if (service.valid() &&
            ChangeServiceConfigW(service.get(), SERVICE_NO_CHANGE, start_type, SERVICE_NO_CHANGE, nullptr, nullptr,
                                 nullptr, nullptr, nullptr, nullptr, nullptr) != FALSE) {
            return Outcome::success(L"Service updated: " + std::wstring(name));
        }
    }
    return set_start_registry(name, start_type);
}

Outcome stop(std::wstring_view name) {
    Manager manager;
    if (manager.get() == nullptr) {
        return Outcome::failure(L"Cannot open the service manager");
    }
    Handle service(OpenServiceW(manager.get(), std::wstring(name).c_str(), SERVICE_STOP | SERVICE_QUERY_STATUS));
    if (!service.valid()) {
        return Outcome::failure(L"Service not found: " + std::wstring(name));
    }
    SERVICE_STATUS status{};
    if (ControlService(service.get(), SERVICE_CONTROL_STOP, &status) == FALSE) {
        const DWORD error = GetLastError();
        if (error == ERROR_SERVICE_NOT_ACTIVE) {
            return Outcome::success(L"Service already stopped: " + std::wstring(name));
        }
        return Outcome::failure(L"Cannot stop service: " + std::wstring(name));
    }
    return Outcome::success(L"Service stopped: " + std::wstring(name));
}

Outcome start(std::wstring_view name) {
    Manager manager;
    if (manager.get() == nullptr) {
        return Outcome::failure(L"Cannot open the service manager");
    }
    Handle service(OpenServiceW(manager.get(), std::wstring(name).c_str(), SERVICE_START));
    if (!service.valid()) {
        return Outcome::failure(L"Service not found: " + std::wstring(name));
    }
    if (StartServiceW(service.get(), 0, nullptr) == FALSE) {
        const DWORD error = GetLastError();
        if (error == ERROR_SERVICE_ALREADY_RUNNING) {
            return Outcome::success(L"Service already running: " + std::wstring(name));
        }
        return Outcome::failure(L"Cannot start service: " + std::wstring(name));
    }
    return Outcome::success(L"Service started: " + std::wstring(name));
}

std::optional<std::wstring> state(std::wstring_view name) {
    Manager manager;
    if (manager.get() == nullptr) {
        return std::nullopt;
    }
    Handle service(OpenServiceW(manager.get(), std::wstring(name).c_str(), SERVICE_QUERY_STATUS));
    if (!service.valid()) {
        return std::nullopt;
    }
    SERVICE_STATUS status{};
    if (QueryServiceStatus(service.get(), &status) == FALSE) {
        return std::nullopt;
    }
    switch (status.dwCurrentState) {
        case SERVICE_STOPPED:
            return L"stopped";
        case SERVICE_START_PENDING:
            return L"starting";
        case SERVICE_STOP_PENDING:
            return L"stopping";
        case SERVICE_RUNNING:
            return L"running";
        case SERVICE_CONTINUE_PENDING:
            return L"continuing";
        case SERVICE_PAUSE_PENDING:
            return L"pausing";
        case SERVICE_PAUSED:
            return L"paused";
        default:
            return L"unknown";
    }
}

bool exists(std::wstring_view name) {
    if (state(name).has_value()) {
        return true;
    }
    return registry::key_exists(HKEY_LOCAL_MACHINE,
                                L"SYSTEM\\CurrentControlSet\\Services\\" + std::wstring(name));
}

}
