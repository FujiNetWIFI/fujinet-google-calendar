/*
 * layout.h -- where everything goes on the two screens, and the glyphs and
 * colours the backend draws with.
 *
 *   24 x 24                          48 x 12
 *   0  title, clock                  0  title, tabs, clock
 *   1  tabs                          1  rule (or the views' column heads)
 *   2  rule (or column heads)        2-9  the list, 8 rows
 *   3-18  the list, 16 rows          10 status
 *   19 rule                          11 key hints
 *   20-21 the selection, spelled out
 *   22 status
 *   23 key hints
 */
#ifndef OSI_LAYOUT_H
#define OSI_LAYOUT_H

#include "osi.h"

#define HDR_ROW     0

#if OSI_LAYOUT == 48
#define TAB_ROW     0
#define TAB_COL     17
#define RULE_ROW    1
#define BODY_TOP    2
#define BODY_BOT    9               /* the last body row */
#define STAT_ROW    10
#define HINT_ROW    11
#define TITLE_W     16
#else
#define TAB_ROW     1
#define TAB_COL     0
#define RULE_ROW    2
#define BODY_TOP    3
#define BODY_BOT    18
#define RULE2_ROW   19
#define PANEL_ROW   20              /* two rows */
#define STAT_ROW    22
#define HINT_ROW    23
#define TITLE_W     18
#endif
#define CLOCK_COL   (SCR_W - 5)

/* The character ROM's glyphs (chgsup2) */
#define G_BLOCK     0xA1            /* the whole cell */
#define G_LOWER     0x9A            /* the lower half */
#define G_UPPER     0x9B            /* the upper half */
#define G_RULE      0x94            /* a thick line across the middle */
#define G_VBAR      0x95            /* a thick line down the middle */
#define G_ARROW_R   0x12
#define G_ARROW_U   0x10
#define G_ARROW_D   0x14
#define G_DIAMOND   0xE8
#define G_HEART     0xE5
#define G_CLUB      0xE6
#define G_RING      0xE2
#define G_CHECKER   0xBB

/* The colours the backend uses (630 nibbles; plain without the board) */
#define A_TEXT      C_PLAIN
#define A_SEL       C_INVERT        /* black on white: the cursor, the caps */
#define A_RULE      C_BLUE
#define A_TODAY     C_BLUE
#define A_ALERT     C_RED

#endif
