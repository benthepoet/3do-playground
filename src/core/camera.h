#ifndef CORE_CAMERA_H
#define CORE_CAMERA_H

/* A camera that flies over the world of the flat-shaded experiment. */

#define CAMERA_REACH FIX(40) /* the largest |x| and |z| */
#define CAMERA_LOW   FIX(2)
#define CAMERA_HIGH  FIX(20)
#define CAMERA_PITCH 680     /* the steepest look up or down, 60 degrees */

#define CAMERA_MOVE  13107   /* 0.2 a tick, 12 units a second */
#define CAMERA_TURN  17      /* 90 degrees a second */

typedef struct Camera {
    int pos[3]; /* 16.16 */
    int yaw;
    int pitch;
} Camera;

void camera_init(Camera *c);

/* held is a mask of PAD_*. Up and down move, left and right turn, L and R
 * step sideways, A rises, B sinks. With C, up and down look instead. */
void camera_step(Camera *c, unsigned int held, int ticks);

#endif
