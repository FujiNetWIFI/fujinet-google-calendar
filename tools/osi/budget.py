#!/usr/bin/env python3
"""budget.py MAP -- the Challenger 1P build's room, from ld65's map: the variables
below the program ($0200-$0FFF), the program from $1000 to the C stack under the
overlay region, and each overlay in the region up to $8000 (src/osic1p/gcal.cfg).
ld65 already fails a link that overflows one; this says how much is left, and
fails when any part has less than --spare bytes (default 0)."""
import argparse
import re
import sys

LOW_END = 0x1000
STACK = 0x200
TOP = 0x8000


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("map")
    parser.add_argument("--spare", type=int, default=0)
    args = parser.parse_args()
    text = open(args.map).read()
    segs = {name: (int(start, 16), int(end, 16), int(size, 16)) for name, start, end, size in
            re.findall(r"^(\w+)\s+([0-9A-F]{6})\s+([0-9A-F]{6})\s+([0-9A-F]{6})\s+[0-9A-F]+$",
                       text, re.M)}
    region = segs.get("LISTS", (0, 0, 0))[0]
    resident_end = max(end for name, (start, end, size) in segs.items()
                       if size and 0x1000 <= start < region)
    parts = [("low variables", LOW_END - 1 - segs["LOWBSS"][1] if segs["LOWBSS"][2] else
              LOW_END - 0x200),
             ("program", region - STACK - 1 - resident_end)]
    for name in ("LISTS", "FORM", "GRID"):
        start, end, size = segs.get(name, (region, region - 1, 0))
        parts.append((name, TOP - 1 - end))
    short = [name for name, spare in parts if spare < args.spare]
    print("budget: " + ", ".join("%s %d spare" % part for part in parts))
    if short:
        sys.exit("budget: under %d bytes spare: %s" % (args.spare, ", ".join(short)))


if __name__ == "__main__":
    main()
