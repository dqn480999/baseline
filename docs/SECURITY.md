# Security

## Privilege model

Baseline requires administrator rights. The requirement is declared in the application manifest with
`requireAdministrator` and verified at runtime with a token membership check for the Administrators group.
If the check fails, the application offers to relaunch elevated and exits.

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
operations such as service removal, hibernation disablement and application removal require a separate
confirmation.

## Logging

Actions are appended to `%ProgramData%\Baseline\logs\baseline-YYYYMMDD-HHMMSS.log` as UTF-8. A line contains
a timestamp, a severity and the action result. Logs never contain credentials, tokens or personal data beyond
the computer and user names shown in the audit report.

## Network access

Baseline performs network access only in two cases:

1. The user confirms a Zapret download. The request goes to the GitHub API and the release asset URL returned
   by that API.
2. The user starts a winget installation or a browser download. winget performs its own network access;
   browser downloads use `curl.exe` with a PowerShell fallback and write only to the user Downloads folder.

There is no telemetry, analytics, update check or background synchronization.

## System changes

Changes fall into four groups:

- Appx package removal for all users and from the provisioned image.
- Registry policy and preference values under `HKLM` and `HKCU`.
- Image File Execution Options entries used by the guard. Existing `Debugger` values are saved to
  `%ProgramData%\Baseline\guard-backup.tsv` and restored when the blocks are removed.
- Service start type and state for telemetry services and the optional Zapret services.
- Command invocations: `powercfg`, `sfc`, `chkdsk`, `mdsched`, `sc`, `winget`, `explorer`.

The report export and logs are the only files Baseline writes outside of the optional Zapret directory and
the temporary PowerShell scripts, which are deleted after execution.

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
