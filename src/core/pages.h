#ifndef CORE_PAGES_H
#define CORE_PAGES_H

/* The VRAM hardware can fill whole pages far faster than cels can draw. A page
 * is 2048 bytes, and a screen keeps its rows in pairs of 1280 bytes, so pages
 * and rows don't line up.
 *
 * Find the pages that hold nothing but rows top to bottom - 1. Returns how
 * many there are, and sets *first to the first. Then narrows *top and *bottom
 * to the rows that lie wholly inside them: the caller draws the others. If
 * none do, it returns 0 and leaves an empty range. top is at least 0. */
int pages_between(int *top, int *bottom, int *first);

#endif
