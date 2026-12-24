#ifndef PLATFORM_RENDER3D_H
#define PLATFORM_RENDER3D_H

#include "types.h"

#include "core/texture.h"

/* Faces of one colour, each drawn as a cel of one pixel, stretched, and faces
 * with a picture. Each frame:
 *
 *   render_begin with the eye;
 *   for each object, farthest first: render_points, then for each face
 *   either render_face and render_paint, or render_textured;
 *   render_end.
 *
 * There is no depth buffer. A later face covers an earlier one. Positions
 * are 16.16, and no point may be 120 units or more from the eye. */

#define RENDER_MAX_POINTS 64 /* in one render_points */

/* max_cels: a face takes one, and up to four where the near
 * plane or the guard, far outside the screen, cuts it. */
Err render_open(int max_cels);
void render_close(void);

/* axes comes from rotate_axes in core/rotate.h. */
void render_begin(const int eye[3], int axes[3][3]);

/* False if a ball at pos is out of sight. depth is for sorting. */
int render_sees(const int pos[3], int radius, int *depth);

/* Place an object's points, 1 to RENDER_MAX_POINTS of them: turned by axes,
 * or not at all when that is NULL, then moved to pos. Returns 0 if they are
 * all beyond one edge of the screen, so that no face of them can show. */
int render_points(const int (*points)[3], int count, const int pos[3],
                  int axes[3][3]);

/* Add a face over the last render_points. Corners run clockwise from
 * outside; a triangle repeats its last one. Returns 0 if it can't be seen.
 * Otherwise give it a colour with render_paint. The two are apart so that
 * nobody works out the shade of a face that doesn't show. */
int render_face(const unsigned char corners[4]);
void render_paint(unsigned int rgb15);

/* Add a cell of a height map, in one colour. Its points were given row by row,
 * side of them to a row, and first is the one with the smallest x and z. The
 * four needn't lie in one plane. Seen from nearly along it, as on the crest of
 * a hill, a cell can be turned away as a whole while half of it still shows.
 * This draws that half, where render_face would leave a hole. */
void render_grid_cell(int first, int side, unsigned int rgb15);

/* Add a band across the whole screen, from row top to the one before bottom,
 * for a sky or a sea. Rows outside the screen are left out. Returns 0 if none
 * is left. Otherwise give it a colour with render_paint. */
int render_band(int top, int bottom);

/* Add a face with a picture, whose top left is at the first corner. shade is
 * from shade_eighths. The texture must be in memory for cels, and stay there
 * until render_end. The engine can't correct perspective or cut a picture, so
 * a near face is split into smaller ones, and where it reaches past the eye,
 * as far as blocks of 4 by 4 pixels, drawn in one colour. */
void render_textured(const unsigned char corners[4], const Texture *texture,
                     int shade);

/* render_grid_cell with a picture, whose top is at the larger z. shade is from
 * shade_eighths. rgb15 is the plain colour, shaded already, for a cell seen
 * nearly edge-on. The middle size of the picture is used even close by, so it
 * should look the same as the largest. */
void render_grid_picture(int first, int side, const Texture *texture,
                         int shade, unsigned int rgb15);

/* Add a picture that stands upright and always turns towards the eye. top and
 * foot are points of the last render_points, one above the other, in the
 * middle of its edges. half is half its width, 16.16. The eye must not roll. */
void render_card(int top, int foot, int half, const Texture *texture,
                 int shade);

/* Cells and cards with pictures fade with distance, by each picture's faded
 * palettes, and are left out from end on, 16.16. The fade is as long as that of
 * core/fog.h. 0 is for no fog, and render_begin sets it back to that. */
void render_fog(int end);

/* For anything else in the fog: a colour, faded as far as a point of the last
 * render_points is. Without fog, the same colour. */
unsigned int render_faded(int point, unsigned int rgb15);

/* 0: split only the faces that can't be drawn otherwise, so that the bent
 * pictures show. render_begin sets it back to 1. */
void render_split(int for_perspective);

/* Send it all to the screen. Returns the cels drawn, or an error. *dropped
 * is how many more cels there was no room for. */
Err render_end(int *dropped);

#endif
