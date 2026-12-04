#!/usr/bin/env python3
import argparse
import hashlib
import json
import os
import re
import subprocess
import sys
import urllib.parse
import urllib.request

CATALOG = [
    {"name": "Steam", "url": "https://cdn.fastly.steamstatic.com/client/installer/SteamSetup.exe", "file": "SteamSetup.exe"},
    {"name": "Discord", "url": "https://discord.com/api/downloads/distributions/app/installers/latest?channel=stable&platform=win&arch=x64", "file": "DiscordSetup.exe"},
    {"name": "Telegram", "repo": "telegramdesktop/tdesktop", "pattern": "setup-win-x64", "file": "TelegramSetup.exe"},
    {"name": "7-Zip", "repo": "ip7z/7zip", "pattern": "-x64.exe", "file": "7zip-x64.exe"},
    {"name": "WinRAR", "index": "https://www.win-rar.com/download.html", "pattern": "winrar-x64-", "file": "WinRARSetup.exe"},
    {"name": "VLC", "index": "https://get.videolan.org/vlc/last/win64/", "pattern": "win64.exe", "file": "VLCSetup.exe"},
    {"name": "Firefox", "url": "https://download.mozilla.org/?product=firefox-latest-ssl&os=win64&lang=en-US", "file": "FirefoxSetup.exe"},
    {"name": "Chrome", "url": "https://dl.google.com/chrome/install/ChromeStandaloneSetup64.exe", "file": "ChromeStandaloneSetup64.exe"},
    {"name": "Git", "repo": "git-for-windows/git", "pattern": "-64-bit.exe", "file": "GitSetup.exe"},
    {"name": "Visual Studio Code", "url": "https://update.code.visualstudio.com/latest/win32-x64-user/stable", "file": "VSCodeSetup.exe"},
    {"name": "Notepad++", "repo": "notepad-plus-plus/notepad-plus-plus", "pattern": "Installer.x64.exe", "file": "NotepadPlusPlusSetup.exe"},
    {"name": "OBS Studio", "repo": "obsproject/obs-studio", "pattern": "Windows-x64-Installer.exe", "file": "OBSSetup.exe"},
    {"name": "Spotify", "url": "https://download.scdn.co/SpotifySetup.exe", "file": "SpotifySetup.exe"},
    {"name": "PowerToys", "repo": "microsoft/PowerToys", "pattern": "PowerToysSetup-", "file": "PowerToysSetup.exe"},
    {"name": "ShareX", "repo": "ShareX/ShareX", "pattern": "setup-x64.exe", "file": "ShareXSetup.exe"},
    {"name": "qBittorrent", "url": "https://sourceforge.net/projects/qbittorrent/files/latest/download", "file": "qBittorrentSetup.exe"},
    {"name": "HWiNFO", "url": "https://www.sac.sk/download/utildiag/hwi_860x.exe", "file": "HWiNFO-x64.exe"},
    {"name": "CrystalDiskInfo", "url": "https://sourceforge.net/projects/crystaldiskinfo/files/latest/download", "file": "CrystalDiskInfo.zip"},
]

USER_AGENT = "Baseline catalog downloader"


def fetch_text(url):
    request = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
    with urllib.request.urlopen(request, timeout=40) as response:
        return response.read().decode("utf-8", errors="replace")


def choose_asset(assets, pattern):
    candidates = [asset for asset in assets if pattern.lower() in asset["name"].lower()]
    if not candidates:
        return None
    for asset in candidates:
        name = asset["name"].lower()
        if ("x64" in name or "64-bit" in name) and "arm64" not in name:
            return asset["browser_download_url"]
    return candidates[0]["browser_download_url"]


def resolve(entry):
    if "url" in entry:
        return entry["url"]
    if "repo" in entry:
        data = json.loads(fetch_text(f"https://api.github.com/repos/{entry['repo']}/releases/latest"))
        return choose_asset(data.get("assets", []), entry["pattern"])
    if "index" in entry:
        html = fetch_text(entry["index"])
        for link in re.findall(r'href="([^"]+)"', html):
            if entry["pattern"].lower() in link.lower():
                return urllib.parse.urljoin(entry["index"], link.replace("&amp;", "&"))
    return None


def download(url, path):
    command = ["curl", "-L", "--fail", "--retry", "3", "--connect-timeout", "20", "--silent", "--show-error", "-o", path, url]
    result = subprocess.run(command)
    if result.returncode != 0:
        return False
    return os.path.exists(path) and os.path.getsize(path) > 1024


def sha256(path):
    digest = hashlib.sha256()
    with open(path, "rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", default=os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "installers"))
    parser.add_argument("--force", action="store_true")
    args = parser.parse_args()
    os.makedirs(args.output, exist_ok=True)
    rows = []
    failures = 0
    for entry in CATALOG:
        print(f"[resolve] {entry['name']}", flush=True)
        url = resolve(entry)
        if not url:
            print(f"[fail] {entry['name']}: no download URL", flush=True)
            failures += 1
            continue
        path = os.path.join(args.output, entry["file"])
        if not args.force and os.path.exists(path) and os.path.getsize(path) > 1024:
            size = os.path.getsize(path)
            rows.append((entry["name"], entry["file"], url, size, sha256(path)))
            print(f"[skip] {entry['file']} {size} bytes", flush=True)
            continue
        print(f"[download] {entry['name']}: {url}", flush=True)
        if not download(url, path):
            print(f"[fail] {entry['name']}", flush=True)
            failures += 1
            continue
        size = os.path.getsize(path)
        digest = sha256(path)
        rows.append((entry["name"], entry["file"], url, size, digest))
        print(f"[ok] {entry['file']} {size} bytes", flush=True)
    manifest = os.path.join(args.output, "manifest.csv")
    with open(manifest, "w", encoding="utf-8") as stream:
        stream.write("name,file,url,bytes,sha256\n")
        for name, file, url, size, digest in rows:
            stream.write(f'"{name}","{file}","{url}",{size},{digest}\n')
    print(f"[done] {len(rows)} downloaded, {failures} failed, manifest: {manifest}", flush=True)
    return 0 if failures == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
