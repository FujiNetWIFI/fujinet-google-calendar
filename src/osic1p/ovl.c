/*
 * ovl.c -- the doors into the two overlays.
 *
 * The program is bigger than the Challenger's 31K, so three parts of it
 * take turns in one region at the top of memory (gcal.cfg's OVL1-3), read
 * off the program's own disk when wanted (ovlload.s):
 *
 *   LISTS  DAY, SCHEDULE and the event detail (views.c), with the core's
 *          detail.c and wrap.c
 *   FORM   the compose / edit form (compose.c, form.c and formui.c's form),
 *          settings and the calendar picker (formui.c)
 *   GRID   WEEK and MONTH (grid.c)
 *
 * Moving about a view and opening its events never touches the disk. A
 * switch between DAY or SCHEDULE and WEEK or MONTH reads the other one in
 * while the listing is fetched anyway; N, E and ESC (settings) read FORM,
 * and the view after them its own back: a few tracks, about a fifth of a
 * second each.
 *
 * The portable core is not touched to make this work (the NES and ZX
 * Spectrum ports' way): the Makefile compiles the core files in an overlay
 * with their entry points renamed (-Dcompose_new=bk_compose_new ...), and
 * the real names are defined here. The rule it rests on: no overlay calls
 * the other, nor anything that would read it in (tools/osi/xovl.py checks
 * the references after every link), so a door never pulls the code out
 * from under its caller.
 *
 * tools/osi/mkdisk.py fills in ovl_dir: each overlay's first track and its
 * length in pages, as it lays them on the disk after the program.
 */

#include "backend.h"

#define OVL_NONE    0xFF
#define OVL_LISTS   0
#define OVL_FORM    1
#define OVL_GRID    2
#define OVL_COUNT   3

/* ovlload.s */
extern uint8_t *ovl_dest;
extern uint8_t  ovl_track, ovl_pages, ovl_head;
uint8_t ovl_read(void);

/* gcal.cfg's overlay region */
extern uint8_t _OVL1_START__[];

/* "OVLD", then each overlay's track and pages (mkdisk.py) */
struct ovl_entry {
    uint8_t track;
    uint8_t pages;
};
struct ovl_dir {
    char             magic[4];
    struct ovl_entry entry[OVL_COUNT];
};
const struct ovl_dir ovl_dir = { { 'O', 'V', 'L', 'D' } };

static uint8_t ovl_cur = OVL_NONE;

/* For the rig: overlay reads, and the last one's milliseconds */
uint8_t  ovl_loads;
uint16_t ovl_ms;

static void ovl_need(uint8_t which)
{
    uint16_t start;

    if (ovl_cur == which)
        return;
    start = port_ticks();
    for (;;) {
        ovl_dest = _OVL1_START__;
        ovl_track = ovl_dir.entry[which].track;
        ovl_pages = ovl_dir.entry[which].pages;
        if (ovl_pages && !ovl_read())
            break;
        /* The disk is gone or the program's tracks unreadable: say so,
           and try again on a key */
        ovl_cur = OVL_NONE;
        chrome_up = 0;
        scr_clear();
        scr_center(SCR_H / 2 - 1, "Can't read the disk", A_TEXT);
        scr_center(SCR_H / 2 + 1, "Press a key to retry", A_TEXT);
        plat_anykey();
        ovl_head = 0xFF;
    }
    ovl_cur = which;
    ++ovl_loads;
    ovl_ms = port_ticks() - start;
}

/* ------------------------------------------------------------------ */
/* LISTS and GRID                                                      */
/* ------------------------------------------------------------------ */

void bk_detail_reset(void);
void bk_detail_ingest(const unsigned char *data, unsigned int len);
void bk_detail_finish(void);

static uint8_t is_grid(unsigned char view)
{
    return view == VIEW_WEEK || view == VIEW_MONTH;
}

void ui_view(unsigned char view, unsigned char sel, unsigned char first)
{
    if (is_grid(view)) {
        ovl_need(OVL_GRID);
        g_view(view, sel, first);
    } else {
        ovl_need(OVL_LISTS);
        v_view(view, sel, first);
    }
}

void ui_view_sel(unsigned char view, unsigned char from, unsigned char to_row,
                 unsigned char first)
{
    if (is_grid(view)) {
        ovl_need(OVL_GRID);
        g_view_sel(view, from, to_row, first);
    } else {
        ovl_need(OVL_LISTS);
        v_view_sel(view, from, to_row, first);
    }
}

void ui_detail(unsigned char event_idx, unsigned int top)
{
    ovl_need(OVL_LISTS);
    v_detail(event_idx, top);
}

void detail_reset(void)
{
    ovl_need(OVL_LISTS);
    bk_detail_reset();
}

void detail_ingest(const unsigned char *data, unsigned int len)
{
    ovl_need(OVL_LISTS);
    osi_poll();                 /* (a read's worth is wrapped at once) */
    bk_detail_ingest(data, len);
}

void detail_finish(void)
{
    ovl_need(OVL_LISTS);
    bk_detail_finish();
}

/* ------------------------------------------------------------------ */
/* FORM                                                                */
/* ------------------------------------------------------------------ */

unsigned char bk_compose_new(unsigned int year, unsigned char month, unsigned char day);
unsigned char bk_compose_edit(unsigned char view, unsigned char event_idx);

unsigned char compose_new(unsigned int year, unsigned char month, unsigned char day)
{
    ovl_need(OVL_FORM);
    return bk_compose_new(year, month, day);
}

unsigned char compose_edit(unsigned char view, unsigned char event_idx)
{
    ovl_need(OVL_FORM);
    return bk_compose_edit(view, event_idx);
}

void ui_setup(void)
{
    ovl_need(OVL_FORM);
    f_setup();
}

void ui_setup_lead(void)
{
    ovl_need(OVL_FORM);
    f_setup_lead();
}

void ui_pick(unsigned char sel, unsigned char first)
{
    ovl_need(OVL_FORM);
    f_pick(sel, first);
}
