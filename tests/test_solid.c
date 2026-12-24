/* PC tests for src/core/solid.c. */
#include "check.h"
#include "core/fix.h"
#include "core/solid.h"

#define BOX(x0, x1, y0, y1, z0, z1) \
    { { FIX(x0), FIX(y0), FIX(z0) }, { FIX(x1), FIX(y1), FIX(z1) } }

/* Where a solid comes in the order. */
static int place_of(const int *order, int count, int solid)
{
    int i;

    for (i = 0; i < count; i++)
        if (order[i] == solid)
            return i;
    return -1;
}

static void test_sweep(void)
{
    static const Solid solids[] = {
        BOX(4, 5, 0, 4, -4, 4),   /* thin, to the right */
        BOX(8, 12, 0, 4, -4, 4),  /* behind it */
        BOX(-8, -4, 0, 4, -4, 0), /* two side by side, to the left */
        BOX(-8, -4, 0, 4, 0, 4),
        BOX(-4, 4, -2, 0, -4, 4)  /* the ground */
    };
    static const Solid body = BOX(-1, 1, 0, 2, -1, 1);
    static const Solid beside = BOX(2, 4, 0, 2, 0, 2);
    static const Solid above = BOX(3, 5, 4, 6, 0, 2);
    unsigned int touched = 0;

    /* Free, or just as far as the gap: that isn't a hit. */
    CHECK_EQ(solid_sweep(solids, 5, &body, 0, FIX(2), &touched), FIX(2));
    CHECK_EQ(solid_sweep(solids, 5, &body, 0, FIX(3), &touched), FIX(3));
    CHECK_EQ(solid_sweep(solids, 5, &body, 0, 0, &touched), 0);
    CHECK_EQ(touched, 0);
    /* Far past the thin one: it still stops, at the nearest. */
    CHECK_EQ(solid_sweep(solids, 5, &body, 0, FIX(50), &touched), FIX(3));
    CHECK_EQ(touched, 1);
    /* Left, against two at once. The bit from before stays. */
    CHECK_EQ(solid_sweep(solids, 5, &body, 0, FIX(-50), &touched), FIX(-3));
    CHECK_EQ(touched, 1 | 4 | 8);
    /* It stands on the ground, and slides along it. */
    touched = 0;
    CHECK_EQ(solid_sweep(solids, 5, &body, 1, -1, &touched), 0);
    CHECK_EQ(touched, 16);
    CHECK_EQ(solid_sweep(solids, 5, &body, 2, FIX(9), &touched), FIX(9));
    CHECK_EQ(touched, 16);
    /* Against a wall: stopped, but free to slide and to back off. */
    touched = 0;
    CHECK_EQ(solid_sweep(solids, 5, &beside, 0, 1, &touched), 0);
    CHECK_EQ(touched, 1);
    CHECK_EQ(solid_sweep(solids, 5, &beside, 2, FIX(1), &touched), FIX(1));
    CHECK_EQ(solid_sweep(solids, 5, &beside, 0, -1, &touched), -1);
    CHECK_EQ(touched, 1);
    /* On top of a wall it walks across. */
    CHECK_EQ(solid_sweep(solids, 5, &above, 0, FIX(9), &touched), FIX(9));
}

static void test_sort(void)
{
    /* A long wall whose middle is nearer than the box before it, which is
     * where sorting by the middles goes wrong; and a slab on a post. */
    static const Solid solids[] = {
        BOX(-30, 30, 0, 4, 10, 12),
        BOX(26, 30, 0, 4, 4, 8),
        BOX(-10, -6, 0, 4, 0, 4),
        BOX(-12, -4, 4, 5, -2, 6)
    };
    static const int near_eye[3] = { 0, FIX(3), FIX(-20) };
    static const int far_eye[3] = { 0, FIX(3), FIX(40) };
    static const int high_eye[3] = { FIX(-8), FIX(20), FIX(2) };
    int order[4];
    int i;
    int j;

    for (i = 0; i < 4; i++) { /* from any order */
        for (j = 0; j < 4; j++)
            order[j] = (i + j) & 3;
        solid_sort(solids, order, 4, near_eye);
        CHECK_EQ(place_of(order, 4, 0) < place_of(order, 4, 1), 1);
        CHECK_EQ(place_of(order, 4, 0) < place_of(order, 4, 2), 1);
        /* The eye is under the slab, so the post hides part of it. The slab
         * and the wall can't hide each other from there. */
        CHECK_EQ(place_of(order, 4, 3) < place_of(order, 4, 2), 1);
        solid_sort(solids, order, 4, far_eye);
        for (j = 1; j < 4; j++)
            CHECK_EQ(place_of(order, 4, j) < place_of(order, 4, 0), 1);
        solid_sort(solids, order, 4, high_eye);
        CHECK_EQ(place_of(order, 4, 2) < place_of(order, 4, 3), 1);
    }
    order[0] = 2;
    solid_sort(solids, order, 1, near_eye);
    CHECK_EQ(order[0], 2);
    solid_sort(solids, order, 0, near_eye);
}

/* Three beams, each over one end of the next: no order is right, but it must
 * end, and keep all three. */
static void test_ring(void)
{
    static const Solid ring[] = {
        BOX(0, 2, 0, 2, 0, 9), BOX(-1, 9, 2, 4, 0, 2),
        BOX(7, 9, -4, 2, -1, 9)
    };
    static const int eye[3] = { FIX(4), FIX(30), FIX(-30) };
    int order[3];

    order[0] = 0;
    order[1] = 1;
    order[2] = 2;
    solid_sort(ring, order, 3, eye);
    CHECK_EQ(1 << order[0] | 1 << order[1] | 1 << order[2], 7);
}

int main(void)
{
    test_sweep();
    test_sort();
    test_ring();
    return check_done("test_solid");
}
