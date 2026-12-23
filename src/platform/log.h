#ifndef PLATFORM_LOG_H
#define PLATFORM_LOG_H

#include "types.h"
#include "debug.h"

/* tests/scenarios/ looks for lines that start with this. kprintf prints at
 * most 3 values after the format. */
#define LOG "game: "

/* If err is an error, report it and stop for good. */
void check(Err err, const char *what);

#endif
