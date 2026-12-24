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

/* The same for a ball at d from the eye along the world's axes, which must be
 * under 128 units long, with a quicker sum that lets a little more through.
 * Also false if the whole ball is far or more deep, unless far is 0. axes
 * comes from rotate_axes. */
int view_sees(int axes[3][3], const int d[3], int radius, int far);

/* The edges of the screen that a point is beyond, as OUT_ bits. When all of a
 * face's points share a bit, no part of it can show. */
#define OUT_LEFT   1
#define OUT_RIGHT  2
#define OUT_TOP    4
#define OUT_BOTTOM 8
#define OUT_NEAR   16
int view_outside(int x, int y, int z);

/* The same, without OUT_NEAR, for a point in front of the eye at a pixel. */
int view_pixel_outside(int x, int y);

/* Cut a convex face to the near plane and the guard on each side. in has
 * 4 corners, and out has room for CLIP_MAX. Returns the corners left, 0 or
 * at least 3. Two faces that share an edge get the same cut points. */
int view_clip(ViewPoint *out, const ViewPoint *in);

/* True only if a flat face is turned away from the eye, even when part of it
 * is behind the eye. a, b and d are its first, second and last corners. A
 * face that is nearly edge-on may get 0 either way. Edges are under 32 units
 * long, and corners within 120 of the eye. */
int view_faces_away(const ViewPoint *a, const ViewPoint *b,
                    const ViewPoint *d);

/* The pixel for a point inside those planes, rounded as the matrix call's
 * results are. */
void view_project(int *sx, int *sy, const ViewPoint *p);

/* For corners in pixels, in order, 3 or 4 of them (repeat the last for 3):
 * positive when they run clockwise on the screen, 0 when edge-on. */
int view_area2(const int *x, const int *y);

/* 1 if a face of four corners, cut from corner 0 to 2, has neither half facing
 * the eye. One that bends may have just one that does. */
int view_halves_away(const int *x, const int *y);

/* For a face with a picture, corners in pixels. Neighbours with other sizes or
 * slopes step along their shared edge differently, which leaves pinholes. So
 * this moves the right and lower edges out, under or over the next face: a
 * pixel for the steps, and one for a neighbour that is split where this one
 * isn't. Corners run clockwise, so those are the edges that go mostly down or
 * to the left. Returns 0, and moves nothing, if the face is turned away. */
int view_widen(int *x, int *y);

#endif
