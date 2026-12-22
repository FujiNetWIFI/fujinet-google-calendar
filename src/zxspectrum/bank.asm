; bank.asm -- calls into the RAM pages at C000h, and the check that there
; are any.
;
; A 128K Spectrum (and the +2, +2A, +3) pages one of eight 16K RAM banks in
; at C000h through port 7FFDh's bits 0-2. The ROM keeps its last write in
; BANKM (5B5Ch), and bit 4 there is the 48 BASIC ROM the program runs with.
; The crt's loader (spec_crt0's loadbanks) reads each bank's block off the
; tape into its page and leaves page 0 in.
;
; The Makefile compiles each banked module with its code in CODE_<page> and
; its entry points renamed bk_<name>; the trampolines below take the real
; names. far_call pages the routine in, calls it, and puts the caller's page
; back, keeping the caller's return address on a stack of its own so the
; routine finds its arguments on the main stack exactly where the compiler
; left them. HL and DE come back untouched: the result.
;
; A symbol in a page links at page * 10000h + C000h, so the page is its
; third byte and the address its low two.

    SECTION code_user

    PUBLIC  far_call
    PUBLIC  _bank_check

    defc    BANKM = 5B5Ch

; HL = the routine, A = its page.
far_call:
    di
    ld      (fc_target),hl
    pop     hl                  ; the caller's return
    ld      (fc_sp),sp
    ld      sp,(fc_top)
    ld      c,a
    ld      a,(BANKM)
    push    af                  ; the caller's page
    push    hl
    ld      (fc_top),sp
    ld      sp,(fc_sp)
    and     0F8h
    or      c
    ld      (BANKM),a
    ld      bc,7FFDh
    out     (c),a
    ei
    ld      hl,(fc_target)
    call    jp_hl

    di
    ld      (fc_sp),sp
    ld      sp,(fc_top)
    pop     bc                  ; the caller's return
    pop     af                  ; the caller's page
    ld      (fc_top),sp
    ld      sp,(fc_sp)
    push    bc
    ld      (BANKM),a
    ld      bc,7FFDh
    out     (c),a
    ei
    ret

jp_hl:
    jp      (hl)

; bank_check(): 1 when pages 1 and 3 are two different pieces of RAM, which
; they are on a 128K and later; on a 48K a write to 7FFDh pages nothing, and
; C000h is the same byte whatever was asked for. Both pages hold program by
; now, so the bytes it tries are put back.
_bank_check:
    di
    ld      a,(BANKM)
    ld      d,a
    and     0F8h
    ld      e,a                 ; BANKM without the page
    ld      bc,7FFDh
    or      3
    out     (c),a
    ld      a,(0C000h)
    ld      h,a                 ; page 3's byte
    ld      a,e
    or      1
    out     (c),a
    ld      a,(0C000h)
    ld      l,a                 ; page 1's byte
    ld      a,e
    or      3
    out     (c),a
    ld      a,l
    cpl
    ld      (0C000h),a          ; page 3 := NOT page 1's byte
    ld      a,e
    or      1
    out     (c),a
    ld      a,(0C000h)
    sub     l
    ld      l,a                 ; 0 when page 1 is still as it was
    ld      a,e
    or      3
    out     (c),a
    ld      a,h
    ld      (0C000h),a          ; page 3's byte back
    ld      a,d
    out     (c),a               ; and the page that was in
    ei
    ld      a,l
    or      a
    ld      hl,1
    ret     z
    dec     l
    ret

    SECTION data_user

fc_top:     defw    fc_stack_end

    SECTION bss_user

fc_target:  defs    2
fc_sp:      defs    2
fc_stack:   defs    64          ; 16 calls deep
fc_stack_end:
