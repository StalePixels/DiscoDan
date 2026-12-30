/* The keyboard and the joystick, as the original reads them with the ROM. */
#include <stdint.h>
#include <z80.h>

#include "game.h"

/* What the ROM gives for each key, five for each half row, from CAPS SHIFT to SPACE. */
static const char codes[] = "\0ZXCVASDFGQWERT1234509876POIUY\rLKJH \0MNB";

static uint8_t row_read(uint8_t high) { return (uint8_t)~z80_inp((uint16_t)high << 8 | 0xFE) & 0x1F; }

/* Two keys count only when one is a SHIFT. CAPS SHIFT and 0 are DELETE, and SYMBOL SHIFT
 * and M are the full stop. */
uint8_t key_code(void)
{
    uint8_t n = 0, bit, high = 0xFE, r, found = 0, caps = 0, symbol = 0;

    for (; n != 40; high = high << 1 | 1) {
        r = row_read(high);
        for (bit = 1; bit != 32; bit <<= 1, ++n) {
            if (!(r & bit))
                continue;
            if (n == 0)
                caps = 1;
            else if (n == 36)
                symbol = 1;
            else if (found)
                return 0;
            else
                found = codes[n];
        }
    }
    if (caps && symbol)
        return 0;
    if (caps && found == '0')
        return KEY_DELETE;
    if (symbol)
        return found == 'M' ? '.' : 0;
    return found;
}

uint8_t key_fire(void) { return row_read(0xFE) | row_read(0x7F); }

uint8_t joystick(void) { return z80_inp(0x1F); }

uint8_t key_any(void) { return (uint8_t)~z80_inp(0x00FE) & 0x1F; }

void keys_up(void)
{
    do
        tick();
    while (key_any());
}
