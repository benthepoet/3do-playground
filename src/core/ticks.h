#ifndef CORE_TICKS_H
#define CORE_TICKS_H

/* Turns elapsed time into whole steps of 1/60 s, so that things move at the
 * same speed whatever the frame rate, on NTSC and PAL alike. */

#define TICKS_PER_SEC 60
#define TICK_USEC     16667
#define TICKS_MAX     6 /* after a long stall, slow down instead of jumping */

typedef struct Ticks {
    unsigned int last; /* time of the last call */
    unsigned int spare; /* less than one tick, not yet handed out */
} Ticks;

/* now is a clock in microseconds. It may wrap past 2^32. */
void ticks_init(Ticks *t, unsigned int now);

/* The steps to run since the last call, 0 to TICKS_MAX. */
int ticks_step(Ticks *t, unsigned int now);

#endif
