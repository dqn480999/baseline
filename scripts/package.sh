#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
version="$(sed -n 's/^project(baseline VERSION \([0-9.]*\).*/\1/p' "$root/CMakeLists.txt")"

"$root/scripts/build.sh"

if command -v zip >/dev/null 2>&1; then
  (cd "$root" && zip -j "dist/baseline-${version}-win64.zip" \
    dist/baseline.exe README.md LICENSE CHANGELOG.md)
  echo "archive: $root/dist/baseline-${version}-win64.zip"
else
  echo "zip is not installed, archive skipped" >&2
fi

if command -v makensis >/dev/null 2>&1; then
  makensis "$root/installer/baseline.nsi"
  echo "installer: $root/dist/baseline-setup.exe"
else
  echo "makensis is not installed, installer skipped" >&2
fi
