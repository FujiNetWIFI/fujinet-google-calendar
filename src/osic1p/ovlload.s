;=====================================================================
; ovlload.s -- reads the program's overlays off its own disk through
; the card's 610 floppy, the way the boot track loads the program
; (tools/osi/boot.s): each track holds one OS-65D sector of up to 8
; pages, read from the index on.
;
;   uint8_t ovl_read(void);
;
; reads ovl_pages pages into ovl_dest from track ovl_track on; returns 0,
; or 1 when the disk gave nothing for 20 s (no index, no sector header,
; no byte) or track 0 was not found. The head's track is kept in
; ovl_head ($FF before the first seek, which finds track 0 first with
; the 610's track-0 sensor). osi_poll runs between the steps and while
; the index is awaited, so the card's millisecond count and the keyboard
; are looked at; not while a track's sector streams in (the ACIA keeps one
; byte, 88 us), about 180 ms for 8 pages.
;
; The 610 (the card's model of it): PIA port A $C000 bit 1 low at track
; 0, bit 7 low in the index hole; port B $C002 bit 2 high steps out
; toward track 0, bit 3 steps on its fall, bit 7 low loads the head;
; the ACIA at $C010/$C011 reads the track's bytes, 8E1.
;=====================================================================

        .export     _ovl_read
        .export     _ovl_dest, _ovl_track, _ovl_pages, _ovl_head
        .import     _osi_poll

FLOPIN  = $C000
FLOPOT  = $C002
ACIA    = $C010
ACIADAT = $C011
TICK    = $C202

PB_IN   = $7B                   ; head loaded, stepping in
PB_OUT  = $7F                   ; head loaded, stepping out
PB_STEP = $08
PB_UP   = $FF                   ; head up

; Our own zero page: osi_poll is C, and C's helpers use ptr1 and tmp1-4
.segment "ZEROPAGE"
dest:       .res 2
left:       .res 1              ; pages still to read

.segment "DATA"
_ovl_head:  .byte $FF

.segment "BSS"
_ovl_dest:  .res 2
_ovl_track: .res 1
_ovl_pages: .res 1
count:      .res 1              ; pages left in this track's sector
tries:      .res 1              ; steps toward track 0 so far
lastick:    .res 1
waited:     .res 2              ; ms waited for the disk this wait
savesp:     .res 1              ; the stack at ovl_read's start

.segment "CODE"

_ovl_read:
        tsx
        stx     savesp
        lda     _ovl_dest
        sta     dest
        lda     _ovl_dest+1
        sta     dest+1
        lda     _ovl_pages
        sta     left
        lda     #PB_IN          ; head down; let it settle
        sta     FLOPOT
        ldx     #32
        jsr     delay

        lda     _ovl_head       ; the first time: find track 0
        cmp     #$FF
        bne     seek
        lda     #90
        sta     tries
home:   lda     FLOPIN
        and     #$02
        beq     athome
        dec     tries
        bne     @out
        jmp     fail
@out:   lda     #PB_OUT
        jsr     step
        jmp     home
athome: lda     #0
        sta     _ovl_head

seek:   lda     _ovl_head
        cmp     _ovl_track
        beq     track
        bcc     @in
        lda     #PB_OUT
        jsr     step
        dec     _ovl_head
        jmp     seek
@in:    lda     #PB_IN
        jsr     step
        inc     _ovl_head
        jmp     seek

track:  jsr     startwait
@hole:  jsr     _osi_poll       ; the index, then its end (no bytes come
        jsr     waitick         ; yet: the keyboard is looked at meanwhile)
        lda     FLOPIN
        bmi     @hole
@after: jsr     _osi_poll
        jsr     waitick
        lda     FLOPIN
        bpl     @after
        lda     #$03            ; reset the ACIA, then 8E1
        sta     ACIA
        lda     #$58
        sta     ACIA
@mark:  jsr     getb            ; 43 57 track 58
        cmp     #$43
        bne     @mark
        jsr     getb
        cmp     #$57
        bne     @mark
        jsr     getb
        jsr     getb
@sector:
        jsr     getb            ; 76 number pages
        cmp     #$76
        bne     @sector
        jsr     getb
        jsr     getb
        sta     count
        ldy     #0
@page:  lda     ACIA            ; (getb inline: 88 us a byte)
        lsr     a
        bcc     @page
        lda     ACIADAT
        sta     (dest),y
        iny
        bne     @page
        inc     dest+1
        dec     left
        beq     done
        dec     count
        bne     @page
        jsr     _osi_poll       ; the next track
        lda     #PB_IN
        jsr     step
        inc     _ovl_head
        inc     _ovl_track
        jmp     track

done:   lda     #PB_UP
        sta     FLOPOT
        jsr     _osi_poll
        lda     #0
        ldx     #0
        rts

; From anywhere in ovl_read, however deep: the stack as it started
fail:   ldx     savesp
        txs
        lda     #PB_UP
        sta     FLOPOT
        lda     #1
        ldx     #0
        rts

; A byte from the ACIA in A; after 20 s of none, ovl_read fails.
getb:   jsr     startwait
@poll:  lda     ACIA
        lsr     a
        bcs     @got
        jsr     waitick
        jmp     @poll
@got:   lda     ACIADAT
        rts

; Start counting the card's milliseconds for one wait.
startwait:
        lda     TICK
        sta     lastick
        lda     #0
        sta     waited
        sta     waited+1
        rts

; Count the milliseconds since startwait; past 20 s (20480), ovl_read
; fails.
waitick:
        lda     TICK
        cmp     lastick
        beq     @same
        sec
        sbc     lastick
        clc
        adc     waited
        sta     waited
        bcc     @noc
        inc     waited+1
@noc:   lda     TICK
        sta     lastick
        lda     waited+1
        cmp     #$50
        bcc     @same
        jmp     fail
@same:  rts

; Step the head once, in the direction A says ($7B in, $7F out).
step:   sta     FLOPOT
        and     #<~PB_STEP
        sta     FLOPOT
        ora     #PB_STEP
        sta     FLOPOT
        ldx     #10
        ; fall through

; X times about 1.3 ms at 1 MHz.
delay:  ldy     #$F8
@inner: dey
        bne     @inner
        dex
        bne     delay
        rts
