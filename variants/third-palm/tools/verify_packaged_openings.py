"""Verify the built ASI carries every generated True Double-Jump opening witness."""

import argparse
from pathlib import Path
import re

import pefile


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("asi", type=Path)
    args = cli.parse_args()
    header = Path(__file__).resolve().parents[1] / "src/PalmTdj110Openings.generated.h"
    content = header.read_text(encoding="utf-8")
    records = {
        name: bytes.fromhex(" ".join(re.findall(r"0x([0-9a-fA-F]{2})", body)))
        for name, body in re.findall(r"inline constexpr uint8_t (R\d+_\d+)\[\] = \{(.*?)\};",
                                     content, re.S)
    }
    groups = set(name.split("_", 1)[0] for name in records)
    if len(groups) != 7 or not all(len(record) >= 0xa8 for record in records.values()):
        cli.error("the generated header must contain the seven approved opening groups")
    image = pefile.PE(str(args.asi), fast_load=True)
    readonly = [
        section.get_data()[:section.Misc_VirtualSize]
        for section in image.sections
        if section.Characteristics & 0xe0000000 == 0x40000000
    ]
    missing = [name for name, record in records.items() if not any(record in data for data in readonly)]
    if missing:
        print(f"Refused: {len(missing)} of {len(records)} generated witnesses absent from read-only PE sections")
        return 1
    print(f"Verified {len(records)} generated record witnesses across {len(groups)} opening groups in read-only PE sections")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
