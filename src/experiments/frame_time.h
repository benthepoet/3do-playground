#ifndef EXPERIMENTS_FRAME_TIME_H
#define EXPERIMENTS_FRAME_TIME_H

#include "types.h"

/* Shows the time a frame takes: the worst of the last second. It reads 0
 * until the first second is over. */
void frame_time_open(void);
void frame_time_toggle(void);

/* Call last in a frame, with the clock at its start and the ticks since the
 * one before. The text's own time isn't counted. */
Err frame_time_draw(u32 started, int steps);

#endif
