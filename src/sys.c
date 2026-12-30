/* The interrupt, the time, and texts. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>
#include <intrinsic.h>

#include "file/file.h"
#include "irq/irq.h"
#include "game.h"

volatile uint8_t ticks;
uint8_t hz60;
uint16_t ticks_late;
uint8_t sprite_bytes[SPRITES * 5];
volatile uint8_t sprites_ready, colours_ready, turn_ready, cut_ready;
uint8_t colour_bytes[192 * 2], colour_first, colour_count;
uint8_t turn_bytes[24 * 2];
uint8_t cut_bytes[512];
pic_t picture_at;
uint8_t scenes_bad;
uint8_t cast_on, menu_mode, light;

uint16_t print_from;
uint8_t print_n, print_basic, print_row, print_col, print_hue;

static uint8_t vectors[64];
static uint8_t last_tick;

/* ---- the interrupt ---- */

static void sprites_send(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld bc,0x303B
    xor a,a
    out (c),a
    ld hl,_sprite_bytes
    ld bc,0xC857                ; 200 bytes
    otir
    ret
__endasm;
}
/* The same in C:
static void sprites_send(void)
{
    uint8_t n;

    IO_SPRITE_SLOT = 0;
    for (n = 0; n != SPRITES * 5; ++n)
        IO_SPRITE_ATTRIBUTE = sprite_bytes[n];
}
 */

static void cut_send(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld bc,0x303B
    ld a,60                     ; PATTERN_CUT
    out (c),a
    ld hl,_cut_bytes
    ld bc,0x005B
    otir
    otir
    ret
__endasm;
}
/* The same in C:
static void cut_send(void)
{
    uint16_t n;

    IO_SPRITE_SLOT = PATTERN_CUT;
    for (n = 0; n != 512; ++n)
        IO_SPRITE_PATTERN = cut_bytes[n];
}
 */

/* Writes n colours of two bytes from p on. The index is set. */
static void colours_send(const uint8_t *p, uint8_t n) __naked __preserves_regs(iyl,iyh) __z88dk_callee
{
    (void)p; (void)n;
__asm
    pop de
    pop hl
    dec sp
    pop bc                      ; b = n, which is one byte on the stack
    push de
colours_loop:
    ld a,(hl)
    inc hl
    nextreg 0x44,a
    ld a,(hl)
    inc hl
    nextreg 0x44,a
    djnz colours_loop
    ret
__endasm;
}
/* The same in C:
static void colours_send(const uint8_t *p, uint8_t n)
{
    do {
        ZXN_NEXTREGA(REG_PALETTE_VALUE_16, *p++);
        ZXN_NEXTREGA(REG_PALETTE_VALUE_16, *p++);
    } while (--n);
}
 */

static void frame(void)
{
    if (sprites_ready) {
        sprites_send();
        sprites_ready = 0;
    }
    if (cut_ready) {
        cut_send();
        cut_ready = 0;
    }
    if (colours_ready) {
        ZXN_NEXTREG(REG_PALETTE_CONTROL, RPC_SELECT_LAYER_2_PALETTE_0);
        ZXN_NEXTREGA(REG_PALETTE_INDEX, colour_first);
        colours_send(colour_bytes, colour_count);
        colours_ready = 0;
    }
    if (turn_ready) {
        ZXN_NEXTREG(REG_PALETTE_CONTROL, RPC_SELECT_LAYER_2_PALETTE_0);
        ZXN_NEXTREG(REG_PALETTE_INDEX, TURN_INK);
        colours_send(turn_bytes, 24);
        turn_ready = 0;
    }
    sound_frame();
    ++ticks;
}

/* When the work took too long, the next tick does not wait, so the game stays on time. */
void tick(void)
{
    if (last_tick == ticks) {
        sp_far16(view_frame, VIEW);
        while (last_tick == ticks)
            intrinsic_halt();
    } else
        ++ticks_late;
    ++last_tick;
    if ((uint8_t)(ticks - last_tick) > 4)
        last_tick = ticks;
}

void ticks_wait(uint8_t n)
{
    for (; n; --n)
        tick();
}

/* ---- the time of the original, in units of 16 T-states ---- */

static uint16_t owed, frame_units;

void spend(uint16_t n)
{
    while (n >= frame_units) {
        n -= frame_units;
        tick();
    }
    owed += n;
    if (owed >= frame_units) {
        owed -= frame_units;
        tick();
    }
}

void on_pass(void) {}

/* ---- the scenes ---- */

/* The file is before the data of SPO/OGE in the NEX. */
void scenes_load(void)
{
    uint32_t left = SCENES_SIZE;
    uint16_t n;
    uint8_t page = PAGE_SCENES, *to = SP_PTR(WIN_B);

    scenes_bad = sp_nex_data_seek(0 - left);
    while (left && !scenes_bad) {
        n = left > sizeof cut_bytes ? sizeof cut_bytes : (uint16_t)left;
        scenes_bad = sp_nex_data_read(cut_bytes, n) != n;
        ZXN_WRITE_MMU3(page);
        memcpy(to, cut_bytes, n);
        ZXN_WRITE_MMU3(11);
        to += n;
        if (to == SP_PTR(WIN_B + 0x2000)) {
            to = SP_PTR(WIN_B);
            ++page;
        }
        left -= n;
    }
}

/* ---- texts ---- */

void print(uint16_t from, uint8_t n)
{
    print_from = from;
    print_n = n;
    sp_far16(draw_print, VIEW);
}

void print_long(uint16_t from, uint16_t n)
{
    while (n > 200) {
        print(from, 200);
        from += 200;
        n -= 200;
    }
    print(from, (uint8_t)n);
}

void sys_start(void)
{
    uint8_t *table = vectors + (0x20 - ((uint8_t)(uint16_t)vectors & 0x1F));

    hz60 = sp_video_is_60hz();
    frame_units = hz60 ? 3646 : 4368;
    ZXN_WRITE_MMU0(PAGE_CODE);
    ZXN_WRITE_MMU1(PAGE_CODE + 1);
    sound_on = 1;
    sound_quiet();
    sp_irq_im2_on(table, frame);
}
