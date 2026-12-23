#ifndef PLATFORM_CLOCK_H
#define PLATFORM_CLOCK_H

#include "types.h"

Err clock_open(void);

/* Microseconds, from an unknown start. Wraps after 71 minutes, so use only
 * the difference between two calls, as unsigned. */
Err clock_read(u32 *usec);

#endif
