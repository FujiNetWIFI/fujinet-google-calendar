/*
 * vshare.h -- what the views share, compiled into each overlay that draws
 * them (views.c, grid.c): one copy each, so neither calls into the other.
 * An includer defines VSHARE_ROWS for the list rows (event_row, date_rule)
 * and VSHARE_RANGE for time_range, so the other overlay carries no copy it
 * never calls.
 */
#ifndef OSI_VSHARE_H
#define OSI_VSHARE_H

#include <string.h>

#include "backend.h"

#define G_TILDE     0x7F            /* the ROM's ~ */

#if OSI_LAYOUT == 48
#define TIME_W      11              /* "09:00-10:00" */
#define MARK_COL    13
#define TITLE_COL   15
#define WK_EVCOL    9               /* a day's first event */
#define WK_EVW      19              /* chip, 09:00, title, a gap */
#define MO_TOP      BODY_TOP        /* the first week's row */
#define MO_LEFT     3
#define MO_COLW     6
#define MO_PITCH    1
#define DET_HEAD    3               /* the description's first row */
#else
#define TIME_W      5               /* "09:00" */
#define MARK_COL    7
#define TITLE_COL   8
#define WK_CHIPCOL  9               /* a day's first chip */
#define WK_CHIPS    13
#define WK_RULE     (BODY_TOP + 7)  /* the chosen day's name */
#define WK_EVTOP    (WK_RULE + 1)
#define WK_EVROWS   (BODY_BOT - WK_RULE)
#define MO_TOP      BODY_TOP
#define MO_LEFT     1
#define MO_COLW     3
#define MO_PITCH    3
#define DET_HEAD    5
#endif

static char tbuf[32];

static void cat_num(char *dst, unsigned int value)
{
    char digits[6];

    num(digits, value);
    strcat(dst, digits);
}

/* "Tue 22 Dec" */
static void day_label(char *dst, unsigned int year, unsigned char month,
                      unsigned char day)
{
    strcpy(dst, date_dow3(date_dow(year, month, day)));
    strcat(dst, " ");
    cat_num(dst, day);
    strcat(dst, " ");
    strcat(dst, date_mon3(month));
}

#if defined(VSHARE_RANGE) || (defined(VSHARE_ROWS) && OSI_LAYOUT == 48)
/* "09:00-10:00", "09:00->" or "All day" */
static void time_range(char *dst, const struct event *evt)
{
    if (evt->flags & EVF_ALLDAY) {
        strcpy(dst, "All day");
        return;
    }
    ui_hhmm(dst, evt->sh, evt->sm);
    if (evt->flags & EVF_OPENEND) {
        strcat(dst, "->");
        return;
    }
    dst[5] = '-';
    ui_hhmm(dst + 6, evt->eh, evt->em);
}
#endif

#ifdef VSHARE_ROWS
/* The list's time column (a timed event's) */
static void time_short(char *dst, const struct event *evt)
{
#if OSI_LAYOUT == 48
    time_range(dst, evt);
#else
    ui_hhmm(dst, evt->sh, evt->sm);
#endif
}

#endif

/* The cursor's mark at the left of a row: an arrow without a 630 */
static void caret(uint8_t col, uint8_t row, uint8_t chosen)
{
    scr_put(col, row, chosen && !osi_color ? G_ARROW_R : ' ', chosen ? A_SEL : A_TEXT);
}

#ifdef VSHARE_ROWS
/* One event on one list row */
static void event_row(uint8_t row, const struct event *evt, uint8_t chosen)
{
    uint8_t colour = chosen ? A_SEL : A_TEXT;

    chip_put(0, row, evt->color);
    caret(1, row, chosen);
    if (evt->flags & EVF_ALLDAY) {
        /* All day: a bar of its colour where the times go, as Google
           sets all-day events apart */
        scr_fill(2, row, TIME_W, G_RULE, osi_color ? chip_hue(evt->color) : A_TEXT);
        scr_fill(2 + TIME_W, row, TITLE_COL - 2 - TIME_W, ' ', colour);
    } else {
        time_short(tbuf, evt);
        scr_field(2, row, tbuf, colour, TITLE_COL - 2);
    }
    if (evt->flags & EVF_RECURRING)
        scr_put(MARK_COL, row, G_TILDE, colour);
    scr_field(TITLE_COL, row, evt->title, colour, SCR_W - TITLE_COL);
}
#endif

static void blank_row(uint8_t row)
{
    scr_fill(0, row, SCR_W, ' ', A_TEXT);
}

#ifdef VSHARE_ROWS
/* A date rule: the day's name in a gap in the rule, "Today" on today */
static void date_rule(uint8_t row, unsigned int year, unsigned char month,
                      unsigned char day)
{
    chrome_rule(row);
    tbuf[0] = ' ';
    tbuf[1] = '\0';
    if (clk_is_today(year, month, day))
        strcat(tbuf, "Today, ");
    day_label(tbuf + strlen(tbuf), year, month, day);
    strcat(tbuf, " ");
    scr_text(1, row, tbuf, A_TEXT);
}
#endif

#endif
