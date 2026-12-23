/*
 * grid.c -- the WEEK and MONTH views (the GRID overlay, read from the disk
 * by ovl.c's doors, which call g_view and g_view_sel; switching to one of
 * these views waits on the network anyway).
 *
 *   WEEK   a row a day with its events' chips (on 48 columns its first
 *          events themselves); on 24 columns the chosen day's events
 *          under the week
 *   MONTH  six weeks of dates, each with a bar as long as the day is busy
 *          in its first event's colour; the chosen day on the status row
 */

#if OSI_LAYOUT != 48
#define VSHARE_ROWS             /* the chosen day's events under the week */
#endif
#include "vshare.h"

static const char *const mon_name[13] = {
    "", "January", "February", "March", "April", "May", "June", "July",
    "August", "September", "October", "November", "December"
};

/* The anchor's week's Sunday, then day days on */
static void week_day(unsigned char day, unsigned int *year, unsigned char *month,
                     unsigned char *date)
{
    unsigned char idx;

    *year = cur_y;
    *month = cur_mo;
    *date = cur_d;
    for (idx = date_dow(*year, *month, *date); idx; --idx)
        date_subday(year, month, date);
    for (idx = 0; idx < day; ++idx)
        date_addday(year, month, date);
}

/* The view's title: the period it shows */
static void period_title(unsigned char view)
{
    unsigned int  year, year2;
    unsigned char month, date, month2, date2;

    sbuf[0] = '\0';
    if (view == VIEW_MONTH) {
        strcpy(sbuf, mon_name[cur_mo]);
        strcat(sbuf, " ");
        cat_num(sbuf, cur_y);
        return;
    }
    week_day(0, &year, &month, &date);
    week_day(6, &year2, &month2, &date2);
    cat_num(sbuf, date);
    if (month2 != month) {
        strcat(sbuf, " ");
        strcat(sbuf, date_mon3(month));
    }
    strcat(sbuf, "-");
    cat_num(sbuf, date2);
    strcat(sbuf, " ");
    strcat(sbuf, date_mon3(month2));
    if (month2 == month) {
        strcat(sbuf, " ");
        cat_num(sbuf, year2);
    }
}

/* ------------------------------------------------------------------ */
/* WEEK                                                                */
/* ------------------------------------------------------------------ */

static unsigned char day_events(unsigned char day)
{
    unsigned char idx, count = 0;

    for (idx = 0; idx < gc_count; ++idx)
        if (gc_index[idx].day == day)
            ++count;
    return count;
}

/* One day's row: the cursor, "Sun 20" (a * on today), then its events */
static void week_row(unsigned char day, unsigned char sel)
{
    uint8_t row = (uint8_t) (BODY_TOP + day);
    uint8_t chosen = (uint8_t) (day == sel);
    uint8_t col, shown = 0;
    unsigned int  year;
    unsigned char month, date, idx, count;
    const struct event *evt;

    week_day(day, &year, &month, &date);
    blank_row(row);
    caret(1, row, chosen);
    strcpy(tbuf, date_dow3(day));
    strcat(tbuf, " ");
    if (date < 10)
        strcat(tbuf, " ");
    cat_num(tbuf, date);
    scr_text(2, row, tbuf, chosen ? A_SEL : A_TEXT);
    if (clk_is_today(year, month, date))
        scr_put(8, row, '*', A_TEXT);

    count = day_events(day);
#if OSI_LAYOUT == 48
    col = WK_EVCOL;
    for (idx = 0; idx < gc_count; ++idx) {
        evt = &gc_index[idx];
        if (evt->day != day)
            continue;
        /* Two fit; a third and more are counted after the first */
        if (shown == 1 && count > 2) {
            tbuf[0] = '+';
            num(tbuf + 1, (unsigned int) (count - shown));
            strcat(tbuf, " more");
            scr_text(col, row, tbuf, A_TEXT);
            break;
        }
        chip_put(col, row, evt->color);
        if (evt->flags & EVF_ALLDAY)
            strcpy(tbuf, "all  ");
        else
            ui_hhmm(tbuf, evt->sh, evt->sm);
        scr_text((uint8_t) (col + 1), row, tbuf, A_TEXT);
        scr_textn((uint8_t) (col + 7), row, evt->title, A_TEXT, WK_EVW - 8);
        col = (uint8_t) (col + WK_EVW);
        if (++shown == 2)
            break;
    }
#else
    col = WK_CHIPCOL;
    for (idx = 0; idx < gc_count; ++idx) {
        evt = &gc_index[idx];
        if (evt->day != day)
            continue;
        if (shown == WK_CHIPS - 1 && count > WK_CHIPS) {
            scr_put(col, row, '+', A_TEXT);
            break;
        }
        chip_put(col++, row, evt->color);
        if (++shown == WK_CHIPS)
            break;
    }
#endif
}

#if OSI_LAYOUT != 48
/* The chosen day's name in the rule, its events under it */
static void week_panel(unsigned char sel)
{
    unsigned int  year;
    unsigned char month, date, idx, row = WK_EVTOP, shown = 0;
    unsigned char count = day_events(sel);
    const struct event *evt;

    week_day(sel, &year, &month, &date);
    date_rule(WK_RULE, year, month, date);
    for (idx = 0; idx < gc_count && row <= BODY_BOT; ++idx) {
        evt = &gc_index[idx];
        if (evt->day != sel)
            continue;
        /* The last row counts what does not fit */
        if (row == BODY_BOT && count > WK_EVROWS) {
            strcpy(tbuf, "  and ");
            cat_num(tbuf, (unsigned int) (count - shown));
            strcat(tbuf, " more");
            scr_field(0, row++, tbuf, A_TEXT, SCR_W);
            break;
        }
        event_row(row++, evt, 0);
        ++shown;
    }
    if (row == WK_EVTOP)
        scr_field(0, row++, "  Nothing planned", A_TEXT, SCR_W);
    while (row <= BODY_BOT)
        blank_row(row++);
}
#endif

/* The chosen day on the status row */
static void week_status(unsigned char sel)
{
    unsigned char count = day_events(sel);

    strcpy(tbuf, date_dow3(sel));
    strcat(tbuf, ": ");
    if (count == 0) {
        strcat(tbuf, "nothing");
    } else {
        cat_num(tbuf, count);
        strcat(tbuf, count == 1 ? " event" : " events");
    }
    chrome_status(tbuf, gc_trunc ? "more" : "");
}

static void draw_week(unsigned char sel)
{
    unsigned char day;

    for (day = 0; day < 7; ++day)
        week_row(day, sel);
#if OSI_LAYOUT == 48
    chrome_rule(BODY_TOP + 7);
#else
    week_panel(sel);
    scr_rows(RULE2_ROW, PANEL_ROW + 1);
#endif
    week_status(sel);
}

/* ------------------------------------------------------------------ */
/* MONTH                                                               */
/* ------------------------------------------------------------------ */

/* What the month on screen was drawn with, for a cursor move to patch */
static uint8_t       mo_epoch;
static unsigned int  mo_y;
static unsigned char mo_mo, mo_d, mo_lead, mo_today;

/* One day: the cursor, the date (a * on today), and under the date (on 48
   columns after the date) a bar of its first event's colour, a cell for
   each event up to three */
static void month_day(unsigned char date)
{
    unsigned char slot = (unsigned char) (mo_lead + date - 1);
    unsigned char week = 0, wday = slot, count, bar;
    uint8_t row, col, chosen = (uint8_t) (date == cur_d);
    char digits[4];

    while (wday >= 7) {
        wday -= 7;
        ++week;
    }
    row = (uint8_t) (MO_TOP + week * MO_PITCH);
    col = (uint8_t) (MO_LEFT + wday * MO_COLW);

    if (chosen && !osi_color)
        scr_put(col, row, G_ARROW_R, A_TEXT);
    else
        scr_put(col, row, date == mo_today ? '*' : ' ', chosen ? A_SEL : A_TEXT);
    num2(digits, date);
    if (digits[0] == '0')
        digits[0] = ' ';
    scr_text((uint8_t) (col + 1), row, digits, chosen ? A_SEL : A_TEXT);

    count = gc_daycnt[date];
    bar = count > 3 ? 3 : count;
#if OSI_LAYOUT == 48
    scr_fill((uint8_t) (col + 3), row, 3, ' ', A_TEXT);
    if (bar)
        scr_fill((uint8_t) (col + 3), row, bar, G_LOWER, chip_hue(gc_daycol[date]));
#else
    scr_fill(col, (uint8_t) (row + 1), 3, ' ', A_TEXT);
    if (bar)
        scr_fill(col, (uint8_t) (row + 1), bar, G_UPPER, chip_hue(gc_daycol[date]));
#endif
}

/* The chosen day on the status row */
static void month_status(void)
{
    unsigned char count = gc_daycnt[cur_d];

    day_label(tbuf, cur_y, cur_mo, cur_d);
    strcat(tbuf, ": ");
    if (count == 0) {
        strcat(tbuf, "nothing");
    } else {
        cat_num(tbuf, count);
        strcat(tbuf, count == 1 ? " event" : " events");
    }
    chrome_status(gc_ecode ? chrome_status_text() : tbuf, gc_trunc ? "more" : "");
}

/* The cursor moved inside the month on screen: two days and the status.
   0 when the screen is not that month any more. */
static unsigned char month_patch(void)
{
    if (mo_epoch != scr_epoch || mo_y != cur_y || mo_mo != cur_mo || mo_d == cur_d)
        return 0;
    month_day(mo_d);
    month_day(cur_d);
    mo_d = cur_d;
    month_status();
    return 1;
}

static void draw_month(void)
{
    unsigned char dim, date, wday;

    /* The weekdays over the columns, in place of the rule */
    scr_fill(0, RULE_ROW, SCR_W, ' ', A_TEXT);
    for (wday = 0; wday < 7; ++wday)
#if OSI_LAYOUT == 48
        scr_text((uint8_t) (MO_LEFT + 1 + wday * MO_COLW), RULE_ROW, date_dow3(wday), A_TEXT);
#else
        scr_put((uint8_t) (MO_LEFT + 2 + wday * MO_COLW), RULE_ROW, "SMTWTFS"[wday], A_TEXT);
#endif

    mo_lead = date_dow(cur_y, cur_mo, 1);
    dim = date_dim(cur_y, cur_mo);
    mo_today = (unsigned char) ((clk_ok && clk_y == cur_y && clk_mo == cur_mo)
                                ? clk_d : 0);

#if OSI_LAYOUT == 48
    scr_rows(BODY_TOP, BODY_BOT);
    chrome_rule(BODY_TOP + 6);
#else
    scr_rows(BODY_TOP, PANEL_ROW + 1);
#endif
    for (date = 1; date <= dim; ++date)
        month_day(date);
    month_status();

    mo_y = cur_y;
    mo_mo = cur_mo;
    mo_d = cur_d;
    mo_epoch = scr_epoch;
}

/* ------------------------------------------------------------------ */
/* The views                                                           */
/* ------------------------------------------------------------------ */

void g_view(unsigned char view, unsigned char sel, unsigned char first)
{
    (void) first;
    if (view == VIEW_MONTH && month_patch())
        return;
    period_title(view);
    chrome_header(sbuf, view);
    if (view == VIEW_MONTH)
        draw_month();
    else
        draw_week(sel);
    if (al_active)
        ui_alarm(1);
    ui_hints(view);
}

/* The selection moved to another day of the week: just its rows */
void g_view_sel(unsigned char view, unsigned char from, unsigned char to_row,
                unsigned char first)
{
    (void) first;
    if (view != VIEW_WEEK)
        return;
    week_row(from, to_row);
    week_row(to_row, to_row);
#if OSI_LAYOUT != 48
    week_panel(to_row);
#endif
    week_status(to_row);
}
