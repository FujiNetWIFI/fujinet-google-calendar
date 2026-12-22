/*
 * The compose / edit form: captions in 32 columns, the fields in 64 on
 * Google's grey field paper, the active one in the selection's blue with
 * the cursor a character in reverse.
 *
 * On the form's RAM page with compose.c and form.c (ZX_BANK_FORM), which
 * call everything here directly. input.c's word about CAPS LOCK comes in
 * through a door.
 */

#include <string.h>

#include "../gcal.h"
#include "platform.h"

/* Each field's row, first character and window width. The date and the
   two times share a row, as Google's form has them: "date  start to end". */
static const unsigned char frm_rows[FRM_NFIELDS] = { 5, 7, 7, 7, 9, 11, 13 };
static const unsigned char frm_col[FRM_NFIELDS] = { 16, 16, 30, 40, 16, 16, 16 };
static const unsigned char frm_w[FRM_NFIELDS] = { 48, 12, 6, 6, 48, 48, 14 };

/* The captions, by row. */
static const unsigned char cap_rows[5] = { 5, 7, 9, 11, 13 };
static const char *const cap_text[5] = {
    "Title", "When", "Where", "Notes", "Colour"
};

#define LABEL_COL       1
#define TO_COL64        36
#define A_FIELD         ATTR(ZX_BLACK, ZX_WHITE)

static const char *const hints_form[] = {
    "ENTER", "next", "CAPS+6/7", "field", "CAPS+5/8", "move",
    "CAPS+0", "delete", "", ""
};
static const char *const hints_form2[] = {
    "SYM+ENTER", "save", "BREAK", "finish", "CAPS+2", "caps lock", "", ""
};

unsigned char ui_form_width(unsigned char f)
{
    return frm_w[f];
}

void ui_caps(void)
{
    if (kbd_caps_lock())
        scr64_field(TAB_ROW, 56, " CAPS ", 6, A_CAP);
    else
        scr64_field(TAB_ROW, 56, "", 6, A_PAGE);
    chrome_rule();
}

void ui_form(unsigned char editing)
{
    unsigned char f;

    chrome_header(editing ? "Edit event" : "New event", 0xFF);
    scr64_field(TAB_ROW, 8, "A blank start makes it all day", 40, A_PAGE);
    ui_caps();
    chrome_rule();
    scr_rows_clear(HEAD_ROW, STAT_ROW, A_PAGE);

    for (f = 0; f < 5; f++)
        scr_text(cap_rows[f], LABEL_COL, cap_text[f], A_PAGE | STY_BOLD);
    scr64_field(7, TO_COL64, " to ", 4, A_PAGE);

    scr64_field(16, 16, "The date is YYYY-MM-DD, the times HH:MM", 44, A_META);
    scr64_field(17, 16, "The colour is Google's name, like Tomato", 44, A_META);
    if (editing)
        scr64_field(18, 16, "A field left alone stays as it is", 40, A_META);

    chrome_hints(HINT_ROW, hints_form);
    chrome_hints(HINT_ROW + 1, hints_form2);
}

void ui_form_row(unsigned char f, const char *win, unsigned char curx,
                 unsigned char active)
{
    unsigned char row = frm_rows[f];
    unsigned char color;

    if (active)
        blt_cur = curx;
    scr64_field(row, frm_col[f], win, frm_w[f], active ? A_SEL : A_FIELD);

    /* The colour field shows the colour it names. */
    if (f == FRM_CAT) {
        color = color_match(frm.cat, (unsigned char) strlen(frm.cat));
        if (color < GC_NCOLORS)
            scr_dot(row, (unsigned char) ((frm_col[f] + frm_w[f]) / 2 + 1), color);
        else
            scr_fill(row, (unsigned char) ((frm_col[f] + frm_w[f]) / 2 + 1), 1,
                     A_PAGE);
    }
}

void ui_form_msg(unsigned char msg)
{
    const char *s;

    switch (msg) {
    case FM_ASK:       s = " Save this event?  Y yes   N no"; break;
    case FM_NEEDTITLE: s = " A title is required";            break;
    case FM_BADDATE:   s = " The date must be YYYY-MM-DD";    break;
    case FM_BADTIME:   s = " A time must be HH:MM";           break;
    case FM_ENDALONE:  s = " An end time needs a start time"; break;
    default:
        scr_fill(STAT_ROW, 0, SCR_COLS, A_PAGE);
        return;
    }
    scr64_field(STAT_ROW, 0, s, SCR_COLS64, msg == FM_ASK ? A_SEL : A_ALARM);
}
