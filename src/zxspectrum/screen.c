/*
 * The text layer over blit.asm: fields in 32 and 64 columns, alignment,
 * attribute-only repaints, blocks of colour, rules, tall text, pictures.
 *
 * Every call that draws glyphs also sets their attributes, so what a cell
 * looks like never depends on what was there before.
 */

#include <string.h>

#include "../gcal.h"
#include "platform.h"

#define BITMAP      ((unsigned char *) 0x4000)
#define ATTRS       ((unsigned char *) 0x5800)

/* The top bitmap line of cell (row, col); the cell's next line is 256 on. */
static unsigned char *cell_line(unsigned char row, unsigned char col)
{
    return (unsigned char *) (0x4000u
        | ((unsigned int) (row & 0x18) << 8)
        | ((unsigned int) (row & 7) << 5)
        | col);
}

static unsigned char *cell_attr(unsigned char row, unsigned char col)
{
    return ATTRS + ((unsigned int) row << 5) + col;
}

/* Bumped by every paint that replaces the whole screen, so a painter can
   tell whether what it drew last is still there to be patched. */
unsigned char scr_epoch;

void scr_clear(unsigned char attr)
{
    scr_epoch++;
    memset(BITMAP, 0, 6144);
    memset(ATTRS, attr, 768);
}

void scr_field(unsigned char row, unsigned char col, const char *text,
               unsigned char width, unsigned int style)
{
    if (col >= SCR_COLS)
        return;
    if (width > SCR_COLS - col)
        width = (unsigned char) (SCR_COLS - col);

    blt_row  = row;
    blt_col  = col;
    blt_len  = width;
    blt_attr = (unsigned char) style;
    blt_bold = (unsigned char) ((style & STY_BOLD) ? 1 : 0);
    blt_rule = (unsigned char) ((style & STY_RULE) ? 1 : 0);
    blt_text = text;
    blt_run();
}

void scr_rows_clear(unsigned char first, unsigned char last, unsigned char attr)
{
    unsigned char row;

    for (row = first; row <= last; row++)
        scr_fill(row, 0, SCR_COLS, attr);
}

void scr_text(unsigned char row, unsigned char col, const char *text,
              unsigned int style)
{
    size_t len = strlen(text);

    scr_field(row, col, text, (unsigned char) (len > SCR_COLS ? SCR_COLS : len),
              style);
}

/* Ending at column rcol. Text wider than the room to its left keeps its
   start and loses its end, as a field does. */
void scr_right(unsigned char row, unsigned char rcol, const char *text,
               unsigned int style)
{
    size_t len = strlen(text);

    if (len > (size_t) rcol + 1)
        len = (size_t) rcol + 1;
    scr_field(row, (unsigned char) (rcol + 1 - len), text, (unsigned char) len,
              style);
}

void scr_center(unsigned char row, const char *text, unsigned int style)
{
    size_t len = strlen(text);

    if (len > SCR_COLS)
        len = SCR_COLS;
    scr_field(row, (unsigned char) ((SCR_COLS - len) / 2), text,
              (unsigned char) len, style);
}

/*
 * 64 columns. col64 is rounded down to a cell and width64 up to one, so a
 * field always owns whole cells and its attribute never splits a cell with
 * its neighbour's.
 */
void scr64_field(unsigned char row, unsigned char col64, const char *text,
                 unsigned char width64, unsigned int style)
{
    col64 &= 0xFE;
    if (col64 >= SCR_COLS64)
        return;
    if (width64 > SCR_COLS64 - col64)
        width64 = (unsigned char) (SCR_COLS64 - col64);

    blt_row  = row;
    blt_col  = (unsigned char) (col64 >> 1);
    blt_len  = width64;
    blt_attr = (unsigned char) style;
    blt_rule = (unsigned char) ((style & STY_RULE) ? 1 : 0);
    blt_text = text;
    blt_run64();
    blt_cur = 0xFF;
}

void scr64_text(unsigned char row, unsigned char col64, const char *text,
                unsigned int style)
{
    size_t len = strlen(text);

    scr64_field(row, col64, text,
                (unsigned char) (len > SCR_COLS64 ? SCR_COLS64 : len), style);
}

static char rbuf[SCR_COLS64 + 2];

/* Ending at character rcol64, which should be odd: the right half of a
   cell. A text of odd length gets a space in front. */
void scr64_right(unsigned char row, unsigned char rcol64, const char *text,
                 unsigned int style)
{
    unsigned char len = (unsigned char) strlen(text);
    unsigned char room = (unsigned char) (rcol64 + 1);
    unsigned char lead;

    if (len > room)
        len = room;
    lead = (unsigned char) (len & 1);
    rbuf[0] = ' ';
    memcpy(rbuf + lead, text, len);
    rbuf[len + lead] = '\0';
    scr64_field(row, (unsigned char) (room - len - lead), rbuf,
                (unsigned char) (len + lead), style);
}

void scr64_center(unsigned char row, const char *text, unsigned int style)
{
    unsigned char len = (unsigned char) strlen(text);

    if (len > SCR_COLS64)
        len = SCR_COLS64;
    scr64_field(row, (unsigned char) ((SCR_COLS64 - len) / 2), text, len,
                style);
}

void scr_attr(unsigned char row, unsigned char col, unsigned char width,
              unsigned char attr)
{
    if (col >= SCR_COLS)
        return;
    if (width > SCR_COLS - col)
        width = (unsigned char) (SCR_COLS - col);
    memset(cell_attr(row, col), attr, width);
}

void scr_fill(unsigned char row, unsigned char col, unsigned char width,
              unsigned char attr)
{
    unsigned char *line;
    unsigned char step;

    if (col >= SCR_COLS)
        return;
    if (width > SCR_COLS - col)
        width = (unsigned char) (SCR_COLS - col);
    line = cell_line(row, col);
    for (step = 0; step < 8; step++) {
        memset(line, 0, width);
        line += 256;
    }
    memset(cell_attr(row, col), attr, width);
}

void scr_hline(unsigned char row, unsigned char col, unsigned char width,
               unsigned char line, unsigned char pattern)
{
    unsigned char *dst;

    if (col >= SCR_COLS)
        return;
    if (width > SCR_COLS - col)
        width = (unsigned char) (SCR_COLS - col);
    /* Not cell_line() + n: sccz80 scales a call's pointer result as an
       int's when n is added to it. */
    dst = cell_line(row, col);
    memset(dst + ((unsigned int) line << 8), pattern, width);
}

void scr_vtick(unsigned char row, unsigned char col, unsigned char from,
               unsigned char to, unsigned char step)
{
    unsigned char *line = cell_line(row, col);

    line += (unsigned int) from << 8;
    for (; from <= to; from += step) {
        *line |= 0x80;
        line += (unsigned int) step << 8;
    }
}

void scr_picture(unsigned char row, unsigned char col, unsigned char rows,
                 unsigned char cols, const unsigned char *bits,
                 const unsigned char *attrs)
{
    unsigned char *line;
    unsigned char rdx, cdx, step;

    for (rdx = 0; rdx < rows; rdx++) {
        for (cdx = 0; cdx < cols; cdx++) {
            line = cell_line((unsigned char) (row + rdx),
                             (unsigned char) (col + cdx));
            for (step = 0; step < 8; step++) {
                *line = *bits++;
                line += 256;
            }
        }
        memcpy(cell_attr((unsigned char) (row + rdx), col), attrs, cols);
        attrs += cols;
    }
}

/*
 * The chip's corners are lit in the cell's ink -- white, or black on the
 * light colours -- and the rest is its paper, the event's colour. On the
 * white page white corners vanish and the chip reads as round; the light
 * chips' black corners are cut back to a single pixel.
 */
static const unsigned char dot_bits[8] = {
    0xC3, 0x81, 0x00, 0x00, 0x00, 0x00, 0x81, 0xC3
};
static const unsigned char dot_bits_dark[8] = {
    0x81, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x81
};

void scr_dot(unsigned char row, unsigned char col, unsigned char color)
{
    unsigned char attr = CHIP_ATTR(color);
    const unsigned char *bits = (attr & 7) == ZX_BLACK ? dot_bits_dark : dot_bits;

    scr_picture(row, col, 1, 1, bits, &attr);
}
