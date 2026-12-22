#!/usr/bin/env python3
"""mkfont64.py FONT64.BIN > src/zxspectrum/font64.asm

z88dk's 64-column font (libsrc/target/zx/classic/stdio/font64.bin in the
z88dk that defoogi carries: 96 glyphs, 20h-7Fh, 8 bytes each, every glyph
drawn twice across its byte) as the backend's zx_font64.

Run it inside defoogi to rebuild:
  defoogi bash -c 'python3 tools/zx/mkfont64.py \
    /usr/local/share/z88dk/libsrc/target/zx/classic/stdio/font64.bin' \
    > src/zxspectrum/font64.asm
"""
import sys

data = open(sys.argv[1], 'rb').read()
if len(data) != 768:
    sys.exit('mkfont64.py: %s is %d bytes, not 768' % (sys.argv[1], len(data)))

print('; font64.asm -- the 64-column font: z88dk\'s font64.bin (its +zx console\'s,')
print('; libsrc/target/zx/classic/stdio), 96 glyphs from 20h, each drawn twice')
print('; across its byte. Made by tools/zx/mkfont64.py; z88dk is under the')
print('; Clarified Artistic License.')
print()
print('    SECTION rodata_user')
print()
print('    PUBLIC  _zx_font64')
print()
print('_zx_font64:')
for glyph in range(96):
    row = data[glyph * 8:glyph * 8 + 8]
    chr_ = chr(0x20 + glyph)
    name = repr(chr_) if 0x20 < 0x20 + glyph < 0x7F else hex(0x20 + glyph)
    print('    defb    ' + ','.join('%03Xh' % b for b in row) + '    ; ' + name)
