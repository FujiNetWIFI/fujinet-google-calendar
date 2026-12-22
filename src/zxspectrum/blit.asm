; blit.asm -- text on the ZX Spectrum's screen, in 32 and 64 columns.
;
; A cell is 8 bitmap bytes 256 apart: the bitmap's thirds put a character
; row's top bits (row AND 18h) in the address's high byte and its low bits
; (row AND 7) above the column. Its attribute is 5800h + row * 32 + column,
; whose low byte is the bitmap address's low byte again.
;
; 32 columns are the ROM's font (font.c copies it to zx_font), one glyph a
; cell. 64 columns are zx_font64 (font64.asm), two glyphs a cell: its glyphs
; are drawn twice across each byte, so the left one is the byte's high
; nibble and the right one its low nibble, and a cell is the two ORed.
;
; Not screen.asm: MekkoGX builds screen.c and screen.asm into one screen.o.

    SECTION code_user

    PUBLIC  _blt_run
    PUBLIC  _blt_run64
    PUBLIC  no_console

    PUBLIC  _blt_row
    PUBLIC  _blt_col
    PUBLIC  _blt_len
    PUBLIC  _blt_attr
    PUBLIC  _blt_bold
    PUBLIC  _blt_rule
    PUBLIC  _blt_cur
    PUBLIC  _blt_text

    PUBLIC  _zx_font
    EXTERN  _zx_font64

; DE = the top bitmap line of (blt_row, blt_col); attr_high = the attribute
; row's high byte. blt_col is a cell.
cell_addr:
    ld      a,(_blt_row)
    ld      c,a
    and     18h
    or      40h
    ld      d,a                 ; 40h + (row AND 18h)
    ld      a,c
    and     7
    rrca
    rrca
    rrca                        ; (row AND 7) * 32
    ld      e,a
    ld      a,(_blt_col)
    or      e
    ld      e,a
    ld      a,c
    rrca
    rrca
    rrca
    and     3
    or      58h
    ld      (attr_high),a       ; 58h + row / 8
    ld      hl,(_blt_text)
    ld      (text_at),hl
    ret

; A = the next character of the text as a glyph number (0-5Fh): past its
; NUL a space, and a byte outside 20h-7Fh a '?'.
next_chr:
    ld      hl,(text_at)
    ld      a,(hl)
    or      a
    jr      z,pad_chr           ; past the NUL: spaces, and stay there
    inc     hl
    ld      (text_at),hl
    cp      20h
    jr      c,not_glyph
    cp      80h
    jr      c,have_glyph
not_glyph:
    ld      a,'?'
    jr      have_glyph
pad_chr:
    ld      a,20h
have_glyph:
    sub     20h
    ret

; HL = glyph A's 8 bytes in the font at BC.
glyph_at:
    ld      l,a
    ld      h,0
    add     hl,hl
    add     hl,hl
    add     hl,hl
    add     hl,bc
    ret

; The cell drawn: the rule, if any, over its top line, and its attribute.
; DE is back at the cell's top line; on return it is at the next cell's.
cell_done:
    ld      a,(_blt_rule)
    or      a
    jr      z,cell_attr
    ld      a,0FFh
    ld      (de),a
cell_attr:
    ld      a,(attr_high)
    ld      h,a
    ld      l,e
    ld      a,(_blt_attr)
    ld      (hl),a
    inc     e                   ; the next column
    ret

; blt_run(): blt_len cells of 32-column text from (blt_row, blt_col), bold
; when blt_bold. The run must not pass column 31.
_blt_run:
    ld      a,(_blt_len)
    or      a
    ret     z
    ld      b,a
    call    cell_addr

next_cell:
    push    bc
    call    next_chr
    ld      bc,_zx_font
    call    glyph_at
    ld      a,(_blt_bold)
    or      a
    jr      nz,bold_cell

    ld      b,8                 ; plain
plain_line:
    ld      a,(hl)
    ld      (de),a
    inc     hl
    inc     d
    djnz    plain_line
    jr      cell_drawn

bold_cell:
    ld      b,8                 ; bold: each line ORed with itself shifted right
bold_line:
    ld      a,(hl)
    ld      c,a
    srl     a
    or      c
    ld      (de),a
    inc     hl
    inc     d
    djnz    bold_line

cell_drawn:
    ld      a,d
    sub     8
    ld      d,a                 ; back to the cell's top line
    call    cell_done
    pop     bc
    djnz    next_cell
    ret

; blt_run64(): blt_len characters of 64-column text from character column
; blt_col * 2 -- so blt_col is still a cell -- (blt_len + 1) / 2 cells, the
; character numbered blt_cur (from 0) in reverse.
_blt_run64:
    ld      a,(_blt_len)
    or      a
    ret     z
    inc     a
    srl     a
    ld      b,a                 ; cells
    call    cell_addr
    xor     a
    ld      (chr_num),a

next_cell64:
    push    bc
    ; the cursor: which half of this cell, if either, is reversed
    ld      a,(_blt_cur)
    ld      c,a
    ld      a,(chr_num)
    ld      b,0
    cp      c
    jr      nz,not_left
    ld      b,0F0h
not_left:
    inc     a
    cp      c
    jr      nz,not_right
    ld      b,0Fh
not_right:
    inc     a
    ld      (chr_num),a
    ld      a,b
    ld      (cur_mask),a

    call    next_chr
    ld      bc,_zx_font64
    call    glyph_at
    push    hl                  ; the left glyph
    call    next_chr
    ld      bc,_zx_font64
    call    glyph_at
    ld      (right_at),hl
    pop     hl

    ld      b,8
line64:
    ld      a,(hl)
    and     0F0h
    ld      c,a
    push    hl
    ld      hl,(right_at)
    ld      a,(hl)
    inc     hl
    ld      (right_at),hl
    pop     hl
    and     0Fh
    or      c
    ld      c,a
    ld      a,(cur_mask)
    xor     c
    ld      (de),a
    inc     hl
    inc     d
    djnz    line64

    ld      a,d
    sub     8
    ld      d,a
    call    cell_done
    pop     bc
    djnz    next_cell64
    ret

; The crt links a console driver whatever the program does. Nothing here
; prints through it, so the Makefile points it at this.
no_console:
    ret

    SECTION bss_user

_blt_row:       defs 1
_blt_col:       defs 1
_blt_len:       defs 1
_blt_attr:      defs 1
_blt_bold:      defs 1
_blt_rule:      defs 1
_blt_cur:       defs 1
_blt_text:      defs 2
text_at:        defs 2
right_at:       defs 2
attr_high:      defs 1
chr_num:        defs 1
cur_mask:       defs 1

; The ROM's font, copied here by font.c.
_zx_font:       defs 768
