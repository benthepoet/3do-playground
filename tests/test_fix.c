/* PC tests for src/core/fix.c, rotate.c and ticks.c. */
#include "check_near.h"
#include "core/fix.h"
#include "core/rotate.h"
#include "core/ticks.h"

static int dot(const int *a, const int *b)
{
    return fix_mul(a[0], b[0]) + fix_mul(a[1], b[1]) + fix_mul(a[2], b[2]);
}

static void test_fix(void)
{
    static const int axis[3] = { 0, 0, FIX_ONE };
    static const int minus[3] = { 0, 0, -FIX_ONE };
    static const int slope[3] = { 39322, 0, -52429 };
    static const int v[] = { 0, 1, -1, 3, 65535, 65536, -65536, 98304,
                             -98305, 6553600, -6553601, 11863283 };
    int i;
    int j;
    int down;
    double want; /* exact: the products fit in 53 bits */

    for (i = 0; i < (int)(sizeof(v) / sizeof(v[0])); i++)
        for (j = 0; j < (int)(sizeof(v) / sizeof(v[0])); j++) {
            want = (double)v[i] * v[j] / 65536;
            if (want > -2147483647.0 && want < 2147483647.0) {
                down = (int)want;
                if (down > want)
                    down--; /* a cast rounds towards 0 */
                CHECK_EQ(fix_mul(v[i], v[j]), down);
            }
        }
    CHECK_EQ(fix_unit_dot(axis, axis), FIX_ONE);
    CHECK_EQ(fix_unit_dot(axis, minus), -FIX_ONE);
    CHECK_NEAR(fix_unit_dot(slope, slope), FIX_ONE, 8); /* 0.6, 0, -0.8 */
    CHECK_NEAR(fix_unit_dot(slope, axis), -52429, 8);
    CHECK_EQ(FIX_UNIT_MUL(-FIX_ONE, -FIX_ONE), FIX_ONE);
    CHECK_EQ(fix_ratio(0, 5), 0);
    CHECK_EQ(fix_ratio(5, 5), FIX_ONE);
    CHECK_EQ(fix_ratio(1, 3), 21845);
    CHECK_EQ(fix_ratio(1, 2147483647), 0);
    CHECK_EQ(fix_ratio(2147483646, 2147483647), 65535);
}

static void test_rotate(void)
{
    int rows[3][3];
    int yaw;
    int pitch;
    int i;

    CHECK_EQ(angle_sin(0), 0);
    CHECK_EQ(angle_sin(ANGLE_QUARTER), FIX_ONE);
    CHECK_EQ(angle_sin(-ANGLE_QUARTER), -FIX_ONE);
    CHECK_EQ(angle_sin(2 * ANGLE_QUARTER), 0);
    CHECK_EQ(angle_cos(0), FIX_ONE);
    CHECK_EQ(angle_cos(2 * ANGLE_QUARTER), -FIX_ONE);
    CHECK_EQ(angle_sin(ANGLE_FULL + 5), angle_sin(5));
    CHECK_NEAR(angle_sin(341), 32739, 6); /* just under 30 degrees */
    CHECK_NEAR(angle_sin(ANGLE_FULL / 8), 46341, 6);

    for (yaw = 0; yaw < ANGLE_FULL; yaw += 111)
        for (pitch = -1000; pitch <= 1000; pitch += 97) {
            rotate_axes(rows, yaw, pitch);
            for (i = 0; i < 3; i++) {
                CHECK_NEAR(dot(rows[i], rows[i]), FIX_ONE, 40);
                CHECK_NEAR(dot(rows[i], rows[(i + 1) % 3]), 0, 40);
            }
        }
    rotate_axes(rows, ANGLE_QUARTER, 0); /* forward turns to the right */
    CHECK_EQ(rows[2][0], FIX_ONE);
    CHECK_EQ(rows[2][2], 0);
    CHECK_EQ(rows[0][2], -FIX_ONE);
    rotate_axes(rows, 0, 512); /* a positive pitch looks up */
    CHECK_NEAR(rows[2][1], 46341, 6);
    CHECK_NEAR(rows[1][2], -46341, 6);
}

static void test_ticks(void)
{
    Ticks t;
    unsigned int now = 4294000000u; /* wraps in the first second */
    int total = 0;
    int n;
    int i;

    ticks_init(&t, now);
    CHECK_EQ(ticks_step(&t, now), 0);
    for (i = 0; i < 300; i++) { /* 10 s at 30 frames a second */
        now += 33334;
        n = ticks_step(&t, now);
        CHECK_NEAR(n, 2, 1);
        total += n;
    }
    CHECK_EQ(total, 10 * TICKS_PER_SEC);
    now += 5000000;
    CHECK_EQ(ticks_step(&t, now), TICKS_MAX);
    CHECK_EQ(ticks_step(&t, now + TICK_USEC - 1), 0);
    CHECK_EQ(ticks_step(&t, now + TICK_USEC), 1);
}

int main(void)
{
    test_fix();
    test_rotate();
    test_ticks();
    return check_done("test_fix");
}
