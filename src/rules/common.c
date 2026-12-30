/* What the reactor and the tunnel share. */
#include <string.h>

#include "rules.h"

/* A number from 0 to n - 1. There are 256 seeds, one after the other. */
uint8_t rules_random(uint8_t n)
{
    uint8_t s = game.seed;
    uint16_t t = (uint16_t)s * 75 + 75;

    game.seed = (uint8_t)(t % 257 - 1);
    return (uint8_t)((uint16_t)n * s >> 8);
}

void rules_delay(uint16_t n)
{
    while (n > 0x4000) {
        spend(0x7C00);
        n -= 0x4000;
    }
    spend(n * 2 - (n >> 4));
}

/* The ROM's beeper: a cycle needs 8 T-states for each unit of the pitch, and 236 more. */
void rules_tone(uint16_t cycles, uint16_t pitch)
{
    on_tone(cycles, pitch);
    ++cycles;
    pitch = (pitch >> 1) + 15;
    while (cycles > 32) {
        spend(pitch * 32);
        cycles -= 32;
    }
    spend(pitch * cycles);
}

void rules_new(void)
{
    playing = PLAY_NONE;
    game.disc_time = 60;
    game.robot_odds = 250;
    game.lives = 5;
    memset(game.score, '0', 5);
    game.holes = 0;
    reactor.jump = 0;
    reactor.shot = 0;
    game.atoms = 0;
    game.pac_odds = 50;
    bonus = 0;
}

/* [C9D0] */
void score_add(uint8_t n)
{
    uint8_t k;

    for (; n; --n)
        for (k = 5; k--; ) {
            if (game.score[k] != '9') {
                ++game.score[k];
                break;
            }
            game.score[k] = '0';
        }
}

/* [BC74] H holds the game: until another key is down. */
void hold(void)
{
    uint8_t k;

    do
        spend(300);
    while (key_code() == 'H');
    do {
        spend(300);
        k = key_code();
    } while (k == 0 || k == 'H');
}
