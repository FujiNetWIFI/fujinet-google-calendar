#!/usr/bin/env python3
"""mkdisk.py -- Google Calendar's .65d disk for the Challenger 1P (fujinet-weather's
osic1p/tools/mkdisk.py, after fujinet-rss-ticker's and fujinet-fujiblast's).

    mkdisk.py BOOT.BIN DIR24 DIR48 OUT.65d [--load ADDR]

Track 0 is BOOT.BIN (tools/osi/boot.s, which the ROM loads at $0E00). Then
each layout's program: DIRnn/gcal.bin from the next track on, and after it its
overlays gcal.bin.1-3 (src/osic1p/gcal.cfg), each from a track of its own, in
OS-65D sectors of up to 8 pages a track, so the disk also boots in osiemu.

Two directories are filled in: the loader's "FN65" block (for each layout the
load address, entry, length in pages and first track: boot.s loads the one the
card's saved layout names), and each program's "OVLD" (each overlay's first
track and length in pages: src/osic1p/ovl.c reads them from there).

A .65d holds the bytes the 610's ACIA reads of each track, 2304 to a track, from
the index on, with no gaps (see pico/osic1p/tools/mk65d.py in fujinet-firmware,
which this takes the format from).
"""
import argparse
import os
import sys

TRACK = 2304
PAGE = 256
SECTOR_PAGES = 8
BOOT_AT = 0x0E00
MAX_TRACKS = 40
OVERLAYS = 3
TOP = 0x8000            # the overlay region's top (gcal.cfg)


def bcd(value):
    return (value // 10) << 4 | value % 10


def sector_track(track, data):
    """An OS-65D track: header, then sector 1 holding data (whole pages)."""
    pages = len(data) // PAGE
    body = bytes([0x43, 0x57, bcd(track), 0x58, 0x76, 0x01, pages]) + data + b"\x47\x53"
    return body + bytes(TRACK - len(body))


def pad(data):
    pages = (len(data) + PAGE - 1) // PAGE
    return data + bytes(pages * PAGE - len(data)), pages


def chunks(data):
    step = SECTOR_PAGES * PAGE
    return [data[start:start + step] for start in range(0, len(data), step)]


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("boot")
    parser.add_argument("dir24")
    parser.add_argument("dir48")
    parser.add_argument("out")
    parser.add_argument("--load", type=lambda text: int(text, 0), default=0x1000)
    args = parser.parse_args()

    loader = bytearray(open(args.boot, "rb").read())
    info = loader.find(b"FN65")
    if info < 0:
        sys.exit("mkdisk: the loader has no FN65 block")

    tracks = []                         # from track 1 on
    pos = info + 4
    report = []
    for folder in (args.dir24, args.dir48):
        program = bytearray(open(os.path.join(folder, "gcal.bin"), "rb").read())
        where = program.find(b"OVLD")
        if where < 0 or program.find(b"OVLD", where + 1) >= 0:
            sys.exit("mkdisk: %s/gcal.bin has no single OVLD directory" % folder)
        overlays = []
        for number in range(1, OVERLAYS + 1):
            data, pages = pad(open(os.path.join(folder, "gcal.bin.%d" % number), "rb").read())
            overlays.append((data, pages))

        first = len(tracks) + 1
        body, pages = pad(bytes(program))
        if pages > 255 or args.load + pages * PAGE > TOP:
            sys.exit("mkdisk: %s/gcal.bin doesn't fit at %04X" % (folder, args.load))
        tracks += chunks(body)

        # the overlays after it, each from a track of its own
        for number, (data, opages) in enumerate(overlays):
            program[where + 4 + number * 2] = len(tracks) + 1
            program[where + 5 + number * 2] = opages
            tracks += chunks(data)
        body = pad(bytes(program))[0]
        tracks[first - 1:first - 1 + len(chunks(body))] = chunks(body)

        loader[pos:pos + 2] = args.load.to_bytes(2, "little")
        loader[pos + 2:pos + 4] = args.load.to_bytes(2, "little")
        loader[pos + 4] = pages
        loader[pos + 5] = first
        pos += 6
        report.append("%s from track %d (%d pages; overlays %s)" % (
            os.path.basename(folder.rstrip("/")), first, pages,
            ", ".join("%d+%d" % (program[where + 4 + num * 2], program[where + 5 + num * 2])
                      for num in range(OVERLAYS))))

    boot_pages = (len(loader) + PAGE - 1) // PAGE
    track0 = bytes([BOOT_AT >> 8, BOOT_AT & 0xFF, boot_pages]) + bytes(loader)
    image = track0 + bytes(TRACK - len(track0))
    for number, data in enumerate(tracks, start=1):
        image += sector_track(number, data)
    count = len(image) // TRACK
    if count > MAX_TRACKS:
        sys.exit("mkdisk: %d tracks, a disk has %d" % (count, MAX_TRACKS))
    open(args.out, "wb").write(image)
    print("mkdisk: %s: %d tracks; %s" % (args.out, count, "; ".join(report)))


if __name__ == "__main__":
    main()
