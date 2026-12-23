/*
 * views.c -- the DAY and SCHEDULE views and the event detail, on 24 x 24
 * or 48 x 12 cells of the character ROM (the LISTS overlay: read from the
 * disk by ovl.c's doors, which call v_view, v_view_sel and v_detail; WEEK
 * and MONTH are grid.c's, the GRID overlay).
 *
 *   DAY       a row an event: its chip, the start (and on 48 columns the
 *             end), a ~ when it repeats, the title; on 24 columns the
 *             selection spelled out under the list
 *   SCHEDULE  the same rows under date rules
 *
 * The cursor is black on white with a 630, an arrow without one.
 */

#define VSHARE_ROWS
#define VSHARE_RANGE
#include "vshare.h"

/* The view last drawn: the detail needs it to find its event's date */
static unsigned char view_now;

/* The window's place in the list at the status row's right: "1-16/23" */
static void list_status(unsigned char first, unsigned char shown,
                        unsigned char total)
{
    tbuf[0] = '\0';
    if (total > shown) {
        cat_num(tbuf, (unsigned int) first + 1);
        strcat(tbuf, "-");
        cat_num(tbuf, (unsigned int) first + shown);
        strcat(tbuf, "/");
        cat_num(tbuf, total);
    }
    chrome_status(chrome_status_text(), tbuf);
}

/* The view's title: the period it shows */
static void period_title(unsigned char view)
{
    sbuf[0] = '\0';
    if (view == VIEW_DAY) {
        day_label(sbuf, cur_y, cur_mo, cur_d);
        strcat(sbuf, " ");
        cat_num(sbuf, cur_y);
        return;
    }
    strcpy(sbuf, "From ");
    cat_num(sbuf, cur_d);
    strcat(sbuf, " ");
    strcat(sbuf, date_mon3(cur_mo));
}

#if OSI_LAYOUT != 48
/* Under the list: the rule, then the selected event's times and its whole
   title, word-wrapped over two rows */
static void panel(unsigned char event_idx)
{
    const struct event *evt;
    static char wrapbuf[2][SCR_W + 1];
    unsigned char rows;

    chrome_rule(RULE2_ROW);
    if (event_idx >= gc_count) {
        scr_rows(PANEL_ROW, PANEL_ROW + 1);
        return;
    }
    evt = &gc_index[event_idx];
    time_range(sbuf, evt);
    if (evt->flags & EVF_RECURRING)
        strcat(sbuf, ", repeats");
    strcat(sbuf, ": ");
    strcat(sbuf, evt->title);
    rows = (unsigned char) wrap_text(sbuf, (char *) wrapbuf, 2, SCR_W, SCR_W + 1);
    scr_field(0, PANEL_ROW, rows > 0 ? wrapbuf[0] : "", A_TEXT, SCR_W);
    scr_field(0, PANEL_ROW + 1, rows > 1 ? wrapbuf[1] : "", A_TEXT, SCR_W);
}
#endif

/* ------------------------------------------------------------------ */
/* DAY                                                                 */
/* ------------------------------------------------------------------ */

static void draw_day(unsigned char sel, unsigned char first)
{
    unsigned char idx, shown;

    shown = gc_count > first ? (unsigned char) (gc_count - first) : 0;
    if (shown > LIST_ROWS)
        shown = LIST_ROWS;

    for (idx = 0; idx < LIST_ROWS; ++idx) {
        if (idx < shown)
            event_row((uint8_t) (BODY_TOP + idx), &gc_index[first + idx],
                      (uint8_t) (first + idx == sel));
        else
            blank_row((uint8_t) (BODY_TOP + idx));
    }
    if (gc_count == 0)
        scr_center(BODY_TOP + 2, "Nothing planned", A_TEXT);
#if OSI_LAYOUT != 48
    panel(sel);
#endif
    list_status(first, shown, gc_count);
}

/* ------------------------------------------------------------------ */
/* SCHEDULE                                                            */
/* ------------------------------------------------------------------ */

static void agenda_row(uint8_t row, unsigned char slot, unsigned char chosen)
{
    const struct event *evt = &gc_index[slot & AGD_IDX];

    if (slot & AGD_SEP) {
        /* The year is the anchor's, or the next once the schedule has run
           into January */
        date_rule(row, cur_y + (evt->mon < cur_mo ? 1 : 0), evt->mon, evt->day);
        return;
    }
    event_row(row, evt, chosen);
}

static void draw_agenda(unsigned char sel, unsigned char first)
{
    unsigned char idx, shown;

    shown = gc_agd_count > first ? (unsigned char) (gc_agd_count - first) : 0;
    if (shown > LIST_ROWS)
        shown = LIST_ROWS;

    for (idx = 0; idx < LIST_ROWS; ++idx) {
        if (idx < shown)
            agenda_row((uint8_t) (BODY_TOP + idx), gc_agd[first + idx],
                       (uint8_t) (first + idx == sel));
        else
            blank_row((uint8_t) (BODY_TOP + idx));
    }
    if (gc_count == 0)
        scr_center(BODY_TOP + 2, "Nothing planned", A_TEXT);
#if OSI_LAYOUT != 48
    panel(sel < gc_agd_count && !(gc_agd[sel] & AGD_SEP)
          ? (unsigned char) (gc_agd[sel] & AGD_IDX) : 0xFF);
#endif
    list_status(first, shown, gc_agd_count);
}

/* ------------------------------------------------------------------ */
/* The views                                                           */
/* ------------------------------------------------------------------ */

void v_view(unsigned char view, unsigned char sel, unsigned char first)
{
    view_now = view;
    period_title(view);
    chrome_header(sbuf, view);
    if (view == VIEW_AGENDA)
        draw_agenda(sel, first);
    else
        draw_day(sel, first);
    if (al_active)
        ui_alarm(1);
    ui_hints(view);
}

/* The selection moved inside the window: just the rows it touched */
void v_view_sel(unsigned char view, unsigned char from, unsigned char to_row,
                unsigned char first)
{
    if (view == VIEW_AGENDA) {
        agenda_row((uint8_t) (BODY_TOP + from - first), gc_agd[from], 0);
        agenda_row((uint8_t) (BODY_TOP + to_row - first), gc_agd[to_row], 1);
#if OSI_LAYOUT != 48
        panel((unsigned char) (gc_agd[to_row] & AGD_IDX));
#endif
        return;
    }
    event_row((uint8_t) (BODY_TOP + from - first), &gc_index[from], 0);
    event_row((uint8_t) (BODY_TOP + to_row - first), &gc_index[to_row], 1);
#if OSI_LAYOUT != 48
    panel(to_row);
#endif
}

/* ------------------------------------------------------------------ */
/* Event detail                                                        */
/* ------------------------------------------------------------------ */

static const char *const hints_detail[] = {
    "U/D", "scroll", ",.", "page", "E", "edit", "ESC", "back", "", ""
};

/* The event whose head is on screen, so a scroll redraws only the text */
static uint8_t       det_epoch;
static unsigned char det_ev;

/* The event's own date. The anchor is only right in DAY: in SCHEDULE an
   event carries its day and month (next year's once the schedule has run
   into January). (WEEK and MONTH open no event.) */
static void event_date(const struct event *evt, unsigned int *year,
                       unsigned char *month, unsigned char *date)
{
    *year = cur_y;
    *month = cur_mo;
    *date = cur_d;
    if (view_now == VIEW_AGENDA && evt->mon) {
        if (evt->mon < cur_mo)
            ++*year;
        *month = evt->mon;
        *date = evt->day;
    }
}

/* The head: the chip, the title, the date and times, a rule */
static void detail_head(const struct event *evt)
{
    unsigned int  year;
    unsigned char month, date;

    scr_clear();
    ++scr_epoch;
    chrome_up = 1;
    chip_put(0, 0, evt->color);
#if OSI_LAYOUT == 48
    scr_field(2, 0, evt->title, A_TEXT, SCR_W - 2);
    event_date(evt, &year, &month, &date);
    day_label(sbuf, year, month, date);
    strcat(sbuf, " ");
    cat_num(sbuf, year);
    strcat(sbuf, "  ");
    time_range(tbuf, evt);
    strcat(sbuf, tbuf);
    if (evt->flags & EVF_RECURRING)
        strcat(sbuf, "  Repeats");
    scr_field(2, 1, sbuf, A_TEXT, SCR_W - 2);
    chrome_rule(2);
#else
    {
        static char wrapbuf[2][SCR_W - 1];
        unsigned char rows = (unsigned char) wrap_text(evt->title, (char *) wrapbuf, 2,
                                                       SCR_W - 2, SCR_W - 1);

        chip_put(0, 1, evt->color);
        scr_field(2, 0, rows > 0 ? wrapbuf[0] : "", A_TEXT, SCR_W - 2);
        scr_field(2, 1, rows > 1 ? wrapbuf[1] : "", A_TEXT, SCR_W - 2);
    }
    event_date(evt, &year, &month, &date);
    day_label(sbuf, year, month, date);
    strcat(sbuf, " ");
    cat_num(sbuf, year);
    scr_field(0, 2, sbuf, A_TEXT, SCR_W);
    time_range(sbuf, evt);
    if (evt->flags & EVF_RECURRING)
        strcat(sbuf, "  Repeats");
    scr_field(0, 3, sbuf, A_TEXT, SCR_W);
    chrome_rule(4);
#endif
    chrome_hints(HINT_ROW, hints_detail);
}

/*
 * Google's event card: the head from the listing, then the description
 * the adapter sent, DET_WIN rows of it from top, with arrows at the right
 * when there is more above or below.
 */
void v_detail(unsigned char event_idx, unsigned int top)
{
    const struct event *evt = &gc_index[event_idx];
    unsigned int  idx;
    uint8_t row;

    if (det_epoch != scr_epoch || det_ev != event_idx) {
        detail_head(evt);
        det_epoch = scr_epoch;
        det_ev = event_idx;
    }

    for (idx = 0; idx < DET_WIN; ++idx) {
        row = (uint8_t) (DET_HEAD + idx);
        if (top + idx < gc_det_rows)
            scr_field(0, row, gc_det[top + idx], A_TEXT, DET_COLS);
        else
            scr_fill(0, row, DET_COLS, ' ', A_TEXT);
        scr_put(SCR_W - 1, row, ' ', A_TEXT);
    }
    if (gc_det_rows == 0)
        scr_text(0, DET_HEAD + 1, "No description", A_TEXT);
    if (top)
        scr_put(SCR_W - 1, DET_HEAD, G_ARROW_U, A_TEXT);
    if (top + DET_WIN < gc_det_rows)
        scr_put(SCR_W - 1, DET_HEAD + DET_WIN - 1, G_ARROW_D, A_TEXT);

    tbuf[0] = '\0';
    if (gc_det_rows > DET_WIN) {
        cat_num(tbuf, top + 1);
        strcat(tbuf, "-");
        cat_num(tbuf, top + DET_WIN < gc_det_rows ? top + DET_WIN : gc_det_rows);
        strcat(tbuf, "/");
        cat_num(tbuf, gc_det_rows);
        if (gc_det_trunc)
            strcat(tbuf, "+");
    }
    chrome_status("", tbuf);
}
