/*
 * ui.c -- what every screen shares, always in memory: the header with the
 * title, the view tabs and the clock, the rules, the status row and the
 * key hints, an event's chip; and the screens main.c shows between the
 * views -- the splash, "not found", the clock failing, busy, errors -- and
 * the alarm's banner. The views, the detail and the form are overlays
 * (views.c, formui.c), read from the disk when they are wanted (ovl.c).
 *
 * Text is plain white on black, the only readable thing on a 630 (it draws
 * a cell's background as a dim copy of its colour). Colour goes on
 * graphics: the chips, the rules, the logo. The cursor and the key caps
 * are black on white (the 630's inverse); with no 630 there is no inverse,
 * and the cursor is an arrow.
 */

#include <stdlib.h>
#include <string.h>

#include "backend.h"

char    sbuf[64];
uint8_t chrome_up;
uint8_t scr_epoch;

void num(char *dst, unsigned int value)
{
    utoa(value, dst, 10);
}

void num2(char *dst, unsigned char value)
{
    dst[0] = (char) ('0' + value / 10);
    dst[1] = (char) ('0' + value % 10);
    dst[2] = '\0';
}

void ui_hhmm(char *dst, unsigned char hour, unsigned char minute)
{
    num2(dst, hour);
    dst[2] = ':';
    num2(dst + 3, minute);
}

/* ------------------------------------------------------------------ */
/* Chips                                                               */
/* ------------------------------------------------------------------ */

/*
 * Google's eleven event colours on the 630's six hues and grey:
 *
 *   TOMATO, FLAMINGO   red        PEACOCK             cyan
 *   TANGERINE, BANANA  yellow     BLUEBERRY, LAVENDER blue
 *   SAGE, BASIL        green      GRAPE               magenta
 *   GRAPHITE           grey (white, inverted: the 630's dim white)
 *
 * An event with no colour of its own is in its calendar's, which this
 * client cannot ask for: Peacock, the colour Google gives a new calendar.
 * Without a 630 a chip is one of five shapes (gcal.h's CHIP_*), as on the
 * H89: blue a diamond, red a heart, green a club, yellow a ring, graphite
 * a checkerboard.
 */
static const uint8_t ev_hue[GC_NCOLORS + 1] = {
    C_BLUE,                 /* LAVENDER */
    C_GREEN,                /* SAGE */
    C_MAGENTA,              /* GRAPE */
    C_RED,                  /* FLAMINGO */
    C_YELLOW,               /* BANANA */
    C_YELLOW,               /* TANGERINE */
    C_CYAN,                 /* PEACOCK */
    C_WHITE | C_INVERT,     /* GRAPHITE: inverted, the block is the dim one */
    C_BLUE,                 /* BLUEBERRY */
    C_GREEN,                /* BASIL */
    C_RED,                  /* TOMATO */
    C_CYAN                  /* no colour: the calendar's */
};

static const uint8_t chip_shape[CHIP_COUNT] = {
    G_DIAMOND, G_HEART, G_CLUB, G_RING, G_CHECKER
};

uint8_t chip_hue(unsigned char color)
{
    return ev_hue[color > GC_NCOLORS ? GC_NCOLORS : color];
}

void chip_put(uint8_t xpos, uint8_t ypos, unsigned char color)
{
    if (osi_color)
        scr_put(xpos, ypos, G_BLOCK, chip_hue(color));
    else
        scr_put(xpos, ypos, chip_shape[color_chip(color > GC_NCOLORS ? GC_NCOLORS : color)],
                A_TEXT);
}

/* ------------------------------------------------------------------ */
/* Header                                                              */
/* ------------------------------------------------------------------ */

/* The views, as Google names them ("Schedule" short), with their keys */
static const char *const tab_name[4] = { "Day", "Week", "Month", "Sched" };

static void chrome_tabs(unsigned char view)
{
    uint8_t idx, col = TAB_COL;

#if TAB_ROW != HDR_ROW
    scr_fill(0, TAB_ROW, SCR_W, ' ', A_TEXT);
#endif
    for (idx = 0; idx < 4; ++idx) {
        if (idx == view && !osi_color) {
            scr_put(col, TAB_ROW, '[', A_TEXT);
            col = scr_text((uint8_t) (col + 1), TAB_ROW, tab_name[idx], A_TEXT);
            scr_put(col, TAB_ROW, ']', A_TEXT);
            ++col;
            continue;
        }
        scr_put(col, TAB_ROW, ' ', idx == view ? A_SEL : A_TEXT);
        col = scr_text((uint8_t) (col + 1), TAB_ROW, tab_name[idx],
                       idx == view ? A_SEL : A_TEXT);
        scr_put(col, TAB_ROW, ' ', idx == view ? A_SEL : A_TEXT);
        ++col;
    }
}

void chrome_clock(void)
{
    char hhmm[6];

    if (!clk_ok)
        return;
    ui_hhmm(hhmm, clk_h, clk_mi);
    scr_text(CLOCK_COL, HDR_ROW, hhmm, A_TEXT);
}

void chrome_rule(uint8_t row)
{
    scr_fill(0, row, SCR_W, G_RULE, A_RULE);
}

/* The title at the left, the tabs (when view is one), the clock at the
   right, and the rule under them. */
void chrome_header(const char *title, unsigned char view)
{
    ++scr_epoch;
    scr_fill(0, HDR_ROW, SCR_W, ' ', A_TEXT);
    scr_textn(0, HDR_ROW, title, A_TEXT, TITLE_W);
    if (view < 4)
        chrome_tabs(view);
#if TAB_ROW != HDR_ROW
    else
        scr_fill(0, TAB_ROW, SCR_W, ' ', A_TEXT);
#endif
    chrome_clock();
    chrome_rule(RULE_ROW);
    chrome_up = 1;
}

/* ------------------------------------------------------------------ */
/* Status and hints                                                    */
/* ------------------------------------------------------------------ */

void chrome_status(const char *left, const char *right)
{
    scr_field(0, STAT_ROW, left, A_TEXT, SCR_W);
    if (right && *right)
        scr_right(SCR_W - 1, STAT_ROW, right, A_TEXT);
}

/* A row of key hints: each key a cap (black on white), its meaning after
   it; hints that would run off the row are left off. */
void chrome_hints(uint8_t row, const char *const *pairs)
{
    uint8_t col = 0, capw, labw;

    scr_fill(0, row, SCR_W, ' ', A_TEXT);
    for (; pairs[0][0]; pairs += 2) {
        capw = scr_width(pairs[0]);
        labw = scr_width(pairs[1]);
        if (col + capw + 1 + labw > SCR_W)
            break;
        col = scr_text(col, row, pairs[0], A_SEL);
        col = scr_text((uint8_t) (col + 1), row, pairs[1], A_TEXT);
        ++col;
    }
}

/* How the fetch went. An error and a partial listing are not exclusive:
   whatever was parsed before the stream broke stays on screen. */
const char *chrome_status_text(void)
{
    char count[6];

    if (gc_ecode) {
        switch (gc_ecode) {
        case GC_BADSPEC:
        case GC_NOTFOUND:   return "Bad calendar name";
        case GC_DENIED:     return "Authorize in web UI";
        case GC_NOAUTH:     return "Not authorized";
        case GC_NOSERVICE:  return "Service unavailable";
        case GC_BADDRAFT:   return "Rejected: check fields";
        case GC_FULL:       return "Draft too large";
        case GC_RDONLY:     return "Calendar is read-only";
        default:            return "Calendar error";
        }
    }
    if (gc_count == 0)
        return "No events";
    if (gc_count == 1)
        return "1 event";
    num(count, gc_count);
    strcpy(sbuf, count);
    strcat(sbuf, gc_trunc ? " events+" : " events");
    return sbuf;
}

/* ------------------------------------------------------------------ */
/* Hints                                                               */
/* ------------------------------------------------------------------ */

static const char *const hints_list[] = {
    "U/D", "pick", ",.", "prev/next", "RET", "open", "N", "new", "E", "edit",
    "1-4", "view", "ESC", "menu", "", ""
};
static const char *const hints_week[] = {
    "U/D", "day", ",.", "week", "RET", "open day", "N", "new", "1-4", "view",
    "ESC", "menu", "", ""
};
static const char *const hints_month[] = {
    "U/D", "week", ",.", "day", "RET", "open day", "N", "new", "1-4", "view",
    "ESC", "menu", "", ""
};
static const char *const hints_ok[] = { "RET", "carry on", "", "" };
static const char *const hints_none[] = { "", "" };

/* Set while the alarm's banner holds the status row */
static uint8_t banner_up;

void ui_hints(unsigned char view)
{
    /* alarm.c's teardown comes here: give the status row back */
    if (banner_up && !al_active) {
        banner_up = 0;
        chrome_status(chrome_status_text(), "");
    }
    switch (view) {
    case VIEW_WEEK:  chrome_hints(HINT_ROW, hints_week);  break;
    case VIEW_MONTH: chrome_hints(HINT_ROW, hints_month); break;
    default:         chrome_hints(HINT_ROW, hints_list);  break;
    }
}

/* ------------------------------------------------------------------ */
/* Flat screens                                                        */
/* ------------------------------------------------------------------ */

#if OSI_LAYOUT == 48
#define LOGO_COL    3
#define LOGO_ROW    2
#define FLAT_COL    16
#define FLAT_ROW    3
#else
#define LOGO_COL    7
#define LOGO_ROW    3
#define FLAT_COL    0
#define FLAT_ROW    12
#endif

/* The logo, then a line of the screen's own beside or under it */
static void flat_screen(void)
{
    scr_clear();
    ++scr_epoch;
    chrome_up = 0;
    logo_draw(LOGO_COL, LOGO_ROW);
#if OSI_LAYOUT == 48
    scr_text(FLAT_COL, FLAT_ROW - 2, "Google Calendar", A_TEXT);
#else
    scr_center(FLAT_ROW - 1, "Google Calendar", A_TEXT);
#endif
}

static void flat_line(uint8_t line, const char *str)
{
#if OSI_LAYOUT == 48
    scr_field(FLAT_COL, (uint8_t) (FLAT_ROW + line), str, A_TEXT, SCR_W - FLAT_COL);
#else
    scr_center((uint8_t) (FLAT_ROW + 1 + line), str, A_TEXT);
#endif
}

void ui_splash(void)
{
    flat_screen();
    flat_line(1, "for the Challenger 1P");
    flat_line(3, "Looking for FujiNet...");
#ifdef GC_SHOT
    /* For the rig's pictures: the canned build has nothing to look for */
    {
        unsigned long until = plat_ticks() + 150;

        while (plat_ticks() < until)
            ;
    }
#endif
}

void ui_notfound(void)
{
    flat_screen();
    flat_line(1, "FujiNet not found");
    flat_line(3, "Check the card,");
    flat_line(4, "then press a key");
    chrome_hints(HINT_ROW, hints_ok);
}

void ui_noclock(void)
{
    flat_screen();
    flat_line(1, "FujiNet clock failed");
    flat_line(3, "Check the FujiNet");
    flat_line(4, "and its POSIX timezone");
    chrome_hints(HINT_ROW, hints_ok);
}

/* Busy is said in place on a view's status row; only before the first
   view is it a screen of its own. */
void ui_busy(unsigned char reason)
{
    const char *msg;

    switch (reason) {
    case BUSY_CLOCK:  msg = "Reading the clock...";  break;
    case BUSY_DETAIL: msg = "Fetching the event..."; break;
    case BUSY_CALS:   msg = "Reading calendars...";  break;
    case BUSY_SAVE:   msg = "Saving the event...";   break;
    default:          msg = "Fetching...";           break;
    }
    if (chrome_up) {
        chrome_status(msg, "");
        return;
    }
    flat_screen();
    flat_line(1, msg);
    chrome_hints(HINT_ROW, hints_none);
}

void ui_error(unsigned char code)
{
    char value[6];

    gc_ecode = code;
    flat_screen();
    flat_line(1, "Calendar error");
    flat_line(2, chrome_status_text());

    /* The raw codes underneath: "Calendar error" alone is not something
       anyone can act on */
    strcpy(sbuf, gc_stage ? gc_stage : "?");
    strcat(sbuf, " code ");
    num(value, code);
    strcat(sbuf, value);
    strcat(sbuf, " dev ");
    num(value, gc_dev_ecode);
    strcat(sbuf, value);
    flat_line(4, sbuf);
    chrome_hints(HINT_ROW, hints_ok);
}

/* ------------------------------------------------------------------ */
/* Clock and alarm                                                     */
/* ------------------------------------------------------------------ */

void ui_clock(void)
{
    if (chrome_up)
        chrome_clock();
}

/* The banner takes the status row: a red light (a '!' without the 630),
   then "At", the event's start and title, flashing between the cap's
   black on white and plain with alarm.c's phase. */
void ui_alarm(unsigned char phase)
{
    const struct event *evt;
    uint8_t colour = phase ? A_SEL : A_TEXT;
    char hhmm[6];

    if (al_ev >= gc_count || !chrome_up)
        return;
    evt = &gc_index[al_ev];

    strcpy(sbuf, "At ");
    if (!(evt->flags & EVF_ALLDAY)) {
        ui_hhmm(hhmm, evt->sh, evt->sm);
        strcat(sbuf, hhmm);
        strcat(sbuf, " ");
    }
    strncat(sbuf, evt->title, SCR_W - 10);
    if (osi_color)
        scr_put(0, STAT_ROW, G_BLOCK, A_ALERT);
    else
        scr_put(0, STAT_ROW, '!', A_TEXT);
    scr_field(1, STAT_ROW, sbuf, colour, SCR_W - 1);
    banner_up = 1;
}
