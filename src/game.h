/* What the parts of the program share: the pages, main memory, and the calls into the
 * banks. The rules are in rules/rules.h. docs/map.md has the original. */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include <arch/zxn.h>

#include "mem/mem.h"
#include "spooge.h"
#include "bank.h"
#include "scenes.h"
#include "rules/rules.h"

/* --- pages above 11 ---------------------------------------------------------
 *
 * 18 to 27     Layer 2, 320 x 256
 * 28, 29       SPO/OGE: where the files are on the card
 * 32, 33       bank view (16)
 * 34, 35       bank front (17)
 * 36, 37       bank rules (18)
 * 40 to 42     SPO/OGE: pages boot and disk, and the index of the pictures
 * 48, 49       the original's code block. After the start it is in MMU0 and MMU1: ORIG()
 * 50           the original's BASIC program
 * 52, 53       the finished pictures of the cast
 * 54 to 63     the scene with nothing on it
 * 64 to 83     data/scenes.bin
 * 84           the discs, and the letters of the ROM
 */
#define PAGE_L2       18
#define PAGE_CODE     DATA_CODE
#define PAGE_BASIC    DATA_BASIC
#define PAGE_CLEAN    54
#define PAGE_SCENES   64
#define PAGE_WORK     84
#define WORK_DISCS    0             /* two of 32 columns of 28 */
#define WORK_FONT     0x1000        /* 96 letters of the ROM */

#define VIEW          SP_BANK16(16)
#define FRONT         SP_BANK16(17)
#define RULES         SP_BANK16(18)

/* MMU2 and MMU3 are windows. A function that uses one maps it first, and nothing
 * expects to find it as it was. The interrupt uses neither. */
#define WIN_A         0x4000        /* MMU2 */
#define WIN_B         0x6000        /* MMU3 */

/* The original's screen is at 32, 32 of the picture. */
#define FIELD         32

/* --- main memory: sys.c ----------------------------------------------------*/

void sys_start(void);
extern volatile uint8_t ticks;      /* frames */
extern uint8_t hz60;
extern uint16_t ticks_late;         /* frames that came before the picture was ready */
void tick(void);                    /* makes the next picture, and waits for its frame */
void ticks_wait(uint8_t n);

/* What the next interrupt sends. */
#define SPRITES       40
extern uint8_t sprite_bytes[SPRITES * 5];
extern volatile uint8_t sprites_ready;
extern uint8_t colour_bytes[192 * 2];   /* from index colour_first of Layer 2 on */
extern uint8_t colour_first, colour_count;
extern volatile uint8_t colours_ready;
extern uint8_t turn_bytes[24 * 2];      /* the hues that take turns */
extern volatile uint8_t turn_ready;
#define PATTERN_CUT   60            /* two patterns that change: a figure of which a part is there */
extern uint8_t cut_bytes[512];
extern volatile uint8_t cut_ready;

extern uint8_t light;               /* what draw_fade has set */
extern pic_t picture_at;            /* for pic_get, which cannot write to a bank */
extern uint8_t scenes_bad;          /* the scenes could not be read */
void scenes_load(void);             /* from the NEX to PAGE_SCENES, once */

/* A text of the original, with its codes for place and colour. */
extern uint16_t print_from;         /* its address: in the code block, or in BASIC */
extern uint8_t print_n, print_basic;
void print(uint16_t from, uint8_t n);
void print_long(uint16_t from, uint16_t n);
extern uint8_t print_row, print_col, print_hue; /* from here on, until a code changes it */

/* --- main memory: keys.c ---------------------------------------------------*/

uint8_t key_any(void);              /* a key or a button is down */
void keys_up(void);                 /* waits until none is */

/* --- main memory: sound.c --------------------------------------------------*/

extern uint8_t sound_on;
extern uint16_t tune_notes;         /* notes that are left until the demo starts */
void sound_frame(void);             /* from the interrupt */
void sound_quiet(void);
void tune_start(void);
void tune_stop(void);
extern volatile uint8_t tune_beat;  /* counts sixteenths */

/* --- bank view: draw.c, the picture on Layer 2 ------------------------------*/

void *draw_start(void);             /* once */
void *draw_scene(uint8_t scene);    /* SCENE_*. The sprites of the last one go first */
void *draw_blank(void);             /* the scene again, with nothing on it */
void *draw_print(void);             /* print_* */
void *draw_box(void);               /* the plate behind GAME OVER */
void *draw_fade(uint8_t light);     /* 0 is dark, 8 is all the light */

/* Indexes, as tools/art/common.py has them */
#define TEXT_INK      192           /* 8 hues of 4 */
#define SHADOW_INK    224
#define NIGHT_INK     225
#define TURN_INK      228           /* 6 hues of 4 that take turns */
#define METAL_INK     252
#define DISC_INK      128           /* 8 for each state */
enum { HUE_WHITE, HUE_YELLOW, HUE_CYAN, HUE_MAGENTA, HUE_GREEN, HUE_RED, HUE_BLUE, HUE_GREY, HUE_TURN };

/* --- bank view: view.c, what changes ---------------------------------------*/

void *view_start(void);             /* once: the patterns of the sprites */
void *view_frame(void);             /* the next picture. tick calls it */
extern uint8_t cast_on;             /* the page of the briefing with everybody on it */

/* --- bank front: front.c ---------------------------------------------------*/

void *front_title(void);            /* returns at a key */
void *front_menu(void);             /* returns when a game starts, with menu_mode */
void *front_over(void);             /* the end of a game */
extern uint8_t menu_mode;

#define CALL(bank, f) sp_far16(f, bank)
#define CALL_U8(bank, f, v) sp_far16_u8(f, v, bank)

#endif
