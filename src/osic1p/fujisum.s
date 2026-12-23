;=====================================================================
; fujisum.s -- FujiBus's checksum in 6502, for src/osic1p/fujibus.c:
;
;   uint8_t __fastcall__ fuji_sum(const void *buf, uint16_t len, uint8_t sum);
;
; each byte added to sum with its carry added back in (the lib's
; "chk += b; chk = (chk >> 8) + (chk & 0xFF)" in C). About 15 cycles a byte
; against the C loop's 0.3 ms, so a frame needs no keyboard look while it
; is summed.
;=====================================================================

        .export     _fuji_sum
        .import     popax
        .importzp   ptr1, ptr2, tmp1

_fuji_sum:
        sta     tmp1            ; the sum so far
        jsr     popax           ; len
        sta     ptr2
        stx     ptr2+1
        jsr     popax           ; buf
        sta     ptr1
        stx     ptr1+1
        lda     tmp1
        ldy     #0
        ldx     ptr2+1          ; whole pages first
        beq     @tail
@page:  clc
        adc     (ptr1),y
        adc     #0
        iny
        bne     @page
        inc     ptr1+1
        dex
        bne     @page
@tail:  ldx     ptr2            ; then the rest
        beq     @done
@byte:  clc
        adc     (ptr1),y
        adc     #0
        iny
        dex
        bne     @byte
@done:  ldx     #0
        rts
