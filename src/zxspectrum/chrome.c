/*
 * What every screen shares: the header with the mark, the view tabs, the
 * clock, the status row and the key hints -- and the colour of an event.
 *
 * This file is in the fixed part of the program, not a RAM page: the
 * views, the main loop's screens and the form are all on different pages
 * and every one of them paints the header.
 */

#include <string.h>
#include <stdlib.h>

#include "../gcal.h"
#include "platform.h"

char sbuf[80];

/*
 * Google's eleven event colours on the Spectrum's fifteen, each its own:
 *
 *   TOMATO    #D50000  red             BASIL     #0B8043  green
 *   FLAMINGO  #E67C73  bright magenta  PEACOCK   #039BE5  cyan
 *   TANGERINE #F4511E  bright red      BLUEBERRY #3F51B5  blue
 *   BANANA    #F6BF26  bright yellow   LAVENDER  #7986CB  bright blue
 *   SAGE      #33B679  bright green    GRAPE     #8E24AA  magenta
 *   GRAPHITE  #616161  black
 *
 * Text on a chip is white, but black on the three light papers. An event
 * with no colour of its own is in its calendar's, which this client cannot
 * ask for: it gets Peacock, the colour Google gives a new calendar.
 */
const unsigned char ev_chip[GC_NCOLORS + 1] = {
    ATTR(ZX_WHITE, ZX_BLUE) | BRIGHT,       /* LAVENDER */
    ATTR(ZX_BLACK, ZX_GREEN) | BRIGHT,      /* SAGE */
    ATTR(ZX_WHITE, ZX_MAGENTA),             /* GRAPE */
    ATTR(ZX_WHITE, ZX_MAGENTA) | BRIGHT,    /* FLAMINGO */
    ATTR(ZX_BLACK, ZX_YELLOW) | BRIGHT,     /* BANANA */
    ATTR(ZX_WHITE, ZX_RED) | BRIGHT,        /* TANGERINE */
    ATTR(ZX_BLACK, ZX_CYAN),                /* PEACOCK */
    ATTR(ZX_WHITE, ZX_BLACK) | BRIGHT,      /* GRAPHITE */
    ATTR(ZX_WHITE, ZX_BLUE),                /* BLUEBERRY */
    ATTR(ZX_WHITE, ZX_GREEN),               /* BASIL */
    ATTR(ZX_WHITE, ZX_RED),                 /* TOMATO */
    ATTR(ZX_BLACK, ZX_CYAN)                 /* no colour: the calendar's */
};

void num(char *dst, unsigned int v)
{
    utoa(v, dst, 10);
}

void num2(char *dst, unsigned char v)
{
    dst[0] = (char) ('0' + v / 10);
    dst[1] = (char) ('0' + v % 10);
    dst[2] = '\0';
}

void ui_hhmm(char *dst, unsigned char h, unsigned char m)
{
    num2(dst, h);
    dst[2] = ':';
    num2(dst + 3, m);
}

/* ------------------------------------------------------------------ */
/* Header                                                              */
/* ------------------------------------------------------------------ */

#define MARK_COL        0
#define TEXT_COL        4
#define TITLE_W         (SCR_COLS - TEXT_COL)
#define TAB_COL64       (TEXT_COL * 2)
#define CLOCK_COL64     63

/* The view tabs: Google's view names, with the key that picks each. */
static const char *const tab_names[4] = {
    " Day ", " Week ", " Month ", " Schedule "
};

void chrome_tabs(unsigned char view)
{
    unsigned char i, col, len;

    col = TAB_COL64;
    for (i = 0; i < 4; i++) {
        len = (unsigned char) strlen(tab_names[i]);
        len = (unsigned char) ((len + 1) & 0xFE);
        scr64_field(TAB_ROW, col, tab_names[i], len,
                    i == view ? A_SEL : A_PAGE);
        col = (unsigned char) (col + len);
    }
    scr64_field(TAB_ROW, col, "", (unsigned char) (SCR_COLS64 - col),
                A_PAGE);
}

void chrome_clock(void)
{
    char t[8];

    if (!clk_ok)
        return;
    ui_hhmm(t, clk_h, clk_mi);
    scr64_right(HDR_ROW, CLOCK_COL64, t, A_PAGE);
}

/*
 * Rows 0-2: the mark at the left, then "Calendar" as Google writes it
 * beside its icon, the title in bold under it, and the tabs. Painted whole:
 * every screen that changes calls this rather than patching its rows.
 */
void chrome_header(const char *title, unsigned char view)
{
    scr_epoch++;
    scr_rows_clear(HDR_ROW, TAB_ROW, A_PAGE);
    art_mark(HDR_ROW, MARK_COL);
    scr_text(HDR_ROW, TEXT_COL, "Calendar", A_META);
    scr_field(TITLE_ROW, TEXT_COL, title, TITLE_W, A_PAGE | STY_BOLD);
    if (view != 0xFF)
        chrome_tabs(view);
    chrome_clock();
    chrome_rule();
}

/* Google's line under the header, from beside the mark to the right edge,
   along the tabs' bottom line: their ink is black whatever the tab. */
void chrome_rule(void)
{
    scr_hline(TAB_ROW, TEXT_COL - 1, SCR_COLS - TEXT_COL + 1, 7, 0xFF);
}

/* ------------------------------------------------------------------ */
/* Status and hints                                                    */
/* ------------------------------------------------------------------ */

void chrome_status(const char *left, const char *right)
{
    scr64_field(STAT_ROW, 0, left, SCR_COLS64, A_META);
    if (right && *right)
        scr64_right(STAT_ROW, SCR_COLS64 - 1, right, A_META);
}

/*
 * A row of key hints in 64 columns: each key a cap in reverse, its meaning
 * after it. Caps and meanings are padded to whole cells, since a cap is a
 * colour of its own. Hints that would run off the row are left off.
 */
void chrome_hints(unsigned char row, const char *const *pairs)
{
    unsigned char col = 0, capw, labw;
    char lab[24];

    for (; pairs[0][0]; pairs += 2) {
        capw = (unsigned char) ((strlen(pairs[0]) + 1) & 0xFE);
        lab[0] = ' ';
        strcpy(lab + 1, pairs[1]);
        labw = (unsigned char) ((strlen(lab) + 2) & 0xFE);
        if (col + capw + labw > SCR_COLS64)
            break;
        scr64_field(row, col, pairs[0], capw, A_CAP);
        col = (unsigned char) (col + capw);
        scr64_field(row, col, lab, labw, A_PAGE);
        col = (unsigned char) (col + labw);
    }
    if (col < SCR_COLS64)
        scr64_field(row, col, "", (unsigned char) (SCR_COLS64 - col), A_PAGE);
}

/*
 * How the fetch went. An error and a partial listing are not exclusive:
 * whatever was parsed before the stream broke stays on screen underneath.
 */
const char *chrome_status_text(void)
{
    char n[6];

    if (gc_ecode) {
        switch (gc_ecode) {
        case GC_BADSPEC:
        case GC_NOTFOUND:   return "Bad calendar selector";
        case GC_DENIED:     return "Authorize Google in the FujiNet's web UI";
        case GC_NOAUTH:     return "Not authorized";
        case GC_NOSERVICE:  return "Service unavailable";
        case GC_BADDRAFT:   return "Rejected - check the fields";
        case GC_FULL:       return "Draft too large";
        case GC_RDONLY:     return "Calendar is read-only";
        default:            return "Calendar error";
        }
    }

    if (gc_count == 0)
        return "No events";
    if (gc_count == 1)
        return "1 event";

    num(n, gc_count);
    strcpy(sbuf, n);
    strcat(sbuf, gc_trunc ? " events, and more" : " events");
    return sbuf;
}
