#!/usr/bin/env python3
"""Check your F.E.A.R. 2 (Xbox 360) game folder and lay it out for the SD card.

    python3 fear2/tools/stage_sd.py --game <your game folder> -o sd/switch/fear2-nx

Your folder is the disc's contents as extracted (default.xex, default.archcfg, autoexec.cfg, the four .Arch01
archives, Game/, LowViolence/). It is copied to <output>/game/, the place src/fear2_app.h looks for it. Nothing is
changed in your folder; existing copies with the same size are skipped. $SystemUpdate (the console's own update) is
not needed and is left out. The largest file (Layer01.Arch01, about 1.7 GB) fits FAT32's 4 GB limit.
"""
import argparse
import hashlib
import shutil
import sys
from pathlib import Path

REQUIRED = ["default.xex", "default.archcfg", "Layer01.Arch01", "Layer02.Arch01", "LayerA.Arch01", "LayerL.Arch01"]
OPTIONAL = ["autoexec.cfg"]
FOLDERS = ["Game", "LowViolence"]
SKIP = {"$SystemUpdate"}
FAT32_LIMIT = 4 * 1024**3 - 1


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def copy(src: Path, dst: Path) -> bool:
    if dst.is_file() and dst.stat().st_size == src.stat().st_size:
        return False
    dst.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(src, dst)
    return True


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--game", required=True, type=Path, help="your extracted game folder")
    ap.add_argument("-o", "--output", required=True, type=Path, help="e.g. sd/switch/fear2-nx")
    ap.add_argument("--check-only", action="store_true", help="only check the folder")
    args = ap.parse_args()

    game: Path = args.game
    missing = [n for n in REQUIRED if not (game / n).is_file()]
    if missing:
        print(f"{game}: missing {', '.join(missing)}", file=sys.stderr)
        return 1
    xex = (game / "default.xex").read_bytes()[:4]
    if xex != b"XEX2":
        print(f"{game}/default.xex is not an Xbox 360 XEX2 executable", file=sys.stderr)
        return 1
    files = [game / n for n in REQUIRED + OPTIONAL if (game / n).is_file()]
    for folder in FOLDERS:
        if (game / folder).is_dir():
            files += [p for p in (game / folder).rglob("*") if p.is_file()]
    too_big = [p for p in files if p.stat().st_size > FAT32_LIMIT]
    if too_big:
        print("warning: larger than FAT32 allows (use exFAT): " + ", ".join(p.name for p in too_big))
    print(f"default.xex SHA-256 {sha256(game / 'default.xex')}")
    total = sum(p.stat().st_size for p in files)
    print(f"{len(files)} files, {total / 1024**3:.2f} GB")
    if args.check_only:
        return 0
    out = args.output / "game"
    copied = 0
    for p in files:
        rel = p.relative_to(game)
        if rel.parts[0] in SKIP:
            continue
        if copy(p, out / rel):
            copied += 1
            print(f"  {rel}")
    print(f"{copied} copied to {out} (the rest were there already)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
