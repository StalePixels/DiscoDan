/* Between the files of the bank view. */
#ifndef VIEW_H
#define VIEW_H

#include <stdint.h>
#include "game.h"

uint8_t *column(uint16_t x);                /* column x of Layer 2, in WIN_A */
const uint8_t *clean(uint16_t x);           /* of the scene with nothing on it, in WIN_B */
void put_disc(uint8_t n, uint8_t state);
void put_letter(uint8_t row, uint8_t col, uint8_t c, uint8_t hue);
uint8_t ink_hue(uint8_t ink);               /* the hue of an ink of the original */
extern uint8_t *scene_colours;              /* the 256 colours of the scene, two bytes each */
void colours_show(void);

#endif
