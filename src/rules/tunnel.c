/* The tunnel to the reactor. Dan runs, and holes, a laser and a pacman come nearer. */
#include "inside.h"

#define PAC_LIMITS    0xDBE5U       /* the first and last column for each stage */

/* The time of the original's code, in units of 16 T-states */
#define T_ROW         45
#define T_DAN         (25 * T_ROW)
#define T_HOLE        (8 * T_ROW)
#define T_PAC         (16 * T_ROW)
#define T_KEY         42
#define T_LIGHTS      185
#define T_RINGS       3680
#define T_BIT         330           /* a bit of energy on the screen */
#define T_SCORE       1350
#define T_LASER       45            /* for each column of it */

#define RUN_Y         0x37          /* where he runs */

/* [DDFC] */
static void energy_less(void)
{
    if (tunnel.energy == 1) {
        tunnel.dead = 1;
        return;
    }
    --tunnel.energy;
    spend(T_BIT);
    rules_tone(8, 150);
}

static uint8_t beside(uint8_t col)  /* Dan is there, or one column away */
{
    return tunnel.col == col || tunnel.col == (uint8_t)(col - 1) || tunnel.col == (uint8_t)(col + 1);
}

/* [D7DA] a hole takes energy */
static void hole_check(void)
{
    uint8_t n, k;
    hole_t *h;

    if (tunnel.jump)
        return;
    for (n = 0, h = tunnel.hole; n != game.holes; ++n, ++h) {
        if (h->stage != 7 || !beside(h->col))
            continue;
        on_fx(FX_HOLE);
        for (k = 8; k; --k) {
            tunnel.edge = k;
            rules_delay(400);
        }
        for (k = 8; k; --k) {
            energy_less();
            if (tunnel.dead)
                return;
        }
        return;
    }
}

/* [D72B] */
static void holes_step(void)
{
    uint8_t n;
    hole_t *h;

    for (n = 0, h = tunnel.hole; n != game.holes; ++n, ++h) {
        if (!h->stage)
            continue;
        spend(2 * T_HOLE);
        h->y -= 8;
        h->col += h->way;
        if (++h->stage == 8) {
            h->stage = 0;
            --tunnel.holes_out;
        }
    }
    if (tunnel.holes_out == game.holes || tunnel.exit)
        return;
    tunnel.hole_turn ^= 1;
    if (!tunnel.hole_turn)
        return;
    for (n = 0, h = tunnel.hole; n != game.holes; ++n, ++h)
        if (!h->stage) {
            h->way = rules_random(5) - 2;
            h->col = 0x0F;
            h->y = 0x53;
            h->stage = 1;
            spend(T_HOLE);
            return;
        }
}

/* [D941] */
static void laser_step(void)
{
    if (!tunnel.laser) {
        if (tunnel.exit || rules_random(15))
            return;
        tunnel.laser = 1;
        on_fx(FX_LASER);
    } else if (++tunnel.laser == 7) {
        tunnel.laser = 0;
        return;
    }
    spend(T_LASER * 6 * (tunnel.laser * 4 + 3));
    if (tunnel.laser == 6 && tunnel.y < 0x19 + 0x2A)
        tunnel.dead = 1;
}

/* [DB18] */
static void pac_step(void)
{
    uint8_t col;
    const uint8_t *limit;

    if (!tunnel.pac) {
        if (tunnel.exit || rules_random(game.pac_odds))
            return;
        do
            col = rules_random(8);
        while (col == 3 || col == 5);
        tunnel.pac_ink = col;
        tunnel.pac = 1;
        on_fx(FX_PAC);
        tunnel.pac_col = 0x0F;
        tunnel.pac_y = 0x5F;
    } else {
        if (++tunnel.pac == 8) {
            tunnel.pac = 0;
            return;
        }
        col = tunnel.pac_col;
        if (col < tunnel.col)
            col += 2;
        else if (col != tunnel.col)
            col -= 2;
        limit = ORIG(PAC_LIMITS) + (tunnel.pac << 1);
        if (col > limit[0] && col <= limit[1])
            tunnel.pac_col = col;
        tunnel.pac_y -= 8;
    }
    if (tunnel.pac == 7 && tunnel.y < 0x19 + 0x2D && beside(tunnel.pac_col))
        tunnel.dead = 1;
    spend(2 * T_PAC);
    rules_tone(5, (uint16_t)tunnel.pac_y << 2);
    rules_tone(7, 300);
}

/* [D324] everything comes a step nearer */
static void step(void)
{
    tunnel.busy = 1;
    ++tunnel.steps;
    spend(T_RINGS);
    if (tunnel.exit)
        ++tunnel.exit;
    spend(T_DAN);
    holes_step();
    laser_step();
    pac_step();
    spend(2 * T_DAN);
    tunnel.busy = 0;
    if (tunnel.jump)
        return;
    tunnel.leg ^= 1;
    rules_tone(3, 300);
}

/* [D36E] */
static void jump_step(void)
{
    spend(T_DAN);
    tunnel.y += tunnel.jump < 9 ? 3 : 0xFD;
    spend(2 * T_DAN);
    rules_tone(2, (uint16_t)tunnel.y << 2);
    if (++tunnel.jump != 17)
        return;
    tunnel.jump = 0;
    energy_less();
    energy_less();
}

enum { DO_NOTHING, DO_LEFT, DO_RIGHT, DO_JUMP };

static uint8_t demo_moves(void)
{
    uint8_t n;
    hole_t *h;

    if (tunnel.pac == 5 || tunnel.laser == 5)
        return DO_JUMP;
    if (!tunnel.demo_steps)         /* [D825] a hole that comes at him */
        for (n = 0, h = tunnel.hole; n != game.holes; ++n, ++h) {
            if (h->stage < 6 || !beside(h->col))
                continue;
            tunnel.demo_steps = 3;
            if (h->col == tunnel.col) {
                tunnel.demo_way = rules_random(2);
                tunnel.demo_steps = 5;
            } else
                tunnel.demo_way = h->col == (uint8_t)(tunnel.col + 1) ? 1 : 0;
            break;
        }
    if (!tunnel.demo_steps) {
        if (rules_random(30) >= 2)
            return DO_NOTHING;
        tunnel.demo_steps = 3;
        tunnel.demo_way = rules_random(2);
    }
    --tunnel.demo_steps;
    return tunnel.demo_way == 1 ? DO_RIGHT : DO_LEFT;
}

static uint8_t moves(void)
{
    uint8_t k;

    switch (game.mode) {
    case MODE_KEYS:
        spend(T_KEY);
        k = key_code();
        return k == 'Q' ? DO_LEFT : k == 'W' ? DO_RIGHT : k == 'P' ? DO_JUMP : DO_NOTHING;
    case MODE_CURSOR:
        spend(T_KEY);
        k = key_code();
        return k == '5' ? DO_LEFT : k == '8' ? DO_RIGHT : k == '7' ? DO_JUMP : DO_NOTHING;
    case MODE_DEMO:
        return demo_moves();
    }
    k = joystick();
    return k & JOY_RIGHT ? DO_RIGHT : k & JOY_LEFT ? DO_LEFT : k & JOY_UP ? DO_JUMP : DO_NOTHING;
}

/* A part of a second: a pass of the original's loop. Returns 1 when Dan is dead. */
static uint8_t pass(void)
{
    if (tunnel.dead)
        return 1;
    if (!--tunnel.pass) {
        tunnel.pass = 3;
        hole_check();
        tunnel.edge = 0;
        if (tunnel.dead)
            return 1;
        if (tunnel.jump)
            jump_step();
        ++lights_turn;
        spend(T_LIGHTS);
        if (!tunnel.jump)
            switch (moves()) {
            case DO_LEFT:
                spend(2 * T_DAN);
                if (tunnel.col != 2)
                    --tunnel.col;
                spend(T_DAN);
                break;
            case DO_RIGHT:
                spend(2 * T_DAN);
                if (tunnel.col != 28)
                    ++tunnel.col;
                spend(T_DAN);
                break;
            case DO_JUMP:
                tunnel.jump = 1;
                on_fx(FX_LEAP);
                jump_step();
            }
    }
    if (!--tunnel.step) {
        tunnel.step = 12;
        step();
        if (tunnel.exit == 10)
            return 0;
    }
    rules_delay(2100);
    if (tunnel.length)
        --tunnel.length;
    else if (!tunnel.exit)
        tunnel.exit = 2;
    return 0;
}

static void dies(void)              /* [DD59] */
{
    --game.lives;
    on_fx(FX_FALL);
    spend(T_SCORE);
    for (tunnel.fall = 0; tunnel.fall != 25; ++tunnel.fall) {
        spend(T_ROW);
        rules_tone(80, 150);
        ++lights_turn;
        spend(T_LIGHTS);
    }
    tunnel.dead = 0;
    tunnel.jump = 0;
    tunnel.col = 0x0F;
    tunnel.y = RUN_Y;
}

static uint8_t demo_ends(void)
{
    if (game.mode != MODE_DEMO)
        return 0;
    spend(T_KEY);
    return key_code() != 0;
}

uint8_t rules_tunnel(void)
{
    uint8_t n, k;

    tunnel.steps = 0;
    tunnel.exit = 0;
    tunnel.holes_out = 0;
    for (n = 0; n != HOLES; ++n)
        tunnel.hole[n].stage = 0;
    tunnel.laser = 0;
    tunnel.jump = 0;
    tunnel.dead = 0;
    tunnel.pac = 0;
    tunnel.fall = 0;
    tunnel.dark = 0;
    tunnel.edge = 0;
    tunnel.busy = 0;
    tunnel.col = 0x0F;
    tunnel.y = RUN_Y;
    tunnel.leg = 1;
    tunnel.step = 12;
    tunnel.pass = 3;
    tunnel.length = 2600;
    tunnel.energy = 225;
    playing = PLAY_TUNNEL;
    spend(3 * T_RINGS);
    if (game.pac_odds != 10)
        game.pac_odds -= 10;
    if (game.holes != HOLES)
        ++game.holes;
    do {
        on_pass();
        spend(T_KEY);
        k = key_code();
        if (k == KEY_DELETE)
            return END_QUIT;
        if (k == 'H')
            hold();
        if (demo_ends())
            return END_QUIT;
        if (pass()) {
            dies();
            if (!game.lives)
                return END_OVER;
            step();
            tunnel.fall = 0;
            tunnel.energy = 225;
            tunnel.dead = 0;
        }
    } while (tunnel.exit != 10);
    /* The reactor's beam room: the rings go dark, and the energy goes to the score. */
    for (n = 1; n != 9; ++n) {
        tunnel.dark = n;
        on_fx(FX_EXIT);
        tunnel.edge = rules_random(8);
        spend(T_RINGS / 4);
        rules_delay(20000);
    }
    bonus = 1;
    for (n = tunnel.energy; n; --n) {
        energy_less();
        score_add(1);
        spend(T_SCORE);
        rules_delay(1000);
        if (demo_ends())
            return END_QUIT;
    }
    bonus = 0;
    return END_DONE;
}
