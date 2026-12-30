/* The title, the menu, the briefing, the best scores and the end of a game. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>

#include "game.h"

/* Texts of the code block: where, and how long */
#define TEXT_MENU     0xC69CU, 0x90
#define TEXT_SOUND_ON 0xC72DU, 0x18
#define TEXT_SOUND_OFF 0xC745U, 0x18
#define TEXT_NO_STICK 0xC624U, 0x77
#define TEXT_OVER     0xBD30U, 0x45
#define TEXT_ANY_KEY  0xDE26U, 0x15
#define TEXT_CAST     0xE9E9U, 0x98
#define TEXT_SCORES   0xF595U, 0x11
#define TEXT_FOR_MENU 0xF286U, 0x1B
#define TEXT_NAME     0xF41EU, 0x1B
/* The menu marks the control that is on with these bytes: they are its FLASH codes. */
#define MARK_CURSOR   0xC6ACU
#define MARK_KEMPSTON 0xC6C5U
#define MARK_KEYS     0xC6E0U

#define SCORES        0xF508U       /* 5 of 18 bytes: 5 digits, 3 spaces, 10 letters */
#define SCORE_ROW(n)  (5 + ((n) << 1))

static void light_go(uint8_t up)
{
    uint8_t n;

    for (n = 1; n <= 8; ++n) {
        tick();
        CALL_U8(VIEW, draw_fade, up ? n : 8 - n);
        tick();
    }
}

static void scene(uint8_t n)
{
    CALL_U8(VIEW, draw_scene, n);
    print_basic = 0;
    print_hue = HUE_WHITE;
}

static void key_wait(void)
{
    keys_up();
    while (!key_code() && !(joystick() & JOY_FIRE))
        tick();
}

/* ---- the title ---- */

typedef struct {
    uint16_t at;                    /* in the BASIC program */
    uint8_t n;
} line_t;

static const line_t lines_room[] = {
    { 246, 30 }, { 2882, 16 }, { 3133, 14 }, { 2480, 20 }, { 2521, 23 }, { 2565, 30 }, { 3133, 14 } };
BANK_TABLE(line_t, lines);
#define LINES         7
#define BLANKS        3011            /* a row of spaces */
#define LINE_TIME     120

/* The lines of the loader's screen, one after the other. */
void *front_title(void)
{
    uint8_t n = 0, k, i;

    scene(SCENE_TITLE);
    print_basic = 1;
    light_go(1);
    tune_start();
    keys_up();
    for (;; n = n == LINES - 1 ? 0 : n + 1) {
        print_col = (32 - lines[n].n) >> 1;
        print_hue = n == 2 || n == 6 ? HUE_TURN : HUE_CYAN;
        print(lines[n].at, lines[n].n);
        for (k = 0; k != LINE_TIME; ++k) {
            tick();
            if (key_any() || joystick() & 0x1F) {
                game.seed = ticks;
                keys_up();
                light_go(0);
                print_basic = 0;
                return 0;
            }
        }
        /* the scene comes back under the letters, a letter each frame */
        for (i = 0; i < lines[n].n; i += 3) {
            print_col = ((32 - lines[n].n) >> 1) + i;
            print(BLANKS, lines[n].n - i > 3 ? 3 : lines[n].n - i);
        }
    }
}

/* ---- the briefing ---- */

static const uint16_t pages_room[] = {
    0xDE3B, 0x1D4, 0xE00F, 0x1C0, 0xE1CF, 0x1C9, 0xE398, 0x1A8, 0xE540, 0x1D2, 0xE712, 0x1A6, 0xE8B8, 0x131 };
BANK_TABLE(uint16_t, pages);

static void page_new(void)
{
    light_go(0);
    CALL(VIEW, draw_blank);
    print_hue = HUE_WHITE;
}

static void briefing(void)
{
    uint8_t n;

    for (n = 0; n != 14; n += 2) {
        page_new();
        print_long(pages[n], pages[n + 1]);
        light_go(1);
        print(TEXT_ANY_KEY);
        key_wait();
        keys_up();
    }
    page_new();
    print(TEXT_CAST);
    cast_on = 1;
    light_go(1);
    print(TEXT_ANY_KEY);
    key_wait();
    keys_up();
    cast_on = 0;
}

/* ---- the best scores ---- */

static void score_print(uint8_t n)
{
    print_row = SCORE_ROW(n);
    print_col = 7;
    print_hue = n == 0 ? HUE_YELLOW : n == 1 ? HUE_CYAN : n == 2 ? HUE_MAGENTA : n == 3 ? HUE_GREEN : HUE_WHITE;
    print(SCORES + n * 18, 18);
}

/* The place of this score, from 0, or 5. */
static uint8_t rank(void)
{
    uint8_t n;

    for (n = 0; n != 5; ++n)
        if (memcmp(game.score, ORIG(SCORES) + n * 18, 5) >= 0)
            break;
    return n;
}

static void name_enter(uint8_t place)
{
    uint8_t *row = ORIG(SCORES) + place * 18, n = 0, k;

    memmove(row + 18, row, (4 - place) * 18);
    memcpy(row, game.score, 5);
    memset(row + 5, ' ', 13);
    for (k = 0; k != 5; ++k)
        score_print(k);
    print(TEXT_NAME);
    keys_up();
    for (;;) {
        print_row = 20;                     /* a mark where the next letter goes */
        print_col = 11 + n;
        print_hue = HUE_TURN;
        if (n != 10)
            print(0xF41AU, 1);              /* X */
        do {
            tick();
            k = key_code();
        } while (!k);
        if (k == '\r')
            break;
        if (k == KEY_DELETE) {
            if (n) {
                --n;
                row[8 + n] = ' ';
                on_tone(200, 300);
            }
        } else if (n != 10) {
            row[8 + n++] = k;
            on_tone(200, (uint16_t)k << 1);
        }
        print_row = 20;
        print_col = 11;
        print_hue = HUE_WHITE;
        print(SCORES + 8 + place * 18, 10);
        if (n != 10)
            print(SCORES + 5, 1);           /* a space over the old mark */
        score_print(place);
        keys_up();
    }
    keys_up();
    for (k = 17; k <= 20; k += 3) {         /* the question goes away */
        print_row = k;
        print_col = 5;
        for (n = 0; n != 8; ++n)
            print(SCORES + 5, 3);
    }
}

static void scores_show(void)
{
    uint8_t n, place = rank();

    light_go(0);
    scene(SCENE_FAME);
    print_hue = HUE_TURN;
    print(TEXT_SCORES);
    for (n = 0; n != 5; ++n)
        score_print(n);
    light_go(1);
    if (place != 5)
        name_enter(place);
    print(TEXT_FOR_MENU);
    key_wait();
    keys_up();
    light_go(0);
}

/* The end of a game: the words over the game, and then the scores. */
void *front_over(void)
{
    CALL(VIEW, draw_box);
    print_hue = HUE_YELLOW;
    print(TEXT_OVER);
    ticks_wait(hz60 ? 159 : 133);           /* 9.3 million T-states */
    playing = PLAY_NONE;
    sound_quiet();
    tune_start();
    scores_show();
    return 0;
}

/* ---- the menu ---- */

static uint8_t control;                     /* [C72C] */

static void menu_print(void)
{
    *ORIG(MARK_KEYS) = control == MODE_KEYS;
    *ORIG(MARK_KEMPSTON) = control == MODE_KEMPSTON;
    *ORIG(MARK_CURSOR) = control == MODE_CURSOR;
    print_hue = HUE_WHITE;
    print(TEXT_MENU);
    if (sound_on)
        print(TEXT_SOUND_ON);
    else
        print(TEXT_SOUND_OFF);
}

static void menu_open(void)
{
    scene(SCENE_CONSOLE);
    menu_print();
    tune_notes = 500;
    light_go(1);
    keys_up();
}

/* The joystick port has other bits than those of a joystick. */
static void no_stick(void)
{
    page_new();
    print(TEXT_NO_STICK);
    light_go(1);
    keys_up();
    while (key_code() != 'M')
        tick();
    keys_up();
    light_go(0);
    menu_open();
}

void *front_menu(void)
{
    uint8_t k;

    memset(game.score, '0', 5);
    tune_start();
    menu_open();
    for (;;) {
        tick();
        k = tune_notes ? key_code() : '6';
        if (!k)
            continue;
        if (tune_notes)
            keys_up();
        switch (k) {
        case '1':
            control = MODE_CURSOR;
            menu_print();
            continue;
        case '2':
            if (joystick() >= 0x20)
                no_stick();
            else {
                control = MODE_KEMPSTON;
                menu_print();
            }
            continue;
        case '3':
            control = MODE_KEYS;
            menu_print();
            continue;
        case '4':
            briefing();
            break;
        case '5':
            scores_show();
            break;
        case '7':
            sound_on = !sound_on;
            menu_print();
            continue;
        case '0':
        case '6':
            menu_mode = k == '6' ? MODE_DEMO : control;
            light_go(0);
            tune_stop();
            return 0;
        default:
            continue;
        }
        light_go(0);
        menu_open();
    }
}
