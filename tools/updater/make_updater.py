#!/usr/bin/env python3
"""Build the Windows USB updater: BoilerAssistant-Updater-<version>.zip.

    python tools/updater/make_updater.py --firmware path/to/firmware.bin \\
        --version 26.12.1 --out dist [--arduino-cli path] [--data arduino-data-dir]

The zip holds only what uploading a ready-made .bin needs: arduino-cli.exe,
the UNO R4 board definition files, bossac (the uploader), Arduino's port
discovery tools and the package index (so it works offline), plus the release
firmware as a fallback for computers without internet.

Without --data it installs the UNO R4 platform into a temporary folder first.
Run it on Windows: the bundled tools are Windows programs.
"""
import argparse
import hashlib
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
PLATFORM = "arduino:renesas_uno"
PLATFORM_VERSION = "1.6.0"   # keep in step with .github/workflows/build.yml
PLATFORM_FILES = ("boards.txt", "platform.txt", "programmers.txt", "installed.json")
SCRIPTS = ("Update-BoilerAssistant.cmd", "Update-BoilerAssistant.ps1", "README.txt")


def install_platform(cli, data):
    config = data.parent / "arduino-cli.yaml"
    config.write_text(f"directories:\n  data: {data.as_posix()}\n"
                      f"  downloads: {(data / 'staging').as_posix()}\n"
                      f"  user: {(data.parent / 'user').as_posix()}\n", encoding="utf-8")
    for args in (["core", "update-index"], ["core", "install", f"{PLATFORM}@{PLATFORM_VERSION}"]):
        subprocess.run([cli, "--config-file", str(config), *args], check=True)


def copy_bundle_data(data, target):
    """Copy the parts of an arduino-cli data folder that an upload uses."""
    vendor, arch = PLATFORM.split(":")
    platform_dir = data / "packages" / vendor / "hardware" / arch / PLATFORM_VERSION
    platform_txt = (platform_dir / "platform.txt").read_text(encoding="utf-8")
    bossac_version = re.search(r"runtime\.tools\.bossac-([\w.\-]+?)\.path", platform_txt).group(1)
    pieces = {platform_dir / name: target / "packages" / vendor / "hardware" / arch / PLATFORM_VERSION / name
              for name in PLATFORM_FILES}
    pieces[data / "packages" / vendor / "tools" / "bossac" / bossac_version] = \
        target / "packages" / vendor / "tools" / "bossac" / bossac_version
    pieces[data / "packages" / "builtin"] = target / "packages" / "builtin"
    pieces[data / "package_index.json"] = target / "package_index.json"
    for source, destination in pieces.items():
        if not source.exists():
            sys.exit(f"missing from the Arduino data folder: {source}")
        destination.parent.mkdir(parents=True, exist_ok=True)
        if source.is_dir():
            shutil.copytree(source, destination)
        else:
            shutil.copy2(source, destination)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--firmware", required=True, type=Path, help="release .bin for the UNO R4 WiFi")
    parser.add_argument("--version", required=True, help="release version, e.g. 26.12.1")
    parser.add_argument("--out", required=True, type=Path, help="folder to write the zip into")
    parser.add_argument("--arduino-cli", default=shutil.which("arduino-cli"), help="arduino-cli.exe to bundle")
    parser.add_argument("--data", type=Path, help="existing arduino-cli data folder with the UNO R4 platform")
    args = parser.parse_args()

    if sys.platform != "win32":
        sys.exit("Build the updater on Windows: it bundles Windows programs.")
    if not re.fullmatch(r"\d+\.\d+\.\d+", args.version):
        sys.exit(f"version must be three numbers, e.g. 26.12.1: {args.version!r}")
    if not args.arduino_cli or not Path(args.arduino_cli).is_file():
        sys.exit("arduino-cli.exe not found: pass --arduino-cli")
    if not args.firmware.is_file():
        sys.exit(f"firmware not found: {args.firmware}")

    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        data = args.data
        if data is None:
            data = tmp / "install" / "data"
            data.mkdir(parents=True)
            install_platform(args.arduino_cli, data)

        bundle = tmp / "BoilerAssistant-Updater"
        (bundle / "tools").mkdir(parents=True)
        (bundle / "firmware").mkdir()
        for name in SCRIPTS:
            shutil.copy2(HERE / name, bundle / name)
        shutil.copy2(args.arduino_cli, bundle / "tools" / "arduino-cli.exe")
        copy_bundle_data(data, bundle / "tools" / "arduino-data")

        name = f"BoilerAssistant_{args.version}.bin"
        shutil.copy2(args.firmware, bundle / "firmware" / name)
        digest = hashlib.sha256(args.firmware.read_bytes()).hexdigest()
        (bundle / "firmware" / f"{name}.sha256").write_text(f"{digest}  {name}\n", encoding="ascii")

        args.out.mkdir(parents=True, exist_ok=True)
        archive = args.out / f"BoilerAssistant-Updater-{args.version}.zip"
        with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
            for path in sorted(bundle.rglob("*")):
                zf.write(path, path.relative_to(tmp).as_posix())
        unpacked = sum(p.stat().st_size for p in bundle.rglob("*") if p.is_file())
    print(f"wrote {archive} ({archive.stat().st_size / 1e6:.1f} MB; {unpacked / 1e6:.1f} MB unpacked)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
