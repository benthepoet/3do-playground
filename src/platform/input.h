#ifndef PLATFORM_INPUT_H
#define PLATFORM_INPUT_H

#include "types.h"

#include "core/pad.h"

Err input_open(void);

/* Update pad from the first controller. Call once a loop. */
Err input_read(Pad *pad);

#endif
