#include "core/view.h"

#define PLANES 5 /* near, right, left, top, bottom */

int view_ball(int x, int y, int z, int radius)
{
    if (x < 0)
        x = -x;
    if (y < 0)
        y = -y;
    if (z + radius < VIEW_NEAR)
        return 0;
    /* A side plane passes through the eye and the screen's edge. The
     * distance beyond it is (x * 200 - z * 160) / 256.1 for the width and
     * (y * 200 - z * 120) / 233.2 for the height. Both are divided by 8
     * here, and the radius is rounded up. */
    if (x * (VIEW_DIST / 8) - z * (SCREEN_W / 16) > radius * 33)
        return 0;
    return y * (VIEW_DIST / 8) - z * (SCREEN_H / 16) <= radius * 30;
}

int view_sees(int axes[3][3], const int d[3], int radius, int far)
{
    /* 24.8 times 14 bits of fraction. The bits dropped put each place off by
     * less than 7 / 256: under 2 for those of d, under 4 for those of the axes
     * at 128 units, and 1 for the sum's. So the ball grows by that. */
    int dx = d[0] >> 8;
    int dy = d[1] >> 8;
    int dz = d[2] >> 8;
    int x;
    int y;
    int z;

    radius += 7 << 8;
    z = (dx * (axes[2][0] >> 2) + dy * (axes[2][1] >> 2)
         + dz * (axes[2][2] >> 2)) >> 14 << 8;
    if (z + radius < VIEW_NEAR || (far && z - radius >= far))
        return 0;
    x = (dx * (axes[0][0] >> 2) + dy * (axes[0][1] >> 2)
         + dz * (axes[0][2] >> 2)) >> 14 << 8;
    y = (dx * (axes[1][0] >> 2) + dy * (axes[1][1] >> 2)
         + dz * (axes[1][2] >> 2)) >> 14 << 8;
    return view_ball(x, y, z, radius);
}

int view_outside(int x, int y, int z)
{
    /* The edges are at x = 160 / 200 z and y = 120 / 200 z. The sums are
     * shifts and adds, far cheaper than a division, and hold behind the eye
     * too. */
    int x5 = x * (VIEW_DIST / 40);
    int y5 = y * (VIEW_DIST / 40);
    int zx = z * (SCREEN_W / 2 / 40);
    int zy = z * (SCREEN_H / 2 / 40);
    int out = 0;

    if (x5 < -zx)
        out |= OUT_LEFT;
    if (x5 > zx)
        out |= OUT_RIGHT;
    if (y5 > zy)
        out |= OUT_TOP;
    if (y5 < -zy)
        out |= OUT_BOTTOM;
    if (z < VIEW_NEAR)
        out |= OUT_NEAR;
    return out;
}

int view_pixel_outside(int x, int y)
{
    return (x < 0 ? OUT_LEFT : x >= SCREEN_W ? OUT_RIGHT : 0)
           | (y < 0 ? OUT_TOP : y >= SCREEN_H ? OUT_BOTTOM : 0);
}

/* How far a point is inside a plane, in units that differ by plane. */
static int inside(const ViewPoint *p, int plane)
{
    switch (plane) {
    case 0:
        return p->z - VIEW_NEAR;
    case 1:
        return p->z * VIEW_GUARD - p->x;
    case 2:
        return p->z * VIEW_GUARD + p->x;
    case 3:
        return p->z * VIEW_GUARD - p->y;
    default:
        return p->z * VIEW_GUARD + p->y;
    }
}

/* armcc warns about struct assignment, and a warning fails the build. */
static void copy(ViewPoint *to, const ViewPoint *from)
{
    to->x = from->x;
    to->y = from->y;
    to->z = from->z;
    to->tag = from->tag;
}

/* Always from the corner that stays to the one that goes, whichever way
 * round the face has them, so that both faces on an edge agree. */
static void cut(ViewPoint *out, const ViewPoint *in, int in_d,
                const ViewPoint *gone, int gone_d)
{
    int t = fix_ratio(in_d, in_d - gone_d);

    out->x = in->x + fix_mul(gone->x - in->x, t);
    out->y = in->y + fix_mul(gone->y - in->y, t);
    out->z = in->z + fix_mul(gone->z - in->z, t);
    out->tag = -1;
}

int view_clip(ViewPoint *out, const ViewPoint *in)
{
    ViewPoint spare[CLIP_MAX];
    ViewPoint *from = spare;
    ViewPoint *to = out; /* PLANES is odd, so the last pass writes here too */
    ViewPoint *swap;
    int count = 4;
    int plane;
    int n;
    int i;
    int j;
    int d;
    int next;

    for (i = 0; i < 4; i++)
        copy(&from[i], &in[i]);
    for (plane = 0; plane < PLANES; plane++) {
        n = 0;
        d = inside(&from[0], plane);
        for (i = 0; i < count; i++) {
            j = i + 1 < count ? i + 1 : 0;
            next = inside(&from[j], plane);
            if (d >= 0) {
                copy(&to[n++], &from[i]);
                if (next < 0)
                    cut(&to[n++], &from[i], d, &from[j], next);
            } else if (next >= 0) {
                cut(&to[n++], &from[j], next, &from[i], d);
            }
            d = next;
        }
        if (n < 3)
            return 0;
        count = n;
        swap = from;
        from = to;
        to = swap;
    }
    return count;
}

int view_faces_away(const ViewPoint *a, const ViewPoint *b,
                    const ViewPoint *d)
{
    /* The edges in 1/256 units, so 13 bits, and their cross product, which
     * points out of the face, with 12 bits dropped: 15 bits at most. */
    int bx = (b->x - a->x) >> 8;
    int by = (b->y - a->y) >> 8;
    int bz = (b->z - a->z) >> 8;
    int dx = (d->x - a->x) >> 8;
    int dy = (d->y - a->y) >> 8;
    int dz = (d->z - a->z) >> 8;
    int nx = (by * dz - bz * dy) >> 12;
    int ny = (bz * dx - bx * dz) >> 12;
    int nz = (bx * dy - by * dx) >> 12;
    int ax = a->x >> 9;
    int ay = a->y >> 9;
    int az = a->z >> 9;
    int size = (ax < 0 ? -ax : ax) + (ay < 0 ? -ay : ay)
               + (az < 0 ? -az : az);

    /* The dropped bits put each part of the product off by a little, more for
     * longer edges. So a face within about 0.01 units of edge-on may be
     * dropped, which doesn't show. */
    return nx * ax + ny * ay + nz * az > 2 * size;
}

void view_project(int *sx, int *sy, const ViewPoint *p)
{
    /* VIEW_DIST / z with 12 bits after the point, as 32 bits have no room
     * for more. The step is 1 part in k, so x and y are within a pixel while
     * z is under 128, and the largest world here is smaller. */
    unsigned int k = ((unsigned int)VIEW_DIST << 24)
                     / ((unsigned int)p->z >> 4);

    *sx = SCREEN_W / 2 + (fix_mul(p->x, (int)k << 4) >> 16);
    *sy = SCREEN_H / 2 - (fix_mul(p->y, (int)k << 4) >> 16);
}

int view_area2(const int *x, const int *y)
{
    return (x[2] - x[0]) * (y[3] - y[1]) - (x[3] - x[1]) * (y[2] - y[0]);
}

int view_halves_away(const int *x, const int *y)
{
    int down_x = x[2] - x[0];
    int down_y = y[2] - y[0];

    return down_x * (y[2] - y[1]) <= (x[2] - x[1]) * down_y
           && (x[3] - x[0]) * (y[3] - y[2]) <= (x[3] - x[2]) * (y[3] - y[0]);
}

#define OVERLAP 2

int view_widen(int *x, int *y)
{
    int right[4];
    int lower[4];
    int slant[4];
    int i;
    int j;
    int before;
    int dx;
    int dy;

    if (view_area2(x, y) <= 0) /* widening could turn a thin one round */
        return 0;
    for (i = 0; i < 4; i++) {
        j = (i + 1) & 3;
        dx = x[j] - x[i];
        dy = y[j] - y[i];
        right[i] = dy > 0 && dy >= dx && dy >= -dx;
        lower[i] = dx < 0 && -dx >= dy && -dx >= -dy;
        /* Below, moving a corner both ways would bring such an edge back
         * towards where it was. */
        slant[i] = right[i] ? 2 * dx > dy : 2 * dy < dx;
    }
    for (i = 0; i < 4; i++) {
        before = (i + 3) & 3;
        if (right[i] || right[before])
            x[i] += OVERLAP;
        if (lower[i] || lower[before])
            y[i] += OVERLAP;
        if (right[before] && lower[i]) {
            if (slant[i])
                x[i]--;
            if (slant[before])
                y[i]--;
        }
    }
    return 1;
}
