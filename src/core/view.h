#ifndef CORE_VIEW_H
#define CORE_VIEW_H

#include "core/fix.h"
#include "core/screen.h"

/* What the eye sees. Points here are in view space, 16.16: x right, y up,
 * z away from the eye, which is at 0, 0, 0. */

#define VIEW_DIST 200     /* eye to screen, in pixels: 77 degrees across */
#define VIEW_NEAR FIX_ONE /* nothing nearer is drawn */

/* A face may reach this many times z to each side, which is 800 pixels from
 * the centre. It keeps edges under the 2048 pixels that a CCB can hold. */
#define VIEW_GUARD        4
#define VIEW_GUARD_PIXELS (VIEW_GUARD * VIEW_DIST)

#define CLIP_MAX 9 /* four corners, and one more for each of five planes */

typedef struct ViewPoint {
    int x, y, z;
    int tag; /* the caller's, 0 or more. -1 marks a corner that clipping made */
} ViewPoint;

/* False only if a ball around x, y, z is wholly out of sight. */
int view_ball(int x, int y, int z, int radius);

/* The edges of the screen that a point is beyond, as OUT_ bits. When all of a
 * face's points share a bit, no part of it can show. */
#define OUT_LEFT   1
#define OUT_RIGHT  2
#define OUT_TOP    4
#define OUT_BOTTOM 8
#define OUT_NEAR   16
int view_outside(int x, int y, int z);

/* Cut a convex face to the near plane and the guard on each side. in has
 * 4 corners, and out has room for CLIP_MAX. Returns the corners left, 0 or
 * at least 3. Two faces that share an edge get the same cut points. */
int view_clip(ViewPoint *out, const ViewPoint *in);

/* The pixel for a point inside those planes, rounded as the matrix call's
 * results are. */
void view_project(int *sx, int *sy, const ViewPoint *p);

/* For corners in pixels, in order, 3 or 4 of them (repeat the last for 3):
 * positive when they run clockwise on the screen, 0 when edge-on. */
int view_area2(const int *x, const int *y);

#endif
