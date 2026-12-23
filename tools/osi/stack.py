#!/usr/bin/env python3
"""stack.py STDOUT -- from a rig run of tools/osi/steps/stack.steps: the C stack's
floor (plat.c's stack_floor) and the lowest byte above it that is no longer the
$A5 it was painted, so how deep the stack went and how much of it was left."""
import re
import sys

STACK = 0x200       # gcal.cfg's __STACKSIZE__

text = open(sys.argv[1]).read()
peeks = re.findall(r"^PEEK ([0-9A-F]{4}):((?: [0-9A-F]{2})+)$", text, re.M)
floor = None
mem = {}
for addr, data in peeks:
    values = [int(val, 16) for val in data.split()]
    if len(values) == 2 and floor is None:
        floor = values[0] | values[1] << 8
        continue
    for offset, value in enumerate(values):
        mem[int(addr, 16) + offset] = value
top = max(mem) + 1
used = next((addr for addr in sorted(mem) if addr >= floor and mem[addr] != 0xA5), top)
print("stack: floor %04X, deepest %04X: %d bytes left of %d" % (floor, used, used - floor,
                                                               STACK))
