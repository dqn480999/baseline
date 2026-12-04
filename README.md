# Baseline

Author: daqn4809

Baseline is a console toolkit that prepares a Windows workstation for daily use. It combines a system audit,
a privacy and debloat pass, performance tuning, software installation, diagnostics and an optional network
helper in one keyboard-driven interface.

The application is written in C++20 against the Win32 API, has no runtime framework dependency, and is built
for Windows from Linux with a MinGW-w64 toolchain.

## Features

- Pastel console theme with a small mascot, the author name and arrow-key navigation.
- Application palettes: pastel, cyber, mono and warm.
- Disclaimer and consent screens before any operation.
- Triple confirmation for dangerous changes.
- Live performance screen with CPU, memory, disk and top-process bars.
- System audit: Windows edition and build, CPU, GPU, memory, uptime, license state, pending reboot, disks.
- Quick setup: one confirmed pass over the recommended privacy and performance baseline.
- Debloat and privacy: bundled applications, additional consumer apps, OneDrive, Xbox components, telemetry
  services and scheduled tasks, consumer features, advertising identifiers, suggestions, Copilot, Cortana,
  activity history, Start web results, widgets, feedback prompts.
- Deep cleanup: administrator-level services, scheduled tasks, optional features, background apps, Recall,
  Delivery Optimization peer uploads and Edge extras that are not exposed in the settings interface.
- Performance and gaming: power plan, Game Mode, GPU scheduling, Game DVR, startup delay, scheduling
  priority, transparency, hibernation.
- Software: a curated winget catalog, browser installation and direct download for Firefox and Chrome through `curl.exe` with a PowerShell fallback,
  Windows Memory Diagnostic, installed application list.
- Unwanted software guard: detects and removes known unwanted processes, services, startup entries and
  uninstall entries, blocks known executables through Image File Execution Options, enables Defender PUA
  protection and SmartScreen, and can install a logon guard task that keeps the blocks in place.
- Network: install and update the Zapret package from its upstream release, open the service tool,
  inspect service state, remove services.
- System tools: elevated PowerShell and Command Prompt, Registry Editor, Services, Task Manager,
  Disk Management, System Properties, environment check.
- Health check: 34 read-only tests for system, security, storage, network, processes and hygiene, with a
  score, text, JSON and HTML reports, and optional safe automatic fixes.
- Interface: theme, transparency, accent color, taskbar position and size, alignment, clock seconds,
  search box, button grouping, widgets button, Explorer details, visual effects, wallpaper, Explorer restart
  and an interface reset.
- Diagnostics and repair: system audit, text and JSON report export, `sfc /verifyonly`, `chkdsk /scan`,
  log access.
- Batch changes offer a restore point before they run.
- `--self-test` validates string conversion, paths, file and registry access, command discovery, large
  output capture, RDTSC, secure wipe and CPUID.
- Low-level CPU details through CPUID, RDTSC and inline assembly, available in System tools.
- Release binary is stripped and section-garbage-collected, about 2.3 MB.
- System restore: create and list restore points, open System Protection settings.

## Safety

- A single-key consent screen is shown before any operation.
- Administrator rights are required, enforced by the application manifest and a token elevation check.
- Every change is opt-in, selected directly and confirmed at the point of execution.
- Single-key navigation: one letter or digit executes a command, without typing a line.
- Crash reports and unhandled exceptions are written to the log folder.
- All actions are written to a local log under `%ProgramData%\Baseline\logs`.
- No telemetry is collected or sent by the application.
- Network access happens only for an explicit Zapret download or a winget installation.
- Windows activation is intentionally out of scope.

## Requirements

- Windows 10 version 1809 or newer, or Windows 11, x86-64.
- Administrator privileges.
- winget (App Installer) for the software catalog.
- PowerShell 5.1 for policy and diagnostic operations.

## Build

Cross-compilation from Linux:

```bash
cmake -S . -B build -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mingw64.cmake \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

The binary is written to `dist/baseline.exe`. `scripts/package.sh` produces a release archive and, when
NSIS is installed, an installer. See `docs/BUILDING.md` for prerequisites and details.

## Run

```powershell
dist\baseline.exe
```

Windows prompts for elevation because the manifest requests administrator rights. Accept the disclaimer,
then the consent screen, with the arrow keys and Enter. Press one highlighted key to run a command.

```powershell
dist\baseline.exe --check
dist\baseline.exe --version
dist\baseline.exe --self-test
dist\baseline.exe --winget-test
dist\baseline.exe --download-test https://www.example.com
dist\baseline.exe --guard
```

`--check` prints the elevation state, account membership, Windows build and tool availability, then exits.

## Repository layout

```
src/app           application lifecycle, consent, main menu
src/core          console, paths, process, registry, service, system, text, logging
src/ui            shared terminal widgets
src/diagnostics   health checks and reports
src/modules       feature modules
resources         manifest, version information
cmake             toolchain files
docs              architecture, building, usage, security
scripts           build and verification helpers
dist              release binary
```

## Documentation

- `docs/ARCHITECTURE.md`
- `docs/BUILDING.md`
- `docs/USAGE.md`
- `docs/SECURITY.md`
- `docs/DISCLAIMER.md`

## Third-party components

The Network module downloads the Zapret package from
`https://github.com/Flowseal/zapret-discord-youtube` only when the user explicitly requests it. The package
is not bundled with Baseline and remains under its own license.

## License

MIT. See `LICENSE`.
