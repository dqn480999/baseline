# Architecture

## Overview

Baseline is a single-process console application. It is organized in five areas with a strict dependency
direction: modules depend on core and ui, the application depends on modules, and core depends on the Win32
API only.

```
app          Application lifecycle, disclaimer, consent, main menu
modules      Feature modules
diagnostics  Health checks and reports
ui           Terminal widgets, palettes and confirmation flows
core         Console, download, lowlevel, paths, process, registry, service, system, text, logging
```

## Core

`core/console` owns the console handles, enables virtual terminal processing and UTF-8, and exposes color,
cursor and raw key input. Output falls back to UTF-8 `WriteFile` when the handle is redirected, which keeps
pipes and CI usable.

`core/process` runs child processes. Captured output is drained on a worker thread while the process runs,
with NUL as stdin, which prevents pipe backpressure and hangs on large output. Output is decoded from UTF-8
when valid and from the OEM code page otherwise. PowerShell scripts are written to a temporary file under the
cache directory and executed with `-File`, which avoids command-line quoting problems and keeps scripts
readable.

`core/registry` wraps `RegCreateKeyExW`, `RegSetValueExW` and read helpers with 64-bit registry views.

`core/service` wraps the service control manager for start type changes and lifecycle operations.

`core/system` collects the machine snapshot and reports license and reboot state. License information is
read through `SoftwareLicensingProduct` and is informational only.

`core/paths` resolves the ProgramData layout:

```
%ProgramData%\Baseline\logs
%ProgramData%\Baseline\reports
%ProgramData%\Baseline\cache
%ProgramData%\Baseline\zapret
```

`core/log` appends one line per action with a timestamp and severity. Logs are UTF-8.

`core/download` downloads official installers using components included with Windows. The order is
`curl.exe` when present, PowerShell WebClient, BITS, `bitsadmin`, `certutil` and WinHTTP COM. It resolves GitHub Releases
assets and vendor download index pages through the same chain and validates the resulting file size.

`core/text` provides string conversion, formatting, line splitting and JSON escaping helpers.

`core/lowlevel` uses CPUID and inline assembly for CPU identification, RDTSC timing and a `rep stosb`
secure wipe.

`core/crash` installs an unhandled exception filter, a terminate handler, a new handler and a CRT invalid
parameter handler. Crash reports are written next to the action logs.

## UI

`ui/widgets` renders the banner, headings, notes, status lines and progress bars. It implements the shared
interaction primitives: a single-choice menu, a multi-select list, a confirmation prompt, a two-option
consent screen, a three-step confirmation and a text prompt. Menus use arrow keys, Enter, Escape, numeric
shortcuts and optional letter hotkeys.

## Modules

Each module is a function that owns its own loop and returns to the main menu. Modules do not call each
other. Shared toggle behavior lives in `modules/toggles`, which maps the selected checkboxes to a list of
actions, runs them sequentially, prints a result line per action and returns a summary.

| Module | Responsibility |
| --- | --- |
| `debloat` | Removes bundled applications and applies consumer-feature and telemetry policy |
| `performance` | Applies power, GPU, scheduling and desktop tweaks |
| `software` | Installs packages through winget with official direct download fallbacks |
| `network` | Manages Zapret and the Telegram proxy |
| `diagnostics` | Prints the audit, exports reports, runs system checks |
| `restore` | Creates and lists restore points |
| `quick_setup` | Applies a curated safe subset of the other modules |
| `tools` | Opens standard system tools and prints an environment check |
| `guard` | Detects and blocks known unwanted software and enables PUA and SmartScreen protection |
| `deep` | Administrator-level services, tasks, optional features and policy changes |
| `health` | Read-only health checks, safe fixes and text, JSON and HTML reports |
| `interface` | Taskbar, theme, transparency, Explorer, visual effects and wallpaper customization |
| `monitor` | Live CPU, memory, disk and process view with bars |
| `internet` | TCP/UDP endpoints, adapters, ping, DNS and process termination |
| `files` | Disk usage, largest files, duplicates, hashing and TEMP cleanup |

## Download flow

1. `software` tries winget with the package identifier.
2. On failure or when winget is missing, it downloads the matching asset from the Baseline installer mirror.
3. If the mirror is unavailable, it selects an official URL, a GitHub Releases asset or a vendor index page.
3. `core/download` writes the file to the user Downloads folder and validates its size.
4. Installers are started directly, MSI packages through `msiexec`, archives after extraction.
5. Failures preserve the process output tail for display and logging.
6. The mirror base is `https://github.com/dqn480999/baseline-installers/releases/latest/download/`.

## Self test

`app/gui` is a Win32 GDI control panel. It launches module commands with `--module <name> --accepted` in a new
console and keeps the terminal interface available through Console mode.

`app/selftest` runs isolated checks against the core helpers and is exposed as `--self-test`. It returns a
non-zero exit code on failure and is used by the CI workflow.

## Execution model

1. The manifest requests administrator rights. A token elevation check verifies the result and reports the
   account membership separately.
2. The disclaimer and consent screens accept with the arrow keys and Enter.
3. The main menu dispatches on a single highlighted key or a digit.
4. Modules render selection screens, confirm, execute, log and return.

There is no background service and no persistent process. The optional startup guard creates a logon
scheduled task named `BaselineGuard`, which runs `baseline.exe --guard` and exits. It is created only on
explicit request and can be removed from the guard screen.

## Error handling

Actions return `Outcome`, a boolean plus a human-readable message. Failures are reported in the interface
and logged, and do not abort the surrounding batch. Process failures carry the exit code. Registry and
service helpers return booleans and are aggregated by the calling module.

## External dependencies

- Win32 API and the Universal C Runtime.
- PowerShell 5.1 for policy, restore and diagnostic operations, and as a download fallback.
- Windows built-in download components: `curl.exe` when present, PowerShell WebClient, BITS, `certutil` and
  WinHTTP COM.
- winget is recommended for software installation but optional.
- GitHub Releases and vendor download pages for direct fallbacks.
- The optional Zapret archive, downloaded by explicit user action.
- BCrypt for SHA-256 file hashing.

## Design constraints

- No runtime framework dependency. The portable binary needs no installer; the optional NSIS package is separate.
- Static GCC and C++ runtime linkage.
- No comments in source files; intent is expressed through naming and structure.
- Documentation lives in `docs`, not in code.
