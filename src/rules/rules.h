/* The rules of Disco Dan. They change the state and never draw. docs/map.md has the
 * original, and the names in brackets are its addresses.
 *
 * The original has no clock: how long its code takes is the speed of the game. The rules
 * give that time to spend(), and the program shows its frames there. */
#ifndef RULES_H
#define RULES_H

#include <stdint.h>

/* ORIG(address) is a byte of the player's file, at its address in the original. */
#define ORIG_FIRST    0xBB80U
#ifdef HOST
extern uint8_t orig_bytes[];
#define ORIG(a)       (orig_bytes + ((a) - ORIG_FIRST))
#else
#define ORIG(a)       ((uint8_t *)((a) - ORIG_FIRST))   /* MMU0 and MMU1 */
#endif

#define DISCS         23
#define ATOMS         5
#define ATOM_ROOM     10
#define HOLES         4

enum { MODE_KEYS, MODE_KEMPSTON, MODE_CURSOR, MODE_DEMO };
enum { END_DONE, END_QUIT, END_OVER };

/* The states of a disc: 0 is green and safe, up to 6. Then it blows up. */
enum { DISC_SAFE = 0, DISC_RED = 6, DISC_BLOWS = 7, DISC_FLASH = 8, DISC_DARK = 9, DISC_GONE = 10 };

typedef struct {
    uint8_t state, timer, count;
} disc_t;

typedef struct {
    uint8_t x, y;
    uint8_t disc;
    uint8_t frame;              /* 1 to 3 */
    uint8_t wait;               /* from 0xF8 on: the steps of a move */
    uint8_t dir;                /* 0 to 5 */
} atom_t;

typedef struct {
    uint8_t mode;               /* [BD0E] MODE_* */
    uint8_t lives;              /* [C97F] */
    char score[5];              /* [C9B7] digits */
    uint8_t seed;               /* [CB31] */
    uint8_t disc_time;          /* [C97D] the discs are faster when it is lower */
    uint8_t robot_odds;         /* [BD75] */
    uint8_t pac_odds;           /* [DB17] */
    uint8_t holes;              /* [D824] */
    uint8_t atoms;              /* [C932] */
    uint8_t energy;             /* [CA37] 0xF0 is full, below 0x10 is none */
} game_t;

typedef struct {
    disc_t disc[DISCS + 1];     /* [EDD6] from 1 */
    atom_t atom[ATOM_ROOM + 1]; /* [C93F] from 1 */
    uint8_t atom_turn;          /* [C931] */
    uint8_t done;               /* [C97C] discs that are green or gone */
    uint8_t breath;             /* [C97B] passes to the next bit of energy */
    uint8_t dead;               /* [C980] */
    uint8_t over;               /* [BFA8] the level is over: nothing hurts any more */

    uint8_t x, y;               /* [CCA8] Dan */
    uint8_t dir;                /* [CE59] 1 to 6 */
    uint8_t disc_at;            /* [CFA7] where he is, or where he jumps to */
    uint8_t jump;               /* [CF79] steps that are left */
    uint16_t jump_path;         /* [CF7A] */
    uint8_t jump_note;          /* [CE5A] */
    uint8_t shown;              /* [CA96] */

    uint8_t shot;               /* [C247] steps that are left */
    uint8_t shot_disc;          /* [C248] */
    uint8_t shot_x, shot_y;     /* [C245] */
    uint8_t shot_x0, shot_y0;   /* [C243] */
    uint16_t shot_way;          /* [C241] */
    uint8_t shot_note;          /* [CE21] */

    uint8_t robot_disc;         /* [BFA9] */
    uint8_t robot_frame;        /* [BFAB] 1 to 3, 0 for none */
    uint8_t robot_x, robot_y;   /* [BFAD] */
    uint8_t robot_note;         /* [BFAA] */
    uint8_t robot_gone;         /* [BFAC] it has left its disc */
    uint8_t robot_stay;         /* [BFAF] */
    uint8_t robot_beat;         /* [BFB0] */
    uint8_t robot_down;         /* [BFB1] rows that are left to go */
    uint8_t robot_up;           /* [BFB2] rows that are left to come */
    uint8_t robot_hit;          /* [BFB5] */

    uint8_t beam;               /* [CC0B] the beam moves */
    uint8_t beam_top, beam_end; /* rows of it that are there: from, and up to */
    uint8_t beam_note;          /* [CC0A] */
    uint8_t beam_beat;          /* [CC0E] */
    uint8_t blast;              /* 1 to 3: Dan falls to pieces */

    uint8_t plan_turn;          /* [C408] the demo's: turns that are left */
    uint8_t plan_left;          /* [C40A] */
    uint8_t plan_robot;         /* [C40B] */
} reactor_t;

typedef struct {
    uint8_t stage;              /* 0: none. 7 is the last, and near */
    uint8_t col, y;
    uint8_t way;
} hole_t;

typedef struct {
    uint8_t demo_steps;         /* [D86A] */
    uint8_t demo_way;           /* [D869] */
    uint8_t col, y;             /* [D5C9] y from the bottom, as PLOT has it */
    uint8_t leg;                /* [D5CB] */
    uint8_t jump;               /* [D36D] 1 to 16 */
    uint8_t exit;               /* [D2F6] 2 to 10: the end of the tunnel comes */
    uint8_t step, pass;         /* [D5CC, D5CD] */
    uint16_t length;            /* [D2F4] */
    uint8_t steps;              /* counts the steps, for the picture */
    uint8_t busy;               /* a step is not complete */
    hole_t hole[HOLES];         /* [D88E] */
    uint8_t holes_out;          /* [D72A] */
    uint8_t hole_turn;          /* [D940] */
    uint8_t laser;              /* [D983] 1 to 6 */
    uint8_t pac;                /* [DB14] 1 to 7 */
    uint8_t pac_col, pac_y;     /* [DB15] */
    uint8_t pac_ink;            /* [DBE6] */
    uint8_t dead;               /* [D984] */
    uint8_t energy;             /* [DE25] 225 is full */
    uint8_t fall;               /* rows of Dan that are gone */
    uint8_t dark;               /* rings that are dark, at the end */
    uint8_t edge;               /* the colour of the border */
} tunnel_t;

extern game_t game;
extern reactor_t reactor;
extern tunnel_t tunnel;
/* What is on the screen: tells the picture which of the two states to read. */
enum { PLAY_NONE, PLAY_TUNNEL, PLAY_REACTOR };
extern uint8_t playing;
extern uint8_t bonus;           /* the energy that is left goes to the score */
extern uint8_t lights_turn;     /* [C76C] the colours of the top line move on */


void rules_new(void);           /* [BBCC] a new game: after it, the menu sets the mode */
uint8_t rules_tunnel(void);     /* [D0E9] */
uint8_t rules_reactor(void);    /* [BC10] */
/* For main memory: the first two in one call each. rules_play goes on until END_QUIT or
 * END_OVER. */
void *rules_begin(void);
void *rules_play(void);
uint8_t rules_random(uint8_t n);    /* [CB01] 0 to n - 1 */
void rules_delay(uint16_t n);   /* [CA90] 31 T-states each */
void rules_tone(uint16_t cycles, uint16_t pitch);   /* [C4F9] */

/* --- what the program gives to the rules ------------------------------------*/

void spend(uint16_t n);         /* the original needs n * 16 T-states here */
void on_tone(uint16_t cycles, uint16_t pitch);      /* before its time is spent */
uint8_t key_code(void);         /* the ROM's code of the key that is down, or 0 */
uint8_t key_fire(void);         /* any key of the bottom row */
uint8_t joystick(void);         /* bits of the Kempston port */
void on_pass(void);             /* at the start of each pass */
void on_fx(uint8_t n);          /* FX_*: something happened that can have a sound of its own */

enum { FX_LAND, FX_GREEN, FX_SHOT, FX_HIT, FX_RON, FX_BLOWS, FX_BURN, FX_DIES, FX_BEAM, FX_LEVEL,
       FX_LEAP, FX_HOLE, FX_LASER, FX_PAC, FX_FALL, FX_EXIT };

#define KEY_DELETE    0x0C
#define JOY_RIGHT     1
#define JOY_LEFT      2
#define JOY_UP        8
#define JOY_FIRE      16

#endif
