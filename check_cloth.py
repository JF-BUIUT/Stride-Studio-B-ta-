"""Audit one 30 fps garment animation with the local review renderer."""
import argparse
import csv
import io
import os
from pathlib import Path
import subprocess


def audit(scene):
    root = Path(__file__).resolve().parent
    result = subprocess.run(
        [root / "Stride.exe", "--review", scene.resolve(), "10", "212", "99"],
        cwd=root, env=dict(os.environ, STRIDE_CLOTH_STATS="1"),
        stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, check=True,
    )
    rows = [r for r in csv.reader(io.StringIO(result.stderr.decode(errors="replace")))
            if r and r[0] == "cloth"]
    layers = [r for r in csv.reader(io.StringIO(result.stderr.decode(errors="replace")))
              if r and r[0] == "layers"]
    if layers:
        print("Layer gap violations after solve", sum(int(r[4]) for r in layers),
              "of", sum(int(r[2]) for r in layers))
    if not rows:
        raise SystemExit("No garment detected")
    if any(int(r[1]) != i for i, r in enumerate(rows)):
        raise SystemExit("Expected one character and sequential frames")
    count, before, after = [sum(int(r[j]) for r in rows) for j in (2, 3, 4)]
    print(scene.name, len(rows), "frames,", count, "samples,", before, "->", after)
    if after > before:
        raise SystemExit("More capsule penetrations after solving")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("scenes", type=Path, nargs="+")
    for scene in parser.parse_args().scenes:
        audit(scene)
