#include "platform/clock.h"

#include "time.h"
#include "timerutils.h"

static Item timer_io;

Err clock_open(void)
{
    timer_io = CreateTimerIOReq();
    return timer_io < 0 ? timer_io : 0;
}

Err clock_read(u32 *usec)
{
    u32 seconds;
    u32 rest;
    Err err;

    err = GetUSecTime(timer_io, &seconds, &rest);
    if (err >= 0)
        *usec = seconds * 1000000 + rest;
    return err;
}
