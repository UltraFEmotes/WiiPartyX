"""Run Blender in the background. No arguments runs an isolated model render."""
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile


def blender():
    override = os.getenv("BLENDER_EXE")
    if override:
        return override
    root = Path(os.environ.get("ProgramFiles", "C:/Program Files")) / "Blender Foundation"
    preferred = root / "Blender 5.3" / "blender.exe"
    if preferred.is_file():
        return str(preferred)
    found = shutil.which("blender")
    if found:
        return found
    raise SystemExit("Set BLENDER_EXE to the Blender executable.")


def run(args):
    cmd = [blender(), "--background", "--factory-startup", "--disable-autoexec",
           "--threads", "4", "--python-exit-code", "1", *args]
    subprocess.run(cmd, check=True, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))


def check():
    # Keep the model generator's relative output directory inside a temporary tree.
    with tempfile.TemporaryDirectory(prefix="wpx-blender-") as tmp:
        script = Path(tmp) / "tools/art/models.py"
        script.parent.mkdir(parents=True)
        shutil.copyfile(Path(__file__).with_name("models.py"), script)
        run(["--python", str(script), "--", "lucky"])
        png = (Path(tmp) / "assets/models/lucky.png").read_bytes()
        if (not png.startswith(b"\x89PNG\r\n\x1a\n") or len(png) < 1024
                or struct.unpack(">II", png[16:24]) != (256, 256) or b"IEND" not in png[-12:]):
            raise SystemExit("Unexpected Blender render output.")
        print("Headless Blender verified with a 256 x 256 Lucky Die render.")


if __name__ == "__main__":
    if sys.argv[1:] in ([], ["--check"]):
        check()
    else:
        run(sys.argv[1:])
