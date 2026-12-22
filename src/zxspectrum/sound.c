/*
 * The alarm chime, on the 128's AY-3-8912: three rising notes, C E G an
 * octave above middle C's, each held on channel A until alarm.c starts the
 * next or silences it. Every machine this program runs on has the AY; the
 * 48K that hasn't is turned away before it gets here.
 *
 * The AY's clock is 1.7734 MHz on the 128 and +2 (1.7735 on the +2A and
 * +3); a tone's period is clock / (16 * frequency).
 */

#include <arch/z80.h>

#include "../gcal.h"
#include "platform.h"

#define AY_REG      0xFFFD
#define AY_DATA     0xBFFD

/* C6, E6, G6 */
static const unsigned char periods[3] = { 106, 84, 71 };

static void ay(unsigned char reg, unsigned char value)
{
    z80_outp(AY_REG, reg);
    z80_outp(AY_DATA, value);
}

void snd_init(void)
{
    ay(7, 0x3F);                /* every tone and noise off */
    ay(8, 0);
    ay(9, 0);
    ay(10, 0);
}

void plat_tone(unsigned char note)
{
    if (note > 2)
        return;
    ay(0, periods[note]);
    ay(1, 0);
    ay(8, 13);                  /* channel A, fixed volume */
    ay(7, 0x3E);                /* channel A's tone on */
}

void plat_silence(void)
{
    ay(8, 0);
    ay(7, 0x3F);
}
