#ifndef PLATFORM_RENDER3D_H
#define PLATFORM_RENDER3D_H

#include "types.h"

/* Flat-shaded faces, each drawn as a cel of one pixel, stretched. Each frame:
 *
 *   render_begin with the eye;
 *   for each object, farthest first: render_points, then render_face and
 *   render_paint for each face;
 *   render_end.
 *
 * There is no depth buffer. A later face covers an earlier one. Positions
 * are 16.16, and no point may be 120 units or more from the eye. */

#define RENDER_MAX_POINTS 49 /* in one render_points */

/* max_cels: a face takes one, and up to four where the near
 * plane or the guard, far outside the screen, cuts it. */
Err render_open(int max_cels);
void render_close(void);

/* axes comes from rotate_axes in core/rotate.h. */
void render_begin(const int eye[3], int axes[3][3]);

/* False if a ball at pos is out of sight. depth is for sorting. */
int render_sees(const int pos[3], int radius, int *depth);

/* Place an object's points, 1 to RENDER_MAX_POINTS of them: turned by axes, or not at all when that is NULL,
 * then moved to pos. */
void render_points(const int (*points)[3], int count, const int pos[3],
                   int axes[3][3]);

/* Add a face over the last render_points. Corners run clockwise from
 * outside; a triangle repeats its last one. Returns 0 if it can't be seen.
 * Otherwise give it a colour with render_paint. The two are apart so that
 * nobody works out the shade of a face that doesn't show. */
int render_face(const unsigned char corners[4]);
void render_paint(unsigned int rgb15);

/* Send it all to the screen. Returns the cels drawn, or an error. *dropped
 * is how many more cels there was no room for. */
Err render_end(int *dropped);

#endif
