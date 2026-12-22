/*
 * The four calendar views and the event detail, in Google Calendar's light
 * look: a white page, events as chips in their own colour, today's date in
 * a blue circle and the "now" line in red.
 *
 *   DAY       one chip a row: the times in 64 columns, then the title --
 *             fifty columns of it, the whole of what is kept
 *   WEEK      Google's grid: a column a day, an hour a row, the all-day
 *             strip on top, each event a block of its colour as tall as
 *             its hours
 *   MONTH     six weeks of day boxes, each with its date and a bar of its
 *             first event's colour as long as the day is busy; the chosen
 *             day spelled out under the grid
 *   SCHEDULE  Google's agenda: date headings, then a round chip, the
 *             times and the title for each event
 *
 * This file is on its own RAM page (the Makefile's ZX_BANK_VIEWS). Nothing
 * it hands the fixed part's painters outlives the call, so its strings can
 * stay on the page with it.
 */

#include <string.h>

#include "../gcal.h"
#include "platform.h"

static const char *const dow_name[7] = {
    "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday",
    "Saturday"
};
static const char *const mon_name[13] = {
    "", "January", "February", "March", "April", "May", "June", "July",
    "August", "September", "October", "November", "December"
};
static const char *const dow_up[7] = {
    "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"
};

static char tbuf[24];

/* ------------------------------------------------------------------ */
/* Shared                                                              */
/* ------------------------------------------------------------------ */

static void cat_num(char *dst, unsigned int v)
{
    char n[6];

    num(n, v);
    strcat(dst, n);
}

/* "09:00-10:00", "09:00->" or "All day". */
static void time_range(char *dst, const struct event *e)
{
    if (e->flags & EVF_ALLDAY) {
        strcpy(dst, "All day");
        return;
    }
    ui_hhmm(dst, e->sh, e->sm);
    if (e->flags & EVF_OPENEND) {
        strcat(dst, "->");
        return;
    }
    dst[5] = '-';
    ui_hhmm(dst + 6, e->eh, e->em);
}

/* The window's own position, "1-17 of 23", at the status row's right. */
static void status_row(unsigned char first, unsigned char shown,
                       unsigned char total)
{
    tbuf[0] = '\0';
    if (total > shown) {
        cat_num(tbuf, (unsigned int) first + 1);
        strcat(tbuf, "-");
        cat_num(tbuf, (unsigned int) first + shown);
        strcat(tbuf, " of ");
        cat_num(tbuf, total);
    }
    chrome_status(chrome_status_text(), tbuf);
}

/* The view's title: the period it shows, as Google words it. */
static void period_title(unsigned char view)
{
    unsigned int  y;
    unsigned char mo, d, i, dow;

    sbuf[0] = '\0';
    switch (view) {
    case VIEW_DAY:
        strcpy(sbuf, dow_name[date_dow(cur_y, cur_mo, cur_d)]);
        strcat(sbuf, " ");
        cat_num(sbuf, cur_d);
        strcat(sbuf, " ");
        strcat(sbuf, mon_name[cur_mo]);
        break;

    case VIEW_WEEK:
        y = cur_y;
        mo = cur_mo;
        d = cur_d;
        dow = date_dow(y, mo, d);
        for (i = 0; i < dow; i++)
            date_subday(&y, &mo, &d);
        cat_num(sbuf, d);
        {
            unsigned int  y2 = y;
            unsigned char mo2 = mo, d2 = d;

            for (i = 0; i < 6; i++)
                date_addday(&y2, &mo2, &d2);
            if (mo2 != mo) {
                strcat(sbuf, " ");
                strcat(sbuf, date_mon3(mo));
            }
            strcat(sbuf, " - ");
            cat_num(sbuf, d2);
            strcat(sbuf, " ");
            strcat(sbuf, mo2 != mo ? date_mon3(mo2) : mon_name[mo2]);
            strcat(sbuf, " ");
            cat_num(sbuf, y2);
        }
        break;

    case VIEW_MONTH:
        strcpy(sbuf, mon_name[cur_mo]);
        strcat(sbuf, " ");
        cat_num(sbuf, cur_y);
        break;

    default:
        strcpy(sbuf, "From ");
        cat_num(sbuf, cur_d);
        strcat(sbuf, " ");
        strcat(sbuf, mon_name[cur_mo]);
        break;
    }
}

/* The selection's marks at both ends of a list row. */
static void row_ends(unsigned char row, unsigned char on)
{
    unsigned char attr = on ? A_MARK : A_PAGE;

    scr_field(row, 0, on ? ">" : "", 1, attr | STY_BOLD);
    scr_field(row, SCR_COLS - 1, on ? "<" : "", 1, attr | STY_BOLD);
}

/* ------------------------------------------------------------------ */
/* DAY                                                                 */
/* ------------------------------------------------------------------ */

#define DAY_TIME64      2
#define DAY_TITLE64     16

static void day_row(unsigned char row, unsigned char ev, unsigned char on)
{
    const struct event *e = &gc_index[ev];
    unsigned char chip = CHIP_ATTR(e->color);

    time_range(tbuf, e);
    strcat(tbuf, "  ");
    scr64_field(row, DAY_TIME64, tbuf, DAY_TITLE64 - DAY_TIME64, chip);
    scr64_field(row, DAY_TITLE64, e->title, SCR_COLS64 - 2 - DAY_TITLE64 - 2,
                chip);
    scr64_field(row, SCR_COLS64 - 4,
                (e->flags & EVF_RECURRING) ? " ~" : "", 2, chip);
    row_ends(row, on);
}

static void draw_day(unsigned char sel, unsigned char first)
{
    unsigned char i, ev, shown, row;
    unsigned char today = clk_is_today(cur_y, cur_mo, cur_d);

    /* The head: the weekday small, the date in bold, in Google's blue circle
       when it is today. */
    scr_fill(HEAD_ROW, 0, SCR_COLS, A_PAGE);
    scr64_field(HEAD_ROW, 2, dow_up[date_dow(cur_y, cur_mo, cur_d)], 4, A_META);
    num2(tbuf, cur_d);
    scr_field(HEAD_ROW, 3, tbuf, 2, (today ? A_TODAY : A_PAGE) | STY_BOLD);

    shown = (gc_count > first) ? (unsigned char) (gc_count - first) : 0;
    if (shown > LIST_ROWS)
        shown = LIST_ROWS;

    for (i = 0; i < LIST_ROWS; i++) {
        row = (unsigned char) (BODY_TOP + i);
        if (i >= shown) {
            scr_fill(row, 0, SCR_COLS, A_PAGE);
            continue;
        }
        ev = (unsigned char) (first + i);
        day_row(row, ev, (unsigned char) (ev == sel));
    }
    if (gc_count == 0)
        scr64_center(BODY_TOP + 3, "Nothing planned for this day", A_META);

    status_row(first, shown, gc_count);
}

/* ------------------------------------------------------------------ */
/* SCHEDULE                                                            */
/* ------------------------------------------------------------------ */

#define AGD_TIME64      6
#define AGD_TITLE64     20

static void agenda_row(unsigned char row, unsigned char slot, unsigned char on)
{
    unsigned char ev = (unsigned char) (slot & AGD_IDX);
    const struct event *e = &gc_index[ev];
    unsigned int  y;
    unsigned char today;

    if (slot & AGD_SEP) {
        /* The date heading: the day of the month in bold, in the blue circle
           on today, then the weekday and the month. The year is the
           anchor's, or the next when the schedule has run into January. */
        y = cur_y + (e->mon < cur_mo ? 1 : 0);
        today = clk_is_today(y, e->mon, e->day);
        scr_fill(row, 0, SCR_COLS, A_PAGE);
        num2(tbuf, e->day);
        if (tbuf[0] == '0')
            tbuf[0] = ' ';
        scr_field(row, 1, tbuf, 2, (today ? A_TODAY : A_PAGE) | STY_BOLD);
        strcpy(tbuf, dow_up[date_dow(y, e->mon, e->day)]);
        strcat(tbuf, ", ");
        strcat(tbuf, date_mon3(e->mon));
        scr64_field(row, 8, tbuf, 12, A_META);
        return;
    }

    scr_fill(row, 0, 2, A_PAGE);
    scr_dot(row, 2, e->color);
    time_range(tbuf, e);
    scr64_field(row, AGD_TIME64, tbuf, AGD_TITLE64 - AGD_TIME64,
                on ? A_SEL : A_PAGE);
    scr64_field(row, AGD_TITLE64, e->title, SCR_COLS64 - 2 - AGD_TITLE64,
                on ? A_SEL : A_PAGE);
    row_ends(row, on);
}

static void draw_agenda(unsigned char sel, unsigned char first)
{
    unsigned char i, shown, row;

    scr_fill(HEAD_ROW, 0, SCR_COLS, A_PAGE);

    shown = (gc_agd_count > first) ? (unsigned char) (gc_agd_count - first) : 0;
    if (shown > LIST_ROWS)
        shown = LIST_ROWS;

    for (i = 0; i < LIST_ROWS; i++) {
        row = (unsigned char) (BODY_TOP + i);
        if (i >= shown) {
            scr_fill(row, 0, SCR_COLS, A_PAGE);
            continue;
        }
        agenda_row(row, gc_agd[first + i], (unsigned char) (first + i == sel));
    }
    if (gc_count == 0)
        scr64_center(BODY_TOP + 3, "Nothing planned", A_META);

    status_row(first, shown, gc_agd_count);
}

/* ------------------------------------------------------------------ */
/* WEEK                                                                */
/* ------------------------------------------------------------------ */

#define WK_GUTTER       4               /* cells of hour labels */
#define WK_COLW         4               /* cells a day */
#define WK_ALLDAY       BODY_TOP        /* the all-day strip */
#define WK_TOP          (BODY_TOP + 1)  /* the first hour's row */
#define WK_HOURS        (BODY_BOT - WK_TOP + 1)     /* 16 */
#define WK_PAPER        (ATTR(ZX_CYAN, ZX_WHITE) | BRIGHT)

static unsigned char wk_first;          /* the hour on the top row */
static unsigned char wk_used[7][WK_HOURS];

/* The hours shown: sixteen of them, from 07:00 unless an event starts
   earlier or ends later. */
static void week_hours(void)
{
    unsigned char i, lo = 24, hi = 0, end;
    const struct event *e;

    for (i = 0; i < gc_count; i++) {
        e = &gc_index[i];
        if (e->flags & EVF_ALLDAY)
            continue;
        if (e->sh < lo)
            lo = e->sh;
        end = (unsigned char) (e->eh + (e->em ? 1 : 0));
        if ((e->flags & EVF_OPENEND) || end > 24)
            end = 24;
        if (end > hi)
            hi = end;
    }

    wk_first = 7;
    if (lo < wk_first)
        wk_first = lo;
    else if (hi > wk_first + WK_HOURS)
        wk_first = (unsigned char) ((hi - WK_HOURS < lo) ? hi - WK_HOURS : lo);
    if (wk_first > 24 - WK_HOURS)
        wk_first = 24 - WK_HOURS;
}

static unsigned char week_col(unsigned char day)
{
    return (unsigned char) (WK_GUTTER + day * WK_COLW);
}

/* Column heads: "SUN 20", the date in the blue circle on today, the whole
   head in the selection's blue on the chosen day. */
static void week_head(unsigned char day, unsigned char sel)
{
    unsigned int  y = cur_y;
    unsigned char mo = cur_mo, d = cur_d, i;
    unsigned char col = week_col(day);
    unsigned char on = (unsigned char) (day == sel);

    for (i = date_dow(y, mo, d); i; i--)
        date_subday(&y, &mo, &d);
    for (i = 0; i < day; i++)
        date_addday(&y, &mo, &d);

    scr64_field(HEAD_ROW, (unsigned char) (col * 2), dow_up[day], 4,
                on ? A_SEL : A_META);
    num2(tbuf, d);
    scr64_field(HEAD_ROW, (unsigned char) (col * 2 + 4), tbuf, 2,
                clk_is_today(y, mo, d) ? A_TODAY : (on ? A_SEL : A_PAGE));
    scr_fill(HEAD_ROW, (unsigned char) (col + 3), 1, on ? A_SEL : A_PAGE);
}

/* An event's block: from its start hour's row to its end's, its title in
   the first row and its start under it, on the left of the day's column --
   or its right half, when another event already holds the left. */
static void week_block(const struct event *e)
{
    unsigned char top, bot, r, col, w, chip, half = 0;
    char t[8];

    if (e->sh >= wk_first + WK_HOURS)
        return;
    top = (unsigned char) (e->sh < wk_first ? 0 : e->sh - wk_first);
    bot = (unsigned char) (e->eh + (e->em ? 1 : 0));
    if ((e->flags & EVF_OPENEND) || bot > 24)
        bot = 24;
    bot = (unsigned char) (bot <= wk_first ? 1 : bot - wk_first);
    if (bot > WK_HOURS)
        bot = WK_HOURS;
    if (bot <= top)
        bot = (unsigned char) (top + 1);

    for (r = top; r < bot; r++)
        if (wk_used[e->day][r])
            half = 1;

    col = week_col(e->day);
    w = WK_COLW;
    if (half) {
        col += 2;
        w = 2;
    }
    chip = CHIP_ATTR(e->color);
    for (r = top; r < bot; r++) {
        scr_fill((unsigned char) (WK_TOP + r), col, w, chip);
        wk_used[e->day][r] = 1;
    }
    scr64_field((unsigned char) (WK_TOP + top), (unsigned char) (col * 2),
                e->title, (unsigned char) (w * 2), chip);
    if (bot - top > 1) {
        ui_hhmm(t, e->sh, e->sm);
        scr64_field((unsigned char) (WK_TOP + top + 1), (unsigned char) (col * 2),
                    t, (unsigned char) (w * 2), chip);
    }
}

/* Google's red line across today's column at this minute, where nothing
   covers the page. */
static void week_now(void)
{
    unsigned char today, r, line, col;

    if (!clk_ok || clk_h < wk_first || clk_h >= wk_first + WK_HOURS)
        return;
    today = date_dow(clk_y, clk_mo, clk_d);
    {
        unsigned int  y = cur_y;
        unsigned char mo = cur_mo, d = cur_d, i;

        for (i = date_dow(y, mo, d); i; i--)
            date_subday(&y, &mo, &d);
        for (i = 0; i < today; i++)
            date_addday(&y, &mo, &d);
        if (!clk_is_today(y, mo, d))
            return;
    }
    r = (unsigned char) (clk_h - wk_first);
    if (wk_used[today][r])
        return;
    line = (unsigned char) ((clk_mi * 8) / 60);
    col = week_col(today);
    /* The cells turn red, so their dotted hour rule would too: it goes. */
    scr_attr((unsigned char) (WK_TOP + r), col, WK_COLW, A_ALERT);
    scr_hline((unsigned char) (WK_TOP + r), col, WK_COLW, 0, 0);
    scr_hline((unsigned char) (WK_TOP + r), col, WK_COLW, line, 0xFF);
    scr_vtick((unsigned char) (WK_TOP + r), col,
              (unsigned char) (line ? line - 1 : 0),
              (unsigned char) (line < 7 ? line + 1 : 7), 1);
}

/* The chosen day spelled out on the status row. */
static void week_status(unsigned char sel)
{
    unsigned char i, n = 0;

    for (i = 0; i < gc_count; i++)
        if (gc_index[i].day == sel)
            n++;
    strcpy(tbuf, dow_name[sel]);
    strcat(tbuf, ": ");
    if (n == 0) {
        strcat(tbuf, "nothing planned");
    } else {
        cat_num(tbuf, n);
        strcat(tbuf, n == 1 ? " event" : " events");
    }
    chrome_status(tbuf, gc_trunc ? "and more" : "");
}

static void draw_week(unsigned char sel)
{
    unsigned char day, r, i, col;
    char t[8];
    const struct event *e;

    week_hours();
    memset(wk_used, 0, sizeof(wk_used));

    scr_fill(HEAD_ROW, 0, SCR_COLS, A_PAGE);
    for (day = 0; day < 7; day++)
        week_head(day, sel);

    /* The grid: hour labels in the gutter, a dotted rule along each hour,
       a line down each day's left edge. */
    scr_fill(WK_ALLDAY, 0, SCR_COLS, WK_PAPER);
    scr64_field(WK_ALLDAY, 0, "all day", 8, A_META);
    for (r = 0; r < WK_HOURS; r++) {
        scr_fill((unsigned char) (WK_TOP + r), 0, SCR_COLS, WK_PAPER);
        ui_hhmm(t, (unsigned char) (wk_first + r), 0);
        scr64_field((unsigned char) (WK_TOP + r), 1, t, 7, A_META);
        scr_hline((unsigned char) (WK_TOP + r), WK_GUTTER, SCR_COLS - WK_GUTTER,
                  0, 0x88);
    }
    for (day = 0; day < 7; day++) {
        col = week_col(day);
        for (r = 0; r <= WK_HOURS; r++)
            scr_vtick((unsigned char) (WK_ALLDAY + r), col, 0, 7, 2);
    }

    /* All-day events into the strip, the first of each day; then the
       timed ones as blocks. */
    for (i = 0; i < gc_count; i++) {
        e = &gc_index[i];
        if (!(e->flags & EVF_ALLDAY) || e->day > 6)
            continue;
        col = week_col(e->day);
        scr64_field(WK_ALLDAY, (unsigned char) (col * 2), e->title, WK_COLW * 2,
                    CHIP_ATTR(e->color));
    }
    for (i = 0; i < gc_count; i++) {
        e = &gc_index[i];
        if (!(e->flags & EVF_ALLDAY) && e->day <= 6)
            week_block(e);
    }
    week_now();
    week_status(sel);
}

/* ------------------------------------------------------------------ */
/* MONTH                                                               */
/* ------------------------------------------------------------------ */

#define MO_LEFT         2
#define MO_COLW         4
#define MO_TOP          BODY_TOP
#define MO_PITCH        2
#define MO_PAPER        (ATTR(ZX_BLUE, ZX_WHITE) | BRIGHT)

/* What the month on screen was drawn with, for a cursor move to patch. */
static unsigned char mo_epoch;
static unsigned int  mo_y;
static unsigned char mo_mo, mo_d, mo_lead, mo_bot, mo_today;

/* One day's box: its date, in the blue circle on today, and a bar of its
   first event's colour, a cell for each event up to four, with the count in
   it; the whole box in the selection's blue when it is the cursor's. */
static void month_box(unsigned char d)
{
    unsigned char idx = (unsigned char) (mo_lead + d - 1);
    unsigned char row = (unsigned char) (MO_TOP + (idx / 7) * MO_PITCH);
    unsigned char col = (unsigned char) (MO_LEFT + (idx % 7) * MO_COLW);
    unsigned char on = (unsigned char) (d == cur_d);
    unsigned char n, w;
    char t[4];

    scr_attr(row, col, MO_COLW, on ? A_SEL : MO_PAPER);
    scr_attr((unsigned char) (row + 1), col, MO_COLW, on ? A_SEL : MO_PAPER);
    num2(t, d);
    if (t[0] == '0')
        t[0] = ' ';
    scr64_field(row, (unsigned char) (col * 2 + 2), t, 2,
                d == mo_today ? A_TODAY : (on ? A_SEL : MO_PAPER));

    n = gc_daycnt[d];
    if (n) {
        w = (unsigned char) (n > MO_COLW ? MO_COLW : n);
        t[0] = ' ';
        num(t + 1, n > 99 ? 99 : n);
        scr64_field((unsigned char) (row + 1), (unsigned char) (col * 2), t,
                    (unsigned char) (w * 2), CHIP_ATTR(gc_daycol[d]));
    }
}

/* The chosen day, under the grid. */
static void month_summary(void)
{
    unsigned char n;

    strcpy(sbuf, dow_name[date_dow(cur_y, cur_mo, cur_d)]);
    strcat(sbuf, " ");
    cat_num(sbuf, cur_d);
    strcat(sbuf, " ");
    strcat(sbuf, mon_name[cur_mo]);
    scr_field((unsigned char) (mo_bot + 1), MO_LEFT, sbuf, SCR_COLS - MO_LEFT,
              A_PAGE | STY_BOLD);
    n = gc_daycnt[cur_d];
    if (n == 0) {
        strcpy(tbuf, "Nothing planned");
        scr_fill((unsigned char) (mo_bot + 2), MO_LEFT, 1, A_PAGE);
    } else {
        tbuf[0] = '\0';
        cat_num(tbuf, n);
        strcat(tbuf, n == 1 ? " event - ENTER to see it"
                            : " events - ENTER to see them");
        scr_dot((unsigned char) (mo_bot + 2), MO_LEFT, gc_daycol[cur_d]);
    }
    scr64_field((unsigned char) (mo_bot + 2), (MO_LEFT + 1) * 2 + 2, tbuf, 50,
                A_META);
}

/* The cursor moved inside the month on screen: two boxes and the summary.
   0 when the screen is not that month any more. */
static unsigned char month_patch(void)
{
    if (mo_epoch != scr_epoch || mo_y != cur_y || mo_mo != cur_mo ||
        mo_d == cur_d)
        return 0;
    month_box(mo_d);
    month_box(cur_d);
    mo_d = cur_d;
    month_summary();
    return 1;
}

static void draw_month(void)
{
    unsigned char dim, d, wk, wd, weeks, row, col;

    scr_fill(HEAD_ROW, 0, SCR_COLS, A_PAGE);
    for (wd = 0; wd < 7; wd++)
        scr64_field(HEAD_ROW, (unsigned char) ((MO_LEFT + wd * MO_COLW) * 2),
                    dow_up[wd], 4, A_META);

    mo_lead = date_dow(cur_y, cur_mo, 1);
    dim = date_dim(cur_y, cur_mo);
    weeks = (unsigned char) ((mo_lead + dim + 6) / 7);
    mo_bot = (unsigned char) (MO_TOP + weeks * MO_PITCH);
    mo_today = (unsigned char) ((clk_ok && clk_y == cur_y && clk_mo == cur_mo)
                                ? clk_d : 0);

    scr_rows_clear(MO_TOP, BODY_BOT, A_PAGE);
    for (row = MO_TOP; row < mo_bot; row++) {
        scr_attr(row, MO_LEFT, 7 * MO_COLW, MO_PAPER);
        scr_vtick(row, MO_LEFT + 7 * MO_COLW, 0, 7, 1);
    }

    /* The grid: a rule along each week's top and the grid's foot, a line
       down each box's left. */
    for (wk = 0; wk <= weeks; wk++)
        scr_hline((unsigned char) (MO_TOP + wk * MO_PITCH), MO_LEFT,
                  7 * MO_COLW, 0, 0xFF);
    scr_attr(mo_bot, MO_LEFT, 7 * MO_COLW + 1, MO_PAPER);
    for (row = MO_TOP; row < mo_bot; row++)
        for (col = MO_LEFT; col < MO_LEFT + 7 * MO_COLW; col += MO_COLW)
            scr_vtick(row, col, 0, 7, 1);

    for (d = 1; d <= dim; d++)
        month_box(d);
    month_summary();

    chrome_status(gc_ecode ? chrome_status_text() : "",
                  gc_trunc ? "more than fit" : "");

    mo_y = cur_y;
    mo_mo = cur_mo;
    mo_d = cur_d;
    mo_epoch = scr_epoch;
}

/* ------------------------------------------------------------------ */
/* The views                                                           */
/* ------------------------------------------------------------------ */

/* The view last drawn: the detail needs it to find its event's date. */
static unsigned char view_now;

void ui_view(unsigned char view, unsigned char sel, unsigned char first)
{
    view_now = view;
    if (view == VIEW_MONTH && month_patch())
        return;
    period_title(view);
    chrome_header(sbuf, view);

    switch (view) {
    case VIEW_WEEK:   draw_week(sel);           break;
    case VIEW_MONTH:  draw_month();             break;
    case VIEW_AGENDA: draw_agenda(sel, first);  break;
    default:          draw_day(sel, first);     break;
    }
    if (al_active)
        ui_alarm(1);
    ui_hints(view);
}

/* The selection moved inside the window: just the two rows it touched. */
void ui_view_sel(unsigned char view, unsigned char from, unsigned char to,
                 unsigned char first)
{
    switch (view) {
    case VIEW_WEEK:
        week_head(from, to);
        week_head(to, to);
        week_status(to);
        return;
    case VIEW_AGENDA:
        agenda_row((unsigned char) (BODY_TOP + from - first), gc_agd[from], 0);
        agenda_row((unsigned char) (BODY_TOP + to - first), gc_agd[to], 1);
        return;
    case VIEW_DAY:
        day_row((unsigned char) (BODY_TOP + from - first), from, 0);
        day_row((unsigned char) (BODY_TOP + to - first), to, 1);
        return;
    }
}

/* ------------------------------------------------------------------ */
/* Event detail                                                        */
/* ------------------------------------------------------------------ */

#define DET_TOP         BODY_TOP
#define DET_TEXT64      2

static const char *const hints_detail[] = {
    "6/7", "scroll", "5/8", "page", "E", "edit", "ENTER", "back", "", ""
};
static const char *const hints_none[] = { "", "" };

/* A 2x2 square of the event's colour with its corners rounded: the chip's
   ink is white, or black on the light colours, so the corner pixels are
   lit only where the ink is the page's white. */
static const unsigned char sq_tl[8] = { 0xC0, 0x80, 0, 0, 0, 0, 0, 0 };
static const unsigned char sq_tr[8] = { 0x03, 0x01, 0, 0, 0, 0, 0, 0 };
static const unsigned char sq_bl[8] = { 0, 0, 0, 0, 0, 0, 0x80, 0xC0 };
static const unsigned char sq_br[8] = { 0, 0, 0, 0, 0, 0, 0x01, 0x03 };

static void detail_chip(unsigned char chip)
{
    unsigned char dark = (unsigned char) ((chip & 7) == ZX_BLACK);

    scr_picture(HDR_ROW, 0, 1, 1, sq_tl, &chip);
    scr_picture(HDR_ROW, 1, 1, 1, sq_tr, &chip);
    scr_picture(HDR_ROW + 1, 0, 1, 1, sq_bl, &chip);
    scr_picture(HDR_ROW + 1, 1, 1, 1, sq_br, &chip);
    if (dark) {
        /* Black ink on a light chip: no corners rather than black ones. */
        scr_fill(HDR_ROW, 0, 2, chip);
        scr_fill(HDR_ROW + 1, 0, 2, chip);
    }
}

/*
 * Google's event card: a square of the event's colour, the title large
 * beside it, the date and times under that, then the description. The
 * head comes from the listing, so it is there before a byte of the reply.
 */
void ui_detail(unsigned char ev, unsigned int top)
{
    const struct event *e = &gc_index[ev];
    unsigned int  i, y;
    unsigned char rows, mo, d, chip = CHIP_ATTR(e->color);
    static char wrapbuf[2][SCR_COLS + 1];

    scr_epoch++;
    scr_rows_clear(HDR_ROW, HEAD_ROW, A_PAGE);
    detail_chip(chip);
    rows = (unsigned char) wrap_text(e->title, (char *) wrapbuf, 2,
                                     SCR_COLS - 3, SCR_COLS + 1);
    for (i = 0; i < 2; i++)
        scr_field((unsigned char) (HDR_ROW + i), 3,
                  (i < rows) ? (const char *) wrapbuf[i] : "", SCR_COLS - 3,
                  A_PAGE | STY_BOLD);

    /* The event's own date. The anchor is only right in DAY: in SCHEDULE
       an event carries its day and month (next year's when the schedule has
       run into January), in WEEK its day of the week. */
    y = cur_y;
    mo = cur_mo;
    d = cur_d;
    if (view_now == VIEW_AGENDA && e->mon) {
        if (e->mon < cur_mo)
            y++;
        mo = e->mon;
        d = e->day;
    } else if (view_now == VIEW_WEEK) {
        for (i = date_dow(y, mo, d); i; i--)
            date_subday(&y, &mo, &d);
        for (i = e->day; i; i--)
            date_addday(&y, &mo, &d);
    }
    strcpy(sbuf, dow_name[date_dow(y, mo, d)]);
    strcat(sbuf, ", ");
    cat_num(sbuf, d);
    strcat(sbuf, " ");
    strcat(sbuf, mon_name[mo]);
    strcat(sbuf, "   ");
    time_range(tbuf, e);
    strcat(sbuf, tbuf);
    if (e->flags & EVF_RECURRING)
        strcat(sbuf, "   Repeats");
    scr64_field(TAB_ROW, 6, sbuf, SCR_COLS64 - 6, A_PAGE);
    scr_hline(TAB_ROW, 2, SCR_COLS - 2, 7, 0xFF);

    for (i = 0; i < DET_WIN; i++) {
        if (top + i < gc_det_rows)
            scr64_field((unsigned char) (DET_TOP + i), DET_TEXT64,
                        gc_det[top + i], SCR_COLS64 - DET_TEXT64, A_PAGE);
        else
            scr_fill((unsigned char) (DET_TOP + i), 0, SCR_COLS, A_PAGE);
    }
    if (gc_det_rows == 0)
        scr64_field(DET_TOP + 1, DET_TEXT64, "No description", 20, A_META);

    tbuf[0] = '\0';
    if (gc_det_rows > DET_WIN) {
        strcpy(tbuf, "Lines ");
        cat_num(tbuf, top + 1);
        strcat(tbuf, "-");
        cat_num(tbuf, top + DET_WIN < gc_det_rows ? top + DET_WIN : gc_det_rows);
        strcat(tbuf, " of ");
        cat_num(tbuf, gc_det_rows);
        if (gc_det_trunc)
            strcat(tbuf, "+");
    }
    chrome_status("", tbuf);
    chrome_hints(HINT_ROW, hints_detail);
    chrome_hints(HINT_ROW + 1, hints_none);
}
