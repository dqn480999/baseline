# Baseline

Author: daqn4809

Baseline is a keyboard-driven Windows setup toolkit. It performs a system audit, privacy and debloat
changes, performance tuning, software installation, health checks and optional interface customization
from one console application.

Written in C++20 against the Win32 API. Built for Windows from Linux with MinGW-w64.

![Baseline main menu](docs/screenshot.png)

![Baseline graphical control panel](docs/gui.png)

## Status

Baseline is under active development. Treat the following features as experimental; they may not work on
every Windows build, edition or configuration.

- Interface taskbar position: Windows 10 only. Windows 11 does not support native repositioning. Some
  Windows 10 builds ignore the registry change until Explorer restarts.
- Classic context menu: Windows 11 only. Windows 10 ignores it.
- Guard executable blocking uses Image File Execution Options and a logon scheduled task. Security software
  may flag or quarantine these changes.
- Health checks depend on PowerShell, WMI and device drivers. A check can return `SKIP` when a subsystem is
  unavailable. Automatic fixes are limited to the cases listed in the interface and may require a reboot.
- Direct download fallbacks depend on vendor pages, GitHub Releases and SourceForge. Links can change
  without notice.
- winget may be unavailable or restricted by policy. Direct downloads are used when winget fails.
- Live performance values are sampled and approximate.
- Interface changes are written to the current user registry and usually require an Explorer restart.

The full maturity list is in `docs/STATUS.md`.

## Features

- Disclaimer and consent screens, arrow-key navigation and three-step confirmation for dangerous actions.
- Application palettes: pastel, cyber, mono and warm, persisted between runs.
- System audit: Windows build, CPU and CPUID details, GPU, memory, uptime, license state, pending reboot,
  Secure Boot and fixed disks.
- Quick setup: one confirmed pass over the recommended privacy and performance baseline.
- Debloat: bundled and consumer applications, OneDrive, Xbox components, telemetry services and tasks,
  consumer features, advertising identifiers, suggestions, Copilot, Cortana, activity history, Start web
  results, widgets and feedback prompts.
- Deep cleanup: administrator-level services, scheduled tasks, optional features, background apps, Recall,
  Delivery Optimization peer uploads and Edge extras.
- Performance and gaming: power plan, Game Mode, GPU scheduling, Game DVR, startup delay, scheduling
  priority, transparency, hibernation, fast startup and mouse acceleration.
- Software: winget catalog with a mirrored installer repository and official vendor fallbacks, a programming language catalog (Python, Node.js, Java, Go, Rust, .NET, PHP, Ruby), browser installation,
  Windows Memory Diagnostic and the installed application list.
- Unwanted software guard: detection and removal, Image File Execution Options blocking, Defender PUA
  protection, SmartScreen and an optional logon guard task.
- Network: optional Zapret package installation, update, service restart and removal; Telegram proxy (tg-ws-proxy) with a prebuilt download or a Python 3.12 source setup.
- Internet manager: TCP/UDP endpoints, adapters, ping, DNS, process termination, DNS flush and network tools.
- File manager: disk usage, largest files, duplicate finder with SHA-256, file hashing, TEMP cleanup and shell folders.
- Graphical control panel: `--gui` or `V` in the console; module buttons open the terminal modules in new windows.
- System tools: PowerShell, Command Prompt, Registry Editor, Services, Task Manager, Disk Management,
  System Properties, environment check and CPUID details.
- Health check: 34 read-only tests across system, security, storage, network, processes and hygiene, with a
  score, automatic fixes and text, JSON and HTML reports.
- Interface: theme, transparency, accent color, taskbar options, Explorer details, visual effects,
  wallpaper, Explorer restart and a reset to Windows defaults.
- Diagnostics: text and JSON audit reports, `sfc /verifyonly`, `chkdsk /scan` and log access.
- Live performance: CPU, memory, disk and top-process bars.
- Low-level module: CPUID, RDTSC and a `rep stosb` secure wipe.

## Safety and scope

- Administrator rights are required by the application manifest and verified with the token elevation state.
- Every change is opt-in and confirmed at the point of execution. Dangerous batches use three-step
  confirmation.
- Batch changes offer a restore point first.
- Actions are written to `%ProgramData%\Baseline\logs`.
- No telemetry is collected or sent by Baseline.
- Network access happens only for an explicit winget operation, browser download or Zapret download.
- Windows activation and licensing bypass are out of scope.

## Requirements

- Windows 10 version 1809 or newer, or Windows 11, x86-64.
- Administrator privileges.
- PowerShell 5.1.
- winget (App Installer) is recommended but not required; direct downloads cover the software catalog.
- Downloads use components included with Windows: `curl.exe` when present, then PowerShell WebClient,
  BITS, `bitsadmin`, `certutil` and WinHTTP COM. No external downloader is required.

## Build

```bash
cmake -S . -B build -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mingw64.cmake \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Output: `dist/baseline.exe`, approximately 2.3 MB. `scripts/package.sh` creates a release archive and,
when NSIS is installed, an installer. See `docs/BUILDING.md`.

## Run

```powershell
dist\baseline.exe
```

Windows prompts for elevation. Accept the disclaimer and consent with the arrow keys and Enter, or press
`Y`. Escape or `N` declines.

## Command line

| Flag | Purpose |
| --- | --- |
| `--check` | Print elevation state, account membership, Windows build and tool availability |
| `--version` | Print the version |
| `--self-test` | Run internal checks |
| `--winget-test` | Print the winget path, version and source list |
| `--download-test <url>` | Test the download path used by the software screens |
| `--guard` | Silent guard pass used by the logon task |

## Repository layout

```
src/app          application lifecycle, consent, main menu
src/core         console, download, lowlevel, paths, process, registry, service, system, text, logging
src/diagnostics  health checks and reports
src/modules      feature modules
src/ui           shared terminal widgets
resources        manifest, icon and version information
cmake            toolchain files
docs             architecture, building, usage, security, status, disclaimer
scripts          build, verify, package and catalog download helpers
dist             release binary
```

## Documentation

- `docs/ARCHITECTURE.md`
- `docs/BUILDING.md`
- `docs/USAGE.md`
- `docs/SECURITY.md`
- `docs/STATUS.md`
- `docs/DISCLAIMER.md`

## Installer mirror

Catalog installers are mirrored at `https://github.com/dqn480999/baseline-installers` as release assets.
The program tries winget first, then the mirror, then the original vendor source. The mirror contains official
unmodified installers and a SHA-256 manifest. Files remain under their vendor licenses.

## Third-party components

The Network module downloads the Zapret package from
`https://github.com/Flowseal/zapret-discord-youtube` only on explicit request. The package is not bundled
and remains under its own license.

## License

MIT. See `LICENSE`.
