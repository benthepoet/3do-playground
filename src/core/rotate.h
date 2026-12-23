#ifndef CORE_ROTATE_H
#define CORE_ROTATE_H

/* Angles are whole numbers, ANGLE_FULL to a circle, and wrap. */
#define ANGLE_FULL    4096
#define ANGLE_QUARTER (ANGLE_FULL / 4)
#define ANGLE_MASK    (ANGLE_FULL - 1)

/* 16.16, within 0.0001. */
int angle_sin(int angle);
int angle_cos(int angle);

/* Where the axes end up: rows[0] is right (x), rows[1] up (y) and rows[2]
 * forward (z), as 16.16 unit vectors. With x to the right and y up, z points
 * away from the viewer. Yaw turns forward towards right, then pitch raises
 * it. As a matrix for v * M this turns an object. Its transpose turns the
 * world for a camera that faces that way. */
void rotate_axes(int rows[3][3], int yaw, int pitch);

#endif
