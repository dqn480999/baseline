# Changelog

## 1.13.1

- Telemetry service changes fall back to the service registry key when the SCM denies access.
- Protected services are detected through the registry instead of being reported as missing.
- Telemetry scheduled tasks are disabled by name through Get-ScheduledTask/Disable-ScheduledTask.
- Optional feature removal reports how many features were actually disabled.
- Error reporting policy is treated as the primary result; a protected service no longer fails the action.
- Added MaxTelemetryAllowed, device-name telemetry policy, additional ad keys and the Copilot taskbar button.

## 1.13.0

- New Internet manager: TCP and UDP endpoints with PID/process, adapters, ping, DNS, kill process, flush
  DNS, Resource Monitor and network settings.
- New File manager: disk usage, largest files, duplicate finder by size and SHA-256, file hashing, TEMP
  cleanup, Downloads and Recycle Bin.
- New Win32 graphical control panel: press V in the console or run `--gui`.
- GUI module buttons launch the selected module in a separate console window.
- `--module <name> --accepted` command line mode used by the GUI.
- Added BCrypt SHA-256 hashing and a GUI screenshot.

## 1.12.2

- Windows version detection for Windows 10 and Windows 11.
- Interface entries that do not apply to the running version are disabled with a reason.
- Taskbar position is Windows 10 only; alignment, chat, search highlights, compact mode and the classic
  context menu are Windows 11 only.
- Reset interface restores the taskbar position on Windows 10 and leaves unsupported values untouched.

## 1.12.1

- HWiNFO uses a direct installer URL.
- .NET SDK 8 uses a direct Microsoft installer URL with a vendor page fallback.
- PHP has a vendor page fallback when the release index cannot be parsed.
- Catalog entries with no direct source now open the vendor page after a failed download.

## 1.12.0

- Added a Telegram proxy screen for tg-ws-proxy.
- Prebuilt Windows and Windows 7 builds download from the latest GitHub release.
- Source setup downloads the repository archive, installs Python 3.12 when needed, creates a virtual
  environment and runs `pip install -e .`.
- Added IPv6 disablement, dependency installation and `windows.py` launch.
- Fixed the TgWsProxy catalog entry to use the GitHub release asset.

## 1.11.0

- Multi-select lists support arrow keys and Enter only: Enter toggles the current item, the Continue row
  applies the selection, Space and numbers remain available.
- Software catalog adds a Programming languages screen: Python, Node.js LTS, Java JDK 21, Go, Rust,
  .NET SDK 8, PHP and Ruby.
- Added TgWsProxy as a direct download entry.
- Catalog entries without a winget identifier skip winget and use the download chain.

## 1.10.1

- Multi-select lists refuse to apply an empty selection and show the selected count.
- Software installation shows explicit winget, mirror and vendor steps.
- Download failures display the output tail from every attempted method.
- Added `bitsadmin` to the built-in download fallback chain.

## 1.10.0

- Added a separate installer mirror repository: `dqn480999/baseline-installers`.
- Catalog downloads try winget first, then the mirror release asset, then the vendor source.
- Mirror files are verified by size and started with the same built-in Windows download chain.
- The mirror release contains official unmodified installers and a SHA-256 manifest.

## 1.9.4

- Steam uses the Fastly CDN installer URL.
- Telegram follows the current `td-setup-win-x64` release asset naming.
- Added `scripts/download-catalog.py` to fetch every catalog installer with a manifest of sizes and SHA-256
  hashes.
- Catalog installers are downloaded outside the repository and are not committed.

## 1.9.3

- Downloads now use only components included with Windows: `curl.exe` when present, then PowerShell
  `WebClient`, BITS, `certutil` and WinHTTP COM.
- GitHub API and vendor index pages use the same built-in fallback chain.
- Zip extraction falls back to `tar.exe` and the .NET ZipFile API when `Expand-Archive` is unavailable.
- Download failures report the output of every attempted method.

## 1.9.2

- Every catalog package has an official direct download or a GitHub Releases fallback when winget fails or
  is unavailable.
- GitHub asset selection prefers x64 builds.
- Archives such as CrystalDiskInfo are extracted and the installer is started automatically.
- winget success is validated against "no applicable installer" output; failures fall through to the direct
  download.
- WinRAR and VLC are resolved from their official download index pages when winget fails.
- `--winget-test` prints the winget path, version and source list for diagnostics.
- Documentation refreshed and a project status/maturity document added.

## 1.9.1

- Browser downloads use `curl.exe` with a PowerShell fallback, official Mozilla and Google URLs, size
  validation and direct installer launch.
- winget calls resolve the real `winget.exe` path, use the `winget` source, drop the incompatible
  `--disable-interactivity` flag, retry-friendly arguments and show the output tail on failure.
- Browser installation falls back to the official installer when winget fails.
- Zapret API and archive download use `curl.exe` with a PowerShell fallback.
- Corrected the HWiNFO package identifier to `REALiX.HWiNFO`.
- Added `--download-test <url>` for network diagnostics.

## 1.9.0

- Disclaimer screen before consent on every launch.
- Three-step confirmation for dangerous actions: selection, typed `CONFIRM`, final confirmation.
- Application palettes: pastel, cyber, mono and warm, persisted in the registry.
- Live performance screen with CPU, memory, disk and top-process bars.
- Interface expanded with Explorer details, taskbar extras, visual effects and an interface reset.
- Health check additions: CPU load, Windows Update service, driver errors and risky listening ports.
- Health summary and reports use score bars.
- Version bumped to 1.9.0.

## 1.8.0

- Health check can apply safe automatic fixes for detected issues: long paths, TRIM, SmartScreen,
  firewall, UAC, time synchronization, critical services, temporary files and Recycle Bin.
- Optional re-run after fixes.
- New Interface module: dark or light theme, transparency, accent color, taskbar position on Windows 10,
  taskbar size, Windows 11 alignment, clock seconds, search box, button grouping, widgets button, wallpaper
  and Explorer restart.
- Version bumped to 1.8.0.

## 1.7.0

- New health check module with 30 read-only tests across system, security, storage, network, processes
  and hygiene.
- Per-check status, message, detail and duration, with a health score from 0 to 100.
- Health reports in text, JSON and HTML with a colored table.
- Fixed wide `%s` formatting in file sizes and report names.
- SmartScreen detection covers policy, AppHost and Explorer values.
- Health group screen, report export and reports folder shortcut.
- Author and pastel theme retained.

## 1.6.0

- Arrow-key navigation for the main menu and the consent screen, with Enter to confirm and Escape to go
  back or decline.
- Pastel theme with a flag stripe, a small mascot and the author name in the banner.
- Low-level module: CPUID vendor, brand, family, model, stepping and feature flags, measured TSC frequency,
  and a `rep stosb` secure wipe through inline assembly.
- CPU details screen in System tools.
- Release binary is stripped and section-garbage-collected, reduced from about 16 MB to about 2.0 MB.
- Self test covers RDTSC, secure wipe and CPUID.
- Author metadata set to daqn4809.

## 1.5.1

- Captured child output is drained on a worker thread, with NUL stdin and a timeout, to prevent pipe
  backpressure and hangs on large winget output.
- Self test covers a large-output capture.
- `--guard` is handled before the interface, so the logon task never opens the menu.
- Services and Disk Management launch through `cmd /c start` so the MSC files resolve.
- Guard preserves and restores existing Image File Execution Options values in
  `%ProgramData%\Baseline\guard-backup.tsv`.
- Secure Boot state is reported from the registry instead of an unused snapshot field.
- Crash reports use a deterministic hexadecimal address format.
- Console output loops on partial writes.
- Documentation aligned with the consent flow, the optional guard task and the smoke test.

## 1.5.0

- Batch screens offer a restore point before applying selected actions.
- JSON audit export with machine-readable system information.
- `--self-test` mode covering string conversion, paths, file access, registry access and command discovery.
- Software screen can update all winget packages.
- Network screen can restart the installed Zapret service.
- NSIS installer script and release packaging script.
- GitHub Actions workflow for cross-compilation, self test and artifact upload.
- Deep cleanup additions: clipboard history and cloud sync, recent items, online speech and inking
  personalization.
- Performance additions: fast startup disabled with hibernation, mouse acceleration control.
- Version bumped to 1.5.0.

## 1.4.0

- New deep cleanup module with three categories: telemetry and reporting, services and features, privacy
  and content.
- Debloat and privacy split into Applications, Telemetry and ads, and Privacy and content screens so every
  entry has a numeric shortcut.
- Quick setup extended with telemetry tasks, Recall data analysis, background applications, lock screen
  spotlight and Delivery Optimization.
- Fixed UTF-8 decoding of captured process and PowerShell output.
- Fixed the Downloads folder path expansion in the browser screen.
- Added TLS 1.2 for Zapret and browser downloads.
- Provisioned package removal for the additional consumer and Xbox lists.
- Moved Windows Defender, firewall and Windows Update out of scope by design.

## 1.3.0

- Optional startup guard: a logon scheduled task re-applies executable blocks and removes detected
  unwanted software silently.
- `--guard` command line mode used by the scheduled task.
- Version bumped to 1.3.0.

## 1.2.0

- Expanded debloat: additional consumer applications, OneDrive removal, Xbox components, telemetry
  scheduled tasks and consumer features.
- New unwanted software guard: detection, removal, executable blocking through Image File Execution
  Options, Defender PUA protection and SmartScreen.
- New browser screen: winget installation and official installer downloads for Firefox and Chrome.
- Version bumped to 1.2.0.

## 1.1.0

- Elevation is detected through the token elevation state instead of group membership.
- The consent screen accepts Enter or Y instead of a typed word.
- Single-key main menu and numeric shortcuts in every list.
- System tools screen: PowerShell, Command Prompt, Registry Editor, Services, Task Manager, Disk
  Management, System Properties, environment check.
- Module exceptions are caught, logged and reported without closing the application.
- Unhandled exceptions write a crash report to the log folder.
- Invalid CRT parameters and allocation failures are logged.
- Command line flags `--check` and `--version`.

## 1.0.0

Initial release.

- Console interface with consent, main menu and shared widgets.
- System audit with hardware, license, reboot and disk information.
- Quick setup applying the recommended privacy and performance baseline.
- Debloat and privacy module.
- Performance and gaming module.
- Software catalog with winget installation and Windows Memory Diagnostic.
- Network module for the optional Zapret package.
- Diagnostics with report export, `sfc /verifyonly` and `chkdsk /scan`.
- System restore integration.
- UTF-8 action logging under ProgramData.
- Cross-compilation from Linux with MinGW-w64 and a static runtime.
