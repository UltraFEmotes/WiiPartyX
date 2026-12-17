"""Play the selected Wii Party X Island, with END available throughout."""

import argparse
import json
import os
from pathlib import Path
import subprocess
import sys

from build_release import ISLAND_ID
from wpx_debug import run_menu


SETTINGS = Path(os.environ["APPDATA"]) / "dev.wiiparty.launcher" / "settings.json"


def launch_command(args):
    settings = json.loads(SETTINGS.read_text(encoding="utf-8-sig")) if SETTINGS.is_file() else {}
    if settings.get("activeVersion") != ISLAND_ID:
        print("Install and select Wii Party X in PartyLauncher Versions before playing.")
    if "weirdmm.wii-party-x" in settings.get("enabledMods", []):
        print("Disable Wii Party X in Mod library before pressing Play. Keep the Island selected.")
    parser = argparse.ArgumentParser(add_help=False)
    parser.add_argument("--launcher", default=os.environ.get("WPMOD_LAUNCHER"))
    options, _ = parser.parse_known_args(args)
    if options.launcher:
        return [options.launcher, "--log"]
    for base in ("LOCALAPPDATA", "ProgramFiles"):
        exe = Path(os.environ[base]) / "Wii Party Launcher" / "wp-launcher.exe"
        if exe.is_file():
            return [str(exe), "--log"]
    raise FileNotFoundError("Cannot find PartyLauncher. Set WPMOD_LAUNCHER to wp-launcher.exe.")


def launcher_open():
    # The SDK warns against starting two launchers because they compete for the Wiimotes.
    for name in ("wp-launcher.exe", "Dolphin.exe"):
        output = subprocess.check_output(["tasklist.exe", "/fi", f"imagename eq {name}", "/fo", "csv", "/nh"])
        if name.encode().lower() in output.lower():
            return True
    return False


def main():
    if launcher_open():
        print("PartyLauncher or Dolphin is already open. Opening just the debug menu.")
        print("To install a new build, use PartyLauncher Versions.")
        run_menu()
        return 0

    try:
        command = launch_command(sys.argv[1:])
        session = subprocess.Popen(command)
    except (OSError, ValueError) as error:
        print(error)
        return 1
    run_menu(hidden=True, session=session)
    return session.wait()


if __name__ == "__main__":
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        pass
