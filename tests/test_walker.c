/* PC tests for src/core/walker.c. */
#include "check_near.h"
#include "core/camera.h"
#include "core/fix.h"
#include "core/rotate.h"
#include "core/walker.h"

#define BOX(x0, x1, y0, y1, z0, z1) \
    { { FIX(x0), FIX(y0), FIX(z0) }, { FIX(x1), FIX(y1), FIX(z1) } }

static const Solid solids[] = {
    BOX(-40, 40, -4, 0, -40, 40), /* the ground */
    BOX(-10, 10, 0, 9, 10, 12),   /* a wall ahead */
    BOX(10, 14, 0, 1, -2, 2),     /* two steps to the right */
    BOX(14, 18, 0, 2, -2, 2),
    BOX(18, 22, 0, 4, -2, 2),     /* too high to walk up */
    BOX(-14, -10, 0, 1, -2, 2),   /* a low step to the left, no headroom */
    BOX(-14, -10, 5, 6, -2, 2),
    BOX(-2, 2, 5, 6, -12, -8),    /* a slab behind */
    BOX(28, 32, 0, 1, -30, -26),  /* a step, with a slab over its edge */
    /* It starts 0.1 before the step, which is less than a tick's walk. */
    { { FIX(28) - 6554, FIX(5), FIX(-30) },
      { FIX(32) + 6554, FIX(6), FIX(-26) } },
    BOX(-30, -29, 0, 1, -30, -26), /* steps too steep to follow smoothly */
    BOX(-29, -28, 0, 2, -30, -26),
    BOX(-28, -20, 0, 3, -30, -26)
};

#define SOLIDS ((int)(sizeof(solids) / sizeof(solids[0])))

static void run(Walker *w, unsigned int held, unsigned int pressed, int ticks)
{
    Pad pad;

    pad_init(&pad);
    pad.held = held;
    pad.pressed = pressed;
    walker_step(w, solids, SOLIDS, &pad, ticks);
}

static void start(Walker *w, int x, int z)
{
    int pos[3];

    pos[0] = x;
    pos[1] = 0;
    pos[2] = z;
    walker_init(w, pos);
    run(w, 0, 0, 1); /* onto the ground */
}

static void test_walk(void)
{
    Walker w;

    start(&w, 0, 0);
    CHECK_EQ(w.on_ground, 1);
    CHECK_EQ(w.pos[1], 0);
    CHECK_EQ(w.touched, 1);
    run(&w, PAD_UP, 0, 30);
    CHECK_NEAR(w.pos[2], FIX(6), 64);
    CHECK_EQ(w.pos[0], 0);
    run(&w, PAD_R, 0, 5);
    CHECK_NEAR(w.pos[0], FIX(1), 64);
    run(&w, PAD_DOWN | PAD_L, 0, 5);
    CHECK_NEAR(w.pos[0], 0, 64);
    CHECK_NEAR(w.pos[2], FIX(5), 64);

    /* C looks, and doesn't walk. */
    start(&w, 0, 0);
    run(&w, PAD_UP | PAD_C, 0, 5);
    CHECK_EQ(w.pos[2], 0);
    CHECK_EQ(w.pitch, 5 * CAMERA_TURN);

    /* Into the wall: it stops against it, and lights it up. */
    start(&w, 0, 0);
    run(&w, PAD_UP, 0, 100);
    CHECK_EQ(w.pos[2], FIX(10) - WALKER_HALF);
    CHECK_EQ(w.touched, 1 | 2);
    run(&w, 0, 0, 1);
    CHECK_EQ(w.touched, 1);

    /* At a slant it slides along. */
    start(&w, 0, FIX(8));
    w.yaw = ANGLE_FULL / 8;
    run(&w, PAD_UP, 0, 30);
    CHECK_EQ(w.pos[2], FIX(10) - WALKER_HALF);
    CHECK_NEAR(w.pos[0], fix_mul(angle_sin(ANGLE_FULL / 8), FIX(6)), 64);
}

static void test_steps(void)
{
    Walker w;
    int eye[3];
    int last;
    int i;

    start(&w, FIX(8), 0);
    w.yaw = ANGLE_QUARTER;
    last = WALKER_EYE;
    for (i = 0; i < 60; i++) {
        run(&w, PAD_UP, 0, 1);
        walker_eye(&w, eye);
        /* The eye glides up, and never comes too near a step. */
        CHECK_EQ(eye[1] - last <= WALKER_EASE && eye[1] >= last, 1);
        CHECK_EQ(eye[1] - w.pos[1] >= WALKER_HALF, 1);
        last = eye[1];
    }
    /* Up both steps, and no farther than the block. */
    CHECK_EQ(w.pos[1], FIX(2));
    CHECK_EQ(eye[1], FIX(2) + WALKER_EYE);
    CHECK_EQ(w.pos[0], FIX(18) - WALKER_HALF);
    CHECK_EQ(w.on_ground, 1);

    /* It walks off the side, and falls to the ground. */
    run(&w, PAD_R, 0, 60);
    CHECK_EQ(w.pos[1], 0);
    CHECK_EQ(w.on_ground, 1);

    /* A step that it would bump its head on stays a wall. */
    start(&w, FIX(-8), 0);
    w.yaw = 3 * ANGLE_QUARTER;
    run(&w, PAD_UP, 0, 60);
    CHECK_EQ(w.pos[0], FIX(-10) + WALKER_HALF);
    CHECK_EQ(w.pos[1], 0);
}

/* Raised, it would meet the slab before the step stops it. It must not take
 * that way, and hang there. */
static void test_overhang(void)
{
    Walker w;

    start(&w, FIX(20), FIX(-28));
    w.yaw = ANGLE_QUARTER;
    run(&w, PAD_UP, 0, 60);
    CHECK_EQ(w.pos[0], FIX(28) - WALKER_HALF);
    CHECK_EQ(w.pos[1], 0);
    CHECK_EQ(w.touched, 1 | 1 << 8);
    /* The same the other way, where distances are negative. */
    start(&w, FIX(36), FIX(-28));
    w.yaw = 3 * ANGLE_QUARTER;
    run(&w, PAD_UP, 0, 60);
    CHECK_EQ(w.pos[0], FIX(32) + WALKER_HALF);
}

/* Climbing faster than the eye follows, it is never more than a step behind,
 * and so never inside what is underfoot. */
static void test_steep(void)
{
    Walker w;
    int most = 0;
    int i;

    start(&w, FIX(-34), FIX(-28));
    w.yaw = ANGLE_QUARTER;
    for (i = 0; i < 60; i++) {
        run(&w, PAD_UP, 0, 1);
        if (w.behind > most)
            most = w.behind;
    }
    CHECK_EQ(w.pos[1], FIX(3));
    CHECK_EQ(most, WALKER_STEP);
}

static void test_fall(void)
{
    Walker w;
    int pos[3];
    int fastest = 0;
    int i;

    pos[0] = pos[2] = 0;
    pos[1] = FIX(200);
    walker_init(&w, pos);
    for (i = 0; i < 300; i++) {
        run(&w, 0, 0, 1);
        if (w.rise < fastest)
            fastest = w.rise;
    }
    CHECK_EQ(fastest, -WALKER_FALL);
    CHECK_EQ(w.pos[1], 0);
}

/* Returns the highest that a jump gets. */
static int jump(Walker *w, unsigned int held)
{
    int top = w->pos[1];
    int i;

    run(w, held, PAD_A, 1);
    for (i = 0; i < 90; i++) {
        run(w, held, 0, 1);
        if (w->pos[1] > top)
            top = w->pos[1];
    }
    return top;
}

static void test_jump(void)
{
    Walker w;
    Walker all;
    int i;

    start(&w, 0, 0);
    CHECK_NEAR(jump(&w, 0), FIX(5), FIX_ONE / 8);
    CHECK_EQ(w.pos[1], 0);
    CHECK_EQ(w.on_ground, 1);

    /* Not again in the air. */
    start(&w, 0, 0);
    run(&w, 0, PAD_A, 1);
    run(&w, 0, 0, 20);
    i = w.rise;
    run(&w, 0, PAD_A, 1);
    CHECK_EQ(w.rise, i - WALKER_PULL);
    run(&w, 0, 0, 100);
    CHECK_EQ(w.on_ground, 1); /* and that press has been forgotten */

    /* A press while no tick is due still counts. */
    run(&w, 0, PAD_A, 0);
    CHECK_EQ(w.pos[1], 0);
    run(&w, 0, 0, 1);
    CHECK_EQ(w.pos[1], WALKER_JUMP - WALKER_PULL);

    /* A press a little before landing jumps again on landing. */
    start(&w, 0, 0);
    run(&w, 0, PAD_A, 1);
    for (i = 0; i < 90 && !(w.rise < 0 && w.pos[1] < -3 * w.rise); i++)
        run(&w, 0, 0, 1);
    CHECK_EQ(w.on_ground, 0);
    run(&w, 0, PAD_A, 1);
    CHECK_EQ(w.on_ground, 0);
    run(&w, 0, 0, 5);
    CHECK_EQ(w.rise > 0, 1);

    /* A jump gets onto a block that is 4 high. */
    start(&w, FIX(20), FIX(-8));
    CHECK_EQ(jump(&w, PAD_UP) > FIX(4), 1);
    start(&w, FIX(20), FIX(-8));
    run(&w, PAD_UP, PAD_A, 1);
    run(&w, PAD_UP, 0, 39);
    run(&w, 0, 0, 60);
    CHECK_EQ(w.pos[1], FIX(4));

    /* The head stops at the slab, and the fall starts there. */
    start(&w, 0, FIX(-10));
    CHECK_EQ(jump(&w, 0), FIX(5) - WALKER_TALL);
    CHECK_EQ(w.pos[1], 0);
    /* A bumped head isn't ground to jump from. */
    run(&w, 0, PAD_A, 1);
    for (i = 0; i < 90 && w.rise > 0; i++)
        run(&w, 0, 0, 1);
    CHECK_EQ(w.pos[1], FIX(5) - WALKER_TALL);
    CHECK_EQ(w.on_ground, 0);

    /* The same at any frame rate. */
    start(&w, 0, FIX(-5));
    start(&all, 0, FIX(-5));
    run(&w, PAD_UP, PAD_A, 1);
    for (i = 0; i < 23; i++)
        run(&w, PAD_UP, 0, 1);
    run(&all, PAD_UP, PAD_A, 6);
    for (i = 0; i < 3; i++)
        run(&all, PAD_UP, 0, 6);
    for (i = 0; i < 3; i++)
        CHECK_EQ(w.pos[i], all.pos[i]);
}

int main(void)
{
    test_walk();
    test_steps();
    test_overhang();
    test_steep();
    test_fall();
    test_jump();
    return check_done("test_walker");
}
