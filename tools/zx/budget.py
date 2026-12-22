#!/usr/bin/env python3
"""budget.py MAP [--stack N]

The ZX Spectrum build's room (see the Makefile's ZX banking notes): code,
data and BSS from 6000h must end STACK bytes under C000h, where the stack
starts down; each RAM page's code must fit its 16K at C000h; and pages 2, 5
and 7 -- the fixed part's, the screen's and the 128 editor's -- must hold
nothing.
"""
import argparse
import re
import sys


def read_map(path):
    symbols = {}
    with open(path) as handle:
        for line in handle:
            match = re.match(r'(\S+)\s*=\s*\$([0-9A-Fa-f]+)\s*;', line)
            if match:
                symbols[match.group(1)] = int(match.group(2), 16)
    return symbols


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('map')
    parser.add_argument('--stack', type=int, default=512)
    args = parser.parse_args()

    sym = read_map(args.map)
    end = sym.get('__BSS_END_tail')
    if end is None:
        sys.exit('budget.py: no __BSS_END_tail in ' + args.map)
    top = 0xC000 - args.stack
    failed = False
    print('budget.py: fixed 6000h-%04Xh (code and data to %04Xh), %d bytes under %04Xh'
          % (end, sym.get('__DATA_END_tail', 0), top - end, top))
    if end > top:
        print('budget.py: the fixed part ends %d bytes past %04Xh' % (end - top, top))
        failed = True
    for page in range(8):
        tail = sym.get('__BANK_%d_END_tail' % page, 0)
        base = (page << 16) | 0xC000
        used = tail - base if tail else 0
        if page in (2, 5, 7):
            if used:
                print('budget.py: page %d holds %d bytes and must hold none' % (page, used))
                failed = True
            continue
        print('budget.py: page %d  %5d bytes, %5d free' % (page, used, 0x4000 - used))
        if used > 0x4000:
            failed = True
    sys.exit(1 if failed else 0)


main()
