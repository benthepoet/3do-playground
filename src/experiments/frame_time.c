#include "experiments/frame_time.h"

#include "core/readout.h"
#include "core/screen.h"
#include "core/ticks.h"
#include "platform/clock.h"
#include "platform/display.h"

static int shown;
static u32 worst; /* microseconds, in this second */
static int worst_ticks;
static char readout[READOUT_SIZE];

void frame_time_open(void)
{
    shown = 1;
    worst = 0;
    worst_ticks = 0;
    readout_format(readout, 0);
}

void frame_time_toggle(void)
{
    shown = !shown;
}

/* The time is taken before the text is drawn, because the text is slow. */
Err frame_time_draw(u32 started, int steps)
{
    u32 now;
    Err err;

    err = clock_read(&now);
    if (err < 0)
        return err;
    if (now - started > worst)
        worst = now - started;
    worst_ticks += steps;
    if (worst_ticks >= TICKS_PER_SEC) {
        readout_format(readout, (unsigned int)worst);
        worst = 0;
        worst_ticks = 0;
    }
    if (!shown)
        return 0;
    return display_text(SAFE_LEFT, SAFE_TOP, readout);
}
