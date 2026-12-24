#ifndef PLATFORM_DISPLAY_H
#define PLATFORM_DISPLAY_H

#include "types.h"
#include "graphics.h"

/* A 320x240 display with three screens, 150 KB of VRAM each. Each frame: display_clear unless the
 * drawing covers the whole screen, display_draw, display_flip. */

/* What you draw once shows only on every third flip. A screen that changes
 * rarely must be drawn this many times. */
#define DISPLAY_SCREENS 3

Err display_open(void);
Err display_clear(unsigned int rgb15); /* as RGB15 in core/shade.h */

/* Fill rows *top to *bottom - 1 as far as whole pages of VRAM allow, which is
 * far faster than drawing. Narrows the two to the rows it has filled, or to
 * none if there are too few to be worth it. The caller draws the others. Call
 * it after display_clear and before display_draw. */
Err display_fill(int *top, int *bottom, unsigned int rgb15);

Err display_draw(CCB *cels);

/* The system's 8-pixel font: always light grey on dark grey, whatever the pens
 * are set to. It has A-Z (lower case is drawn as upper), 0-9, space and
 * ! * ( ) - + = : , . ? / and leaves a gap for anything else. Slow,
 * about 0.13 ms a character in Opera: for menus and short labels. */
Err display_text(int x, int y, const char *text);

/* Show the finished picture from the next vertical blank on. Waits for that
 * blank, or if the picture was late, only until there is a screen to draw
 * on. */
Err display_flip(void);

#endif
