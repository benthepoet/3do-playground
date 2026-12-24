#include "core/walker.h"

#include "core/camera.h"
#include "core/fix.h"
#include "core/rotate.h"

#define JUMP_FOR 6 /* so that a press just before landing still jumps */

void walker_init(Walker *w, const int pos[3])
{
    int i;

    for (i = 0; i < 3; i++)
        w->pos[i] = pos[i];
    w->yaw = 0;
    w->pitch = 0;
    w->rise = 0;
    w->on_ground = 0;
    w->behind = 0;
    w->jump_for = 0;
    w->touched = 0;
}

static int go(int pos[3], const Solid *solids, int count, int axis,
              int distance, unsigned int *touched)
{
    Solid body;
    int gone;

    body.lo[0] = pos[0] - WALKER_HALF;
    body.hi[0] = pos[0] + WALKER_HALF;
    body.lo[1] = pos[1];
    body.hi[1] = pos[1] + WALKER_TALL;
    body.lo[2] = pos[2] - WALKER_HALF;
    body.hi[2] = pos[2] + WALKER_HALF;
    gone = solid_sweep(solids, count, &body, axis, distance, touched);
    pos[axis] += gone;
    return gone;
}

static int size_of(int distance)
{
    return distance < 0 ? -distance : distance;
}

/* Along x or z. What it can't pass it tries to step onto. */
static void walk(Walker *w, const Solid *solids, int count, int axis,
                 int distance)
{
    unsigned int hit = 0;
    unsigned int ignored = 0;
    int up[3];
    int gone;
    int i;

    for (i = 0; i < 3; i++)
        up[i] = w->pos[i];
    gone = go(w->pos, solids, count, axis, distance, &hit);
    if (gone != distance && w->on_ground
        && go(up, solids, count, 1, WALKER_STEP, &ignored) == WALKER_STEP
        && size_of(go(up, solids, count, axis, distance, &ignored))
               > size_of(gone)) {
        go(up, solids, count, 1, -WALKER_STEP, &ignored);
        w->behind += up[1] - w->pos[1];
        if (w->behind > WALKER_STEP)
            w->behind = WALKER_STEP;
        for (i = 0; i < 3; i++)
            w->pos[i] = up[i];
        return;
    }
    w->touched |= hit;
}

static void fall(Walker *w, const Solid *solids, int count)
{
    int gone;

    if (w->jump_for > 0) {
        w->jump_for--;
        if (w->on_ground) {
            w->rise = WALKER_JUMP;
            w->jump_for = 0;
        }
    }
    w->rise -= WALKER_PULL;
    if (w->rise < -WALKER_FALL)
        w->rise = -WALKER_FALL;
    gone = go(w->pos, solids, count, 1, w->rise, &w->touched);
    w->on_ground = w->rise < 0 && gone != w->rise;
    if (gone != w->rise)
        w->rise = 0; /* the ground, or a bumped head */
}

void walker_step(Walker *w, const Solid *solids, int count, const Pad *pad,
                 int ticks)
{
    int fwd = 0;
    int side;
    int s;
    int k;
    int dx;
    int dz;

    if (pad->pressed & PAD_A)
        w->jump_for = JUMP_FOR; /* kept while ticks is 0 */
    if (ticks <= 0)
        return;
    camera_look(&w->yaw, &w->pitch, pad->held, ticks);
    if (!(pad->held & PAD_C))
        fwd = ((pad->held & PAD_UP) != 0) - ((pad->held & PAD_DOWN) != 0);
    side = ((pad->held & PAD_R) != 0) - ((pad->held & PAD_L) != 0);
    s = angle_sin(w->yaw);
    k = angle_cos(w->yaw);
    dx = fix_mul(s, fwd * WALKER_MOVE) + fix_mul(k, side * WALKER_MOVE);
    dz = fix_mul(k, fwd * WALKER_MOVE) - fix_mul(s, side * WALKER_MOVE);
    /* One tick at a time, so that a jump is the same at any frame rate. */
    do {
        w->touched = 0;
        w->behind -= WALKER_EASE;
        if (w->behind < 0)
            w->behind = 0;
        walk(w, solids, count, 0, dx);
        walk(w, solids, count, 2, dz);
        fall(w, solids, count);
    } while (--ticks > 0);
}

void walker_eye(const Walker *w, int eye[3])
{
    eye[0] = w->pos[0];
    eye[1] = w->pos[1] + WALKER_EYE - w->behind;
    eye[2] = w->pos[2];
}
