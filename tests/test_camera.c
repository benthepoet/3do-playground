/* PC tests for src/core/camera.c. */
#include "check_near.h"
#include "core/camera.h"
#include "core/fix.h"
#include "core/pad.h"
#include "core/rotate.h"

#define REACH FIX(40)
#define LOW   FIX(2)

int main(void)
{
    Camera c;
    Camera start;

    camera_init(&start, REACH, LOW);

    c = start;
    camera_step(&c, 0, 6);
    CHECK_EQ(c.pos[2], start.pos[2]);
    camera_step(&c, PAD_UP, 60); /* a second forward */
    CHECK_NEAR(c.pos[2], start.pos[2] + FIX(12), 64);
    CHECK_EQ(c.pos[0], start.pos[0]);
    CHECK_EQ(c.pos[1], start.pos[1]);
    camera_step(&c, PAD_UP | PAD_DOWN, 60);
    CHECK_NEAR(c.pos[2], start.pos[2] + FIX(12), 64);
    camera_step(&c, PAD_UP, 0);
    CHECK_NEAR(c.pos[2], start.pos[2] + FIX(12), 64);

    c = start;
    camera_step(&c, PAD_R, 60); /* a step to the right */
    CHECK_NEAR(c.pos[0], FIX(12), 64);
    CHECK_EQ(c.pos[2], start.pos[2]);

    /* Turned a quarter right, forward is +x and right is -z. */
    c = start;
    c.pos[2] = 0;
    c.yaw = ANGLE_QUARTER;
    camera_step(&c, PAD_UP, 60);
    CHECK_NEAR(c.pos[0], FIX(12), 64);
    camera_step(&c, PAD_R, 60);
    CHECK_NEAR(c.pos[2], -FIX(12), 64);

    /* Turning wraps. */
    c = start;
    camera_step(&c, PAD_LEFT, 1);
    CHECK_EQ(c.yaw, ANGLE_FULL - CAMERA_TURN);
    camera_step(&c, PAD_RIGHT, 1);
    CHECK_EQ(c.yaw, 0);

    /* With C, up looks and doesn't move. */
    c = start;
    camera_step(&c, PAD_C | PAD_UP, 1);
    CHECK_EQ(c.pitch, start.pitch + CAMERA_TURN);
    CHECK_EQ(c.pos[2], start.pos[2]);
    camera_step(&c, PAD_C | PAD_UP, 500);
    CHECK_EQ(c.pitch, CAMERA_PITCH);
    camera_step(&c, PAD_C | PAD_DOWN, 500);
    CHECK_EQ(c.pitch, -CAMERA_PITCH);

    /* It can't leave the world, sink into the floor, or fly off. */
    c = start;
    camera_step(&c, PAD_DOWN | PAD_L | PAD_B, 600);
    CHECK_EQ(c.pos[0], -REACH);
    CHECK_EQ(c.pos[1], LOW);
    CHECK_EQ(c.pos[2], -REACH);
    camera_step(&c, PAD_UP | PAD_R | PAD_A, 600);
    CHECK_EQ(c.pos[0], REACH);
    CHECK_EQ(c.pos[1], CAMERA_HIGH);
    CHECK_EQ(c.pos[2], REACH);

    return check_done("test_camera");
}
