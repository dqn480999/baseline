# Usage

Run `dist\baseline.exe` from an elevated terminal or accept the elevation prompt. Two screens are shown
before the main menu: the disclaimer and the consent confirmation. Accept both with the arrow keys and
Enter, or press `Y`. Escape or `N` declines.

Some modules are experimental and may not work on every Windows build or edition. See `docs/STATUS.md` for
the current maturity list. Health checks can return `SKIP` when PowerShell, WMI or a device subsystem is not
available.

## Navigation

- Disclaimer and consent screens: left/right or up/down selects, Enter confirms, Escape declines, `Y` and `N` are shortcuts.
- Main menu: arrow keys move, Enter selects. A highlighted letter also selects immediately. `X` or Escape exits.
- Lists: press a number to run that entry immediately, or use arrow keys and Enter.
- Multi-select lists: arrow keys move, Enter toggles the current item, Space also toggles, numbers toggle
  the matching item, `A` toggles all. Move to the Continue row and press Enter to apply. Escape cancels.
  The screen shows the selected count; Continue with nothing selected keeps the list open.
- Confirmations: `Y` or Enter accepts the default, `N` declines.
- Batch screens offer to create a restore point before applying the selected actions.
- Dangerous actions use a three-step confirmation: a yes/no prompt, typing `CONFIRM`, and a final yes/no
  prompt.
- `--check` prints the elevation state and tool availability without opening the interface.
- `--version` prints the version.
- `--self-test` runs internal checks.
- `--winget-test` prints the winget path, version and source list.
- `--download-test <url>` tests the download path used by the software screens.
- `--guard` runs the silent guard pass used by the logon task.

## Quick setup

Applies a curated subset of the other modules in one confirmed pass:

1. Creates a restore point named `Baseline Quick Setup`.
2. Disables the telemetry services `DiagTrack` and `dmwappushservice`.
3. Applies the telemetry policy, disables the advertising identifier and consumer suggestions.
4. Disables activity feed collection.
5. Disables Copilot, widgets and taskbar news.
6. Enables Game Mode and disables Game DVR.
7. Enables hardware accelerated GPU scheduling.
8. Selects the high performance power plan.
9. Removes the Explorer startup delay.
10. Disables compatibility and CEIP scheduled tasks.
11. Disables Recall data analysis, background applications, lock screen spotlight and Delivery Optimization
    peer uploads.

Bundled applications are not removed and no software is installed by Quick setup. A restart is required for
GPU scheduling and some policy changes.

## Debloat and privacy

The module is divided into Applications, Telemetry and ads, and Privacy and content. Each item is
independent and selected explicitly.

| Item | Effect |
| --- | --- |
| Remove bundled applications | Removes a fixed list of consumer Appx packages for all users and from the provisioned image |
| Remove additional consumer apps | Removes 3D Viewer, Print 3D, Wallet, Copilot, Todos, Outlook for Windows and similar packages |
| Remove OneDrive | Stops OneDrive, runs its uninstaller and removes the startup entry |
| Remove Xbox components | Removes the Xbox app and overlay packages; may affect Game Pass |
| Disable telemetry services | Stops and disables DiagTrack and dmwappushservice |
| Disable telemetry tasks | Disables the compatibility appraiser, CEIP and feedback scheduled tasks |
| Disable consumer features | Disables cloud content and automatic application suggestions |
| Apply telemetry policy | Sets diagnostic data to the minimum available level and disables settings downloads and feedback prompts |
| Disable ads and suggestions | Turns off the advertising identifier, Start menu suggestions, silent app installation and OEM promotions |
| Disable Copilot | Sets the Windows Copilot policy for the current user and the machine |
| Disable Cortana | Disables Cortana through the Windows Search policy |
| Disable activity history | Disables activity feed publishing and upload |
| Disable Start web results | Disables Bing results and search box suggestions |
| Disable widgets | Disables the news and interests policy and the taskbar entry |
| Disable feedback prompts | Stops periodic Windows feedback requests |

The bundled application list covers consumer titles such as News, Weather, Solitaire, Office Hub, Skype,
Teams, Clipchamp and similar packages. Xbox components are intentionally preserved.

## Deep cleanup

Deep cleanup groups administrator-level changes that the normal settings interface does not expose. Some
services and optional features are edition-dependent and may be absent.

Telemetry and reporting:

- Disable telemetry services: DiagTrack and dmwappushservice.
- Disable telemetry tasks: compatibility appraiser, CEIP, feedback and error queues.
- Disable error reporting: WerSvc and the Windows Error Reporting policy.
- Disable legacy services: Remote Registry, Fax, Retail Demo and Maps Broker.
- Disable Delivery Optimization uploads: stop peer-to-peer update sharing.

Services and features:

- Disable Xbox services: may affect Game Pass and Xbox features.
- Disable Search indexing: Start menu and file search become slower.
- Disable SysMain: prefetching, optional on SSDs.
- Disable optional features: Fax, Work Folders, XPS, Internet Printing, PowerShell 2.0, Media Player, SMB1.

Privacy and content:

- Disable background apps.
- Disable Copilot and Recall.
- Disable tips and ads, including lock screen spotlight and sync notifications.
- Disable setting synchronization and cloud content.
- Remove OneDrive.
- Disable Edge sidebar, shopping and recommendations.
- Disable clipboard history and cloud clipboard upload.
- Disable recent files and jump list tracking.
- Disable online speech recognition and inking personalization.

Windows Defender, the firewall and Windows Update are intentionally not disabled. They are security and
maintenance components, not consumer bloat.

## Performance and gaming

| Item | Effect |
| --- | --- |
| High performance power plan | Activates the built-in high performance scheme |
| Enable Game Mode | Enables automatic Game Mode |
| Hardware accelerated GPU scheduling | Sets `HwSchMode` to 2, reboot required |
| Disable Game DVR | Disables background capture |
| Remove startup delay | Sets `StartupDelayInMSec` to 0 |
| Foreground scheduling preference | Sets `Win32PrioritySeparation` to 26 |
| Disable transparency effects | Turns off desktop transparency |
| Disable hibernation and fast startup | Runs `powercfg /hibernate off`, removes `hiberfil.sys` and disables fast startup |
| Disable mouse acceleration | Sets the pointer to raw input for games |

## Software

The catalog contains desktop applications, utilities, browsers, TgWsProxy and programming languages. Each
entry follows the same order:

1. winget install with silent, non-interactive flags.
2. If winget is missing or fails, the Baseline installer mirror release asset.
3. If the mirror is unavailable, an official direct installer or a GitHub Releases asset.
4. If no direct source exists, the vendor download page is opened.

Direct downloads use `curl.exe` with a PowerShell fallback, are validated by size and are started from the
Downloads folder. Archive packages are extracted first. MSI packages are started through `msiexec`.

Windows Memory Diagnostic schedules the built-in memory test and offers a restart. The installed application
list opens the classic Programs and Features dialog. Update all packages runs `winget upgrade --all`.

Programming languages:

- Python 3.13
- Node.js LTS
- Java JDK 21
- Go
- Rust
- .NET SDK 8
- PHP 8.4
- Ruby

Each language entry tries winget first, then the mirror, then the official download source.

## Network

The Network module manages the optional Zapret package. It is experimental and depends on the upstream release layout and the WinDivert driver.

- Status shows whether the files are present and the state of the `winws2` and `WinDivert` services.
- Restart service stops and starts the installed service without reinstalling it.
- Install or update downloads the latest release archive from GitHub, extracts the directory that contains
  `service.bat` and replaces the local copy under `%ProgramData%\Baseline\zapret`.
- Open service tool launches `service.bat` in a separate console window. Strategy selection and service
  installation are performed there, because the upstream script is interactive.
- Open install folder opens the extracted files.
- Remove services stops and deletes the known service entries.

The package is not bundled. Review the upstream documentation and your local regulations before enabling it.

### Telegram proxy

The Network menu contains a Telegram proxy screen for `tg-ws-proxy`.

- Install prebuilt downloads `TgWsProxy_windows.exe` from the latest GitHub release and starts it.
- Install prebuilt for Windows 7 downloads the 64-bit Windows 7 build.
- Set up from source downloads the repository archive, installs Python 3.12 when needed, creates `.venv` and
  runs `pip install -e .`.
- Install dependencies only repeats the pip step in an existing source tree.
- Disable IPv6 writes the Tcpip6 policy and disables the ms_tcpip6 binding on adapters. A reboot is
  recommended.
- Run from source starts `windows.py` with the virtual environment.
- Open project page and Open install folder expose the upstream repository and local source.

The source setup follows the upstream sequence: repository, Python 3.12, dependencies, IPv6, `windows.py`.
It is experimental and depends on upstream changes and network access.

## Unwanted software guard

The guard targets known unwanted software, with 360 Total Security as the default target.

- Status detects matching processes, services, startup values and uninstall entries.
- Remove unwanted software stops the processes, deletes the services, removes startup values and startup
  folder shortcuts. Installed files are left in place.
- Block executables writes Image File Execution Options entries for the known product and installer image
  names, so Windows starts a no-op command instead of the blocked program.
- Unblock executables removes those entries.
- Enable Defender PUA protection turns on potentially unwanted application blocking.
- Enable SmartScreen sets the SmartScreen policy to block.
- Installed applications opens the classic uninstall list for manual removal.
- Install startup guard creates a logon scheduled task named `BaselineGuard` that runs
  `baseline.exe --guard` with the highest privileges. The task re-applies the blocks and removes detected
  unwanted software at every sign in.
- Remove startup guard deletes that task.

This module is experimental. Security software may flag Image File Execution Options changes or the logon
task. Blocking is system-wide and reversible. Existing Image File Execution Options values are saved to
`%ProgramData%\Baseline\guard-backup.tsv` before they are replaced and restored when the blocks are removed.
Use Unblock executables if a legitimate program is affected. Remove the startup guard first, otherwise the
logon task re-applies the blocks at the next sign in. The `--guard`
flag performs the same removal and blocking without the interface and is intended for the scheduled task.

## Browsers

The Software menu contains a Browsers screen:

- Install Firefox and Install Chrome use winget and fall back to the official installer when winget fails.
- Direct downloads use `curl.exe` and fall back to PowerShell. The file is validated by size before launch.
- Download Firefox installer and Download Chrome installer fetch the official installers to the user
  Downloads folder and start the installer.
- Open Downloads opens the folder.

## System tools

The tools screen opens standard Windows tools directly.

- Elevated PowerShell and Command Prompt open in the user profile.
- Registry Editor, Services, Task Manager, Disk Management and System Properties open the standard
  Windows tools.
- Environment check prints the elevation state, account membership, Windows build, PowerShell and winget
  availability.
- CPU details prints the CPUID vendor, brand, family, model, stepping, SSE2/AVX/AVX2/AES/FMA/BMI flags and a
  measured TSC frequency.

## Internet manager

- Connections: TCP and UDP endpoints with state, local and remote address, PID and process name.
- Adapters: link state, speed and byte counters.
- Ping test, DNS lookup, process termination by PID.
- Flush DNS, Resource Monitor and Network Connections.

## File manager

- Disk usage for fixed volumes.
- Largest files in a chosen folder.
- Duplicate finder by size and SHA-256.
- SHA-256 hash of a single file.
- TEMP cleanup with confirmation.
- Open Downloads or the Recycle Bin.

## Graphical control panel

Press `V` in the console menu or run:

```powershell
baseline.exe --gui
```

The window lists the main modules. Accept the responsibility notice, then click a module. The module opens in
a separate console window with the normal confirmations. Console mode opens the original terminal interface.

## Live performance

The Live performance screen samples CPU, memory and system disk usage and lists the top five processes by
working set. Bars refresh every 700 ms. Escape returns to the menu.

## Health check

Health check runs read-only tests and produces a score from 0 to 100. Some checks return `SKIP` when a
subsystem is unavailable; a skip is not a failure. Each result has a status, a short
message, optional details and a duration.

- System: Windows build, memory pressure, CPU load, uptime, pending reboot, Secure Boot, critical
  services, Windows Update, driver errors, time synchronization and recent system errors.
- Security: Defender, firewall, UAC, Remote Desktop, SmartScreen, the hosts file and risky listening
  ports.
- Storage: free space, SMART health, read and write roundtrip, long path support, TRIM, dirty bit and
  temporary files.
- Network: public ping, DNS resolution, HTTPS request, active adapters and listening sockets.
- Processes: process count and known unwanted software.
- Hygiene: startup entries and Recycle Bin size.

Run all checks or one group. Export the last result as text, JSON or HTML. Reports are written to
`%ProgramData%\Baseline\reports`.

After a run, Baseline offers safe automatic fixes for detected issues: long path support, TRIM,
SmartScreen, firewall profiles, UAC, time synchronization, critical services, temporary files and the
Recycle Bin. Each fix is selected explicitly and logged. The health check can be re-run immediately after
the fixes.

## Interface

The Interface module customizes the shell without third-party tools. It is experimental. Windows 11 does not
support native taskbar repositioning, and most taskbar changes require an Explorer restart.

- Application palette: pastel, cyber, mono or warm.
- Theme: dark or light.
- Transparency and accent color.
- Taskbar position: bottom, top, left or right on Windows 10. Windows 11 does not support native
  repositioning.
- Taskbar size: small, medium or large.
- Taskbar alignment: left or center on Windows 11.
- Clock seconds, search box mode, button grouping and the widgets button.
- Explorer details: file extensions, hidden files, compact mode, recent files and the classic context menu.
- Taskbar extras: task view, chat and search highlights.
- Visual effects: animations, menu delay and font smoothing.
- Wallpaper from a file path.
- Reset interface restores Windows defaults with a three-step confirmation.
- Restart Explorer to apply taskbar changes.

Changes are written to the current user registry and are logged. Restart Explorer closes and reopens the
shell; open File Explorer windows are closed.

Version-specific entries are disabled when they do not apply:

- Taskbar position: Windows 10 only.
- Taskbar alignment, chat, search highlights, compact mode and the classic context menu: Windows 11 only.
- Reset interface applies version-specific defaults and restores the Windows 10 taskbar position.

## Diagnostics and repair

- System audit prints the machine snapshot, license state, pending reboot and fixed disks.
- Export text report writes the same information to `%ProgramData%\Baseline\reports`.
- Export JSON report writes the same information as a machine-readable JSON document.
- System file check runs `sfc /verifyonly`, which reads and verifies system files without repairing them.
- Disk scan runs `chkdsk C: /scan`, an online read-only scan.
- Open logs opens `%ProgramData%\Baseline\logs`.

## System restore

Create restore point enables System Protection on the system drive when possible and creates a checkpoint
named `Baseline`. List restore points shows the most recent checkpoints. System protection settings opens
the Windows dialog.

## Logs

Every action is appended to a timestamped UTF-8 log in `%ProgramData%\Baseline\logs`. Each file is named
`baseline-YYYYMMDD-HHMMSS.log`.

If an unhandled exception occurs, a `crash-YYYYMMDD-HHMMSS.txt` file is written to the same folder with the
exception code and address. Module failures are caught, logged and shown in the interface without closing
the application.

## Removal

The portable binary does not install a service or an uninstaller; delete `dist\baseline.exe` to remove it.
The NSIS build registers an uninstaller. Delete `%ProgramData%\Baseline` to remove logs, reports, downloads
and the optional Zapret copy. Registry and policy changes remain in effect and can be reverted through
Windows settings or a restore point.
