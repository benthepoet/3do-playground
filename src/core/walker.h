#ifndef CORE_WALKER_H
#define CORE_WALKER_H

#include "core/pad.h"
#include "core/solid.h"

/* Someone who walks, jumps and falls among solids, and sees through their own
 * eyes. */

/* No solid comes nearer to the eye than WALKER_HALF. The farthest thing that
 * the near plane can cut off is in the corners of the screen, at 1.41 (see
 * VIEW_NEAR), so a wall never opens up. */
#define WALKER_HALF 98304  /* 1.5: half as wide, and as deep */
#define WALKER_EYE  FIX(3) /* above the feet */
#define WALKER_TALL (WALKER_EYE + WALKER_HALF)

#define WALKER_MOVE 13107  /* 0.2 a tick, 12 units a second */
#define WALKER_STEP FIX(1) /* walks up a step this high without a jump */
#define WALKER_JUMP 19114  /* a tick: rises 5.0 units */
#define WALKER_PULL 546    /* gravity, a tick each tick: 30 units / s / s */
#define WALKER_FALL FIX(1) /* the fastest, a tick */
#define WALKER_EASE 6554   /* 0.1 a tick: how fast the eye follows a step */

typedef struct Walker {
    int pos[3]; /* the middle of the feet, 16.16 */
    int yaw;
    int pitch;
    int rise;      /* speed up, a tick */
    int on_ground;
    int behind;    /* how far the eye is still below its place */
    int jump_for;  /* ticks that a press of A still counts for */
    unsigned int touched; /* a bit for each solid that stopped it */
} Walker;

/* pos must be clear of every solid. */
void walker_init(Walker *w, const int pos[3]);

/* Up and down walk, left and right turn, L and R step sideways, A jumps.
 * With C, up and down look instead. count is at most SOLIDS_MAX. */
void walker_step(Walker *w, const Solid *solids, int count, const Pad *pad,
                 int ticks);

void walker_eye(const Walker *w, int eye[3]);

#endif
