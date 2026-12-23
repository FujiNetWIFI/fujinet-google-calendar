#!/usr/bin/env python3
"""xovl.py OBJDIR MAP -- the Challenger 1P build's overlay rule, checked on the
objects after every link (the NES and ZX ports' xbank.py, for disk overlays).

Three overlays take turns in one region (src/osic1p/ovl.c): LISTS, FORM and GRID.
A call into one from anywhere but src/osic1p/ovl.c's doors would run whatever
overlay happens to be in, and a call from one overlay into another would read the
other in over its caller. So: every symbol an object in an overlay exports at an
address in the overlay region (from the map: its variables are elsewhere) may be
imported only by objects in the same overlay or by ovl.o. Fails (exit 1) and names
the references otherwise.
"""
import os
import re
import subprocess
import sys

OVERLAYS = ("LISTS", "FORM", "GRID")
DOORS = "ovl.o"


def od65(flag, path):
    return subprocess.run(["od65", flag, path], check=True, capture_output=True,
                          text=True).stdout


def names(text):
    return re.findall(r'Name:\s+"([^"]+)"', text)


def group(path):
    sizes = dict(re.findall(r"^\s+(\w+):\s+(\d+)$", od65("--dump-segsize", path), re.M))
    found = [seg for seg in OVERLAYS if int(sizes.get(seg, 0))]
    if len(found) > 1:
        sys.exit("xovl: %s is in %s at once" % (path, " and ".join(found)))
    return found[0] if found else None


def region_symbols(mapfile):
    text = open(mapfile).read()
    start = int(re.search(r"^LISTS\s+([0-9A-F]{6})", text, re.M).group(1), 16)
    exports = text.split("Exports list by name:")[1].split("Exports list by value:")[0]
    return {name for name, addr in re.findall(r"(\S+)\s+([0-9A-F]{6})\s+[A-Z]+", exports)
            if int(addr, 16) >= start}


def main():
    objdir = sys.argv[1]
    inregion = region_symbols(sys.argv[2])
    objects = []
    for root, _dirs, files in os.walk(objdir):
        objects += [os.path.join(root, name) for name in files if name.endswith(".o")]
    owner = {}
    where = {}
    for path in objects:
        where[path] = group(path)
        for sym in names(od65("--dump-exports", path)):
            owner[sym] = path
    bad = []
    for path in objects:
        for sym in names(od65("--dump-imports", path)):
            home = owner.get(sym)
            if sym not in inregion or not home or not where[home] or where[home] == where[path]:
                continue
            if os.path.basename(path) == DOORS:
                continue
            bad.append("%s (%s) -> %s in %s (%s)" % (
                os.path.relpath(path, objdir), where[path] or "resident", sym,
                os.path.relpath(home, objdir), where[home]))
    for line in bad:
        print("xovl: " + line)
    if bad:
        sys.exit("xovl: %d references into an overlay not through a door" % len(bad))
    print("xovl: %d objects, no reference into an overlay but through ovl.c" % len(objects))


if __name__ == "__main__":
    main()
