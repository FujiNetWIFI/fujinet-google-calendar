/*
 * formui.c -- the compose / edit form, the settings and the calendar
 * picker (the FORM overlay, with compose.c and form.c: compose.c calls the
 * form's painters here directly, main.c reaches settings and the picker
 * through ovl.c's doors).
 *
 * A field sits between brackets; the one being typed in is black on white
 * with a 630, and its cursor a plain cell, or a block without one. The
 * Challenger has no arrow keys, so a field is typed at its end: RETURN or
 * LINE FEED goes on to the next field, RUB OUT erases, ESC leaves.
 */

#include <string.h>

#include "backend.h"

/* Each field's row, first column and width; a label's row and column */
#if OSI_LAYOUT == 48
static const uint8_t frm_row[FRM_NFIELDS] = { 2, 3, 3, 3, 4, 5, 6 };
static const uint8_t frm_col[FRM_NFIELDS] = { 8, 8, 28, 41, 8, 8, 8 };
static const uint8_t frm_w[FRM_NFIELDS]   = { 38, 10, 5, 5, 38, 38, 14 };
#define CAPS        7
static const uint8_t cap_row[CAPS] = { 2, 3, 3, 3, 4, 5, 6 };
static const uint8_t cap_col[CAPS] = { 1, 1, 21, 36, 1, 1, 1 };
#define HELP_ROW    7
#else
static const uint8_t frm_row[FRM_NFIELDS] = { 4, 6, 7, 8, 11, 14, 16 };
static const uint8_t frm_col[FRM_NFIELDS] = { 1, 8, 8, 8, 1, 1, 8 };
static const uint8_t frm_w[FRM_NFIELDS]   = { 22, 10, 5, 5, 22, 22, 14 };
#define CAPS        7
static const uint8_t cap_row[CAPS] = { 3, 6, 7, 8, 10, 13, 16 };
static const uint8_t cap_col[CAPS] = { 1, 1, 1, 1, 1, 1, 1 };
#define HELP_ROW    18
#endif
static const char *const cap_text[CAPS] = {
    "Title", "Date", "Start", "End", "Where", "Notes", "Colour"
};

static const char *const hints_form[] = {
    "RET", "next", "RUB", "erase", "ESC", "done", "", ""
};

unsigned char ui_form_width(unsigned char field)
{
    return frm_w[field];
}

void ui_form(unsigned char editing)
{
    uint8_t idx;

    chrome_header(editing ? "Edit event" : "New event", 0xFF);
    scr_rows(RULE_ROW + 1, HINT_ROW);
    for (idx = 0; idx < CAPS; ++idx)
        scr_text(cap_col[idx], cap_row[idx], cap_text[idx], A_TEXT);
    for (idx = 0; idx < FRM_NFIELDS; ++idx) {
        scr_put((uint8_t) (frm_col[idx] - 1), frm_row[idx], '[', A_TEXT);
        scr_put((uint8_t) (frm_col[idx] + frm_w[idx]), frm_row[idx], ']', A_TEXT);
    }
    scr_text(1, HELP_ROW, "Blank start: all day", A_TEXT);
    scr_text(1, HELP_ROW + 1, "YYYY-MM-DD, HH:MM", A_TEXT);
    if (editing)
        scr_text(1, HELP_ROW + 2, "Blank: left as it is", A_TEXT);
    chrome_hints(HINT_ROW, hints_form);
}

void ui_form_row(unsigned char field, const char *win, unsigned char curx,
                 unsigned char active)
{
    uint8_t row = frm_row[field], col = frm_col[field];
    unsigned char color;

    scr_field(col, row, win, active ? A_SEL : A_TEXT, frm_w[field]);
    if (active && curx < frm_w[field]) {
        if (osi_color)
            scr_colour((uint8_t) (col + curx), row, 1, A_TEXT);
        else
            scr_put((uint8_t) (col + curx), row, G_BLOCK, A_TEXT);
    }

    /* The colour field shows the colour it names */
    if (field == FRM_CAT) {
        col = (uint8_t) (col + frm_w[field] + 2);
        color = color_match(frm.cat, (unsigned char) strlen(frm.cat));
        if (color < GC_NCOLORS)
            chip_put(col, row, color);
        else
            scr_put(col, row, ' ', A_TEXT);
    }
}

void ui_form_msg(unsigned char msg)
{
    const char *text;

    switch (msg) {
    case FM_ASK:       text = "Save it? Y yes, N no";    break;
    case FM_NEEDTITLE: text = "A title is needed";       break;
    case FM_BADDATE:   text = "Date is YYYY-MM-DD";      break;
    case FM_BADTIME:   text = "Times are HH:MM";         break;
    case FM_ENDALONE:  text = "An end needs a start";    break;
    default:           text = "";                        break;
    }
    scr_field(0, STAT_ROW, text, msg == FM_ASK ? A_SEL : A_TEXT, SCR_W);
}

/* ------------------------------------------------------------------ */
/* Calendar picker                                                     */
/* ------------------------------------------------------------------ */

static const char *const hints_pick[] = {
    "U/D", "pick", "RET", "choose", "ESC", "keep", "", ""
};

static const char *cal_label(unsigned char idx)
{
    return gc_cals[idx].sel[0] ? gc_cals[idx].sel : "All shown calendars";
}

/* The calendars, the saved one starred; the cursor's whole name under
   them (on 24 columns over two rows) */
void f_pick(unsigned char sel, unsigned char first)
{
    uint8_t idx, row, slot, colour;

    chrome_header("Calendars", 0xFF);
    for (idx = 0; idx < PICK_ROWS; ++idx) {
        row = (uint8_t) (BODY_TOP + idx);
        slot = (uint8_t) (first + idx);
        if (slot >= gc_cal_count) {
            scr_fill(0, row, SCR_W, ' ', A_TEXT);
            continue;
        }
        colour = slot == sel ? A_SEL : A_TEXT;
        scr_put(0, row, strcmp(gc_cals[slot].sel, gc_cal) == 0 ? '*' : ' ', A_TEXT);
        scr_put(1, row, slot == sel && !osi_color ? G_ARROW_R : ' ', colour);
        scr_field(2, row, cal_label(slot), colour, SCR_W - 2);
    }
#if OSI_LAYOUT == 48
    chrome_status(sel < gc_cal_count ? cal_label(sel) : "", "");
#else
    chrome_rule(RULE2_ROW);
    scr_rows(PANEL_ROW, STAT_ROW);
    if (sel < gc_cal_count) {
        scr_textn(0, PANEL_ROW, cal_label(sel), A_TEXT, SCR_W);
        if (scr_width(cal_label(sel)) > SCR_W)
            scr_textn(0, PANEL_ROW + 1, cal_label(sel) + SCR_W, A_TEXT, SCR_W);
    }
#endif
    chrome_hints(HINT_ROW, hints_pick);
}

/* ------------------------------------------------------------------ */
/* Settings                                                            */
/* ------------------------------------------------------------------ */

static const char *const hints_setup[] = {
    ",.", "lead", "1", "calendar", "RET", "done", "", ""
};

/* Every key, as nothing else has room to name them all */
#if OSI_LAYOUT == 48
#define KEYS_ROW    6
#define KEYS_LINES  4
static const char *const keys_text[KEYS_LINES] = {
    "1-4 the four views      T 0 today",
    "U D up and down         N C a new event",
    ", . previous, next      E   edit the event",
    "RET open   R refresh    Q   quit to CONFIG",
};
#define LEAD_ROW    4
#define LEAD_COL    10
#else
#define KEYS_ROW    13
#define KEYS_LINES  9
static const char *const keys_text[KEYS_LINES] = {
    "1-4  the four views",
    "U D  up and down",
    ", .  previous, next",
    "RET  open",
    "T 0  today",
    "N C  a new event",
    "E    edit the event",
    "R    refresh",
    "Q    quit to CONFIG",
};
#define LEAD_ROW    11
#define LEAD_COL    1
#endif

void f_setup_lead(void)
{
    char value[6];

    num(value, al_lead);
    strcpy(sbuf, value);
    strcat(sbuf, al_lead == 1 ? " minute before" : " minutes before");
    scr_field(LEAD_COL, LEAD_ROW, sbuf, A_SEL, 18);
}

void f_setup(void)
{
    char hhmm[6];
    uint8_t idx;

    chrome_header("Settings", 0xFF);
    scr_rows(RULE_ROW + 1, HINT_ROW);

    /* The clock as the FujiNet tells it, which shows its POSIX timezone at
       work. The GCAL adapter rejects an IANA name and falls back to UTC
       without a word, and both this clock and the days events land on come
       from that one setting. */
    if (clk_ok) {
        date_iso(sbuf, clk_y, clk_mo, clk_d);
        strcat(sbuf, " ");
        ui_hhmm(hhmm, clk_h, clk_mi);
        strcat(sbuf, hhmm);
    } else {
        strcpy(sbuf, "(not read)");
    }
#if OSI_LAYOUT == 48
    scr_text(1, 2, "Clock", A_TEXT);
    idx = scr_text(LEAD_COL, 2, sbuf, A_TEXT);
    if (clk_get_tz(sbuf, sizeof(sbuf)) && sbuf[0])
        scr_text((uint8_t) (idx + 2), 2, sbuf, A_TEXT);
    scr_text(1, 3, "Calendar", A_TEXT);
    scr_field(LEAD_COL, 3, gc_cal[0] ? gc_cal : "All shown calendars", A_TEXT,
              SCR_W - LEAD_COL);
    scr_text(1, 4, "Remind", A_TEXT);
    chrome_rule(5);
#else
    scr_text(0, 3, "FujiNet clock", A_TEXT);
    scr_text(1, 4, sbuf, A_TEXT);
    if (clk_get_tz(sbuf, sizeof(sbuf)) && sbuf[0])
        scr_textn(1, 5, sbuf, A_TEXT, SCR_W - 1);
    scr_text(0, 7, "Calendar", A_TEXT);
    scr_textn(1, 8, gc_cal[0] ? gc_cal : "All shown calendars", A_TEXT, SCR_W - 1);
    scr_text(0, 10, "Reminders", A_TEXT);
    chrome_rule(12);
#endif
    f_setup_lead();
    for (idx = 0; idx < KEYS_LINES; ++idx)
        scr_text(1, (uint8_t) (KEYS_ROW + idx), keys_text[idx], A_TEXT);
    chrome_hints(HINT_ROW, hints_setup);
}
