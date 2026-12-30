/* Start-up, then the title, the menu and the games. */
#include <stdint.h>
#include <arch/zxn.h>
#include <intrinsic.h>

#include "game.h"

uint8_t program_runs;                   /* for the tests: 0xA5 when the memory is set up */

static void play(void)
{
    uint8_t end;

    CALL(RULES, rules_begin);
    game.mode = menu_mode;
    end = (uint8_t)(uint16_t)CALL(RULES, rules_play);
    bonus = 0;
    if (end == END_OVER && game.mode != MODE_DEMO)
        CALL(FRONT, front_over);
}

int main(void)
{
    intrinsic_di();
    ZXN_NEXTREG(REG_TURBO_MODE, 0x03);      /* 28 MHz */
    sp_far8(boot_run, SPO_PAGE_BOOT);
    load_group(GROUP_CODE);
    load_group(GROUP_BASIC);
    scenes_load();
    CALL(VIEW, draw_start);
    CALL(VIEW, view_start);
    sys_start();
    program_runs = 0xA5;
    CALL(FRONT, front_title);
    for (;;) {
        CALL(FRONT, front_menu);
        play();
        playing = PLAY_NONE;
        sound_quiet();
    }
}
