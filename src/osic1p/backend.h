/*
 * backend.h -- what the Challenger 1P backend's files share: the chrome
 * every screen paints with (ui.c, always in memory), the event chips, and
 * the overlays' entry points (ovl.c's doors call them).
 */
#ifndef OSI_BACKEND_H
#define OSI_BACKEND_H

#include <stdint.h>

#include "../gcal.h"
#include "layout.h"
#include "scr.h"

/* ui.c */
extern char sbuf[64];           /* scratch text, any painter's */
extern uint8_t chrome_up;       /* a view's header is on screen */
extern uint8_t scr_epoch;       /* counts whole screens drawn */
void num(char *dst, unsigned int value);
void num2(char *dst, unsigned char value);
void ui_hhmm(char *dst, unsigned char hour, unsigned char minute);
void chip_put(uint8_t xpos, uint8_t ypos, unsigned char color);
uint8_t chip_hue(unsigned char color);
void chrome_header(const char *title, unsigned char view);
void chrome_clock(void);
void chrome_rule(uint8_t row);
void chrome_status(const char *left, const char *right);
void chrome_hints(uint8_t row, const char *const *pairs);
const char *chrome_status_text(void);
void logo_draw(uint8_t xpos, uint8_t ypos);

/* views.c (the LISTS overlay) */
void v_view(unsigned char view, unsigned char sel, unsigned char first);
void v_view_sel(unsigned char view, unsigned char from, unsigned char to_row,
                unsigned char first);
void v_detail(unsigned char event_idx, unsigned int top);

/* grid.c (the GRID overlay) */
void g_view(unsigned char view, unsigned char sel, unsigned char first);
void g_view_sel(unsigned char view, unsigned char from, unsigned char to_row,
                unsigned char first);

/* formui.c (the FORM overlay) */
void f_form(unsigned char editing);
unsigned char f_form_width(unsigned char field);
void f_form_row(unsigned char field, const char *win, unsigned char curx,
                unsigned char active);
void f_form_msg(unsigned char msg);
void f_pick(unsigned char sel, unsigned char first);
void f_setup(void);
void f_setup_lead(void);

#endif
