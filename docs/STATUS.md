# Project status

Baseline is under active development. The table below describes the current maturity of each area.

| Area | Status | Notes |
| --- | --- | --- |
| System audit | Stable | Read-only. Some values depend on WMI and may be unavailable. |
| Quick setup | Stable | Creates a restore point first. Reboot required for some changes. |
| Debloat | Stable | Appx removal depends on the Windows edition and package presence. |
| Deep cleanup | Experimental | Service and optional feature availability depends on the Windows edition. |
| Performance | Stable | GPU scheduling requires a reboot. |
| Software catalog | Experimental | winget, mirror and vendor links can change. Some packages open a vendor page. Programming language installers depend on vendor indexes. |
| Browser installers | Stable | Official Mozilla and Google URLs, with a PowerShell fallback. |
| Unwanted software guard | Experimental | Image File Execution Options and the logon task may be flagged by security software. |
| Network (Zapret) | Experimental | Depends on the upstream release layout and WinDivert driver. |
| Telegram proxy | Experimental | Prebuilt builds and Python source setup depend on upstream releases and package indexes. |
| System tools | Stable | Standard Windows tools and CPUID. |
| Internet manager | Experimental | Depends on Get-NetTCPConnection/Get-NetUDPEndpoint and process permissions. |
| File manager | Experimental | Largest-file and duplicate scans can be slow on large folders. |
| Graphical panel | Experimental | Win32 GDI front end; modules open in separate console windows. |
| Health check | Experimental | Some checks return SKIP when PowerShell, WMI or a device subsystem is unavailable. |
| Automatic fixes | Experimental | Limited set. Some fixes require a reboot. Recycle Bin and temporary file cleanup are destructive. |
| Interface | Experimental | Taskbar position is Windows 10 only. Windows 11-only entries are disabled on Windows 10. Changes usually require an Explorer restart. |
| Classic context menu | Experimental | Windows 11 only. |
| Live performance | Stable | Sampled values, approximate by design. |
| Self test | Stable | Covers core helpers and low-level routines. |
| Downloads | Experimental | Direct links and GitHub Releases can change without notice. |

## Known limitations

- Windows 11 does not support moving the taskbar to the top or sides through supported settings.
- Explorer restart closes open File Explorer windows.
- Some health checks require an elevated session, PowerShell 5.1, WMI or a device driver.
- The guard blocks known executable names; installers with different names are not covered.
- The startup guard is a scheduled task, not a background service.
- Automatic fixes intentionally exclude SMART failures, dirty volumes, free space, pending reboots, Secure
  Boot and network configuration.
- No feature activates or licenses Windows.

## Reporting a problem

Include the Baseline version, Windows build, the affected module and the relevant log from
`%ProgramData%\Baseline\logs`. For download problems, also include the output of `baseline.exe --winget-test`
or `baseline.exe --download-test <url>`.
