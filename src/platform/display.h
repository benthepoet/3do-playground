#ifndef PLATFORM_DISPLAY_H
#define PLATFORM_DISPLAY_H

#include "types.h"
#include "graphics.h"

/* A double-buffered 320x240 display. Each frame: display_clear,
 * display_draw, display_flip. */

Err display_open(void);
Err display_clear(void);
Err display_draw(CCB *cels);

/* Show the finished picture and wait for the vertical blank. */
Err display_flip(void);

#endif
