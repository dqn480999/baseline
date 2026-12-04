# Security

## Privilege model

Baseline requires administrator rights. The requirement is declared in the application manifest with
`requireAdministrator` and verified at runtime with the token elevation state. Account membership is
reported separately. If the process is not elevated and the account is an administrator, the application
offers to relaunch elevated.

Some modules are experimental and depend on edition-specific services, optional features, vendor links or
security-software behavior. See `docs/STATUS.md`.

The application does not create background services or persistent processes. The optional startup guard
creates a logon scheduled task named `BaselineGuard` that runs `baseline.exe --guard` and exits. The task is
created only on explicit request and can be removed from the guard screen. Each other operation runs in the
current elevated session and finishes before control returns to the menu.

## Consent

A disclaimer screen is shown first and states that the software is provided as is and that the operator is
responsible for the approved changes. The consent screen follows. Both accept with the arrow keys and Enter
or `Y`; Escape or `N` declines.
Declining writes a log entry and exits with code 0. No operation runs before consent.

## Confirmation

Every module requires an explicit selection. Multi-select screens start with no items selected. Destructive
operations such as Deep cleanup, Quick setup, Guard removal or blocking, health auto-fix and interface reset
require three-step confirmation: a yes/no prompt, the typed word `CONFIRM`, and a final yes/no prompt.

## Logging

Actions are appended to `%ProgramData%\Baseline\logs\baseline-YYYYMMDD-HHMMSS.log` as UTF-8. A line contains
a timestamp, a severity and the action result. Logs never contain credentials, tokens or personal data beyond
the computer and user names shown in the audit report.

## Network access

Baseline performs network access only on explicit user action:

1. A Zapret download. The request goes to the GitHub API and the release asset URL returned by that API.
2. A winget installation. winget performs its own network access.
3. A direct software or browser download. The downloader tries the Baseline installer mirror first, then the
   vendor source. It uses `curl.exe` when present, then PowerShell WebClient, BITS, `bitsadmin`, `certutil` and WinHTTP COM.
   Files are written to the user Downloads folder; GitHub API and vendor index pages are queried to resolve
   the asset.
4. Manual packages open the vendor download page in the default browser.

There is no telemetry, analytics, update check or background synchronization.

## System changes

Changes fall into these groups:

- Appx package removal for all users and from the provisioned image.
- Registry policy and preference values under `HKLM` and `HKCU`.
- Image File Execution Options entries used by the guard. Existing `Debugger` values are saved to
  `%ProgramData%\Baseline\guard-backup.tsv` and restored when the blocks are removed.
- Service start type and state for telemetry services and the optional Zapret services.
- Command invocations: `powercfg`, `sfc`, `chkdsk`, `mdsched`, `sc`, `winget`, `curl`, `explorer`.
- Downloaded installers in the user Downloads folder, started only after an explicit selection.

The report export, logs, optional Zapret directory, downloaded installers and temporary PowerShell scripts
are the files Baseline writes. Temporary scripts are deleted after execution.

## Windows activation

Baseline does not activate, license or modify Windows licensing state. The audit reports the license status
returned by Windows for information only. No product keys, KMS servers or activation commands are used.

## Third-party package

The Zapret package is downloaded from its upstream repository on explicit request and executed from the
local ProgramData directory. It contains a WinDivert driver that some antivirus products classify as a
risk tool. Review the upstream documentation and add an exclusion only if you understand the consequences.
Baseline does not modify antivirus configuration.

## Rollback

- Create a restore point before applying changes. Quick setup does so automatically.
- Registry policy values can be removed through Group Policy Editor or the registry.
- Removed Appx packages can be reinstalled from the Microsoft Store.
- Disabled services can be re-enabled with `sc config <name> start= auto`.
- The optional Zapret copy can be removed by deleting `%ProgramData%\Baseline\zapret`.

## Reporting a vulnerability

Open a private security advisory in the repository. Include the version, the Windows build and a minimal
reproduction. Do not include personal data from logs.
