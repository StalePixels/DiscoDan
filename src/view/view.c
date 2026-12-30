/* The sprites, and the parts of the picture that change. It reads the state of the rules
 * and never changes it. What the rules move in steps goes there pixel by pixel here. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>

#include "sprite/sprite.h"
#include "view.h"

/* Patterns, in the order that view_start loads them */
#define PATTERN_DAN   0             /* 6 ways of two */
#define PATTERN_RON   12            /* 3 of two */
#define PATTERN_ATOM  18            /* 3 */
#define PATTERN_BLAST 21            /* 3 of two */
#define PATTERN_RUN   27            /* 6 of two */
#define PATTERN_HOLE  39            /* 7 */
#define PATTERN_PAC   46            /* 7 */
#define PATTERN_OWN   53
#define PATTERN_SPARK PATTERN_OWN   /* two sizes */
#define PATTERN_BEAM  (PATTERN_OWN + 2)
#define PATTERN_LASER (PATTERN_OWN + 3)     /* thin to thick */
#define PATTERN_SHADE (PATTERN_OWN + 6)
#define OWN           7
#define PICTURES      35

#define TOP_COLOURS   0xC786U       /* the colour of each letter of the top line */
#define WORD_SCORE    0xC9B1U
#define WORD_LIVES    0xC9BFU
#define SHOT_WAYS     0xEAECU
#define BAR_INKS      0xEAC3U       /* in the text of the bar, one every 6 bytes */

BANK_ARRAY(uint8_t, pattern, 256);
BANK_ARRAY(uint8_t, pic_page, PICTURES);
BANK_ARRAY(uint16_t, pic_off, PICTURES);

static uint8_t *put;
static uint8_t frames;

static void sprite(uint16_t x, uint8_t y, uint8_t n, uint8_t how)
{
    if (put == sprite_bytes + SPRITES * 5)
        return;
    *put++ = (uint8_t)x;
    *put++ = y;
    *put++ = how | (uint8_t)(x >> 8) & 1;
    *put++ = 0xC0 | n;
    *put++ = 0;
}

/* A figure of two patterns, one on the other */
static void figure(uint16_t x, uint8_t y, uint8_t n)
{
    sprite(x, y, n, 0);
    sprite(x, y + 16, n + 1, 0);
}

/* ---- the start ---- */

void *view_start(void)
{
    uint8_t n, slot = 0, i, tiles;
    uint16_t at;
    uint8_t page;

    for (n = 0; n != PICTURES; ++n) {
        pic_get(n, &picture_at);
        pic_page[n] = picture_at.page;
        pic_off[n] = picture_at.off;
        tiles = picture_at.h > 16 ? 2 : 1;
        for (i = 0; i != tiles; ++i) {
            uint16_t rest = (uint16_t)(picture_at.h - (i << 4)) << 4;

            if (rest > 256)
                rest = 256;
            memset(pattern, PIC_TRANSPARENT, 256);
            ZXN_WRITE_MMU3(pic_page[n]);
            memcpy(pattern, SP_PTR(WIN_B) + pic_off[n] + ((uint16_t)i << 8), rest);
            sp_spr_8bpp_pattern_upload(slot++, 1, pattern);
        }
    }
    ZXN_WRITE_MMU3(PAGE_SCENES);
    at = *(const uint16_t *)SP_PTR(WIN_B + PART_SPRITES * 4);
    page = PAGE_SCENES + (uint8_t)*(const uint16_t *)SP_PTR(WIN_B + PART_SPRITES * 4 + 2) * 8 + (uint8_t)(at >> 13);
    at &= 0x1FFF;
    for (n = 0; n != OWN; ++n) {
        for (i = 0; ; ++i, ++at) {
            if (at == 0x2000) {
                at = 0;
                ++page;
            }
            ZXN_WRITE_MMU3(page);
            pattern[i] = *SP_PTR(WIN_B + at);
            if (i == 255)
                break;
        }
        ++at;
        sp_spr_8bpp_pattern_upload(slot++, 1, pattern);
    }
    ZXN_WRITE_MMU3(11);                 /* a read of the card needs it */
    load_palette(SET_CAST, RPC_SELECT_SPRITES_PALETTE_0);
    sp_spr_transparency_set(PIC_TRANSPARENT);
    sp_spr_layers_set(RSLS_SPRITES_VISIBLE | RSLS_SPRITES_OVER_BORDER | RSLS_LAYER_PRIORITY_SLU | 0x40);
    return 0;
}

/* ---- a figure of which a part is there ---- */

/* The rows of picture n from `first` on, with a bright row where it begins. */
static void cut(uint8_t n, uint8_t rows, uint8_t first)
{
    uint16_t skip = (uint16_t)first << 4, size = (uint16_t)rows << 4;
    uint8_t *p, k;

    if (cut_ready)
        return;
    memset(cut_bytes, PIC_TRANSPARENT, 512);
    ZXN_WRITE_MMU3(pic_page[n]);
    memcpy(cut_bytes + skip, SP_PTR(WIN_B) + pic_off[n] + skip, size - skip);
    for (k = 16, p = cut_bytes + skip; k && first; --k, ++p)
        if (*p != PIC_TRANSPARENT)
            *p = (uint8_t)(0x86 + 5 * 16);         /* white, of the last pacman */
    cut_ready = 1;
}

/* ---- from place to place ---- */

/* The next place on the way from a to b: far things go faster. Over 40 it is not a move. */
static uint8_t near_(uint8_t a, uint8_t b, uint8_t shift)
{
    uint8_t d;

    if (a == b)
        return b;
    if (a < b) {
        d = b - a;
        return d > 40 ? b : a + (d >> shift) + (d >> shift != d);
    }
    d = a - b;
    return d > 40 ? b : a - (d >> shift) - (d >> shift != d);
}

/* ---- the panel ---- */

BANK_ARRAY(char, seen_score, 5);
static uint8_t seen_lives, seen_energy, seen_turn, energy_y;

static void top_letter(uint8_t col, uint8_t c)
{
    put_letter(0, col, c, HUE_TURN - 2 + (ORIG(TOP_COLOURS)[col] & 7));
}

/* A column of the bar. Column 16 of the original is its first. */
static void bar_column(uint8_t x, uint8_t on)
{
    uint8_t *to = column(FIELD + x) + energy_y, ink, k;

    if (!on) {
        memset(to, SHADOW_INK, 8);
        return;
    }
    ink = TEXT_INK + (ink_hue(ORIG(BAR_INKS)[((uint8_t)(x - 16) >> 5) * 6]) << 2);
    for (k = 0; k != 8; ++k)
        *to++ = ink + (k >> 1);
}

static void panel(uint8_t energy)
{
    uint8_t k, n;

    for (k = 0; k != 5; ++k)
        if (seen_score[k] != game.score[k]) {
            seen_score[k] = game.score[k];
            top_letter(9 + k, seen_score[k]);
        }
    if (seen_lives != game.lives) {
        seen_lives = game.lives;
        for (k = 0; k != 8; ++k)
            top_letter(24 + k, k < seen_lives ? 0x90 : ' ');
    }
    for (n = 24; seen_energy != energy && n; --n)
        if (seen_energy < energy)
            bar_column(seen_energy++, 1);
        else
            bar_column(--seen_energy, 0);
}

static void panel_start(uint8_t y, uint8_t energy)
{
    uint8_t k;

    energy_y = y;
    print_basic = 0;
    for (k = 0; k != 5; ++k) {
        top_letter(3 + k, ORIG(WORD_SCORE)[k]);
        top_letter(18 + k, ORIG(WORD_LIVES)[k]);
        seen_score[k] = 0;
    }
    seen_lives = 0xFF;
    seen_energy = 16;
    while (seen_energy != energy)
        bar_column(seen_energy++, 1);
}

/* The six hues change places. */
static void turn_show(uint8_t turn)
{
    uint8_t k, j;

    if (seen_turn == turn || turn_ready || light != 8)
        return;
    seen_turn = turn;
    j = (6 - turn % 6) % 6;
    for (k = 0; k != 6; ++k) {
        memcpy(turn_bytes + (k << 3), scene_colours + ((uint16_t)(TURN_INK + (j << 2)) << 1), 8);
        if (++j == 6)
            j = 0;
    }
    turn_ready = 1;
}

/* ---- the reactor ---- */

BANK_ARRAY(uint8_t, seen_disc, DISCS + 1);
BANK_ARRAY(uint8_t, atom_x, ATOMS + 1);
BANK_ARRAY(uint8_t, atom_y, ATOMS + 1);
static uint8_t dan_x, dan_y;

static void reactor_scene(void)
{
    uint8_t n;

    draw_scene(SCENE_REACTOR);
    for (n = 1; n <= DISCS; ++n)
        put_disc(n, seen_disc[n] = reactor.disc[n].state);
    panel_start(FIELD + 16, 0xF0);
    memset(atom_x, 255, ATOMS + 1);     /* so they do not come from somewhere */
    memset(atom_y, 255, ATOMS + 1);
}

/* How a disc looks: some states look the same. */
static uint8_t disc_look(uint8_t state)
{
    return state == DISC_BLOWS || state == DISC_FLASH ? DISC_RED : state;
}

static void discs_show(void)
{
    uint8_t n, s, todo = 3;

    for (n = 1; n <= DISCS && todo; ++n) {
        s = disc_look(reactor.disc[n].state);
        if (s == seen_disc[n])
            continue;
        seen_disc[n] = s;
        put_disc(n, s);
        --todo;
    }
}

static void shot_show(void)
{
    const uint8_t *way = ORIG(reactor.shot_way);
    uint8_t first = 0, end = way[2], n, x = reactor.shot_x0, y = reactor.shot_y0;

    if (reactor.shot > end)
        end = (end << 1) - reactor.shot;
    else
        first = end - reactor.shot;
    for (n = 0; n != end; ++n, x += way[3], y += way[4])
        if (n >= first)
            sprite(FIELD - 7 + (uint16_t)x, FIELD - 7 + y, PATTERN_SPARK + ((n ^ frames >> 1) & 1), 0);
}

static void robot_show(void)
{
    uint8_t y = reactor.robot_y, rows = 24, n = reactor.robot_frame - 1;

    if (reactor.robot_up) {
        rows = 24 - reactor.robot_up;
        y -= reactor.robot_up;
    } else if (reactor.robot_down) {
        rows = reactor.robot_down;
        y += rows - 23;
    } else if (reactor.robot_gone)
        return;
    if (rows == 24)
        figure(FIELD + (uint16_t)reactor.robot_x, FIELD + y, PATTERN_RON + (n << 1));
    else {
        cut(6 + n, 24, 24 - rows);
        figure(FIELD + (uint16_t)reactor.robot_x, FIELD + y, PATTERN_CUT);
    }
}

static void reactor_show(void)
{
    uint8_t n, y;
    atom_t *a;

    discs_show();
    panel(game.energy < 16 ? 16 : game.energy);
    dan_x = near_(dan_x, reactor.x, 1);
    dan_y = near_(dan_y, reactor.y, 1);
    if (reactor.shot)
        shot_show();
    if (reactor.blast)
        figure(FIELD + (uint16_t)dan_x, FIELD + dan_y, PATTERN_BLAST - 2 + (reactor.blast << 1));
    else if (reactor.shown)
        figure(FIELD + (uint16_t)dan_x, FIELD + dan_y, PATTERN_DAN - 2 + (reactor.dir << 1));
    for (n = 1, a = reactor.atom + 1; n <= game.atoms; ++n, ++a) {
        atom_x[n] = near_(atom_x[n], a->x, 2);
        atom_y[n] = near_(atom_y[n], a->y, 2);
        sprite(FIELD + (uint16_t)atom_x[n], FIELD + atom_y[n], PATTERN_ATOM - 1 + a->frame, 0);
    }
    if (reactor.robot_frame)
        robot_show();
    if (reactor.beam && reactor.beam_end)
        for (n = 0, y = FIELD + 16 + reactor.beam_end; y >= 38; y -= 16, ++n)
            sprite(FIELD + (uint16_t)reactor.x, y - 32, PATTERN_BEAM, frames & 2 ? SP_SPR_YMIRROR : 0);
}

/* ---- the tunnel ----
 *
 * tools/art/scenes.py has the shape. A place in depth is a number of steps: 0 is far, 7 is
 * where Dan runs, and 10 is behind the player. 256 is one step. At depth t the tunnel is
 * 1.35^(t - 7.4) times 138 x 60 pixels from its middle to its walls. */
#define MIDDLE_X      160
#define MIDDLE_Y      120
#define FACE          62            /* indexes of a face: 6 for each step */

BANK_ARRAY(uint8_t, depth, 176);    /* the scale at t / 16, where 128 is 1 */
BANK_ARRAY(uint8_t, ring_colours, 3 * 2 * 9 * 2);
BANK_ARRAY(tunnel_t, seen_room, 1);
#define seen (*seen_room)

static uint16_t run;                /* how far Dan has come, for the picture */
static uint8_t was_steps;
static int16_t pac_lane;

static const uint8_t ring_inks_room[18] = {     /* red, green, blue: the wide rings and the others */
    0, 5, 6,  6, 0, 5,              /* floor */
    0, 4, 6,  5, 0, 5,              /* walls */
    0, 3, 5,  4, 0, 4 };            /* ceiling */
BANK_TABLE(uint8_t, ring_inks);

static void tunnel_tables(void)
{
    uint8_t n, k, r, g, b, *to = ring_colours;
    const uint8_t *ink = ring_inks;
    uint16_t scale = 3556;          /* 1.35^-7.4, where 32768 is 1 */

    for (n = 0; n != 176; ++n) {
        depth[n] = scale >= 0xFE00 ? 254 : (uint8_t)(scale >> 8);
        if (scale < 0xFD00)
            scale += (uint16_t)((uint32_t)scale * 1240 >> 16);
    }
    for (n = 0; n != 6; ++n, ink += 3)
        for (k = 0; k != 9; ++k) {
            r = (uint8_t)(ink[0] * k + 3) / 7;
            g = (uint8_t)(ink[1] * k + 3) / 7;
            b = (uint8_t)(ink[2] * k + 3) / 7;
            if (r > 7) r = 7;
            if (g > 7) g = 7;
            if (b > 7) b = 7;
            if (r == 7 && !g && b > 5) b = 5;
            *to++ = r << 5 | g << 2 | b >> 1;
            *to++ = b & 1;
        }
}

static void tunnel_scene(void)
{
    tunnel_tables();
    draw_scene(SCENE_TUNNEL);
    panel_start((uint8_t)(FIELD + 160), 16);
    run = 0;
    was_steps = 0;
    pac_lane = 0;
    memcpy(&seen, &tunnel, sizeof seen);
    dan_x = 0;
}

static const uint8_t portal_room[8] = { 0xFF, 1, 0xFC, 1, 0x9F, 1, 0xFF, 1 };
BANK_TABLE(uint8_t, portal);

static void rings_show(void)
{
    uint8_t k, level, face, *to = colour_bytes, gate, dark, wide;
    uint16_t phase, start;
    const uint8_t *from, *ink;

    if (colours_ready)
        return;
    start = 768 - run % 768;
    gate = tunnel.exit > 1 ? tunnel.exit * 6 : 0;
    dark = tunnel.dark == 8 ? FACE : tunnel.dark * 6;
    for (face = 0; face != 3; ++face) {
        ink = ring_colours + face * 36;
        for (k = 0, phase = start; k != FACE; ++k) {
            if (phase >= 768)
                phase -= 768;
            if (k < dark) {
                *to++ = 0;
                *to++ = 0;
            } else if (k < gate) {
                from = portal + ((frames + k & 12) >> 1);
                *to++ = *from++;
                *to++ = *from;
            } else {
                wide = phase >= 256;
                level = k >> 3;
                if ((uint8_t)phase < 44)            /* the joint between two rings */
                    level = level > 1 ? level - 2 : 0;
                else if ((uint8_t)phase >= 212)
                    ++level;
                from = ink + (level << 1);
                if (!wide)
                    from += 18;
                *to++ = *from++;
                *to++ = *from;
            }
            phase += 43;
        }
    }
    from = scene_colours + 186 * 2;
    memcpy(to, from, 12);
    if (tunnel.edge && !(frames & 2))
        for (k = 1; k != 6; ++k)
            memcpy(to + (k << 1), scene_colours + ((uint16_t)(uint8_t)(TEXT_INK + (tunnel.edge & 7) * 4) << 1), 2);
    if (tunnel.dark)
        memset(to, 0, 12);
    colour_first = 0;
    colour_count = 192;
    colours_ready = 1;
}

/* lane is the place at Dan's depth, from the middle. */
static uint16_t lane_x(int16_t lane, uint8_t scale)
{
    return (uint16_t)(MIDDLE_X + ((lane + (lane >> 3)) * (int16_t)scale >> 7));
}

static uint8_t floor_y(uint8_t scale) { return MIDDLE_Y + (uint8_t)((uint16_t)60 * scale >> 7); }

static uint8_t part;                /* of a step: 0 to 255 */

/* The scale of a thing at a stage. It is on its way to the next one. */
static uint8_t scale_at(uint8_t stage) { return depth[(uint8_t)((stage << 4) + (part >> 4))]; }

static void laser_show(void)
{
    uint8_t scale = scale_at(seen.laser + 1), n, y, thick;
    uint16_t x, half = (uint16_t)138 * scale >> 7, end;

    thick = seen.laser < 3 ? 0 : seen.laser < 5 ? 1 : 2;
    y = floor_y(scale) - (scale >> 4) - 8;
    if (half > 159)
        half = 159;
    x = MIDDLE_X - half;
    end = MIDDLE_X + half - 32;
    for (n = 12; n; --n, x += 32) {
        if (x > end)
            x = end;
        sprite(x, y, PATTERN_LASER + thick, 0);
        put[-1] = SP_SPR_XSCALE_2X;
        if (x == end)
            break;
    }
}

static void pac_show(void)
{
    uint8_t scale = scale_at(seen.pac), n = seen.pac, k;
    int16_t lane = (int16_t)(((uint16_t)seen.pac_col << 3) + 8) - 128, d;

    lane = lane * 7 / (int16_t)n;
    d = lane - pac_lane;
    pac_lane += seen.pac == 1 ? d : d / 4;
    if (part > 128 && n < 7)
        ++n;
    k = seen.pac_ink;               /* 0, 1, 2, 4, 6, 7: black, blue, red, green, yellow, white */
    k = k < 3 ? k : k == 4 ? 3 : k - 2;
    sprite(lane_x(pac_lane, scale) - 8, floor_y(scale) - (scale >> 4) - 9, PATTERN_PAC - 1 + n, k << 4);
}

static void holes_show(void)
{
    uint8_t n, scale, k;
    hole_t *h;

    for (n = 0, h = seen.hole; n != HOLES; ++n, ++h) {
        if (!h->stage)
            continue;
        scale = scale_at(h->stage);
        k = h->stage;
        if (part > 128 && k < 7)
            ++k;
        sprite(lane_x((int8_t)h->way * 48, scale) - 8, floor_y(scale) - 4, PATTERN_HOLE - 1 + k, 0);
    }
}

static void tunnel_show(void)
{
    uint8_t n, x;
    int16_t late;
    uint16_t want;

    panel(tunnel.energy == 1 ? 16 : 15 + tunnel.energy);
    /* While a step is not complete, the things keep the places that they had. */
    if (!tunnel.busy) {
        memcpy(&seen, &tunnel, sizeof seen);
        want = ((uint16_t)seen.steps << 8) + (uint8_t)((12 - seen.step) * 21);
    } else
        want = (uint16_t)(uint8_t)(seen.steps + 1) << 8;
    late = (int16_t)(want - run);
    if (late > 600 || late < -600)
        run = want;
    else
        run += 14 + late / 8;
    late = (int16_t)(run - ((uint16_t)seen.steps << 8));
    part = late < 0 ? 0 : late > 255 ? 255 : (uint8_t)late;
    rings_show();
    if (tunnel.dark)
        return;
    x = tunnel.col << 3;
    dan_x = near_(dan_x, x, 2);
    dan_y = near_(dan_y, 175 - tunnel.y, 1);
    n = tunnel.col < 10 ? 0 : tunnel.col < 22 ? 2 : 4;
    if (tunnel.jump ? tunnel.leg : run >> 7 & 1)
        ++n;
    if (seen.pac == 7)                  /* it is as near as he is, and in front of him */
        pac_show();
    if (!tunnel.fall)
        figure(FIELD + (uint16_t)dan_x, FIELD + dan_y, PATTERN_RUN + (n << 1));
    else if (tunnel.fall < 25) {
        cut(15 + n, 25, tunnel.fall);
        figure(FIELD + (uint16_t)dan_x, FIELD + dan_y, PATTERN_CUT);
    }
    if (tunnel.fall != 25)
        sprite(FIELD + (uint16_t)dan_x, 169, PATTERN_SHADE, 0);
    if (seen.pac && seen.pac != 7)
        pac_show();
    if (seen.laser)
        laser_show();
    holes_show();
}

/* ---- everybody, on the last page of the briefing ---- */

static const uint8_t beat_room[4] = { 0, 1, 2, 1 };
BANK_TABLE(uint8_t, beat);

static void cast_show(void)
{
    uint8_t n = frames >> 3;

    figure(FIELD + 24, FIELD + 40, PATTERN_DAN + (uint8_t)(n % 6 << 1));
    figure(FIELD + 216, FIELD + 40, PATTERN_RON + (uint8_t)(n % 3 << 1));
    sprite(FIELD + 88, FIELD + 88, PATTERN_PAC + 5 + (n >> 1 & 1), 4 << 4);
    sprite(FIELD + 152, FIELD + 88, PATTERN_PAC + 6 - (n >> 1 & 1), 1 << 4);
    sprite(FIELD + 80, (uint8_t)(FIELD + 144), PATTERN_ATOM + beat[n & 3], 0);
    sprite(FIELD + 120, (uint8_t)(FIELD + 144), PATTERN_ATOM + beat[n + 1 & 3], 0);
    sprite(FIELD + 160, (uint8_t)(FIELD + 144), PATTERN_ATOM + beat[n + 2 & 3], 0);
}

/* ---- a picture ---- */

static uint8_t seen_playing;

void *view_frame(void)
{
    ++frames;
    if (playing != seen_playing) {
        seen_playing = playing;
        if (playing == PLAY_TUNNEL)
            tunnel_scene();
        else if (playing == PLAY_REACTOR)
            reactor_scene();
        if (playing != PLAY_NONE)
            draw_fade(8);
        seen_turn = 0xFF;
    }
    if (sprites_ready)
        return 0;
    put = sprite_bytes;
    turn_show(playing == PLAY_NONE ? tune_beat >> 1 : lights_turn);
    if (playing == PLAY_TUNNEL)
        tunnel_show();
    else if (playing == PLAY_REACTOR)
        reactor_show();
    else if (cast_on)
        cast_show();
    while (put != sprite_bytes + SPRITES * 5) {
        put[3] = 0x40;                  /* off, with its fifth byte */
        put += 5;
    }
    sprites_ready = 1;
    return 0;
}
