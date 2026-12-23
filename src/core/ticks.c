#include "core/ticks.h"

void ticks_init(Ticks *t, unsigned int now)
{
    t->last = now;
    t->spare = 0;
}

int ticks_step(Ticks *t, unsigned int now)
{
    unsigned int due = now - t->last; /* right even when now has wrapped */
    int n = 0;

    t->last = now;
    if (due >= TICKS_MAX * TICK_USEC) {
        t->spare = 0;
        return TICKS_MAX;
    }
    due += t->spare;
    while (due >= TICK_USEC) { /* at most TICKS_MAX times */
        due -= TICK_USEC;
        n++;
    }
    t->spare = due;
    return n;
}
