#!/usr/bin/env python3
"""Build a game's companion: one archive for its Switch 2 version and, where there is one, the original. No game files needed."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import runpy
import subprocess
import tempfile
import zipfile

from portable import panel

GAMES = Path(__file__).resolve().parents[1] / "packages"
DM = GAMES.parents[1] / "BananaNative/dm"


def reader(profile):
    """The native companion's settings, or nothing for a game without one."""
    path = profile / "companion.py"
    return runpy.run_path(str(path)) if path.exists() else {}


def native_panel(profile, ndk, title):
    """Compile the checked-in profile reader with the Android NDK."""
    plan = reader(profile)
    switch = title != profile.name   # the original Switch version, where a reader supports it
    if switch and "SWITCH_BUILD" not in plan:
        raise ValueError("The native companion is for the Switch 2 version only")
    if not plan:
        raise ValueError("This game has no native companion")
    if not switch and "BUILD" not in plan:
        raise ValueError("The native companion is for the original Switch version only")
    compilers = list(ndk.glob("toolchains/llvm/prebuilt/*/bin/aarch64-linux-android31-clang"))
    if len(compilers) != 1:
        raise ValueError("Expected an Android NDK with one ARM64 clang toolchain")
    with tempfile.TemporaryDirectory() as work:
        lib = Path(work) / "reader.so"
        zstd = DM / "third_party/zstd/zstddeclib.c"
        obj = Path(work) / "zstd.o"
        subprocess.run([compilers[0], "-c", "-O2", "-fPIC", "-fvisibility=hidden",
                        zstd, "-o", obj], check=True)
        texture = Path(work) / "texture.o"
        subprocess.run([compilers[0], "-c", "-O2", "-fPIC", "-fvisibility=hidden", "-ffunction-sections",
                        DM / "gfx/tex/nvn_deswizzle.c", "-o", texture], check=True)
        subprocess.run([compilers[0], "-shared", "-fPIC", "-O2", "-Wall", "-Werror",
                        "-Wl,-z,max-page-size=16384", "-I", DM / "host/android", "-Wl,--gc-sections", "-I", DM / "gfx/tex", 
                        *([f"-DSWITCH_TITLE=UINT64_C(0x{title})"] if switch else []),
                        profile / plan["SOURCE"], obj, texture, "-lm", "-lz", "-lEGL", "-lGLESv3",
                        "-o", lib], check=True)
        if switch:
            return plan["panel"](switch=True), plan["SWITCH_BUILD"], lib.read_bytes()
        return plan["panel"](), plan["BUILD"], lib.read_bytes()


def has_reader(title):
    """Whether this edition of a game has a native companion."""
    profile = source(title)
    return ("BUILD" if title == profile.name else "SWITCH_BUILD") in reader(profile)


def source(title):
    """Find the profile for a title ID, including the original Switch version of a game."""
    if (GAMES / title / "panel.json").exists():
        return GAMES / title
    for path in GAMES.glob("*/panel.json"):
        if json.loads(path.read_text()).get("switch_title") == title:
            return path.parent
    raise ValueError(f"No companion for {title}")


def level(layout):
    """The app centres every text on its own ink, so "Special" would sit higher than "Star" beside it.
    Moving fixed texts with a descender down by half of it puts all of them on one line."""
    for page in layout["pages"]:
        widgets = []
        for w in page["widgets"]:
            widgets.append(w)
            if w["type"] not in ("label", "button") or "bind_text" in w or not set(w.get("text", "")) & set("gjpqy"):
                continue
            if "bg" in w:   # the plate stays, only its text moves
                widgets[-1] = {k: v for k, v in w.items() if k not in ("text", "text_scale", "color", "align")} | dict(text="")
                w = {k: v for k, v in w.items() if k not in ("bg", "pill", "on_tap", "payload")}
                widgets.append(w)
            x, y, wide, high = w["rect"]
            size = min(9*w.get("text_scale", 4), wide/(.52*len(w["text"])))   # long texts shrink to fit
            down = min(round(.21*size), high//2)
            w["rect"] = [x, y+down, wide, high-down] if high else [x, y+round(.105*size), wide, 0]
        page["widgets"] = widgets


def package(title, ndk=None):
    """The files of the package for one title ID, and its description."""
    if not re.fullmatch("[0-9A-F]{16}", title):
        raise ValueError("Expected a title ID")
    profile = source(title)
    spec = json.loads((profile / "panel.json").read_text())
    base = dict(format=1, title_id=title, name=spec["name"], version="2.1.0")
    if spec.get("native_only") and not ndk:
        raise ValueError("This companion requires the Android NDK (--ndk)")
    if ndk:
        layout, build_id, binary = native_panel(profile, ndk, title)
        path = f"modules/android-arm64-v8a/{title}.so"
        library = dict(path=path, sha256=hashlib.sha256(binary).hexdigest())
        module = dict(abi=1, build_ids=[build_id[:16]], libraries={"android-arm64-v8a": library})
        base.update(version=spec.get("version","1.1.0"), module=module, requires_module=True)
    else:
        gone = spec.get("switch_2_only") if title != profile.name else None
        if gone:   # rows the original Switch version does not have
            for page in spec["pages"]:
                page["rows"] = [row for row in page["rows"] if row[0] not in gone]
        layout = panel(spec)
    for each in [layout, *layout.get("layouts", [])]:
        level(each)
    files = {"package.json": json.dumps(dict(base, type="dual-screen-mod")),
             "dualscreen/manifest.json": json.dumps(dict(base, **layout))}
    if ndk:
        files["dualscreen/" + path] = binary
        files["LICENSE-zstd.txt"] = (DM / "third_party/zstd/LICENSE").read_bytes()
    return files, base


def editions(title):
    """The title IDs a game's archive serves. The Switch 2 version comes first."""
    profile = source(title)
    other = json.loads((profile / "panel.json").read_text()).get("switch_title")
    return [profile.name] + [other] * bool(other)


def build(title, out, ndk=None, only=False):
    """Write the archive with every edition of a game, or with one title alone for apps that read a single one.

    The Switch 2 version is at the root, where every app looks. Another edition is a complete package in editions/<title ID>/."""
    titles = [title] if only else editions(title)
    # A reader may know one edition only. The other one then gets the portable panel.
    mixed = len({has_reader(t) for t in titles}) > 1
    parts = [package(t, ndk if not mixed or has_reader(t) else None) for t in titles]
    with zipfile.ZipFile(out, "x", zipfile.ZIP_DEFLATED) as z:
        for t, (files, _) in zip(titles, parts):
            folder = "" if t == titles[0] else f"editions/{t}/"
            for name, data in files.items():
                if not name.startswith("LICENSE"):
                    z.writestr(folder + name, data)
        for name, data in {n: d for files, _ in parts for n, d in files.items() if n.startswith("LICENSE")}.items():
            z.writestr(name, data)
    return dict(parts[0][1], editions=titles)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("title", help="Title ID of either edition")
    parser.add_argument("--ndk", type=Path, help="Build the native companion using this Android NDK directory")
    parser.add_argument("--only", action="store_true", help="Pack this title ID alone, for app versions that read one edition per archive")
    parser.add_argument("--out", type=Path, help="Destination .dsmod.zip")
    args = parser.parse_args()
    out = args.out or Path(args.title + ".dsmod.zip")
    try:
        if out.exists():
            raise ValueError(f"Destination already exists: {out}")
        build(args.title, out, args.ndk, args.only)
    except (OSError, ValueError, KeyError, TypeError, AttributeError, RuntimeError, subprocess.CalledProcessError, zipfile.BadZipFile) as e:
        parser.error(str(e))
    print(out)


if __name__ == "__main__":
    main()
