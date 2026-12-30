/* The picture on Layer 2: scenes, texts and discs.
 *
 * Layer 2 has 320 x 256 pixels in columns: pixel x, y is at y of the 256 bytes x.
 * PAGE_CLEAN has the same scene with nothing on it, so a text can go away. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>

#include "layer2/layer2.h"
#include "view.h"

#define LETTERS       0xEF61U       /* 8 bytes for each code, from code 0 on */
#define SIGNS         0xF059U       /* the codes from 0x90 on: a small Dan */
#define NUMBERS       0xED74U       /* 14 bytes for each: 16 x 7 */
#define DISC_PLACE    0xEDD1U       /* 5 bytes for each disc: column at 3, row at 4 */
#define ROM_FONT      0x3D00

BANK_ARRAY(uint8_t, colours_scene, 512);
uint8_t *scene_colours;

uint8_t *column(uint16_t x)
{
    ZXN_WRITE_MMU2(PAGE_L2 + (uint8_t)(x >> 5));
    return SP_PTR(WIN_A | (uint16_t)((uint8_t)x & 31) << 8);
}

const uint8_t *clean(uint16_t x)
{
    ZXN_WRITE_MMU3(PAGE_CLEAN + (uint8_t)(x >> 5));
    return SP_PTR(WIN_B | (uint16_t)((uint8_t)x & 31) << 8);
}

/* ---- the packed file ---- */

static uint8_t from_page;
static const uint8_t *from;

static void from_start(uint8_t part)
{
    uint32_t at;

    ZXN_WRITE_MMU3(PAGE_SCENES);
    at = *(const uint32_t *)SP_PTR(WIN_B + ((uint16_t)part << 2));
    from_page = PAGE_SCENES + (uint8_t)(at >> 13);
    from = SP_PTR(WIN_B + ((uint16_t)at & 0x1FFF));
    ZXN_WRITE_MMU3(from_page);
}

static uint8_t from_next(void)
{
    uint8_t v = *from++;

    if (from == SP_PTR(WIN_B + 0x2000)) {
        from = SP_PTR(WIN_B);
        ZXN_WRITE_MMU3(++from_page);
    }
    return v;
}

static void from_take(uint8_t *to, uint16_t n)
{
    for (; n; --n)
        *to++ = from_next();
}

/* ---- light ---- */

/* The colours of the scene at a part of their light, from 0 to 8. */
void *draw_fade(uint8_t to)
{
    uint8_t n = 0, a, b, r, g;
    const uint8_t *p = scene_colours;

    light = to;
    ZXN_NEXTREG(REG_PALETTE_CONTROL, RPC_SELECT_LAYER_2_PALETTE_0);
    ZXN_NEXTREG(REG_PALETTE_INDEX, 0);
    do {
        a = *p++;
        b = (a & 3) << 1 | *p++;
        r = (uint8_t)((a >> 5) * to) >> 3;
        g = (uint8_t)((a >> 2 & 7) * to) >> 3;
        b = (uint8_t)(b * to) >> 3;
        ZXN_NEXTREGA(REG_PALETTE_VALUE_16, r << 5 | g << 2 | b >> 1);
        ZXN_NEXTREGA(REG_PALETTE_VALUE_16, b & 1);
    } while (++n);
    return 0;
}

void *draw_blank(void)
{
    uint8_t page;

    for (page = 0; page != 10; ++page) {
        ZXN_WRITE_MMU2(PAGE_L2 + page);
        ZXN_WRITE_MMU3(PAGE_CLEAN + page);
        memcpy(SP_PTR(WIN_A), SP_PTR(WIN_B), 0x2000);
    }
    return 0;
}

/* It leaves the screen dark: draw_fade brings the light. No packed run goes on into the
 * next column. */
void *draw_scene(uint8_t scene)
{
    uint8_t page, n, v, *to;

    draw_fade(0);
    memset(sprite_bytes, 0x40, sizeof sprite_bytes);        /* all off, with a fifth byte */
    sprites_ready = 1;
    from_start((scene << 1) + 1);
    from_take(scene_colours, 512);
    from_start(scene << 1);
    for (page = 0; page != 10; ++page) {
        ZXN_WRITE_MMU2(PAGE_CLEAN + page);
        to = SP_PTR(WIN_A);
        while (to != SP_PTR(WIN_A + 0x2000)) {
            n = from_next();
            if (n & 128) {
                n -= 125;
                v = from_next();
                do
                    *to++ = v;
                while (--n);
            } else {
                do
                    *to++ = from_next();
                while (n--);
            }
        }
    }
    draw_blank();
    return 0;
}

void *draw_start(void)
{
    scene_colours = colours_scene;
    ZXN_WRITE_MMU2(PAGE_WORK);
    memcpy(SP_PTR(WIN_A + WORK_FONT), SP_PTR(ROM_FONT), 96 * 8);
    from_start(PART_DISCS);
    from_take(SP_PTR(WIN_A + WORK_DISCS), 2 * 32 * 28);
    draw_fade(0);
    sp_l2_mode_set(SP_L2_MODE_320, 0);
    sp_l2_320_clip_set(0, 319, 0, 255);
    sp_l2_show();
    return 0;
}

/* ---- texts ---- */

/* The hues of the original's inks. Its texts are black on white, or white on black: here
 * both are white. */
static const uint8_t ink_hues_room[8] = { HUE_WHITE, HUE_BLUE, HUE_RED, HUE_MAGENTA, HUE_GREEN, HUE_CYAN, HUE_YELLOW, HUE_WHITE };
BANK_TABLE(uint8_t, ink_hues);

uint8_t ink_hue(uint8_t ink) { return ink_hues[ink & 7]; }

BANK_ARRAY(uint8_t, letter, 8);

/* A column of a letter: what the scene has, and then the letter with its shadow. */
static void letter_put(uint16_t x, uint8_t y, uint8_t ink)
{
    uint8_t bit, before = 0, k, *to;
    const uint8_t *g;

    for (bit = 128; bit; bit >>= 1, ++x) {
        to = column(x) + y;
        memcpy(to, clean(x) + y, 8);
        for (k = 0, g = letter; k != 8; ++k, ++to, ++g) {
            if (*g & bit)
                *to = ink + (k >> 1);
            else if (before && k && g[-1] & before)
                *to = SHADOW_INK;
        }
        before = bit;
    }
}

void put_letter(uint8_t row, uint8_t col, uint8_t c, uint8_t hue)
{
    if (print_basic) {
        ZXN_WRITE_MMU3(PAGE_WORK);
        memcpy(letter, SP_PTR(WIN_B + WORK_FONT) + ((uint16_t)(uint8_t)(c - ' ') << 3), 8);
    } else if (c < 0x90)
        memcpy(letter, ORIG(LETTERS) + ((uint16_t)c << 3), 8);
    else
        memcpy(letter, ORIG(SIGNS) + ((uint16_t)(uint8_t)(c - 0x90) << 3), 8);
    letter_put(FIELD + ((uint16_t)col << 3), print_basic ? 244 : FIELD + (row << 3), TEXT_INK + (hue << 2) + (hue >= HUE_TURN ? TURN_INK - TEXT_INK - 32 : 0));
}

/* The codes of the ROM's PRINT: 0x10 ink, 0x11 paper, 0x12 flash, 0x13 bright, 0x14
 * inverse, 0x16 row and column, 8 back. What flashes in the original has the hues that
 * take turns here. The blocks from 0x80 on are frames, and the scenes have those. */
void *draw_print(void)
{
    const uint8_t *p;
    uint8_t n = print_n, c, flash = 0;

    if (print_basic) {
        ZXN_WRITE_MMU3(PAGE_BASIC);
        memcpy(cut_bytes, SP_PTR(WIN_B) + print_from, n);
        p = cut_bytes;
    } else
        p = ORIG(print_from);
    while (n) {
        c = *p++;
        --n;
        if (print_basic || c >= ' ') {
            if (print_basic || c < 0x80 || c >= 0x90 && c < 0x91)
                put_letter(print_row, print_col, c, flash ? HUE_TURN : print_hue);
            if (++print_col == 32) {
                print_col = 0;
                ++print_row;
            }
        } else if (c == 8)
            --print_col;
        else if (c == 0x16) {
            print_row = *p++;
            print_col = *p++;
            n -= 2;
        } else {
            if (c == 0x10)
                print_hue = ink_hue(*p);
            else if (c == 0x12)
                flash = *p;
            ++p;
            --n;
        }
    }
    return 0;
}

/* ---- the plate of GAME OVER ---- */

void *draw_box(void)
{
    uint8_t *p, k;
    uint16_t x;

    for (x = 84; x != 236; ++x) {
        p = column(x) + 106;
        memset(p, NIGHT_INK, 34);
        for (k = 0; k != 3; ++k)
            p[k] = p[33 - k] = METAL_INK + 2 - k;
        if (x < 87 || x > 232)
            memset(p + 1, METAL_INK + 1, 32);
    }
    for (x = 88; x != 232; ++x)             /* the text takes its ground from here */
        memset((uint8_t *)clean(x) + 112, NIGHT_INK, 24);
    return 0;
}

/* ---- the discs ---- */

/* The picture of a disc has 0 to 7: the colours of its state. */
void put_disc(uint8_t n, uint8_t state)
{
    const uint8_t *place = ORIG(DISC_PLACE) + (uint16_t)n * 5, *from_, *g;
    uint8_t i, k, y = FIELD + (place[4] << 3), hue, v, *to, bit, half;
    uint16_t x = FIELD + (place[3] << 3), at = WORK_DISCS;

    hue = state < DISC_RED ? state : DISC_RED;
    if (state == DISC_GONE) {
        hue = 7;
        at += 32 * 28;
    }
    hue = DISC_INK + (hue << 3);
    for (i = 0; i != 32; ++i) {
        to = column(x + i) + y;
        ZXN_WRITE_MMU3(PAGE_WORK);
        from_ = SP_PTR(WIN_B) + at;
        for (k = 28; k; --k, ++to) {
            v = *from_++;
            if (v != PIC_TRANSPARENT)
                *to = hue + v;
        }
        at += 28;
    }
    if (state >= DISC_DARK)
        return;
    g = ORIG(NUMBERS) + (state < DISC_RED ? state : DISC_RED) * 14;
    x += 8;
    y += 7;
    for (half = 0; half != 2; ++half, ++g)
        for (bit = 128; bit; bit >>= 1, ++x) {
            to = column(x) + y;
            for (k = 0; k != 14; k += 2, ++to)
                if (g[k] & bit)
                    *to = hue + 7;
        }
}
