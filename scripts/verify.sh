#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
binary="$root/dist/baseline.exe"

if [[ ! -f "$binary" ]]; then
  echo "missing binary: $binary" >&2
  exit 1
fi

file "$binary"
x86_64-w64-mingw32-objdump -p "$binary" | grep -E "DLL Name|Subsystem"

if command -v wine >/dev/null 2>&1; then
  export WINEPREFIX="${WINEPREFIX:-$HOME/.cache/baseline-wine}"
  export WINEDEBUG="${WINEDEBUG:--all}"
  output="$(printf '\r\r\033' | wine "$binary" 2>/dev/null)"
  if ! grep -q "MAIN MENU" <<<"$output"; then
    echo "wine smoke test failed: main menu not rendered" >&2
    exit 1
  fi
  echo "wine smoke test: ok"
fi
