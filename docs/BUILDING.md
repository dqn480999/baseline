# Building

## Prerequisites

On Debian or Ubuntu:

```bash
sudo apt install build-essential cmake ninja-build mingw-w64 wine
```

On Arch or EndeavourOS:

```bash
sudo pacman -S --needed base-devel cmake ninja mingw-w64-gcc wine
```

`wine` is optional and is used only for smoke testing.

## Configure

```bash
cmake -S . -B build -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mingw64.cmake \
  -DCMAKE_BUILD_TYPE=Release
```

The toolchain file selects `x86_64-w64-mingw32-gcc`, `x86_64-w64-mingw32-g++` and
`x86_64-w64-mingw32-windres`.

## Build

```bash
cmake --build build
```

The output is `dist/baseline.exe`. Release builds use function and data sections, `--gc-sections` and
`-s`, which reduces the stripped binary to about 2.3 MB.

Do not add `-Os` with the MinGW-w64 GCC 16 toolchain used here: it produces an unresolved
`std::string` move constructor at link time. Keep the default `-O2`/`-O3` release optimization.

The target links the GCC and C++ runtimes statically. The Universal C Runtime is resolved from Windows, so
no MinGW runtime DLL has to be shipped.

## Resources

`resources/app.manifest` requests administrator rights, declares UTF-8 as the active code page, enables
per-monitor DPI awareness and long path support.

`resources/baseline.rc` embeds the manifest and version information. Resource compilation uses the include
path `resources`, configured in `CMakeLists.txt`.

## Smoke test

```bash
export WINEPREFIX="$HOME/.cache/baseline-wine"
printf '\r\r\033' | wine dist/baseline.exe
```

The application should print the disclaimer, accept it with Enter, print the consent screen, accept it with
Enter, render the main menu and exit with Escape. System operations are not executed during this check.
`scripts/verify.sh` asserts that the main menu was rendered.

Run the internal checks:

```bash
export WINEPREFIX="$HOME/.cache/baseline-wine"
wine dist/baseline.exe --self-test
```

The self test covers UTF-8 conversion, JSON escaping, the ProgramData layout, file access, registry access,
command discovery, large-output capture, RDTSC, secure wipe and CPUID. It exits non-zero when a check fails.

Winget diagnostics:

```bash
wine dist/baseline.exe --winget-test
```

Download diagnostics:

```bash
wine dist/baseline.exe --download-test https://www.example.com
```

The command uses the same built-in Windows download chain as the download screens: `curl.exe` when
available, then PowerShell WebClient, BITS, `bitsadmin`, `certutil` and WinHTTP COM.

## Catalog installers

```bash
python3 scripts/download-catalog.py --output ../baseline-installers
```

The script resolves GitHub Releases, official URLs and vendor index pages, downloads each catalog installer
and writes `manifest.csv` with the URL, byte size and SHA-256 hash. The directory is intentionally outside
the repository. Use `--force` to redownload existing files.

The complete set is about 1.6 GB. Installers remain under their own licenses and are not committed. The
public mirror is `https://github.com/dqn480999/baseline-installers`; the program downloads from its latest
release.

## Packaging

```bash
./scripts/package.sh
```

The script builds the binary, creates `dist/baseline-<version>-win64.zip` when `zip` is available and runs
`makensis` on `installer/baseline.nsi` when NSIS is installed. The installer installs to Program Files,
creates Start menu and desktop shortcuts and registers an uninstaller.

## Continuous integration

`.github/workflows/build.yml` builds the project on Ubuntu with MinGW-w64, runs the self test under Wine and
uploads the binary as a workflow artifact.

## Inspecting the binary

```bash
file dist/baseline.exe
x86_64-w64-mingw32-objdump -p dist/baseline.exe | grep -E "DLL Name|Subsystem"
```

Expected: PE32+ console executable, x86-64, referencing ADVAPI32, KERNEL32, SHELL32 and the Universal C
Runtime API sets.

## Troubleshooting

- `CMAKE_RC_COMPILER not found`: install `mingw-w64-gcc`, which provides `windres`.
- `undefined reference to WinMain`: the target must remain a console application; do not add `WIN32` to
  `add_executable`.
- Manifest not applied: confirm `resources/baseline.rc` is part of the target sources and that
  `CMAKE_RC_FLAGS` contains the resources include path.
- Elevation loop under Wine: Wine does not enforce the manifest; the runtime check may request elevation.
  Use the smoke test command above, which passes the disclaimer and consent screens.
- Downloads under Wine: Wine lacks the Windows download stack. Test downloads on Windows with
  `--download-test`.
- Some modules are experimental; see `docs/STATUS.md` before reporting a failure.
