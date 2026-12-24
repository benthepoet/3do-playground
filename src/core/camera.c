#include "core/camera.h"

#include "core/fix.h"
#include "core/pad.h"
#include "core/rotate.h"

static int clamp(int v, int lo, int hi)
{
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    return v;
}

/* 1, -1 or 0. */
static int axis(unsigned int held, unsigned int plus, unsigned int minus)
{
    return ((held & plus) != 0) - ((held & minus) != 0);
}

void camera_init(Camera *c, int reach, int low)
{
    c->pos[0] = 0;
    c->pos[1] = FIX(8);
    c->pos[2] = FIX(-26);
    c->yaw = 0;
    c->pitch = -160;
    c->reach = reach;
    c->low = low;
}

void camera_look(int *yaw, int *pitch, unsigned int held, int ticks)
{
    *yaw = (*yaw + axis(held, PAD_RIGHT, PAD_LEFT) * ticks * CAMERA_TURN)
           & ANGLE_MASK;
    if (held & PAD_C)
        *pitch = clamp(*pitch + axis(held, PAD_UP, PAD_DOWN) * ticks
                                    * CAMERA_TURN,
                       -CAMERA_PITCH, CAMERA_PITCH);
}

void camera_step(Camera *c, unsigned int held, int ticks)
{
    int fwd = axis(held, PAD_UP, PAD_DOWN) * ticks;
    int side = axis(held, PAD_R, PAD_L) * ticks;
    int rise = axis(held, PAD_A, PAD_B) * ticks;
    int s;
    int k;

    camera_look(&c->yaw, &c->pitch, held, ticks);
    if (held & PAD_C)
        fwd = 0;
    /* Level flight: looking down doesn't make it sink. */
    s = angle_sin(c->yaw);
    k = angle_cos(c->yaw);
    c->pos[0] = clamp(c->pos[0] + fix_mul(s, fwd * CAMERA_MOVE)
                      + fix_mul(k, side * CAMERA_MOVE),
                      -c->reach, c->reach);
    c->pos[1] = clamp(c->pos[1] + rise * CAMERA_MOVE,
                      c->low, CAMERA_HIGH);
    c->pos[2] = clamp(c->pos[2] + fix_mul(k, fwd * CAMERA_MOVE)
                      - fix_mul(s, side * CAMERA_MOVE),
                      -c->reach, c->reach);
}
