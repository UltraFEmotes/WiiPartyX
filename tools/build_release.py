"""Build, validate and install Wii Party X. Use --no-install for packaging only."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
MOD = ROOT / "mod"
SDK = Path(os.environ.get("WPMOD_SDK", Path.home() / "Downloads" / "WiiParty-ModSDK-0.2.0"))
ISLAND_ID = "weirdmm.wii-party-x-island"
VERSION = "0.2.9"


def dolphin_running():
    output = subprocess.check_output(
        ["tasklist.exe", "/fi", "imagename eq Dolphin.exe", "/fo", "csv", "/nh"],
        creationflags=subprocess.CREATE_NO_WINDOW)
    return b'"dolphin.exe"' in output.lower()


def install(package, launcher):
    """Update this project's Island only. Leave launcher preferences and saves alone."""
    versions = launcher / "versions"
    dest = versions / ISLAND_ID
    if not versions.is_dir() or dest.resolve() != versions.resolve() / ISLAND_ID:
        raise RuntimeError(f"Unexpected PartyLauncher Versions path: {dest}")
    if dest.exists():
        old = json.loads((dest / "version.json").read_text(encoding="utf-8-sig"))
        if old.get("id") != ISLAND_ID:
            raise ValueError("The existing folder belongs to another Island")
    with zipfile.ZipFile(package) as archive:
        manifest = json.loads(archive.read("version.json"))
        if manifest["id"] != ISLAND_ID:
            raise ValueError("Wrong Island package")
        entries = {}
        for item in archive.infolist():
            if item.is_dir():
                continue
            path = Path(item.filename)
            target = dest / path
            if (path.anchor or ".." in path.parts or ":" in item.filename
                    or target.resolve() != dest.resolve() / path or target in entries):
                raise ValueError(f"Invalid package path: {item.filename}")
            entries[target] = archive.read(item)
    changes = [p for p,v in entries.items() if not p.exists() or p.read_bytes() != v]
    changes.sort(key=lambda p: p.name == "version.json")
    with tempfile.TemporaryDirectory(dir=launcher, prefix="wpx-stage-") as stage:
        stage = Path(stage)
        for i, p in enumerate(changes):
            (stage / str(i)).write_bytes(entries[p])
            if p.exists():
                (stage / f"{i}.old").write_bytes(p.read_bytes())
        if changes and dolphin_running():
            raise RuntimeError("Dolphin is running. Close the game before updating Wii Party X.")
        written = []
        try:
            for i, p in enumerate(changes):
                p.parent.mkdir(parents=True, exist_ok=True)
                os.replace(stage / str(i), p)
                written.append((i,p))
            for p,v in entries.items():
                if p.read_bytes() != v:
                    raise OSError(f"Verification failed: {p}")
        except Exception:
            for i,p in reversed(written):
                backup = stage / f"{i}.old"
                if backup.exists():
                    os.replace(backup,p)
                else:
                    p.unlink(missing_ok=True)
            raise
    print(f"Installed {manifest['version']} in PartyLauncher Versions. "
          f"{len(changes)} updated, {len(entries)} files verified.")


def verify_sources(archive, mod):
    """Verify what will ship against both compiler and art outputs."""
    expected = {}
    for path in (mod / "files").rglob("*"):
        if path.is_file():
            expected[path.relative_to(mod / "files").as_posix()] = path
    spec = json.loads((mod / "wpmod.json").read_text(encoding="utf8"))
    manifest = json.loads(archive.read("version.json"))
    verify_manifest(manifest, spec, expected.keys())
    for source in spec["code"]["mr001"]["sources"]:
        obj = Path(source).with_suffix(".o").name
        expected["code/mr001/" + obj] = mod / "build/obj/mr001" / obj
    unexpected = set(archive.namelist()) - set(expected) - {"version.json"}
    if unexpected:
        raise ValueError(f"Unexpected package entries: {sorted(unexpected)}")
    if len(set(archive.namelist())) != len(archive.namelist()):
        raise ValueError("Duplicate package paths")
    for name,path in expected.items():
        if archive.read(name) != path.read_bytes():
            raise ValueError(f"Package differs from {path}")


def verify_manifest(manifest, spec, files):
    """An archive member alone is invisible to the game's virtual filesystem."""
    if spec["id"] != ISLAND_ID or spec["version"] != VERSION or spec.get("package") != "version":
        raise ValueError("Expected the 0.2.9 Island")
    for key in ("id", "version", "games", "messages", "theme", "icon", "conflicts"):
        if manifest.get(key) != spec[key]:
            raise ValueError(f"Package differs from source manifest field {key}")
    expected = sorted(("/" + path[5:], path) for path in files if path.startswith("disc/"))
    for source in (spec, manifest):
        actual = sorted((entry["disc"], entry["file"]) for patch in source["patches"]
                        if patch["type"] == "files" for entry in patch["files"])
        if actual != expected:
            raise ValueError(f"Invalid disc mounts. Missing {set(expected)-set(actual)}, "
                             f"unexpected {set(actual)-set(expected)}, duplicates {len(actual)-len(set(actual))}")
    code = spec["code"]["mr001"]
    objects = ["code/mr001/" + Path(src).with_suffix(".o").name for src in code["sources"]]
    modules = [p["modules"] for p in manifest["patches"] if p["type"] == "code"]
    if modules != [{"mr001": {"objects": objects, "hooks": code["hooks"]}}]:
        raise ValueError("Packaged board objects or hooks differ from the source manifest")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--no-install", action="store_true")
    args = parser.parse_args()
    spec = json.loads((MOD / "wpmod.json").read_text(encoding="utf-8"))
    if spec.get("package") != "version" or spec["id"] != ISLAND_ID or spec["version"] != VERSION:
        raise ValueError("Expected the 0.2.9 Island manifest")
    command = [sys.executable, str(SDK / "wpmod.py")]
    subprocess.run(["node", "tools/art/build.cjs", "--check"], cwd=ROOT, check=True)
    subprocess.run([*command, "build", str(MOD)], check=True)
    package = MOD / "build" / f"Wii-Party-X-{spec['version']}.wpver"
    subprocess.run([*command, "check", str(package), "--dol", "auto"], check=True)
    with zipfile.ZipFile(package) as archive:
        if archive.testzip() is not None:
            raise ValueError("Package CRC failed")
        verify_sources(archive, MOD)
        manifest = json.loads(archive.read("version.json"))
        if manifest["id"] != spec["id"] or manifest["version"] != spec["version"]:
            raise ValueError("Package identity does not match source")
        required = [manifest["icon"]]
        for patch in manifest["patches"]:
            if patch["type"] == "files":
                required.extend(entry["file"] for entry in patch["files"])
        for section in ("hero", "home", "library", "modes"):
            required.extend(entry["image"] for entry in manifest["theme"][section])
        for path in required:
            if not archive.getinfo(path).file_size:
                raise ValueError(f"Empty asset {path} in {package.name}")
    print(f"Island  {package}")
    if not args.no_install:
        import unittest
        suite = unittest.defaultTestLoader.discover(str(ROOT / "tools"))
        result = unittest.TextTestRunner(verbosity=1).run(suite)
        if not result.wasSuccessful() or result.skipped:
            raise SystemExit(f"Install stopped. Failures or skipped checks: {result.skipped}")
        install(package, Path(os.environ["APPDATA"]) / "dev.wiiparty.launcher")


if __name__ == "__main__":
    main()
