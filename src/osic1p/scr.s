;=====================================================================
; scr.s -- the Challenger 1P's character screen at $D000 in the layout
; of the build (OSI_LAYOUT: 24 x 24 of the 32 x 32, or 48 x 12 of the
; 64 x 16), the character ROM's own glyphs, and the 630 board's colour
; nibble a cell at $D400 when CONFIG asks for colour (osi_color). The C
; API is scr.h's; this is fujinet-weather's osic1p/src/scr.c in 6502,
; for room and for speed.
;
; Drawing calls osi_poll every 8 cells, as a screen takes longer than a
; tap (fujinet-battleship's vid_put): the clock and the keyboard keep
; going.
;
; Text is ASCII as the ROM's letters but for | } ~ and the backtick (the
; ROM has } at $7C, | at $7D and ~ at $7F); UTF-8's C3 80-BF (Latin-1's
; C0-FF) are plain letters, any other character a question mark.
;=====================================================================

        .export     _scr_init, _scr_clear, _scr_rows, _scr_put, _scr_fill
        .export     _scr_colour, _scr_text, _scr_textn, _scr_field
        .export     _scr_center, _scr_right, _scr_width
        .import     _osi_init, _osi_poll, _osi_color
        .import     popa, popax
        .importzp   c_sp

VRAM    = $D000
CRAM    = $D400

.if OSI_LAYOUT = 48
SCR_W   = 48
SCR_H   = 12
VFIRST  = $8B
VSTRIDE = 64
.else
SCR_W   = 24
SCR_H   = 24
VFIRST  = $85
VSTRIDE = 32
.endif

.segment "ZEROPAGE"
vptr:   .res 2                  ; the pen's cell in the screen
cptr:   .res 2                  ; and in colour memory
sptr:   .res 2                  ; the text
xpos:   .res 1
ypos:   .res 1
room:   .res 1                  ; cells the pen may still write
colour: .res 1
glyph:  .res 1
pollc:  .res 1
count:  .res 1

.segment "RODATA"

rowlo:
.repeat SCR_H, row
        .byte   <(VRAM + VFIRST + row * VSTRIDE)
.endrep
rowhi:
.repeat SCR_H, row
        .byte   >(VRAM + VFIRST + row * VSTRIDE)
.endrep

; UTF-8's C3 80-BF (Latin-1's C0-FF) as plain letters
latin:  .byte   "AAAAAAACEEEEIIII"
        .byte   "DNOOOOOxOUUUUYTs"
        .byte   "aaaaaaaceeeeiiii"
        .byte   "dnooooo/ouuuuyty"

.segment "CODE"

;---------------------------------------------------------------------
; The pen at (xpos, ypos) with width A: room = the cells it may write
; (none off the screen), vptr/cptr its first cell, Y = 0.

setpen: sta     room
        ldy     #0
        lda     ypos
        cmp     #SCR_H
        bcs     @off
        tax
        lda     xpos
        cmp     #SCR_W
        bcs     @off
        clc
        adc     rowlo,x
        sta     vptr
        sta     cptr
        lda     rowhi,x
        adc     #0
        sta     vptr+1
        adc     #>(CRAM - VRAM)
        sta     cptr+1
        lda     #SCR_W          ; room = min(room, SCR_W - xpos)
        sec
        sbc     xpos
        cmp     room
        bcs     @done
        sta     room
@done:  rts
@off:   sty     room
        rts

; A glyph at the pen, in colour; the pen on. Y is the pen's column from
; its start; osi_poll every 8 cells (it keeps our zero page, saves Y).
putc:   sta     (vptr),y
        lda     _osi_color
        beq     @mono
        lda     colour
        sta     (cptr),y
@mono:  iny
        dec     room
        dec     pollc
        bne     @rts
        lda     #8
        sta     pollc
        tya
        pha
        jsr     _osi_poll
        pla
        tay
@rts:   rts

; The next character of the text as a glyph in A, carry clear; carry set
; at its end.
getc:   ldx     #0
        lda     (sptr,x)
        bne     @char
        sec
        rts
@char:  jsr     next
        cmp     #$80
        bcs     @high
        cmp     #$20
        bcc     @what
        cmp     #$7F
        beq     @what
        cmp     #$60
        bne     @bar
        lda     #$27            ; ` as '
        clc
        rts
@bar:   cmp     #$7C
        bcc     @plain
        beq     @is7d
        cmp     #$7D
        beq     @is7c
        lda     #$7F            ; ~
@plain: clc
        rts
@is7d:  lda     #$7D            ; |
        clc
        rts
@is7c:  lda     #$7C            ; }
        clc
        rts
@high:  cmp     #$C3            ; Latin-1 in UTF-8
        bne     @skip
        lda     (sptr,x)
        cmp     #$80
        bcc     @what
        cmp     #$C0
        bcs     @what
        jsr     next
        and     #$3F
        tax
        lda     latin,x
        clc
        rts
@skip:  lda     (sptr,x)        ; past the rest of the character
        cmp     #$80
        bcc     @what
        cmp     #$C0
        bcs     @what
        jsr     next
        jmp     @skip
@what:  lda     #'?'
        clc
        rts

next:   inc     sptr
        bne     @rts
        inc     sptr+1
@rts:   rts

; The text at the pen until it or the room ends; returns the column after
; it in A.
textout:
        lda     room
        beq     @end
        jsr     getc
        bcs     @end
        jsr     putc
        jmp     textout
@end:   tya
        clc
        adc     xpos
        rts

; Glyph A in the room's remaining cells
fillout:
        sta     glyph
@next:  lda     room
        beq     @rts
        lda     glyph
        jsr     putc
        jmp     @next
@rts:   rts

;---------------------------------------------------------------------
; void scr_init(void): the 630 and CONFIG's prefs (osi_init), then clear

_scr_init:
        jsr     _osi_init
        ; fall through

; void scr_clear(void): spaces, plain, a page at a time

_scr_clear:
        lda     #0
        sta     vptr
        sta     cptr
        lda     #>VRAM
        sta     vptr+1
        lda     #>CRAM
        sta     cptr+1
        lda     #4
        sta     count
@page:  ldy     #0
@cell:  lda     #' '
        sta     (vptr),y
        lda     #0
        sta     (cptr),y
        iny
        bne     @cell
        inc     vptr+1
        inc     cptr+1
        jsr     _osi_poll
        dec     count
        bne     @page
        rts

; void scr_rows(uint8_t top, uint8_t bot)

_scr_rows:
        sta     count           ; bot
        jsr     popa
        sta     ypos            ; top
@row:   lda     ypos
        cmp     count
        beq     @one
        bcs     @rts
@one:   lda     #0
        sta     xpos
        sta     colour
        lda     #SCR_W
        jsr     setpen
        lda     #' '
        jsr     fillout
        inc     ypos
        lda     ypos
        cmp     #SCR_H
        bcc     @row
@rts:   rts

; void scr_put(uint8_t x, uint8_t y, uint8_t gly, uint8_t colour)

_scr_put:
        sta     colour
        jsr     popa
        sta     glyph
        jsr     popa
        sta     ypos
        jsr     popa
        sta     xpos
        lda     #1
        jsr     setpen
        lda     glyph
        jmp     fillout

; void scr_fill(uint8_t x, uint8_t y, uint8_t width, uint8_t gly, uint8_t colour)

_scr_fill:
        sta     colour
        jsr     popa
        sta     glyph
        jsr     popa
        pha                     ; width
        jsr     popa
        sta     ypos
        jsr     popa
        sta     xpos
        pla
        jsr     setpen
        lda     glyph
        jmp     fillout

; void scr_colour(uint8_t x, uint8_t y, uint8_t width, uint8_t colour)

_scr_colour:
        sta     colour
        jsr     popa
        pha                     ; width
        jsr     popa
        sta     ypos
        jsr     popa
        sta     xpos
        pla
        jsr     setpen
        lda     _osi_color
        beq     @rts
        lda     colour
@cell:  ldx     room
        beq     @rts
        sta     (cptr),y
        iny
        dec     room
        jmp     @cell
@rts:   rts

; Pops (x, y, str, colour) under a width already in A, and sets the pen.
textargs:
        pha                     ; width
        jsr     popa
        sta     colour
        jsr     popax
        sta     sptr
        stx     sptr+1
        jsr     popa
        sta     ypos
        jsr     popa
        sta     xpos
        pla
        jmp     setpen

; uint8_t scr_textn(uint8_t x, uint8_t y, const char *str, uint8_t colour, uint8_t width)

_scr_textn:
        jsr     textargs
        jsr     textout
        ldx     #0
        rts

; uint8_t scr_text(uint8_t x, uint8_t y, const char *str, uint8_t colour)

_scr_text:
        sta     colour
        jsr     popax
        sta     sptr
        stx     sptr+1
        jsr     popa
        sta     ypos
        jsr     popa
        sta     xpos
        lda     #SCR_W
        jsr     setpen
        jsr     textout
        ldx     #0
        rts

; void scr_field(uint8_t x, uint8_t y, const char *str, uint8_t colour, uint8_t width)

_scr_field:
        jsr     textargs
        jsr     textout
        lda     #' '
        jmp     fillout

; uint8_t scr_width(const char *str)

_scr_width:
        sta     sptr
        stx     sptr+1
        jsr     measure
        ldx     #0
        rts

; The text at sptr's width in glyphs, in A and count (sptr kept)
measure:
        lda     sptr
        pha
        lda     sptr+1
        pha
        lda     #0
        sta     count
@next:  jsr     getc
        bcs     @end
        inc     count
        jmp     @next
@end:   pla
        sta     sptr+1
        pla
        sta     sptr
        lda     count
        rts

; void scr_center(uint8_t y, const char *str, uint8_t colour)

_scr_center:
        pha                     ; colour
        jsr     popax
        sta     sptr
        stx     sptr+1
        jsr     popa
        sta     ypos
        lda     #0              ; the row blank, plain
        sta     xpos
        sta     colour
        lda     #SCR_W
        jsr     setpen
        lda     #' '
        jsr     fillout
        pla
        sta     colour
        jsr     measure         ; x = (SCR_W - min(width, SCR_W)) / 2
        cmp     #SCR_W
        bcc     @fits
        lda     #SCR_W
        sta     count
@fits:  lda     #SCR_W
        sec
        sbc     count
        lsr     a
        sta     xpos
        lda     count
        jsr     setpen
        jmp     textout

; void scr_right(uint8_t xend, uint8_t y, const char *str, uint8_t colour)

_scr_right:
        sta     colour
        jsr     popax
        sta     sptr
        stx     sptr+1
        jsr     popa
        sta     ypos
        jsr     popa
        sta     xpos            ; xend, for now
        jsr     measure         ; x = xend + 1 - min(width, xend + 1)
        ldx     xpos
        inx
        txa
        cmp     count
        bcs     @fits
        sta     count
@fits:  sec
        sbc     count
        sta     xpos
        lda     count
        jsr     setpen
        jmp     textout
