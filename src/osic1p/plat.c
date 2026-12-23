/*
 * plat.c -- the Challenger 1P's clock, keys, chime and the way back to
 * CONFIG (fujinet-weather's osic1p/src/plat.c, after fujinet-rss-ticker's).
 *
 * Nothing on a C1P interrupts, so time is the card's TICK, a free-running
 * millisecond count (portio.c's port_ticks), turned here into the 50 Hz
 * "frames" the core counts. osi_poll runs it: from osi_key, which every
 * wait calls, from portio.c's byte wait every millisecond while the
 * FujiNet works, and from the screen layer while it draws.
 *
 * The keyboard is a matrix only the program scans: osi_poll runs cc65's
 * kbhit() once a millisecond (twice: see osi_poll), which keeps a key it
 * finds for the next cgetc(), so a tap during a fetch or a redraw is not
 * lost. A held key repeats as the ROM's routine (cc65's copy of it) makes
 * it.
 *
 * The Challenger has no arrow keys: U and D (or LINE FEED) are up and down,
 * , and . (< and >) the previous and next period, as in CONFIG.
 *
 * The chime is the 630 board's tone generator, one square wave of
 * 49152 / N Hz; with no 630 there is none (the 600's DAC shares $DF00 with
 * the keyboard).
 */

#include <stdint.h>
#include <string.h>
#include <conio.h>

#include <fujinet-fuji.h>

#include "../gcal.h"
#include "osi.h"
#include "scr.h"

#define INFO_LEN    6
#define INFO_WAIT   300         /* ms for each byte of the card's INFO */
#define FRAME_MS    20          /* plat_fps() 50 */

uint8_t osi_color;
uint8_t osi_has_630;

static uint16_t ms_last;
static uint8_t  frame_part;     /* ms toward the next frame */
static unsigned long frames;

#ifdef GC_SHOT
uint16_t poll_gap;              /* for the rig: the longest ms between polls */
static uint16_t poll_end;
#endif

/* C6, E6, G6: 49152 / 1047, 1319, 1568 */
static const uint8_t note_div[3] = { 47, 37, 31 };

/* A 630 board's colour memory keeps 4 bits; with none, nothing is there. */
static uint8_t probe_630(void)
{
    uint8_t old, low, high;

    old = OSI_CRAM[0];
    OSI_CRAM[0] = 0x05;
    low = OSI_CRAM[0] & 0x0F;
    OSI_CRAM[0] = 0x0A;
    high = OSI_CRAM[0] & 0x0F;
    OSI_CRAM[0] = old;
    return low == 0x05 && high == 0x0A;
}

/* CONFIG's screen setting, from the card's INFO ('C' '1', then four
   settings, the last the screen); 0 when no card answers. */
static uint8_t card_prefs(void)
{
    static uint8_t info[INFO_LEN];
    uint8_t  idx, last;
    uint16_t waited;

    PIPE_CONTROL = CTL_FLUSH;
    PIPE_CONTROL = CTL_INFO;
    for (idx = 0; idx < INFO_LEN; ++idx) {
        for (waited = 0; !(PIPE_STATUS & ST_AVAIL); ) {
            last = PIPE_TICK;
            while (PIPE_TICK == last && !(PIPE_STATUS & ST_AVAIL))
                ;
            if (++waited > INFO_WAIT)
                return 0;
        }
        info[idx] = PIPE_GETC;
    }
    if (info[0] != 'C' || info[1] != '1')
        return 0;
    return info[5];
}

/* LOWBSS ($0200-$0FFF, below the program: gcal.cfg) is not in the file
   and not cleared by cc65's start-up: the variables there (the Makefile's
   --bss-name) start at 0 as BSS's do. */
extern uint8_t _LOWBSS_RUN__[], _LOWBSS_SIZE__[];

void osi_init(void)
{
    memset(_LOWBSS_RUN__, 0, (uint16_t) _LOWBSS_SIZE__);
    osi_has_630 = probe_630();
    osi_color = osi_has_630 && (card_prefs() & PREF_COLOR);
    TONE_CONTROL = 0;
    OSI_VCTRL = VCTRL_LAYOUT | (osi_color ? VCTRL_CLR : 0);
    PIPE_CONTROL = CTL_FLUSH;
    ms_last = port_ticks();
}

void osi_poll(void)
{
    uint16_t now, delta;

    now = port_ticks();
#ifdef GC_SHOT
    if ((uint16_t) (now - poll_end) > poll_gap)
        poll_gap = now - poll_end;
    poll_end = now;
#endif
    delta = now - ms_last;
    if (!delta)
        return;
    ms_last = now;
    while (delta >= FRAME_MS) {
        delta -= FRAME_MS;
        ++frames;
    }
    frame_part += (uint8_t) delta;
    if (frame_part >= FRAME_MS) {
        frame_part -= FRAME_MS;
        ++frames;
    }
    /* Twice: cc65's kbhit (the ROM's routine) only notes a new key on the
       first call that sees the key, and takes the key on the next; a tap
       that ends before a second call -- the program parsing a listing
       meanwhile -- would be lost. With no key down each is a quick scan. */
    kbhit();
    kbhit();
#ifdef GC_SHOT
    poll_end = port_ticks();
#endif
}

/* A listing's line, after a look at the keyboard: the core parses a whole
   network read's lines at once (index.c, renamed core_idx_line by the
   Makefile), which took longer than a tap */
void core_idx_line(const char *line, unsigned char len);

void idx_line(const char *line, unsigned char len)
{
    osi_poll();
    core_idx_line(line, len);
}

/* For the rig: the last 16 keys taken, and how many */
uint8_t key_log[16];
uint8_t key_count;

uint8_t osi_key(void)
{
    uint8_t chr;

    osi_poll();
    if (!kbhit())
        return 0;
    chr = cgetc();
    key_log[key_count++ & 15] = chr;
    return chr;
}

static uint8_t upper(uint8_t chr)
{
    return chr >= 'a' && chr <= 'z' ? chr - ('a' - 'A') : chr;
}

/* A key as the views read it */
static uint8_t view_key(uint8_t chr)
{
    switch (upper(chr)) {
    case 'U':           return K_UP;
    case 'D':
    case KEY_LINEFEED:  return K_DOWN;
    case ',':
    case '<':           return K_LEFT;
    case '.':
    case '>':           return K_RIGHT;
    case KEY_RETURN:    return K_ENTER;
    case KEY_ESCAPE:    return K_BACK;
    case 'R':           return K_REFRESH;
    case 'Q':           return K_QUIT;
    case 'T':
    case '0':           return K_TODAY;
    case '1':           return K_VIEW1;
    case '2':           return K_VIEW2;
    case '3':           return K_VIEW3;
    case '4':           return K_VIEW4;
    case 'N':
    case 'C':           return K_NEW;
    case 'E':           return K_EDIT;
    }
    return K_NONE;
}

unsigned char plat_getkey_poll(void)
{
    uint8_t chr = osi_key();

    return chr ? view_key(chr) : K_NONE;
}

unsigned char plat_getkey(void)
{
    uint8_t code;

    for (;;) {
        code = plat_getkey_poll();
        if (code != K_NONE)
            return code;
    }
}

void plat_anykey(void)
{
    while (!osi_key())
        ;
}

/* The form's keys: RETURN and LINE FEED go to the next field, RUB OUT
   erases, ESC leaves; anything printable is typed as it is. */
unsigned char plat_getch(void)
{
    uint8_t chr;

    for (;;) {
        chr = osi_key();
        switch (chr) {
        case 0:
            continue;
        case KEY_RETURN:     return E_ENTER;
        case KEY_LINEFEED:   return E_DOWN;
        case KEY_ESCAPE:     return E_DONE;
        case KEY_RUBOUT:
        case KEY_RUBOUT_ALT: return E_BS;
        }
        if (chr >= ' ' && chr < 0x7F)
            return chr;
    }
}

void plat_vsync(void)
{
    unsigned long start = frames;

    while (frames == start)
        osi_poll();
}

unsigned long plat_ticks(void)
{
    osi_poll();
    return frames;
}

unsigned char plat_fps(void)
{
    return 1000 / FRAME_MS;
}

void plat_tone(unsigned char note)
{
    if (!osi_has_630 || note > 2)
        return;
    TONE_DIVISOR = note_div[note];
    TONE_CONTROL = TONE_ON;
}

void plat_silence(void)
{
    TONE_CONTROL = 0;
}

#ifdef GC_SHOT
/* For the rig: the C stack (cc65 puts it right after MAIN) painted $A5 up
   to a little under where it is now; the lowest byte that isn't is as deep
   as it has gone */
extern uint8_t _MAIN_START__[], _MAIN_SIZE__[];
uint8_t *stack_floor;

static void stack_paint(void)
{
    uint8_t here;

    stack_floor = _MAIN_START__ + (uint16_t) _MAIN_SIZE__;
    memset(stack_floor, 0xA5, (uint16_t) (&here - 48 - stack_floor));
}
#endif

void plat_init(void)
{
#ifdef GC_SHOT
    stack_paint();
#endif
    scr_init();
}

void plat_net_begin(void)
{
}

void plat_net_end(void)
{
}

/* Back to CONFIG: the card boots it at the ROM's next D (fw #2839; before
   it a track-cache card boots this disk again). The ROM's reset, $FF00,
   starts over at its D/C/W/M prompt. */
void plat_shutdown(void)
{
    plat_silence();
    fuji_set_boot_mode(FUJI_BOOT_MODE_CONFIG);
    OSI_VCTRL = 0;
    memset(OSI_VRAM, ' ', 0x400);
    __asm__("jmp $FF00");
}
