/*
 * The screens main.c draws and nothing else does: the splash and the flat
 * messages, the busy and error screens, settings, the calendar picker, the
 * clock tick, the alarm banner and the key hints.
 *
 * This file is on main.c's RAM page (the Makefile's ZX_BANK_MAIN). The
 * three of its screens the form's page or plat.c also show -- busy, error
 * and "not found" -- are reached through tramp.asm's doors.
 */

#include <string.h>

#include "../gcal.h"
#include "platform.h"

/* ------------------------------------------------------------------ */
/* Key hints                                                           */
/* ------------------------------------------------------------------ */

static const char *const hints_list[] = {
    "6/7", "select", "5/8", "prev/next", "ENTER", "open", "E", "edit", "", ""
};
static const char *const hints_week[] = {
    "5/8", "prev/next week", "6/7", "day", "ENTER", "open the day", "", ""
};
static const char *const hints_month[] = {
    "5-8", "move", "ENTER", "open the day", "", ""
};
static const char *const hints_keys[] = {
    "DWMA", "view", "T", "today", "C", "create", "R", "refresh",
    "S", "settings", "Q", "quit", "", ""
};

/* Set while the alarm's banner holds the status row. */
static unsigned char banner_up;

void ui_hints(unsigned char view)
{
    /* alarm.c's teardown comes here: give the status row back. */
    if (banner_up && !al_active) {
        banner_up = 0;
        chrome_status(chrome_status_text(), "");
    }

    switch (view) {
    case VIEW_WEEK:  chrome_hints(HINT_ROW, hints_week);  break;
    case VIEW_MONTH: chrome_hints(HINT_ROW, hints_month); break;
    default:         chrome_hints(HINT_ROW, hints_list);  break;
    }
    chrome_hints(HINT_ROW + 1, hints_keys);
}

static const char *const hints_ok[] = { "ENTER", "carry on", "", "" };
static const char *const hints_none[] = { "", "" };

static void hints_flat(const char *const *row)
{
    chrome_hints(HINT_ROW, row);
    chrome_hints(HINT_ROW + 1, hints_none);
}

/* ------------------------------------------------------------------ */
/* Tall text and the big mark: the splash's alone                       */
/* ------------------------------------------------------------------ */

/* Bold text two rows tall: each of the font's lines drawn twice. */
static void scr_tall(unsigned char row, unsigned char col, const char *text,
                     unsigned char attr)
{
    const unsigned char *glyph;
    unsigned char *line;
    unsigned char chr, src, half, step;

    for (; *text && col < SCR_COLS; text++, col++) {
        chr = (unsigned char) *text;
        if (chr < 0x20 || chr > 0x7F)
            chr = '?';
        glyph = zx_font + ((unsigned int) (chr - 0x20) << 3);
        for (half = 0; half < 2; half++) {
            line = (unsigned char *) (0x4000u
                | ((unsigned int) ((row + half) & 0x18) << 8)
                | ((unsigned int) ((row + half) & 7) << 5) | col);
            for (step = 0; step < 8; step++) {
                src = glyph[(half << 2) + (step >> 1)];
                *line = (unsigned char) (src | (src >> 1));
                line += 256;
            }
            scr_attr((unsigned char) (row + half), col, 1, attr);
        }
    }
}

/* The 6x6 mark (art.h): its frame two cells thick. */
void art_mark_big(unsigned char row, unsigned char col)
{
    unsigned char r;

    /* The bands, two cells thick. */
    for (r = 0; r < 2; r++) {
        scr_fill((unsigned char) (row + r), col, 4, BAND_BLUE);
        scr_fill((unsigned char) (row + r), (unsigned char) (col + 4), 2,
                 BAND_BLUE_DARK);
        scr_fill((unsigned char) (row + 2 + r), col, 2, BAND_BLUE);
        scr_fill((unsigned char) (row + 2 + r), (unsigned char) (col + 2), 2,
                 FACE);
        scr_fill((unsigned char) (row + 2 + r), (unsigned char) (col + 4), 2,
                 BAND_YELLOW);
        scr_fill((unsigned char) (row + 4 + r), col, 2, BAND_GREEN);
        scr_fill((unsigned char) (row + 4 + r), (unsigned char) (col + 2), 2,
                 BAND_GREEN);
    }
    art_cell(row, col, art_round_tl, BAND_BLUE);
    art_cell(row, (unsigned char) (col + 5), art_round_tr, BAND_BLUE_DARK);
    art_cell((unsigned char) (row + 5), col, art_round_bl, BAND_GREEN);

    /* "31", twice the font's height, bold. */
    scr_tall((unsigned char) (row + 2), (unsigned char) (col + 2), "31", FACE);

    /* The curl: a 16-pixel triangle over four cells, the page white past
       its edge. */
    scr_fill((unsigned char) (row + 4), (unsigned char) (col + 4), 1,
             ATTR(ZX_WHITE, ZX_RED) | BRIGHT);
    art_cell((unsigned char) (row + 4), (unsigned char) (col + 5), art_curl, CURL);
    art_cell((unsigned char) (row + 5), (unsigned char) (col + 4), art_curl, CURL);
    scr_fill((unsigned char) (row + 5), (unsigned char) (col + 5), 1, A_PAGE);
}

/* ------------------------------------------------------------------ */
/* Flat screens                                                        */
/* ------------------------------------------------------------------ */

#define FLAT_MSG    13

static void flat_screen(void)
{
    scr_clear(A_PAGE);
    art_mark_big(4, 13);
}

void ui_splash(void)
{
    flat_screen();
    scr_tall(FLAT_MSG - 2, 12, "Calendar", A_META);
    scr64_center(FLAT_MSG + 1, "Google Calendar on the FujiNet", A_PAGE);
    scr64_center(FLAT_MSG + 3, "Looking for the FujiNet...", A_META);
}

void ui_notfound(void)
{
    flat_screen();
    scr_center(FLAT_MSG, "FujiNet not found", A_ALERT | STY_BOLD);
    scr64_center(FLAT_MSG + 2, "Check the card, then press a key", A_META);
    hints_flat(hints_ok);
}

/* No clock is fatal, not cosmetic: every device spec this client builds
   names a date, and there is nothing sensible to put there without one. */
void ui_noclock(void)
{
    flat_screen();
    scr_center(FLAT_MSG, "FujiNet clock failed", A_ALERT | STY_BOLD);
    scr64_center(FLAT_MSG + 2, "Check the FujiNet and its POSIX timezone", A_META);
    hints_flat(hints_ok);
}

void ui_busy(unsigned char reason)
{
    const char *msg;

    switch (reason) {
    case BUSY_CLOCK:  msg = "Reading the clock...";  break;
    case BUSY_DETAIL: msg = "Fetching the event..."; break;
    case BUSY_CALS:   msg = "Reading calendars...";  break;
    case BUSY_SAVE:   msg = "Saving the event...";   break;
    default:          msg = "Fetching your calendar..."; break;
    }

    flat_screen();
    scr_center(FLAT_MSG, msg, A_PAGE | STY_BOLD);
    if (reason == BUSY_INDEX)
        scr64_center(FLAT_MSG + 2, "This can take up to a minute", A_META);
    hints_flat(hints_none);
}

void ui_error(unsigned char code)
{
    char n[6];

    gc_ecode = code;
    flat_screen();

    scr_center(FLAT_MSG, "Calendar error", A_ALERT | STY_BOLD);
    scr64_center(FLAT_MSG + 2, chrome_status_text(), A_PAGE);

    /* The raw codes underneath, because "Calendar error" on its own is not
       something anyone can act on. */
    strcpy(sbuf, gc_stage ? gc_stage : "?");
    strcat(sbuf, " code ");
    num(n, code);
    strcat(sbuf, n);
    strcat(sbuf, " dev ");
    num(n, gc_dev_ecode);
    strcat(sbuf, n);
    scr64_center(FLAT_MSG + 4, sbuf, A_META);
    hints_flat(hints_ok);
}

/* ------------------------------------------------------------------ */
/* Clock and alarm                                                     */
/* ------------------------------------------------------------------ */

void ui_clock(void)
{
    chrome_clock();
}

/*
 * The banner takes the status row: the event's start and title on Google's
 * red, flashing to red on white and back with alarm.c's phase.
 */
void ui_alarm(unsigned char phase)
{
    const struct event *e;
    char t[6];

    if (al_ev >= gc_count)
        return;
    e = &gc_index[al_ev];

    strcpy(sbuf, " Reminder  ");
    if (!(e->flags & EVF_ALLDAY)) {
        ui_hhmm(t, e->sh, e->sm);
        strcat(sbuf, t);
        strcat(sbuf, "  ");
    }
    strncat(sbuf, e->title, SCR_COLS64 - 20);
    scr64_field(STAT_ROW, 0, sbuf, SCR_COLS64, phase ? A_ALARM : A_ALERT);
    banner_up = 1;
}

/* ------------------------------------------------------------------ */
/* Calendar picker                                                     */
/* ------------------------------------------------------------------ */

#define PICK_TOP        BODY_TOP
#define PICK_DETAIL     (PICK_TOP + PICK_ROWS + 1)

static const char *const hints_pick[] = {
    "6/7", "select", "ENTER", "choose", "BREAK", "keep", "", ""
};

/*
 * The verbatim selector, which at sixty columns shows more of a Google
 * calendar name than the clipped copy holds; entry 0's is empty, because
 * that is what "every calendar" means to the adapter, so it shows its label.
 * The tick marks whichever calendar is saved; the bar is the cursor.
 */
void ui_pick(unsigned char sel, unsigned char first)
{
    unsigned char i, row, idx;
    char n[6];

    num(n, gc_cal_count);
    strcpy(sbuf, n);
    strcat(sbuf, gc_cal_count == 1 ? " calendar" : " calendars");
    chrome_header("Choose a calendar", 0xFF);
    scr64_field(TAB_ROW, 8, sbuf, 56, A_PAGE);
    chrome_rule();
    scr_fill(HEAD_ROW, 0, SCR_COLS, A_PAGE);

    for (i = 0; i < PICK_ROWS; i++) {
        row = (unsigned char) (PICK_TOP + i);
        idx = (unsigned char) (first + i);
        if (idx >= gc_cal_count) {
            scr_fill(row, 0, SCR_COLS, A_PAGE);
            continue;
        }
        scr64_field(row, 0,
                    strcmp(gc_cals[idx].sel, gc_cal) == 0 ? " *" : "", 2,
                    A_META);
        scr64_field(row, 2,
                    gc_cals[idx].sel[0] ? gc_cals[idx].sel : "All shown calendars",
                    SCR_COLS64 - 2, idx == sel ? A_SEL : A_PAGE);
    }

    scr_rows_clear(PICK_DETAIL, STAT_ROW, A_PAGE);
    if (sel < gc_cal_count)
        scr64_field(PICK_DETAIL, 2,
                    gc_cals[sel].sel[0] ? gc_cals[sel].sel
                                        : "Every calendar Google shows you",
                    SCR_COLS64 - 2, A_META);
    hints_flat(hints_pick);
}

/* ------------------------------------------------------------------ */
/* Settings                                                            */
/* ------------------------------------------------------------------ */

#define SET_TOP     (BODY_TOP + 1)
#define LEAD_ROW    (SET_TOP + 7)

static const char *const hints_setup[] = {
    "5/8", "alarm lead", "D", "calendar", "ENTER", "done", "Q", "cancel",
    "", ""
};

static void setup_lead(void)
{
    char n[6];

    num(n, al_lead);
    strcpy(sbuf, n);
    strcat(sbuf, al_lead == 1 ? " minute before" : " minutes before");
    scr64_field(LEAD_ROW, 4, sbuf, 40, A_SEL);
}

void ui_setup(void)
{
    char t[6];
    unsigned char len;

    chrome_header("Settings", 0xFF);
    scr_rows_clear(HEAD_ROW, STAT_ROW, A_PAGE);

    /*
     * The clock as the FujiNet tells it, which is the observable consequence
     * of its POSIX timezone: the GCAL adapter rejects an IANA name and falls
     * back to UTC without a word, and both this clock and the windows events
     * are resolved in come from that one setting.
     */
    scr_text(SET_TOP, 2, "FujiNet clock", A_PAGE | STY_BOLD);
    if (clk_ok) {
        date_iso(sbuf, clk_y, clk_mo, clk_d);
        strcat(sbuf, "  ");
        ui_hhmm(t, clk_h, clk_mi);
        strcat(sbuf, t);
    } else {
        strcpy(sbuf, "(not read)");
    }
    scr64_field(SET_TOP + 1, 4, sbuf, 60, A_PAGE);
    len = (unsigned char) strlen(sbuf);
    if (clk_get_tz(sbuf, sizeof(sbuf)) && sbuf[0])
        scr64_field(SET_TOP + 1, (unsigned char) ((4 + len + 3) & 0xFE), sbuf,
                    (unsigned char) (60 - len - 3), A_META);

    scr_text(SET_TOP + 3, 2, "Calendar", A_PAGE | STY_BOLD);
    scr64_field(SET_TOP + 4, 4,
                gc_cal[0] ? (const char *) gc_cal : "Every calendar Google shows you",
                60, A_PAGE);

    scr_text(LEAD_ROW - 1, 2, "Reminders", A_PAGE | STY_BOLD);
    setup_lead();

    scr_hline(LEAD_ROW + 2, 0, SCR_COLS, 3, 0xFF);
    scr_attr(LEAD_ROW + 2, 0, SCR_COLS, A_GRID);
    scr64_field(LEAD_ROW + 3, 4, "1-4 or D W M A  the views    T or 0  today", 60, A_META);
    scr64_field(LEAD_ROW + 4, 4, "5-8  move       ENTER  open  C or N  create", 60, A_META);
    scr64_field(LEAD_ROW + 5, 4, "E  edit         R  refresh   Q  quit", 60, A_META);

    hints_flat(hints_setup);
}

void ui_setup_lead(void)
{
    setup_lead();
}
