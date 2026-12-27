#!/usr/bin/env python3
"""Build a fresh directory with one installable package for each game, and a SHA-256 index."""
import argparse
import hashlib
import json
from pathlib import Path
import tempfile

from make_companion import build, reader, GAMES


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ndk", required=True, type=Path)
    parser.add_argument("--out", default=GAMES.parent / "dist", type=Path)
    args = parser.parse_args()
    if args.out.exists():
        parser.error("Choose a new output directory")
    args.out.parent.mkdir(parents=True, exist_ok=True)
    records = []
    with tempfile.TemporaryDirectory(dir=args.out.parent) as work:
        staging = Path(work) / "packages"
        staging.mkdir()
        for profile in sorted(GAMES.glob("*/panel.json")):
            native = bool(reader(profile.parent))
            spec = json.loads(profile.read_text())
            out = staging / (spec["name"] + ".dsmod.zip")
            meta = build(profile.parent.name, out, ndk=args.ndk if native else None)
            records.append(dict(name=spec["name"], title_ids=meta["editions"], file=out.name,
                                version=meta["version"], native=native,
                                sha256=hashlib.sha256(out.read_bytes()).hexdigest()))
        (staging / "catalog.json").write_text(json.dumps(records, ensure_ascii=False, indent=2) + "\n")
        staging.rename(args.out)
    print(f"Built {len(records)} packages in {args.out}")


if __name__ == "__main__":
    main()
