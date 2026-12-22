/*
 * art.c -- Google Calendar's mark, drawn on the Spectrum's cells.
 *
 * Google's icon is a page with a thick frame: blue along the top and the
 * left, a darker blue top-right corner, yellow down the right, green along
 * the bottom with a darker bottom-left corner, a red page-curl at the
 * bottom right, and "31" in blue on the white middle. A cell takes two
 * colours, so the frame is drawn a whole number of cells thick and every
 * cell holds one band (or a corner and the white page beside it).
 *
 *   art_mark      3x3 cells, the header's: art.c, in the fixed part
 *   art_mark_big  6x6 cells, the splash's: ui.c, on the main page
 */

#ifndef ZX_ART_H
#define ZX_ART_H

void art_mark(unsigned char row, unsigned char col);

/* What both marks are made of. */
#define BAND_BLUE       (ATTR(ZX_WHITE, ZX_BLUE) | BRIGHT)
#define BAND_BLUE_DARK  ATTR(ZX_WHITE, ZX_BLUE)
#define BAND_YELLOW     (ATTR(ZX_WHITE, ZX_YELLOW) | BRIGHT)
#define BAND_GREEN      ATTR(ZX_WHITE, ZX_GREEN)
#define CURL            (ATTR(ZX_RED, ZX_WHITE) | BRIGHT)
#define FACE            (ATTR(ZX_BLUE, ZX_WHITE) | BRIGHT)

extern const unsigned char art_round_tl[8];
extern const unsigned char art_round_tr[8];
extern const unsigned char art_round_bl[8];
extern const unsigned char art_curl[8];

/* One cell of bits in one attribute. */
void art_cell(unsigned char row, unsigned char col, const unsigned char *bits,
              unsigned char attr);

#endif
