#ifndef PLATFORM_POINTS_H
#define PLATFORM_POINTS_H

#include "types.h"

#include "core/screen.h"
#include "core/view.h"

/* In points.s, which has these numbers written out. */
#if SCREEN_W != 320 || SCREEN_H != 240 || VIEW_GUARD != 4 || VIEW_DIST != 200 \
    || VIEW_GUARD_PIXELS != 800 || VIEW_NEAR != 65536
#error points.s must change too
#endif
#if OUT_LEFT != 1 || OUT_RIGHT != 2 || OUT_TOP != 4 || OUT_BOTTOM != 8
#error points.s must change too
#endif

#define POINTS_MOST 64 /* in one call */
#if POINTS_MOST > 255
#error the result of points_pixels has 8 bits for the count
#endif

/* Move points, 1 or more of them, by the same vector. */
void points_place(s32 *to, const int *from, int count, const int by[3]);

/* Turn projected points, 16.16 around the middle of the screen, into pixels, up
 * to the first that is nearer than VIEW_NEAR or beyond the guard, and the edges
 * that each is beyond, as OUT_ bits. count is 1 to POINTS_MOST. Returns how
 * many it did, and from bit 8 the OUT_ bits that all of those share. */
int points_pixels(const s32 *from, int *to_x, int *to_y, int count,
                  unsigned char *outside);

/* In debug builds, log it if the results differ from those of the same loops in
 * C. A scenario fails on a line that it doesn't expect. */
#ifdef DEBUG
void points_check_place(const s32 *to, const int *from, int count,
                        const int by[3]);
void points_check_pixels(int result, const s32 *from, const int *to_x,
                         const int *to_y, int count,
                         const unsigned char *outside);
#endif

#endif
