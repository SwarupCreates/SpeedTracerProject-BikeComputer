"""Read-only checks for SpeedTracer PAK1 archives. No OSM dependencies required."""
import argparse
import struct
from pathlib import Path

HEADER = struct.Struct("<4sI")
INDEX = struct.Struct("<HHII")
TILE = struct.Struct("<4sHHBBHHH")
FEATURE = struct.Struct("<BBH")


def check(condition, detail):
    if not condition:
        raise ValueError(detail)


def audit(path):
    size = path.stat().st_size
    with path.open("rb") as src:
        magic, count = HEADER.unpack(src.read(HEADER.size))
        check(magic == b"PAK1" and 0 < count <= 50000, "invalid PAK header")
        entries = list(INDEX.iter_unpack(src.read(count * INDEX.size)))
        check(len(entries) == count, "short index")
        keys = [(x, y) for x, y, _, _ in entries]
        check(len(set(keys)) == count, "duplicate tile")
        end = HEADER.size + count * INDEX.size
        largest = points = 0
        for x, y, offset, length in sorted(entries, key=lambda row: row[2]):
            tag = f"tile {x},{y}"
            check(end <= offset and offset + length <= size, tag + " overlaps or exceeds file")
            end = offset + length
            src.seek(offset)
            magic, tx, ty, z, _, nf, np, _ = TILE.unpack(src.read(TILE.size))
            check((magic, tx, ty, z) == (b"MAP1", x, y, 14), tag + " header mismatch")
            check(TILE.size + FEATURE.size * nf + 4 * np == length, tag + " size mismatch")
            for _, n, first in FEATURE.iter_unpack(src.read(nf * FEATURE.size)):
                check(first + n <= np, tag + " feature exceeds point array")
            largest = max(largest, length)
            points += np
        return (f"{count:,} tiles, {points:,} points, {largest:,} B max tile, "
                f"{INDEX.size * count:,} B index, sorted={keys == sorted(keys)}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("files", nargs="*", type=Path)
    paths = parser.parse_args().files or sorted((Path(__file__).resolve().parents[1] / "maps").glob("*.pak"))
    if not paths:
        parser.error("No .pak files found")
    failed = False
    for path in paths:
        try:
            print(path.name, audit(path))
        except (OSError, ValueError, struct.error) as exc:
            print(path.name, "FAIL", exc)
            failed = True
    raise SystemExit(int(failed))
