/* The state of a game. It is in main memory, where the picture and the tests read it. */
#include "rules.h"

game_t game;
reactor_t reactor;
tunnel_t tunnel = { 1 };
uint8_t playing, bonus, lights_turn;
