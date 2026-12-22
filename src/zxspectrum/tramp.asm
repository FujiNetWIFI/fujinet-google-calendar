; tramp.asm -- the doors into the RAM pages (bank.asm's far_call).
;
; Every function below is defined in a banked module under the name
; bk_<name> (the Makefile's ZX_RENAMES_*), and called everywhere -- its own
; page included -- by its real name, which is this. Nothing in the portable
; core knows it is banked. tools/zx/xbank.py fails the build when a banked
; module is reached any other way.

    SECTION code_user

    EXTERN  far_call

; One door: the real name, the banked one.
MACRO   DOOR    name, banked
    PUBLIC  name
    EXTERN  banked
name:
    ld      hl,banked & 0FFFFh
    ld      a,banked >> 16
    jp      far_call
ENDM

; The main page: the program's loop (plat.c's main() checks for the pages
; first), and the screens it alone draws.
    DOOR    _gcal_main, _bk_main
    DOOR    _ui_busy, _bk_ui_busy
    DOOR    _ui_error, _bk_ui_error
    DOOR    _ui_notfound, _bk_ui_notfound
    DOOR    _ui_hints, _bk_ui_hints
    DOOR    _ui_alarm, _bk_ui_alarm
    DOOR    _clk_is_today, _bk_clk_is_today

; The views' page.
    DOOR    _ui_view, _bk_ui_view
    DOOR    _ui_view_sel, _bk_ui_view_sel
    DOOR    _ui_detail, _bk_ui_detail

; The network's page: fetch, parse, and the draft channel.
    DOOR    _gc_fetch_index, _bk_gc_fetch_index
    DOOR    _gc_fetch_detail, _bk_gc_fetch_detail
    DOOR    _gc_fetch_cals, _bk_gc_fetch_cals
    DOOR    _gc_save_begin, _bk_gc_save_begin
    DOOR    _gc_save_end, _bk_gc_save_end
    DOOR    _form_put, _bk_form_put
    DOOR    _wrap_text, _bk_wrap_text

; The form's page.
    DOOR    _compose_new, _bk_compose_new
    DOOR    _compose_edit, _bk_compose_edit
    DOOR    _ui_caps, _bk_ui_caps
