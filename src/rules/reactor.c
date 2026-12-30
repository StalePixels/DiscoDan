/* The reactor: 23 discs, Dan, up to five atoms, and Ron the robot. */
#include "inside.h"

/* Tables of the original */
#define DISC_PLACE    0xEDD6U       /* 5 bytes for each disc: column at 3, row at 4 */
#define NEIGHBOURS    0xEB10U       /* 6 for each disc, from disc 1 at 0xEB16 */
#define JUMP_PATHS    0xEFC9U       /* 12 steps of x and y for each way */
#define SHOT_WAYS     0xEAECU       /* 7 bytes for each way */
#define ATOM_STEPS    0xC933U       /* x and y for each way */

/* The time of the original's code, in units of 16 T-states: drawing, for the most part. */
#define T_ROW         33            /* a row of a picture */
#define T_DAN         (31 * T_ROW)
#define T_ATOM        (10 * T_ROW)
#define T_ROBOT       (24 * T_ROW)
#define T_DISC        440           /* colours and digits of a disc */
#define T_KEY         42
#define T_LIGHTS      185           /* the colours of the top line */
#define T_DISCS       700           /* the clocks of all discs */
#define T_SCORE       1350
#define T_DOT         36

static uint8_t at_col(uint8_t n) { return ORIG(DISC_PLACE - 5)[(uint16_t)n * 5 + 3]; }
static uint8_t at_row(uint8_t n) { return ORIG(DISC_PLACE - 5)[(uint16_t)n * 5 + 4]; }

static uint8_t neighbour(uint8_t n, uint8_t way) { return ORIG(NEIGHBOURS)[(uint16_t)n * 6 + way]; }

/* [CF7C] the disc that Dan looks at, or 0 */
static uint8_t ahead(void) { return neighbour(reactor.disc_at, reactor.dir - 1); }

/* [C2E4] the first atom that is on a disc or on its way to it, or 0 */
static uint8_t atom_on(uint8_t disc)
{
    uint8_t n;

    for (n = 1; n <= game.atoms; ++n)
        if (reactor.atom[n].disc == disc)
            return n;
    return 0;
}

/* [C9E9] with 0: a bit of energy goes. With none left, Dan dies. */
static void energy_less(void)
{
    uint8_t e = game.energy;

    if (e >= 0x10)
        --e;
    rules_tone(20, (uint16_t)game.energy << 1);
    game.energy = e;
    if (e < 0x10)
        reactor.dead = 1;
    else
        spend(8 * T_DOT);
}

/* [C9E9] with 1 */
static void energy_more(void)
{
    if (game.energy >= 0xEE)
        return;
    if (game.energy < 0x10)
        reactor.dead = 1;
    else {
        spend(8 * T_DOT);
        ++game.energy;
    }
}

/* ---- Ron ---- */

static void robot_place(void)       /* [BDE4] */
{
    uint8_t n;

    do
        n = rules_random(DISCS) + 1;
    while (n == reactor.disc_at || atom_on(n) || n == reactor.robot_disc);
    reactor.robot_disc = n;
    reactor.robot_x = (at_col(n) + 1) << 3;
    reactor.robot_y = (at_row(n) + 1) << 3;
}

static void robot_sinks(void)       /* [BF6A] */
{
    --reactor.robot_down;
    ++reactor.robot_y;
    spend(T_ROW);
    if (reactor.beam)
        return;
    rules_tone(4, (uint16_t)reactor.robot_note << 2);
    --reactor.robot_note;
    rules_delay(300);
}

static void robot_leaves(void)
{
    reactor.robot_gone = 24;
    reactor.robot_down = 24;
    --reactor.robot_y;
}

static void robot_rises(void)       /* [BF20] */
{
    if (!--reactor.robot_up)
        reactor.robot_stay = rules_random(30) + 15;
    --reactor.robot_y;
    spend(T_ROW);
    if (reactor.beam)
        return;
    rules_tone(4, (uint16_t)reactor.robot_note << 2);
    ++reactor.robot_note;
    rules_delay(300);
}

static void robot_step(void)        /* [BE1D] */
{
    disc_t *d;

    if (!reactor.robot_frame)
        return;
    if (reactor.robot_up) {
        robot_rises();
        return;
    }
    if (reactor.robot_down) {
        robot_sinks();
        return;
    }
    if (reactor.robot_gone) {       /* it has left its disc */
        reactor.robot_gone = 0;
        if (reactor.robot_hit) {
            reactor.robot_frame = 0;
            reactor.robot_disc = 0;
            reactor.robot_hit = 0;
            return;
        }
        if (!reactor.over) {
            d = reactor.disc + reactor.robot_disc;
            if (d->state < DISC_BLOWS) {
                if (++d->state == 1)
                    --reactor.done;
                spend(T_DISC);
            }
        }
        robot_place();
        reactor.robot_up = 24;
        reactor.robot_note = 0x7B;
        on_fx(FX_RON);
        robot_rises();
        return;
    }
    if (!reactor.over)
        rules_delay(1500);
    if (--reactor.robot_beat)
        return;
    reactor.robot_beat = 4;
    if (!reactor.over) {
        if (!--reactor.robot_stay) {
            reactor.robot_stay = 1;
            robot_leaves();
            reactor.robot_note = 0x96;
            robot_sinks();
            return;
        }
    }
    if (++reactor.robot_frame == 4)
        reactor.robot_frame = 1;
    spend(2 * T_ROBOT);
}

static void robot_comes(void)       /* [BD76] */
{
    if (game.atoms >= 3) {
        if (reactor.robot_frame)
            return;
        if (!reactor.beam && rules_random(game.robot_odds) <= 1) {
            reactor.robot_frame = 1;
            reactor.robot_up = 24;
            reactor.robot_gone = 0;
            reactor.robot_down = 0;
            reactor.robot_disc = 0;
            reactor.robot_beat = 4;
            reactor.robot_note = 0x7B;
            reactor.robot_stay = rules_random(30) + 15;
            robot_place();
            on_fx(FX_RON);
            robot_step();
            return;
        }
    }
    rules_delay(5800);
}

/* ---- the atoms ---- */

static void atom_frame(atom_t *a)
{
    if (++a->frame == 4)
        a->frame = 1;
    spend(2 * T_ATOM);
}

static void atom_moves(atom_t *a)   /* [C8BB] */
{
    const uint8_t *step = ORIG(ATOM_STEPS) + (a->dir << 1);

    a->x += step[0];
    a->y += step[1];
    atom_frame(a);
    if (!++a->wait)
        a->wait = rules_random(20) + 10;
}

static void atom_new(void)          /* [C7A6] */
{
    atom_t *a;

    if (game.atoms == ATOMS)
        return;
    a = reactor.atom + ++game.atoms;
    a->y = 0x23;
    a->disc = game.atoms;
    a->x = 0xE8 + game.atoms * 0x30;
    a->frame = 1;
    a->wait = rules_random(20) + 5;
    reactor.atom_turn = game.atoms;
    spend(T_ATOM);
}

/* [C7F3] Ron, and one atom: they take turns, and the turns of those that are not there
 * are a wait. */
static void atoms_step(void)
{
    atom_t *a;
    uint8_t n;

    robot_step();
    n = reactor.atom_turn;
    reactor.atom_turn = n == ATOMS ? 1 : n + 1;
    if (n > game.atoms) {
        rules_delay(300);
        return;
    }
    a = reactor.atom + n;
    if (a->wait < 0xF8) {
        if (--a->wait) {
            atom_frame(a);
            if (reactor.jump || a->disc != reactor.disc_at || reactor.over)
                return;
            energy_less();
            energy_less();
            return;
        }
        a->wait = 0xF8;
    }
    if (a->wait == 0xF8) {
        do
            a->dir = rules_random(6);
        while (!neighbour(a->disc, a->dir));
        a->disc = neighbour(a->disc, a->dir);
    }
    atom_moves(a);
}

/* ---- Dan ---- */

static void lights(void)            /* [C76C] */
{
    ++lights_turn;
    spend(T_LIGHTS);
}

/* [C4CB] he is on a disc that is gone: it burns */
static void burn(void)
{
    uint8_t n, beat = 6;

    on_fx(FX_BURN);
    for (n = 32; n; --n) {
        energy_less();
        if (!--beat) {
            atoms_step();
            atoms_step();
            lights();
            atoms_step();
            atoms_step();
            atoms_step();
            beat = 6;
        }
    }
}

static void demo_think(void);

static void jump_start(void)
{
    uint8_t n = ahead();

    if (!n) {
        if (game.mode == MODE_DEMO)
            demo_think();
        return;
    }
    reactor.jump_note = 0x78;
    reactor.disc_at = n;
    reactor.jump_path = JUMP_PATHS - 24 + reactor.dir * 24;
    reactor.jump = 12;
    on_fx(FX_LEAP);
}

static void lands(void)
{
    uint8_t n, state;
    disc_t *d;

    if (game.mode == MODE_DEMO)
        demo_think();
    energy_less();
    n = reactor.disc_at;
    if (reactor.robot_disc == n) {
        reactor.dead = 1;
        return;
    }
    d = reactor.disc + n;
    state = d->state;
    if (state == DISC_SAFE)
        return;
    if (state == DISC_GONE) {
        burn();
        return;
    }
    if (state >= DISC_BLOWS) {
        d->state = DISC_RED;
        if (state == DISC_DARK) {   /* a fault: he stops the disc, but it stays red */
            score_add(6);
            spend(6 * T_SCORE + T_DISC);
            return;
        }
        state = DISC_RED;
    }
    score_add(state);
    spend(state * T_SCORE);
    on_fx(d->state == 1 ? FX_GREEN : FX_LAND);
    if (!--d->state) {
        ++reactor.done;
        for (n = 5; n; --n)
            energy_more();
    }
    spend(T_DISC);
}

/* [CE5B] Returns 1 when Dan is dead and on a disc. */
static uint8_t jump_step(void)
{
    const uint8_t *step;
    uint16_t place;

    if (!reactor.jump) {
        if (reactor.dead)
            return 1;
        switch (game.mode) {
        case MODE_KEYS:
            spend(T_KEY);
            if (key_code() == 'P')
                break;
            goto wait;
        case MODE_CURSOR:
            spend(T_KEY);
            if (key_code() == '7')
                break;
            goto wait;
        case MODE_DEMO:
            if (reactor.plan_turn)
                goto wait;
            if (!reactor.plan_robot)
                break;
            rules_delay(500);
            demo_think();
            return 0;
        default:
            if (joystick() & JOY_UP)
                break;
            goto wait;
        }
        jump_start();
        if (!reactor.jump)
            return 0;
    }
    /* The original adds x and y as one number, so x carries into y. */
    step = ORIG(reactor.jump_path);
    place = (uint16_t)reactor.y << 8 | reactor.x;
    place += (uint16_t)step[1] << 8 | step[0];
    reactor.x = (uint8_t)place;
    reactor.y = place >> 8;
    reactor.jump_path += 2;
    spend(T_DAN);
    rules_tone(3, reactor.jump_note);
    reactor.jump_note += 2;
    spend(T_DAN);
    if (!--reactor.jump)
        lands();
    return 0;
wait:
    rules_delay(500);
    return 0;
}

static void turn(void)              /* [CDA9] */
{
    uint8_t k, left;

    switch (game.mode) {
    case MODE_KEYS:
        spend(T_KEY);
        k = key_code();
        if (k != 'Q' && k != 'W')
            return;
        left = k == 'Q';
        break;
    case MODE_CURSOR:
        spend(T_KEY);
        k = key_code();
        if (k != '5' && k != '8')
            return;
        left = k == '5';
        break;
    case MODE_DEMO:
        if (!reactor.plan_turn)
            return;
        --reactor.plan_turn;
        left = reactor.plan_left;
        break;
    default:
        k = joystick();
        if (!(k & (JOY_LEFT | JOY_RIGHT)))
            return;
        left = k & JOY_LEFT;
    }
    if (left) {
        if (!--reactor.dir)
            reactor.dir = 6;
    } else if (++reactor.dir == 7)
        reactor.dir = 1;
    spend(2 * T_DAN);
}

/* ---- his shots ---- */

static uint8_t fires(void)          /* [C304] */
{
    uint8_t n;

    switch (game.mode) {
    case MODE_KEYS:
        return key_fire();
    case MODE_CURSOR:
        spend(T_KEY);
        return key_code() == '0';
    case MODE_DEMO:
        n = ahead();
        return atom_on(n) || reactor.robot_disc == n;
    }
    return joystick() & JOY_FIRE;
}

/* [C249] the atom that is hit goes on in the same direction, or to the next free disc */
static void shot_at_atom(void)
{
    uint8_t n = atom_on(reactor.shot_disc), way, to;
    atom_t *a;

    if (!n)
        return;
    a = reactor.atom + n;
    if (a->wait >= 0xF8)
        return;
    a->wait = 0xF8;
    way = reactor.dir - 1;
    for (;;) {
        to = neighbour(a->disc, way);
        if (to && to != reactor.disc_at)
            break;
        if (++way == 6)
            way = 0;
    }
    a->dir = way;
    a->disc = to;
    atom_moves(a);
}

/* [C296] an atom that comes along the line of the shot turns round */
static void shot_at_comer(void)
{
    uint8_t n, left, back;
    atom_t *a = reactor.atom;

    left = game.atoms;
    for (;;) {
        for (;;) {
            if (!left)
                return;
            ++a;
            if (a->disc == reactor.disc_at)
                break;
            --left;
        }
        left = game.atoms + 1 - left;   /* the original counts on from its place */
        back = reactor.dir < 4 ? reactor.dir + 2 : reactor.dir - 4;
        if (a->wait >= 0xF8 && a->dir == back)
            break;
        --left;
    }
    n = reactor.dir - 1;
    a->disc = neighbour(a->disc, n);
    a->dir = n;
    a->wait = 0xF8 - a->wait;
    atom_moves(a);
}

static void shot_hits(void)
{
    if (!(reactor.robot_up | reactor.robot_down | reactor.robot_hit | reactor.robot_gone)
        && reactor.robot_disc == reactor.shot_disc) {
        robot_leaves();
        reactor.robot_hit = 24;
        on_fx(FX_HIT);
    }
    shot_at_atom();
    shot_at_comer();
    reactor.shot_note = 100;
    energy_less();
}

/* [C13A] The shot goes to the disc in front, a dot at a time. Then the dots go away. */
static void shot_step(void)
{
    const uint8_t *way;
    uint8_t n;

    if (!reactor.shot) {
        if (reactor.jump || reactor.dead || !fires())
            return;
        n = ahead();
        if (!n)
            return;
        reactor.shot_disc = n;
        reactor.shot_note = 100;
        reactor.shot_way = SHOT_WAYS - 7 + reactor.dir * 7;
        way = ORIG(reactor.shot_way);
        reactor.shot_x = reactor.shot_x0 = reactor.x + way[0];
        reactor.shot_y = reactor.shot_y0 = reactor.y + way[1];
        reactor.shot = way[2] << 1;
        on_fx(FX_SHOT);
    }
    way = ORIG(reactor.shot_way);
    spend(4 * T_DOT);
    rules_tone(2, reactor.shot_note++);
    if (!--reactor.shot)
        return;
    if (reactor.shot == way[2]) {
        reactor.shot_x = reactor.shot_x0;
        reactor.shot_y = reactor.shot_y0;
        shot_hits();
    } else {
        reactor.shot_x += way[3];
        reactor.shot_y += way[4];
    }
}

/* ---- the demo's player ---- */

static void demo_think(void)        /* [C350] */
{
    uint8_t n, to, worst = 0, state, turns = 0, way = reactor.dir;

    reactor.plan_robot = 0;
    reactor.plan_left = 0;
    for (n = 0; n != 6; ++n) {
        to = neighbour(reactor.disc_at, way - 1);
        if (to) {
            if (to == reactor.robot_disc) {
                reactor.plan_robot = to;
                turns = n;
                goto turns_known;
            }
            state = reactor.disc[to].state;
            if (state != DISC_GONE && worst < state) {
                worst = state;
                turns = n;
            }
        }
        if (++way == 7)
            way = 1;
    }
    spend(300);
    if (worst) {
        reactor.plan_turn = turns;
        if (turns >= 4)
            reactor.plan_turn = reactor.plan_left = 6 - turns;
        return;
    }
    reactor.plan_turn = 0;
    to = ahead();
    if (to && reactor.disc[to].state != DISC_GONE)
        return;
    do {
        turns = rules_random(6);
        n = turns + reactor.dir;
        if (n >= 7)
            n -= 6;
    } while (!neighbour(reactor.disc_at, n - 1));
turns_known:
    if (turns >= 4)
        turns = reactor.plan_left = 6 - turns;
    reactor.plan_turn = turns;
}

/* ---- the discs ---- */

static void disc_tick(disc_t *d)    /* [CA38] */
{
    if (d->timer) {
        --d->timer;
        return;
    }
    if (d->count) {
        --d->count;
        return;
    }
    if (d->state) {
        if (d->state >= DISC_BLOWS)
            return;
        ++d->state;
        spend(T_DISC);
    }
    d->count = rules_random(game.disc_time) + 1;
    d->timer = rules_random(255);
}

/* [D017] a disc blows up, and those beside it get hotter */
static void disc_blows(uint8_t n)
{
    uint8_t way, to;
    disc_t *d;

    for (way = 0; way != 6; ++way) {
        to = neighbour(n, way);
        if (!to)
            continue;
        d = reactor.disc + to;
        if (d->state >= DISC_BLOWS)
            continue;
        if (!d->state)
            --reactor.done;
        ++d->state;
        spend(T_DISC);
    }
}

static void discs_blow(void)        /* [CFA8] */
{
    uint8_t n;
    disc_t *d;

    for (n = DISCS; n; --n) {
        d = reactor.disc + n;
        if (d->state == DISC_GONE || d->state < DISC_BLOWS)
            continue;
        if (d->state == DISC_BLOWS) {
            d->state = DISC_FLASH;
            d->timer = 19;
            d->count = 15;
        }
        if (d->timer >= 10) {
            d->timer -= 10;
            continue;
        }
        d->state ^= 1;
        d->timer = 19;
        spend(T_DISC / 2);
        if (--d->count)
            continue;
        on_fx(FX_BLOWS);
        if (n == reactor.disc_at && !reactor.jump) {
            burn();                 /* a fault: those beside this one stay as they are */
            d->state = DISC_GONE;
        } else {
            d->state = DISC_GONE;
            disc_blows(n);
        }
        ++reactor.done;
    }
}

static void reactor_start(void)     /* [CA99] */
{
    uint8_t n;
    disc_t *d;

    /* A shot of the level before goes on, as in the original. */
    reactor.done = 0;
    reactor.dead = 0;
    reactor.over = 0;
    reactor.disc_at = 0;
    reactor.shown = 0;
    reactor.blast = 0;
    reactor.robot_disc = 0;
    reactor.robot_frame = 0;
    reactor.robot_gone = 0;
    reactor.robot_down = 0;
    reactor.robot_up = 0;
    reactor.robot_hit = 0;
    for (n = 1, d = reactor.disc + 1; n <= DISCS; ++n, ++d) {
        d->state = rules_random(3) + 2;
        d->timer = rules_random(15) + 1;
        d->count = game.disc_time;
    }
    reactor.dir = 1;
    reactor.x = 0xD8;
    reactor.y = 0x98;
    playing = PLAY_REACTOR;
    spend(DISCS * T_DISC * 2);
}

/* ---- the beam ---- */

static void beam_row(void)          /* [CBE2] */
{
    spend(T_ROW);
    rules_tone(10, reactor.beam_note);
    rules_delay(100);
    if (!--reactor.beam_beat) {
        atoms_step();
        lights();
        reactor.beam_beat = 4;
    }
}

static void beam_comes(void)        /* [CB67] */
{
    uint8_t n;

    reactor.beam = 1;
    on_fx(FX_BEAM);
    reactor.beam_beat = 4;
    reactor.beam_note = 100;
    reactor.beam_top = 0;
    reactor.beam_end = 0;
    for (n = reactor.y + 30; n; --n) {
        ++reactor.beam_end;
        beam_row();
        ++reactor.beam_note;
    }
}

static void beam_goes(void)         /* [CBA5] */
{
    uint8_t n;

    reactor.beam_note = 100 + reactor.y + 30;
    reactor.beam_beat = 4;
    for (n = reactor.y + 30; n; --n) {
        --reactor.beam_end;
        beam_row();
        --reactor.beam_note;
    }
    reactor.beam = 0;
}

static void beam_carries(uint8_t up)    /* [CC0F] */
{
    uint8_t n;

    n = reactor.y >> 1;
    if (!up) {
        reactor.y = 0;
        reactor.shown = 1;
        spend(T_DAN);
    }
    for (; n; --n) {
        reactor.y += up ? 0xFE : 2;
        spend(2 * T_DAN);
        rules_delay(1000);
        rules_tone(20, 299);
        atoms_step();
        lights();
    }
    if (up)
        reactor.shown = 0;
}

/* ---- a life ---- */

/* [C06F] Returns 0 when that was the last life, 2 when nothing is left to do, or 1. */
static uint8_t dies(void)
{
    uint8_t n, k;
    uint8_t on;

    --game.lives;
    for (n = 24; n; --n)
        shot_step();
    reactor.dead = 0;
    reactor.shown = 0;
    spend(2 * T_SCORE + T_DAN);
    for (n = 1; n != 4; ++n) {
        reactor.blast = n;
        on_fx(FX_DIES);
        spend(T_DAN);
        for (k = 10; k; --k) {
            atoms_step();
            rules_tone(10, 1000);
            rules_tone(5, 700);
            lights();
            atoms_step();
            rules_delay(700);
            atoms_step();
        }
        spend(T_DAN);
    }
    reactor.blast = 0;
    if (!game.lives)
        return 0;
    /* The next disc for him: one that is neither green nor blowing up, and not Ron's. */
    n = DISCS;
    for (;;) {
        on = n;
        if (reactor.disc[n].state && reactor.disc[n].state < DISC_BLOWS) {
found:
            if (n != reactor.robot_disc)
                break;
        }
        if (--n)
            continue;
        on = reactor.robot_disc;
        if (!on || reactor.disc[on].state >= DISC_BLOWS)
            return 2;
        n = rules_random(DISCS) + 1;    /* a fault: he goes to Ron's place all the same */
        goto found;
    }
    reactor.disc_at = n;
    reactor.x = (at_col(on) + 1) << 3;
    reactor.y = (at_row(on) - 2) << 3;
    return 1;
}

static uint8_t demo_ends(void)
{
    if (game.mode != MODE_DEMO)
        return 0;
    spend(T_KEY);
    return key_code() != 0;
}

/* [BFB6] The level is over. The energy goes to the score, and Dan goes up to the ship. */
static uint8_t level_ends(void)
{
    uint8_t n, beat = 40, green, y;

    reactor.over = 1;
    bonus = 1;
    on_fx(FX_LEVEL);
    for (n = game.energy - 14; n; --n) {
        score_add(1);
        spend(T_SCORE);
        energy_less();
        atoms_step();
        if (!--beat) {
            lights();
            atoms_step();
            beat = 40;
        }
        atoms_step();
        rules_delay(600);
        atoms_step();
        if (demo_ends())
            return END_QUIT;
    }
    bonus = 0;
    for (green = 0, n = DISCS; n; --n)
        if (!reactor.disc[n].state)
            ++green;
    if (!green)
        return END_OVER;
    if (green == DISCS)
        ++game.lives;
    reactor.done = green;
    beam_comes();
    y = reactor.y;
    beam_carries(1);
    reactor.y = y;
    beam_goes();
    rules_delay(65535);
    rules_delay(65535);
    if (game.robot_odds >= 101)
        game.robot_odds -= 10;
    if (game.disc_time >= 15)
        game.disc_time -= 10;
    return END_DONE;
}

static uint8_t passes(void)         /* [BC65] Returns END_*, or 0xFF when Dan is dead */
{
    uint8_t k, n;

    for (;;) {
        on_pass();
        robot_comes();
        spend(T_KEY);
        k = key_code();
        if (k == KEY_DELETE)
            return END_QUIT;
        if (k == 'H')
            hold();
        if (demo_ends())
            return END_QUIT;
        if (!--reactor.breath) {
            energy_less();
            reactor.breath = 10;
        }
        if (!reactor.jump)
            turn();
        shot_step();
        atoms_step();
        shot_step();
        if (jump_step())
            return 0xFF;
        shot_step();
        atoms_step();
        shot_step();
        lights();
        shot_step();
        atoms_step();
        if (jump_step())
            return 0xFF;
        shot_step();
        atoms_step();
        shot_step();
        if (jump_step())
            return 0xFF;
        shot_step();
        atoms_step();
        shot_step();
        if (jump_step())
            return 0xFF;
        shot_step();
        discs_blow();
        for (n = DISCS; n; --n)
            disc_tick(reactor.disc + n);
        spend(T_DISCS);
        if (!reactor.jump && reactor.done == DISCS)
            return level_ends();
    }
}

uint8_t rules_reactor(void)
{
    uint8_t n, r;

    rules_delay(65535);
    reactor_start();
    n = game.atoms == ATOMS ? ATOMS : game.atoms + 1;
    game.atoms = 0;
    for (; n; --n)
        atom_new();
    reactor.disc_at = DISCS;
    for (;;) {
        beam_comes();
        beam_carries(0);
        beam_goes();
        reactor.plan_turn = 0;
        reactor.dead = 0;
        game.energy = 0xF0;
        reactor.breath = 10;
        spend(3 * T_SCORE);
        r = passes();
        if (r != 0xFF)
            break;
        n = dies();
        if (n == 0) {
            r = END_OVER;
            break;
        }
        if (n == 2) {
            r = level_ends();
            break;
        }
    }
    return r;
}
