/*
 * logo.c -- the Calendar mark: a square page with "31" on it, its edges in
 * Google's four colours (blue at the top and left, yellow down the right,
 * green along the bottom, the folded corner red), out of the character
 * ROM's quarter and half blocks. The "31" is plain white: on a 630 that is
 * the only colour text reads in. Without a 630 it is a white page outline.
 *
 * Ten cells by seven. Quarter blocks: $A5 lower right, $A6 upper right,
 * $A7 lower left, $A8 upper left; halves: $9A lower, $9B upper, $9C left,
 * $9D right; $A1 the whole cell.
 */

#include "backend.h"

#define LOGO_W  10
#define LOGO_H  7

static const uint8_t logo_glyph[LOGO_H][LOGO_W] = {
    { 0xA5, 0x9A, 0x9A, 0x9A, 0x9A, 0x9A, 0x9A, 0x9A, 0x9A, 0xA7 },
    { 0x9D, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x9C },
    { 0x9D, 0x20, 0x9B, 0x9B, 0xA1, 0x20, 0xA5, 0xA1, 0x20, 0x9C },
    { 0x9D, 0x20, 0xA6, 0x9B, 0xA1, 0x20, 0x20, 0xA1, 0x20, 0x9C },
    { 0x9D, 0x20, 0x9A, 0x9A, 0xA1, 0x20, 0x9A, 0xA1, 0x9A, 0x9C },
    { 0x9D, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0xA1 },
    { 0xA6, 0x9B, 0x9B, 0x9B, 0x9B, 0x9B, 0x9B, 0x9B, 0xA1, 0xA8 },
};

#define BLU C_BLUE
#define YEL C_YELLOW
#define GRN C_GREEN
#define RED C_RED
#define WHT C_PLAIN

static const uint8_t logo_colour[LOGO_H][LOGO_W] = {
    { BLU, BLU, BLU, BLU, BLU, BLU, BLU, BLU, YEL, YEL },
    { BLU, WHT, WHT, WHT, WHT, WHT, WHT, WHT, WHT, YEL },
    { BLU, WHT, WHT, WHT, WHT, WHT, WHT, WHT, WHT, YEL },
    { BLU, WHT, WHT, WHT, WHT, WHT, WHT, WHT, WHT, YEL },
    { BLU, WHT, WHT, WHT, WHT, WHT, WHT, WHT, WHT, YEL },
    { GRN, WHT, WHT, WHT, WHT, WHT, WHT, WHT, WHT, RED },
    { GRN, GRN, GRN, GRN, GRN, GRN, GRN, GRN, RED, RED },
};

void logo_draw(uint8_t xpos, uint8_t ypos)
{
    uint8_t row, col;

    for (row = 0; row < LOGO_H; ++row)
        for (col = 0; col < LOGO_W; ++col)
            scr_put((uint8_t) (xpos + col), (uint8_t) (ypos + row),
                    logo_glyph[row][col], logo_colour[row][col]);
}
