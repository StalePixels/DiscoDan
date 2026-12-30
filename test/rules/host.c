/* The rules on this computer, for rules.py. The keys and the time are here, and at each
 * pass Python looks at the state. */
#define HOST
#include "../../src/rules/state.c"
#include "../../src/rules/common.c"
#include "../../src/rules/reactor.c"
#undef PAC_LIMITS
#define energy_less tunnel_energy_less
#define demo_ends tunnel_demo_ends
#define dies tunnel_dies
#define jump_step tunnel_jump_step
#undef T_ROW
#undef T_DAN
#undef T_KEY
#undef T_LIGHTS
#undef T_SCORE
#include "../../src/rules/tunnel.c"
#include "../../src/rules/calls.c"

uint8_t orig_bytes[16384];
long long host_time;
uint8_t host_key, host_fire, host_joy;
void (*host_pass)(void);
void (*host_spend)(void);

void spend(uint16_t n)
{
    host_time += n * 16LL;
    if (host_spend)
        host_spend();
}
void on_tone(uint16_t cycles, uint16_t pitch) { }
uint8_t key_code(void) { return host_key; }
uint8_t key_fire(void) { return host_fire; }
uint8_t joystick(void) { return host_joy; }
void on_pass(void) { host_pass(); }
void on_fx(uint8_t n) { }
