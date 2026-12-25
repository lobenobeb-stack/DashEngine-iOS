#!/usr/bin/env python3
"""Dash Engine iOS preflight checks.

Verifies everything the iOS port needs from this repository before a Mac
runner spends time on Unreal Engine access: the launcher sources, the
staged launcher artwork (a real PNG at landscape resolution), the iOS
target/plugin configuration in the .uproject, and the iOS config that
selects the touch viewport. Exits non-zero and lists every failure it
finds instead of stopping at the first one.

Usage: python3 tools/ios_preflight.py [--root PATH]
"""

import argparse
import json
import struct
import sys
from pathlib import Path

REQUIRED_FILES = [
    "DashEngine.uproject",
    "Source/DashEngine/Private/DashTouchViewport.cpp",
    "Source/DashEngine/Private/DashTouchViewport.h",
    "Source/DashEngine/Private/DashDeckCore.h",
    "Source/DashEngine/Private/IOS/DashDeckFeedback.mm",
    "Content/DashLaunchArt/Backdrop.png",
    "Config/IOS/IOSEngine.ini",
]

# Plugins that must stay off iOS; the .uproject blacklists them for IOS.
IOS_BLACKLISTED_PLUGINS = [
    "SteamAudio",
    "SteamController",
    "OnlineSubsystemSteam",
    "ApexDestruction",
    "WindowsDeviceProfileSelector",
]

PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
MIN_BACKDROP_WIDTH = 1280
MIN_BACKDROP_HEIGHT = 720


def check_png(path):
    """Return (width, height) for a PNG, or raise ValueError."""
    data = path.read_bytes()[:33]
    if len(data) < 33 or not data.startswith(PNG_SIGNATURE):
        raise ValueError("not a PNG file (bad signature)")
    if data[12:16] != b"IHDR":
        raise ValueError("PNG has no IHDR chunk")
    width, height = struct.unpack(">II", data[16:24])
    return width, height


def run(root):
    failures = []

    for rel in REQUIRED_FILES:
        if not (root / rel).is_file():
            failures.append(f"missing required file: {rel}")

    backdrop = root / "Content/DashLaunchArt/Backdrop.png"
    if backdrop.is_file():
        try:
            width, height = check_png(backdrop)
            if width < MIN_BACKDROP_WIDTH or height < MIN_BACKDROP_HEIGHT:
                failures.append(
                    f"Backdrop.png is {width}x{height}, need at least "
                    f"{MIN_BACKDROP_WIDTH}x{MIN_BACKDROP_HEIGHT} landscape"
                )
            elif width <= height:
                failures.append(f"Backdrop.png is {width}x{height}, must be landscape")
        except ValueError as exc:
            failures.append(f"Backdrop.png invalid: {exc}")

    uproject = root / "DashEngine.uproject"
    if uproject.is_file():
        try:
            project = json.loads(uproject.read_text(encoding="utf-8"))
        except (ValueError, UnicodeDecodeError) as exc:
            failures.append(f"DashEngine.uproject is not valid JSON: {exc}")
            project = None
        if project is not None:
            if project.get("EngineAssociation") != "4.27":
                failures.append(
                    "DashEngine.uproject EngineAssociation is "
                    f"{project.get('EngineAssociation')!r}, expected '4.27'"
                )
            if "IOS" not in project.get("TargetPlatforms", []):
                failures.append("DashEngine.uproject TargetPlatforms does not include IOS")
            plugins = {p.get("Name"): p for p in project.get("Plugins", [])}
            for name in IOS_BLACKLISTED_PLUGINS:
                plugin = plugins.get(name)
                if plugin and plugin.get("Enabled") and "IOS" not in plugin.get(
                    "BlacklistPlatforms", []
                ):
                    failures.append(f"plugin {name} is enabled without an IOS blacklist")

    ios_engine = root / "Config/IOS/IOSEngine.ini"
    if ios_engine.is_file():
        text = ios_engine.read_text(encoding="utf-8", errors="replace")
        if "DashTouchViewport" not in text:
            failures.append(
                "Config/IOS/IOSEngine.ini does not select DashTouchViewport "
                "as the game viewport client"
            )

    default_game = root / "Config/DefaultGame.ini"
    if default_game.is_file():
        text = default_game.read_text(encoding="utf-8", errors="replace")
        if 'DirectoriesToAlwaysStageAsUFS=(Path="DashLaunchArt")' not in text:
            failures.append(
                "Config/DefaultGame.ini does not stage DashLaunchArt as UFS, "
                "so Backdrop.png would not ship in the iOS package"
            )
    else:
        failures.append("missing required file: Config/DefaultGame.ini")

    return failures


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", default=".", help="repository root (default: .)")
    args = parser.parse_args(argv)
    root = Path(args.root).resolve()

    failures = run(root)
    if failures:
        print("Dash Engine iOS preflight FAILED:")
        for failure in failures:
            print(f"  - {failure}")
        return 1
    print("Dash Engine iOS preflight passed: launcher sources, artwork, "
          "iOS target/plugin config and staging are all present.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
