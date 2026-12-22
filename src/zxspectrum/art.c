/*
 * Google Calendar's mark (see art.h).
 *
 * Google's colours, and the Spectrum's nearest:
 *
 *   #4285F4  top and left        bright blue
 *   #1967D2  top-right corner    blue (normal: darker)
 *   #FBBC04  right               bright yellow
 *   #34A853  bottom              green
 *   #188038  bottom-left corner  green
 *   #EA4335  the page-curl       bright red
 *   #1A73E8  "31"                bright blue, on the bright white page
 *
 * The outer corners are rounded the way the icon's are: a pixel or three of
 * the cell lit in the page's white over the band's colour.
 */

#include "../gcal.h"
#include "platform.h"

/* The corners' white pixels, in a band cell's ink. The bands' ink is white,
   so on the white page these round the corner off. */
const unsigned char art_round_tl[8] = { 0xC0, 0x80, 0, 0, 0, 0, 0, 0 };
const unsigned char art_round_tr[8] = { 0x03, 0x01, 0, 0, 0, 0, 0, 0 };
const unsigned char art_round_bl[8] = { 0, 0, 0, 0, 0, 0, 0x80, 0xC0 };

/* The curl's diagonal: pixel (x, y) lit when x + y <= 7. */
const unsigned char art_curl[8] = {
    0xFF, 0xFE, 0xFC, 0xF8, 0xF0, 0xE0, 0xC0, 0x80
};

void art_cell(unsigned char row, unsigned char col,
                 const unsigned char *bits, unsigned char attr)
{
    scr_picture(row, col, 1, 1, bits, &attr);
}

void art_mark(unsigned char row, unsigned char col)
{
    art_cell(row, col, art_round_tl, BAND_BLUE);
    scr_fill(row, (unsigned char) (col + 1), 1, BAND_BLUE);
    art_cell(row, (unsigned char) (col + 2), art_round_tr, BAND_BLUE_DARK);

    scr_fill((unsigned char) (row + 1), col, 1, BAND_BLUE);
    scr64_field((unsigned char) (row + 1), (unsigned char) ((col + 1) * 2),
                "31", 2, FACE);
    scr_fill((unsigned char) (row + 1), (unsigned char) (col + 2), 1,
             BAND_YELLOW);

    art_cell((unsigned char) (row + 2), col, art_round_bl, BAND_GREEN);
    scr_fill((unsigned char) (row + 2), (unsigned char) (col + 1), 1,
             BAND_GREEN);
    art_cell((unsigned char) (row + 2), (unsigned char) (col + 2), art_curl,
         CURL);
}
