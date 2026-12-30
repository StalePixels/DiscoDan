/* The bank rules, for main memory. */
#include "rules.h"

void *rules_begin(void)
{
    rules_new();
    return 0;
}

void *rules_play(void)
{
    uint8_t end;

    do {
        end = rules_tunnel();
        if (!end)
            end = rules_reactor();
    } while (!end);
    return (void *)(uint16_t)end;
}
