"""Generate isolated test databases using a local CDAL SDK and official data."""
import argparse
import json
from pathlib import Path

from cdal_tools import binfmt


def symbols(variant):
    path = Path(__file__).resolve().parents[2] / variant / "cdal" / "features.json"
    groups = json.loads(path.read_text(encoding="utf-8"))["features"]
    return {name for group in groups for name in group["ids"]}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("catalog", type=Path)
    parser.add_argument("output", type=Path, help="A new directory outside the game")
    args = parser.parse_args()
    shared = symbols("double-jump")
    palm = symbols("third-palm")
    if shared != symbols("keypress") or not shared < palm:
        parser.error("Update the test scenarios for the current feature lists.")
    data = args.catalog.read_bytes()
    db = binfmt.read(data)
    ids = {e.name: e.id for e in db.entries}
    missing = palm.difference(ids)
    if missing:
        parser.error("Catalog lacks " + ", ".join(sorted(missing)))
    if not {6564, 6578}.issubset({ids[name] for name in shared}):
        parser.error("Unexpected CDAL fixture targets.")
    args.output.mkdir(parents=True, exist_ok=False)
    for mode in ("ready", "missing", "bad-kind", "wrong-site", "bad-field", "movement-only"):
        db = binfmt.read(data)
        keep = shared if mode == "movement-only" else palm
        entries = [e for e in db.entries if e.name in keep and
                   not (mode == "missing" and e.id == 6564)]
        for entry in entries:
            if mode == "bad-kind" and entry.id == 6564:
                entry.kind = "function"
            elif mode == "wrong-site" and entry.id == 6564:
                entry.value += 1
            elif mode == "bad-field" and entry.id == 6578:
                entry.value += 1
        fixture = binfmt.CdalFile(db.build, db.pe_timestamp, db.size_of_image, db.flags, entries)
        dest = args.output / mode
        dest.mkdir()
        (dest / args.catalog.name).write_bytes(binfmt.write(fixture))


if __name__ == "__main__":
    main()
