/* The sound, on the three AY chips. The interrupt writes all of it, once a frame.
 *
 * Chip 1 has the tune: the two voices of the original's data, and a bass of our own. Chip 2
 * has an echo and the drums in the menu, and sweeps in the game. Chip 3 has the tones of the
 * rules, as the original's beeper has them, and noise. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>
#include <intrinsic.h>

#include "game.h"

#define TUNE          0xF8F7U       /* 4 bytes for each note: two periods, and how long */
#define CHIP_REGS     11
#define LEVEL(n)      ((uint8_t)((n) << 4))

typedef struct {
    uint16_t tone[3];
    uint8_t noise, mix;
    uint8_t level[3];
} chip_t;

static chip_t chip[3];

uint8_t sound_on;
uint16_t tune_notes;
volatile uint8_t tune_beat;

/* ---- to the chips ---- */

static void chips_send(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld hl,_chip
    ld a,0xFF                   ; chip 1, both sides
chips_next:
    ld bc,0xFFFD
    out (c),a
    ld d,a
    ld e,0
chips_loop:
    ld b,0xFF
    out (c),e
    ld b,0xBF
    ld a,(hl)
    inc hl
    out (c),a
    inc e
    ld a,e
    cp a,11
    jr nz,chips_loop
    ld a,d
    dec a
    cp a,0xFC
    jr nz,chips_next
    ret
__endasm;
}
/* The same in C:
static void chips_send(void)
{
    const uint8_t *p = (const uint8_t *)chip;
    uint8_t n, r;

    for (n = 0xFF; n != 0xFC; --n) {
        IO_FFFD = n;
        for (r = 0; r != CHIP_REGS; ++r) {
            IO_FFFD = r;
            IO_BFFD = *p++;
        }
    }
}
 */

/* ---- a voice that fades ---- */

typedef struct {
    uint16_t tone;
    int16_t slide;                  /* for each frame */
    uint8_t level;                  /* 16 for each step of the AY */
    uint8_t fade;                   /* for each frame */
} voice_t;

static uint8_t voice_step(voice_t *v)
{
    uint8_t l = v->level;

    v->tone += v->slide;
    v->level = l > v->fade ? l - v->fade : 0;
    return l >> 4;
}

/* ---- the tune ----
 *
 * The original counts: a voice changes the speaker every n turns of a loop of 119 T-states.
 * So its period is n * 7.54 of the AY, and 4500 turns are a sixteenth. */
static uint8_t tune_on;
static uint16_t tune_at, tune_left, beat_left;
static voice_t lead[2], bass, echo, kick, drum;
static uint16_t echo_tone;

#define UNITS(turns)  ((turns) + ((turns) >> 6) * 55)      /* of 64 T-states */
#define SIXTEENTH     8367

static uint16_t period(uint8_t n) { return (uint16_t)n * 241 >> 5; }

/* The bass goes up and down an octave, over G and then D. */
static const uint8_t bass_line[16] = { 1, 0, 2, 0, 1, 0, 2, 1, 1, 0, 2, 0, 1, 0, 2, 2 };

static void beat_step(void)
{
    uint8_t n = tune_beat & 15, bar = tune_beat >> 4 & 3;
    uint16_t root = bar == 3 && n >= 8 ? 1510 : 1131;

    if (bass_line[n]) {
        bass.tone = bass_line[n] == 1 ? root << 1 : root;
        bass.level = LEVEL(13);
        bass.fade = 10;
    }
    if (!(n & 3)) {                     /* four on the floor */
        kick.tone = 500;
        kick.slide = 260;
        kick.level = LEVEL(15);
        kick.fade = 34;
    }
    if ((n & 7) == 4) {                 /* clap */
        drum.tone = 9;
        drum.level = LEVEL(13);
        drum.fade = 26;
    } else if ((n & 3) == 2) {          /* open hat */
        drum.tone = 2;
        drum.level = LEVEL(11);
        drum.fade = 16;
    } else if (n & 1) {
        drum.tone = 1;
        drum.level = LEVEL(8);
        drum.fade = 44;
    }
    echo.tone = echo_tone;
    echo.level = echo_tone ? LEVEL(8) : 0;
    echo.fade = 3;
    ++tune_beat;
}

static void note_next(void)
{
    const uint8_t *p = ORIG(tune_at);
    uint16_t turns = p[2] | (uint16_t)p[3] << 8;

    if (!turns) {
        tune_at = TUNE;
        p = ORIG(TUNE);
        turns = p[2] | (uint16_t)p[3] << 8;
    }
    tune_at += 4;
    tune_left += UNITS(turns);
    echo_tone = lead[0].tone;
    if (tune_notes)
        --tune_notes;
    if (p[0] | p[1]) {
        lead[0].tone = period(p[0]);
        lead[1].tone = period(p[1]);
        lead[0].level = lead[1].level = LEVEL(14);
        lead[0].fade = lead[1].fade = turns > 5000 ? 5 : 8;
    } else {
        lead[0].fade = lead[1].fade = 60;
        echo_tone = 0;
    }
}

static void tune_frame(void)
{
    uint16_t passed = hz60 ? 911 : 1092;
    uint8_t n;

    if (tune_left < passed)
        note_next();
    tune_left -= passed;
    if (beat_left < passed) {
        beat_left += SIXTEENTH;
        beat_step();
    }
    beat_left -= passed;
    for (n = 0; n != 2; ++n) {
        chip[0].tone[n] = lead[n].tone;
        chip[0].level[n] = voice_step(lead + n);
    }
    chip[0].tone[2] = bass.tone;
    chip[0].level[2] = voice_step(&bass);
    chip[0].mix = 0x38;
    chip[1].tone[0] = echo.tone;
    chip[1].level[0] = voice_step(&echo);
    chip[1].tone[1] = kick.tone;
    chip[1].level[1] = voice_step(&kick);
    chip[1].noise = (uint8_t)drum.tone;
    chip[1].level[2] = voice_step(&drum);
    chip[1].mix = 0x1C;                 /* tones on A and B, noise on C */
}

void tune_start(void)
{
    intrinsic_di();
    tune_at = TUNE;
    tune_left = beat_left = 0;
    tune_beat = 0;
    memset(lead, 0, sizeof lead);
    echo_tone = 0;
    tune_on = 1;
    intrinsic_ei();
}

void tune_stop(void)
{
    intrinsic_di();
    tune_on = 0;
    memset(chip, 0, sizeof chip);
    intrinsic_ei();
}

/* ---- the game ---- */

static voice_t blip[2], sweep[3], hiss;
static uint8_t blip_turn, sweep_turn;

/* A tone of the original: a period of 8 * pitch + 236 T-states. It fades here. Two voices
 * take turns, so one is not cut off by the next. */
void on_tone(uint16_t cycles, uint16_t pitch)
{
    voice_t *v = blip + blip_turn;

    blip_turn ^= 1;
    intrinsic_di();
    v->tone = (pitch >> 2) + 7;
    v->slide = 0;
    v->level = cycles < 4 ? LEVEL(9) : LEVEL(11);
    v->fade = cycles > 30 ? 4 : 28;
    intrinsic_ei();
}

/* What happened: a sweep, and noise. */
typedef struct {
    uint16_t tone;
    int8_t slide;
    uint8_t level, fade;
    uint8_t noise, noise_level, noise_fade;
} fx_t;

static const fx_t fxs[] = {
    { 240, -6, 12, 12,  0, 0, 0 },      /* LAND */
    { 110, -3, 13, 6,   0, 0, 0 },      /* GREEN */
    { 40, 6, 13, 14,    2, 9, 30 },     /* SHOT */
    { 90, 22, 14, 7,    6, 13, 12 },    /* HIT */
    { 700, -12, 10, 4,  0, 0, 0 },      /* RON */
    { 900, 60, 15, 6,   28, 15, 4 },    /* BLOWS */
    { 500, 9, 11, 3,    18, 12, 3 },    /* BURN */
    { 200, 14, 14, 5,   20, 14, 6 },    /* DIES */
    { 1200, -9, 11, 2,  0, 0, 0 },      /* BEAM */
    { 170, -1, 13, 3,   0, 0, 0 },      /* LEVEL */
    { 420, -14, 12, 9,  0, 0, 0 },      /* LEAP */
    { 600, 40, 14, 8,   24, 14, 9 },    /* HOLE */
    { 60, 1, 10, 3,     1, 8, 5 },      /* LASER */
    { 900, -8, 10, 3,   0, 0, 0 },      /* PAC */
    { 150, 12, 14, 3,   16, 11, 5 },    /* FALL */
    { 800, -20, 12, 7,  4, 9, 12 },     /* EXIT */
};

void on_fx(uint8_t n)
{
    const fx_t *f = fxs + n;
    voice_t *v = sweep + sweep_turn;

    if (++sweep_turn == 3)
        sweep_turn = 0;
    intrinsic_di();
    v->tone = f->tone;
    v->slide = f->slide;
    v->level = f->level << 4;
    v->fade = f->fade;
    if (f->noise_level) {
        hiss.tone = f->noise;
        hiss.level = f->noise_level << 4;
        hiss.fade = f->noise_fade;
    }
    intrinsic_ei();
}

static void game_frame(void)
{
    uint8_t n;

    for (n = 0; n != 3; ++n) {
        chip[1].level[n] = voice_step(sweep + n);
        if (sweep[n].tone < 8 || sweep[n].tone > 4000)
            sweep[n].slide = 0;
        chip[1].tone[n] = sweep[n].tone;
    }
    chip[1].mix = 0x38;
    for (n = 0; n != 2; ++n) {
        chip[2].tone[n] = blip[n].tone;
        chip[2].level[n] = voice_step(blip + n);
    }
    chip[2].noise = (uint8_t)hiss.tone;
    chip[2].level[2] = voice_step(&hiss);
    chip[2].mix = 0x1C;
}

void sound_quiet(void)
{
    ZXN_WRITE_REG(REG_PERIPHERAL_3, ZXN_READ_REG(REG_PERIPHERAL_3) | 0x02);     /* three chips */
    intrinsic_di();
    memset(chip, 0, sizeof chip);
    memset(blip, 0, sizeof blip);
    memset(sweep, 0, sizeof sweep);
    memset(&hiss, 0, sizeof hiss);
    intrinsic_ei();
}

void sound_frame(void)
{
    uint8_t n;

    if (tune_on)
        tune_frame();
    if (playing)
        game_frame();
    else if (!tune_on)
        memset(chip, 0, sizeof chip);
    if (!sound_on)
        for (n = 0; n != 3; ++n)
            memset(chip[n].level, 0, 3);
    chips_send();
}
