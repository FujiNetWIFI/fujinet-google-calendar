#!/usr/bin/env python3
"""xbank.py OBJDIR

The banked build's one rule (see the Makefile's ZX banking notes): nothing
reaches into a RAM page except through tramp.asm's doors. Code on page n
may call fixed code and page n's own; fixed code and every other page may
only call the doors. A symbol's page is its section's number (CODE_1,
RODATA_1 ...); one with none is in the fixed part.

Runs z88dk-z80nm (defoogi's) on every object under OBJDIR; exits 1 and
names each reference that breaks the rule.
"""
import os
import re
import subprocess
import sys

SECTION_PAGE = re.compile(r'^(?:CODE|RODATA|DATA|BSS)_(\d)$')


def page_of(section):
    match = SECTION_PAGE.match(section)
    return int(match.group(1)) if match else None


def read(path):
    out = subprocess.run(['z88dk-z80nm', path], capture_output=True, text=True,
                         check=True).stdout
    defs, uses, pages = {}, set(), set()
    for line in out.splitlines():
        match = re.match(r'\s+Section (\S+): (\d+) bytes', line)
        if match and int(match.group(2)) and match.group(1).startswith('CODE_'):
            pages.add(page_of(match.group(1)))
        match = re.match(r'\s+G A \$[0-9A-F]+: (\S+) \(section (\S+)\)', line)
        if match:
            defs[match.group(1)] = page_of(match.group(2))
        match = re.match(r'\s+U\s+(\S+)', line)
        if match:
            uses.add(match.group(1))
    return defs, uses, pages


def main():
    objs = []
    for root, _dirs, files in os.walk(sys.argv[1]):
        objs += [os.path.join(root, name) for name in files if name.endswith('.o')]

    owner, info = {}, {}
    for path in objs:
        defs, uses, pages = read(path)
        page = pages.pop() if len(pages) == 1 else None
        info[path] = (page, uses)
        for sym, sym_page in defs.items():
            owner[sym] = (path, sym_page)

    bad = 0
    for path, (page, uses) in sorted(info.items()):
        if os.path.basename(path) == 'tramp.o':
            continue
        for sym in sorted(uses):
            if sym not in owner:
                continue
            where, sym_page = owner[sym]
            if sym_page is not None and sym_page != page:
                print('xbank.py: %s (page %s) reaches %s on page %d (%s) without a door'
                      % (path, 'fixed' if page is None else page, sym, sym_page, where))
                bad += 1
    if bad:
        sys.exit(1)
    print('xbank.py: %d objects, every call into a page through a door' % len(objs))


main()
