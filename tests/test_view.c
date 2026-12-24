/* PC tests for src/core/view.c. */
#include "check_near.h"
#include "core/rotate.h"
#include "core/view.h"

static ViewPoint at(int x, int y, int z, int tag)
{
    ViewPoint p;

    p.x = x;
    p.y = y;
    p.z = z;
    p.tag = tag;
    return p;
}

static void test_project(void)
{
    ViewPoint p;
    int x;
    int y;

    p = at(0, 0, FIX(5), 0);
    view_project(&x, &y, &p);
    CHECK_EQ(x, 160);
    CHECK_EQ(y, 120);
    p = at(FIX(4), FIX(3), FIX(5), 0); /* right and up */
    view_project(&x, &y, &p);
    CHECK_NEAR(x, 320, 1);
    CHECK_NEAR(y, 0, 1);
    p = at(FIX(-4), FIX(-3), FIX(5), 0);
    view_project(&x, &y, &p);
    CHECK_NEAR(x, 0, 1);
    CHECK_NEAR(y, 240, 1);
    p = at(FIX(4), FIX(-4), FIX(1), 0); /* the corner of the guard */
    view_project(&x, &y, &p);
    CHECK_EQ(x, 160 + VIEW_GUARD_PIXELS);
    CHECK_EQ(y, 120 + VIEW_GUARD_PIXELS);
}

static void test_ball(void)
{
    CHECK_EQ(view_ball(0, 0, FIX(10), FIX(1)), 1);
    CHECK_EQ(view_ball(0, 0, FIX(-10), FIX(1)), 0);
    CHECK_EQ(view_ball(0, 0, FIX(-1), FIX(3)), 1); /* around the eye */
    /* At z = 10 the screen's edges are at x = 8 and y = 6. */
    CHECK_EQ(view_ball(FIX(9), 0, FIX(10), FIX(1)), 1);
    CHECK_EQ(view_ball(FIX(10), 0, FIX(10), FIX(1)), 0);
    CHECK_EQ(view_ball(FIX(-9), 0, FIX(10), FIX(1)), 1);
    CHECK_EQ(view_ball(FIX(-10), 0, FIX(10), FIX(1)), 0);
    CHECK_EQ(view_ball(0, FIX(7), FIX(10), FIX(1)), 1);
    CHECK_EQ(view_ball(0, FIX(8), FIX(10), FIX(1)), 0);
    CHECK_EQ(view_ball(0, FIX(-8), FIX(10), FIX(1)), 0);
    CHECK_EQ(view_ball(FIX(100), FIX(20), FIX(100), FIX(5)), 0); /* fits */
}

static void test_outside(void)
{
    /* At z = 10 the screen's edges are at x = 8 and y = 6. */
    CHECK_EQ(view_outside(FIX(7), FIX(5), FIX(10)), 0);
    CHECK_EQ(view_outside(FIX(-7), FIX(-5), FIX(10)), 0);
    CHECK_EQ(view_outside(FIX(9), 0, FIX(10)), OUT_RIGHT);
    CHECK_EQ(view_outside(FIX(-9), 0, FIX(10)), OUT_LEFT);
    CHECK_EQ(view_outside(0, FIX(7), FIX(10)), OUT_TOP);
    CHECK_EQ(view_outside(0, FIX(-7), FIX(10)), OUT_BOTTOM);
    CHECK_EQ(view_outside(FIX(9), FIX(7), FIX(10)), OUT_RIGHT | OUT_TOP);
    CHECK_EQ(view_outside(0, 0, FIX_ONE / 2), OUT_NEAR);
    CHECK_EQ(view_outside(FIX(100), 0, FIX(-100)),
             OUT_NEAR | OUT_RIGHT | OUT_TOP | OUT_BOTTOM);
}

static void test_area(void)
{
    static const int x[4] = { 10, 20, 20, 10 };
    static const int y[4] = { 10, 10, 20, 20 };
    static const int ty[4] = { 10, 10, 20, 20 };
    static const int tx[4] = { 10, 20, 15, 15 };

    CHECK_EQ(view_area2(x, y) > 0, 1); /* clockwise, with y down */
    CHECK_EQ(view_area2(y, x) < 0, 1);
    CHECK_EQ(view_area2(tx, ty) > 0, 1);
    CHECK_EQ(view_area2(x, x), 0);
}

/* Random faces: what is left is inside, still convex the same way round,
 * keeps the corners that were inside, and shares cut points with the face on
 * the other side of each edge. */
static unsigned int seed = 1;

static int rnd(int range)
{
    seed = seed * 1103515245u + 12345u;
    return (int)((seed >> 8) % (unsigned int)(2 * range + 1)) - range;
}

static int is_inside(const ViewPoint *p, int slack)
{
    return p->z >= VIEW_NEAR - slack
           && p->x <= p->z * VIEW_GUARD + slack
           && -p->x <= p->z * VIEW_GUARD + slack
           && p->y <= p->z * VIEW_GUARD + slack
           && -p->y <= p->z * VIEW_GUARD + slack;
}

static void test_clip(void)
{
    ViewPoint in[4];
    ViewPoint back[4];
    ViewPoint out[CLIP_MAX];
    ViewPoint other[CLIP_MAX];
    int a[3];
    int b[3];
    int kept;
    int all;
    int most = 0;
    int gone = 0;
    int n;
    int m;
    int i;
    int j;
    int k;
    int found;
    int x;
    int y;

    for (k = 0; k < 20000; k++) {
        /* A parallelogram, so that it is flat and convex. */
        for (i = 0; i < 3; i++) {
            a[i] = rnd(FIX(30));
            b[i] = rnd(FIX(30));
        }
        in[0] = at(rnd(FIX(40)), rnd(FIX(40)), rnd(FIX(40)), 0);
        in[1] = at(in[0].x + a[0], in[0].y + a[1], in[0].z + a[2], 1);
        in[2] = at(in[1].x + b[0], in[1].y + b[1], in[1].z + b[2], 2);
        in[3] = at(in[0].x + b[0], in[0].y + b[1], in[0].z + b[2], 3);
        kept = 0;
        for (i = 0; i < 4; i++)
            kept += is_inside(&in[i], 0);
        n = view_clip(out, in);
        CHECK_EQ(n == 0 || (n >= 3 && n <= CLIP_MAX), 1);
        if (n > most)
            most = n;
        gone += n == 0;
        all = 0;
        for (i = 0; i < n; i++) {
            CHECK_EQ(is_inside(&out[i], 64), 1);
            if (out[i].tag >= 0) {
                all++;
                CHECK_EQ(out[i].x, in[out[i].tag].x);
                CHECK_EQ(out[i].z, in[out[i].tag].z);
            }
            view_project(&x, &y, &out[i]);
            CHECK_NEAR(x, 160, VIEW_GUARD_PIXELS + 1);
            CHECK_NEAR(y, 120, VIEW_GUARD_PIXELS + 1);
        }
        if (n > 0)
            CHECK_EQ(all, kept);
        if (kept == 4)
            CHECK_EQ(n, 4);
        /* The same face from behind meets the same planes. */
        for (i = 0; i < 4; i++)
            back[i] = in[3 - i];
        m = view_clip(other, back);
        CHECK_EQ(m, n);
        for (i = 0; i < n; i++) {
            found = 0;
            for (j = 0; j < m; j++)
                found |= out[i].x == other[j].x && out[i].y == other[j].y
                         && out[i].z == other[j].z;
            CHECK_EQ(found, 1);
        }
        if (failures > 5)
            return;
    }
    CHECK_EQ(most >= 7, 1); /* the test did reach the hard cases */
    CHECK_EQ(gone > 1000, 1);
}

/* The quick sum never drops a ball that the exact one keeps, and rarely
 * keeps one that it drops. */
static void test_sees(void)
{
    int axes[3][3];
    int d[3];
    int p[3];
    int far;
    int exact;
    int quick;
    int radius;
    int lost = 0;
    int extra = 0;
    int kept = 0;
    int i;
    int k;

    for (i = 0; i < 40000; i++) {
        if (i % 100 == 0)
            rotate_axes(axes, (rnd(2048) + 2048) & ANGLE_MASK, rnd(680));
        d[0] = rnd(FIX(88));
        d[1] = rnd(FIX(20));
        d[2] = rnd(FIX(88));
        radius = FIX(9) + rnd(FIX(8));
        far = i & 1 ? FIX(56) : 0;
        for (k = 0; k < 3; k++)
            p[k] = fix_mul(d[0], axes[k][0]) + fix_mul(d[1], axes[k][1])
                   + fix_mul(d[2], axes[k][2]);
        /* Some just reach the near plane, and some just come under far. */
        if (i % 4 == 2 && p[2] < VIEW_NEAR)
            radius = VIEW_NEAR - p[2];
        else if (i % 4 == 3 && p[2] >= far)
            radius = p[2] - far + 1;
        exact = view_ball(p[0], p[1], p[2], radius)
                && (!far || p[2] - radius < far);
        quick = view_sees(axes, d, radius, far);
        lost += exact && !quick;
        extra += quick && !exact;
        kept += quick;
    }
    CHECK_EQ(lost, 0);
    CHECK_EQ(extra < 100, 1);
    CHECK_EQ(kept > 5000 && kept < 20000, 1);
}

static void test_pixel_outside(void)
{
    CHECK_EQ(view_pixel_outside(0, 0), 0);
    CHECK_EQ(view_pixel_outside(SCREEN_W - 1, SCREEN_H - 1), 0);
    CHECK_EQ(view_pixel_outside(-1, 100), OUT_LEFT);
    CHECK_EQ(view_pixel_outside(SCREEN_W, 100), OUT_RIGHT);
    CHECK_EQ(view_pixel_outside(100, -1), OUT_TOP);
    CHECK_EQ(view_pixel_outside(100, SCREEN_H), OUT_BOTTOM);
    CHECK_EQ(view_pixel_outside(-9, 900), OUT_LEFT | OUT_BOTTOM);
}

/* Against the area of each half. */
static void test_halves(void)
{
    int x[4];
    int y[4];
    int hx[4];
    int hy[4];
    int faces;
    int one = 0;
    int i;
    int k;

    for (i = 0; i < 20000; i++) {
        for (k = 0; k < 4; k++) {
            x[k] = rnd(900);
            y[k] = rnd(900);
        }
        faces = 0;
        for (k = 0; k < 2; k++) {
            hx[0] = x[0];
            hy[0] = y[0];
            hx[1] = x[k + 1];
            hy[1] = y[k + 1];
            hx[2] = hx[3] = x[k + 2];
            hy[2] = hy[3] = y[k + 2];
            faces += view_area2(hx, hy) > 0;
        }
        CHECK_EQ(view_halves_away(x, y), faces == 0);
        if (view_area2(x, y) > 0)
            CHECK_EQ(view_halves_away(x, y), 0);
        one += faces == 1;
    }
    CHECK_EQ(one > 1000, 1);
}

int main(void)
{
    test_pixel_outside();
    test_halves();
    test_sees();
    test_project();
    test_ball();
    test_outside();
    test_area();
    test_clip();
    /* Facing the eye, and then the same face from behind. */
    {
        ViewPoint a = { FIX(-2), FIX(2), FIX(5), 0 };
        ViewPoint b = { FIX(2), FIX(2), FIX(5), 0 };
        ViewPoint d = { FIX(-2), FIX(-2), FIX(5), 0 };

        CHECK_EQ(view_faces_away(&a, &b, &d), 0);
        CHECK_EQ(view_faces_away(&b, &a, &d), 1);
        /* A floor below the eye, half of it behind. */
        a.y = b.y = d.y = FIX(-3);
        a.z = b.z = FIX(6);
        d.z = FIX(-5);
        CHECK_EQ(view_faces_away(&a, &b, &d), 0);
        CHECK_EQ(view_faces_away(&b, &a, &d), 1);
        /* The same floor seen edge-on isn't dropped. */
        a.y = b.y = d.y = 0;
        CHECK_EQ(view_faces_away(&a, &b, &d), 0);
        CHECK_EQ(view_faces_away(&b, &a, &d), 0);
        /* As far away, and as long, as it may be. */
        a.x = d.x = FIX(-60);
        b.x = FIX(-29);
        a.y = b.y = FIX(60);
        d.y = FIX(29);
        a.z = b.z = d.z = FIX(80);
        CHECK_EQ(view_faces_away(&a, &b, &d), 0);
        CHECK_EQ(view_faces_away(&b, &a, &d), 1);
    }

    /* Only the right and lower edges move. */
    {
        int x[4] = { 10, 50, 50, 10 };
        int y[4] = { 20, 20, 60, 60 };
        int bx[4] = { 1, 0, 0, 1 }; /* turned away, and 1 pixel wide */
        int by[4] = { 0, 0, 100, 100 };

        CHECK_EQ(view_widen(x, y), 1);
        CHECK_EQ(x[0], 10);
        CHECK_EQ(y[0], 20);
        CHECK_EQ(x[1], 52);
        CHECK_EQ(y[1], 20);
        CHECK_EQ(x[2], 52);
        CHECK_EQ(y[2], 62);
        CHECK_EQ(x[3], 10);
        CHECK_EQ(y[3], 62);
        CHECK_EQ(view_widen(bx, by), 0);
        CHECK_EQ(bx[0], 1);
        CHECK_EQ(bx[1], 0);
    }

    return check_done("test_view");
}
