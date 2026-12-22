/*
 * ZX Spectrum backend -- internal interface shared by the files in this
 * directory. The portable half talks to us only through ../gcal.h.
 *
 * The screen is the Spectrum's own: a 256x192 bitmap at 4000h and one
 * attribute byte per 8x8 cell at 5800h. Each cell has two colours and no
 * more. Text comes in two sizes on that grid:
 *
 *   32 columns   the 48 BASIC ROM's font, copied to RAM (font.c), plain or
 *                bold (each line ORed with itself a pixel to the right):
 *                titles, dates, headings, what is read at a glance
 *   64 columns   z88dk's 4x8 font (font64.asm), two characters to a cell:
 *                times, event titles, descriptions, fields and key hints
 *
 * Colour still changes only cell by cell, so a 64-column run starts on an
 * even column and covers whole cells; scr64_field() rounds to that.
 *
 * The look is Google Calendar on the web in its light theme: a white page,
 * blue for today and the chosen view, events as chips in their own colour.
 *
 * The program is banked (the Makefile's ZX_BANK_* lists, bank.asm): code
 * from 6000h to the stack at C000h is always there, and four 16K RAM pages
 * take turns at C000h. Only code is banked; every variable is in the fixed
 * part, so any page can read any of them.
 */

#ifndef ZX_PLATFORM_H
#define ZX_PLATFORM_H

#define SCR_COLS        32
#define SCR_ROWS        24
#define SCR_COLS64      64

/* ------------------------------------------------------------------ */
/* Colour                                                              */
/* ------------------------------------------------------------------ */

#define ZX_BLACK        0
#define ZX_BLUE         1
#define ZX_RED          2
#define ZX_MAGENTA      3
#define ZX_GREEN        4
#define ZX_CYAN         5
#define ZX_YELLOW       6
#define ZX_WHITE        7

/* No cast to unsigned char here: sccz80 keeps a constant's char type
   through a later | STY_BOLD and drops the bit. */
#define ATTR(ink, paper)    ((ink) | ((paper) << 3))
#define BRIGHT          0x40
#define FLASH           0x80

/*
 * A style is an attribute byte, with STY_BOLD above it for 32-column text in
 * the bold font and STY_RULE for a one-pixel rule along the top of the
 * cells. Neither font lights its glyphs' top pixel row (the ROM's copyright
 * sign does, and never reaches the screen), so a rule never touches text.
 */
#define STY_BOLD        0x100
#define STY_RULE        0x200

/* The page: Google's white, and its near-black text. */
#define A_PAGE          (ATTR(ZX_BLACK, ZX_WHITE) | BRIGHT)
/* Secondary text: Google's grey has no Spectrum ink, its blue does. */
#define A_META          (ATTR(ZX_BLUE, ZX_WHITE) | BRIGHT)
/* The selection, and the chosen view: Google's light blue. */
#define A_SEL           (ATTR(ZX_BLACK, ZX_CYAN) | BRIGHT)
/* Today's date, in Google's blue circle. */
#define A_TODAY         (ATTR(ZX_WHITE, ZX_BLUE) | BRIGHT)
/* Errors, the alarm, the "now" line: Google's red. */
#define A_ALERT         (ATTR(ZX_RED, ZX_WHITE) | BRIGHT)
#define A_ALARM         (ATTR(ZX_WHITE, ZX_RED) | BRIGHT)
/* The selection's marks at the ends of a list row of chips. */
#define A_MARK          (ATTR(ZX_WHITE, ZX_BLUE) | BRIGHT)
/* Key caps in the hint rows: the key in reverse, its meaning beside it. */
#define A_CAP           (ATTR(ZX_WHITE, ZX_BLACK) | BRIGHT)
/* Rules and grid lines, drawn in the cell's ink. */
#define A_GRID          (ATTR(ZX_CYAN, ZX_WHITE) | BRIGHT)

/* The border, and what it turns while the program is in a device call. */
#define BORDER_IDLE     ZX_WHITE
#define BORDER_BUSY     ZX_BLUE

/* An event's chip: its colour as the paper, text that reads on it. */
extern const unsigned char ev_chip[GC_NCOLORS + 1];
#define CHIP_ATTR(color)    ev_chip[(color) > GC_NCOLORS ? GC_NCOLORS : (color)]

/* ------------------------------------------------------------------ */
/* Screen layout                                                       */
/* ------------------------------------------------------------------ */

#define HDR_ROW         0       /* the mark (3x3), "Calendar", the clock */
#define TITLE_ROW       1       /* the period, in bold */
#define TAB_ROW         2       /* the views */
#define HEAD_ROW        3       /* the view's own column heads */
#define BODY_TOP        4
#define BODY_BOT        20
#define BODY_ROWS       (BODY_BOT - BODY_TOP + 1)
#define STAT_ROW        21
#define HINT_ROW        22      /* and 23 */

/* ------------------------------------------------------------------ */
/* blit.asm and screen.c                                               */
/* ------------------------------------------------------------------ */

/*
 * blit.asm's entry points read their arguments from here rather than from
 * the stack, which keeps them out of the compiler's calling convention:
 * blt_len cells (32 columns) or characters (64) from (blt_row, blt_col),
 * glyphs from blt_text until its NUL and spaces after, each cell given
 * blt_attr. blt_cur is the 64-column character drawn in reverse (the
 * form's cursor), FFh for none.
 */
extern unsigned char        blt_row;
extern unsigned char        blt_col;
extern unsigned char        blt_len;
extern unsigned char        blt_attr;
extern unsigned char        blt_bold;
extern unsigned char        blt_rule;
extern unsigned char        blt_cur;
extern const char          *blt_text;
extern unsigned char        zx_font[96 * 8];
extern const unsigned char  zx_font64[96 * 8];

void blt_run(void);
void blt_run64(void);

extern unsigned char scr_epoch;

void scr_clear(unsigned char attr);
void scr_rows_clear(unsigned char first, unsigned char last, unsigned char attr);

/* 32 columns: text into [col, col+width), space padded and cut to fit. */
void scr_field(unsigned char row, unsigned char col, const char *text,
               unsigned char width, unsigned int style);
void scr_text(unsigned char row, unsigned char col, const char *text,
              unsigned int style);
void scr_right(unsigned char row, unsigned char rcol, const char *text,
               unsigned int style);
void scr_center(unsigned char row, const char *text, unsigned int style);

/* 64 columns: col64 and width64 are rounded to whole cells. */
void scr64_field(unsigned char row, unsigned char col64, const char *text,
                 unsigned char width64, unsigned int style);
void scr64_text(unsigned char row, unsigned char col64, const char *text,
                unsigned int style);
void scr64_right(unsigned char row, unsigned char rcol64, const char *text,
                 unsigned int style);
void scr64_center(unsigned char row, const char *text, unsigned int style);

/* Attributes alone, the bitmap under them untouched. */
void scr_attr(unsigned char row, unsigned char col, unsigned char width,
              unsigned char attr);
/* Cells emptied and given attr: a block of colour. */
void scr_fill(unsigned char row, unsigned char col, unsigned char width,
              unsigned char attr);
/* One pixel line (0-7) of the cells lit, in the cells' ink. */
void scr_hline(unsigned char row, unsigned char col, unsigned char width,
               unsigned char line, unsigned char pattern);
/* The leftmost pixel column of a cell lit on lines from..to, every
   step'th of them (2: dotted). */
void scr_vtick(unsigned char row, unsigned char col, unsigned char from,
               unsigned char to, unsigned char step);

/* A picture of cells: rows x cols cells of 8 bitmap bytes, then one
   attribute byte a cell, in reading order (art.c's layout). */
void scr_picture(unsigned char row, unsigned char col, unsigned char rows,
                 unsigned char cols, const unsigned char *bits,
                 const unsigned char *attrs);

/* A round chip: a cell of the event's colour with its corners cut. */
void scr_dot(unsigned char row, unsigned char col, unsigned char color);

/* ------------------------------------------------------------------ */
/* chrome.c -- what every screen shares                                */
/* ------------------------------------------------------------------ */

extern char sbuf[80];

void ui_hhmm(char *dst, unsigned char h, unsigned char m);
void num(char *dst, unsigned int v);
void num2(char *dst, unsigned char v);

/* The header: the mark, "Calendar", a title, the view tabs (VIEW_* or
   0xFF for none) and the clock. */
void chrome_header(const char *title, unsigned char view);
void chrome_tabs(unsigned char view);
void chrome_rule(void);
void chrome_clock(void);
/* A key hint row: pairs of cap and meaning, an empty cap ending them. */
void chrome_hints(unsigned char row, const char *const *pairs);
void chrome_status(const char *left, const char *right);
/* The fetch's outcome, in words. */
const char *chrome_status_text(void);

/* ------------------------------------------------------------------ */
/* font.c, art.c                                                       */
/* ------------------------------------------------------------------ */

/* The ROM's font into zx_font; 0 when no 48 BASIC ROM could be found. */
unsigned char font_load(void);

#include "art.h"

/* ------------------------------------------------------------------ */
/* input.c                                                             */
/* ------------------------------------------------------------------ */

void          kbd_init(void);
unsigned char kbd_caps_lock(void);

/* formui.c: input.c's word that caps lock changed, for the form's marker. */
void          ui_caps(void);

/* ------------------------------------------------------------------ */
/* plat.c                                                              */
/* ------------------------------------------------------------------ */

/* The ROM's frame counter at 5C78h, which its interrupt counts. */
#define FRAMES_LOW      (*(volatile unsigned char *) 0x5C78)

/* bank.asm: 1 when the RAM pages are really there (a 128K or later). */
unsigned char bank_check(void);

/* sound.c */
void          snd_init(void);

#endif /* ZX_PLATFORM_H */
