cmake_minimum_required(VERSION 3.21)
project(baseline VERSION 1.13.1 LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/dist")

add_executable(baseline
    src/main.cpp
    src/app/application.cpp
    src/app/selftest.cpp
    src/app/gui.cpp
    src/core/console.cpp
    src/core/crash.cpp
    src/core/download.cpp
    src/core/log.cpp
    src/core/lowlevel.cpp
    src/diagnostics/health.cpp
    src/core/paths.cpp
    src/core/process.cpp
    src/core/registry.cpp
    src/core/service.cpp
    src/core/system.cpp
    src/core/text.cpp
    src/ui/widgets.cpp
    src/modules/toggles.cpp
    src/modules/debloat.cpp
    src/modules/performance.cpp
    src/modules/software.cpp
    src/modules/network.cpp
    src/modules/diagnostics.cpp
    src/modules/restore.cpp
    src/modules/quick_setup.cpp
    src/modules/tools.cpp
    src/modules/guard.cpp
    src/modules/deep.cpp
    src/modules/health.cpp
    src/modules/interface.cpp
    src/modules/monitor.cpp
    src/modules/internet.cpp
    src/modules/files.cpp
    src/modules/telegram_proxy.cpp
    resources/baseline.rc
)

target_include_directories(baseline PRIVATE src)
target_compile_definitions(baseline PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX WINVER=0x0A00 _WIN32_WINNT=0x0A00)
target_compile_options(baseline PRIVATE
    -Wall -Wextra -Wpedantic
    "$<$<CONFIG:Release>:-ffunction-sections>"
    "$<$<CONFIG:Release>:-fdata-sections>")
target_link_options(baseline PRIVATE
    -static -static-libgcc -static-libstdc++
    "$<$<CONFIG:Release>:-Wl,--gc-sections>"
    "$<$<CONFIG:Release>:-s>")
target_link_libraries(baseline PRIVATE advapi32 shell32 ole32 user32 gdi32 shlwapi psapi bcrypt)

set_target_properties(baseline PROPERTIES
    OUTPUT_NAME "baseline"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/dist"
)

if(CMAKE_RC_COMPILER)
    set(CMAKE_RC_FLAGS "${CMAKE_RC_FLAGS} -I${CMAKE_SOURCE_DIR}/resources")
endif()
