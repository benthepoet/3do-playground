/* PC tests for src/core/island.c. */
#include "check_near.h"
#include "stddef.h"
#include "core/camera.h"
#include "core/fix.h"
#include "core/island.h"
#include "core/rotate.h"
#include "core/screen.h"
#include "core/view.h"
#include "core/world.h"

static const int to_light[3] = { -35747, 35747, -41705 };

static Island island;
static Island coarse;
static int memory[ISLAND_BYTES(WORLD_CELLS) / 4];
static int coarse_memory[ISLAND_BYTES(WORLD_CELLS / 2) / 4];

#define CELL(what, row, col) island.what[(row) * island.cells + (col)]

static int at(int row, int col)
{
    return island.height[row * (island.cells + 1) + col];
}

static void test_shape(void)
{
    int row;
    int col;
    int i;
    int j;
    int land = 0;
    int shallow = 0;
    int trees = 0;
    int top = 0;
    int highest;
    int near_land;

    for (row = 0; row < island.cells; row++)
        for (col = 0; col < island.cells; col++) {
            highest = 0;
            near_land = 0;
            for (i = 0; i < 4; i++)
                if (at(row + (i >> 1), col + (i & 1)) > highest)
                    highest = at(row + (i >> 1), col + (i & 1));
            if (highest > top)
                top = highest;
            if (highest > 0) {
                CHECK_EQ(CELL(kind, row, col), ISLAND_LAND);
                CHECK_EQ(CELL(colour, row, col) != 0, 1);
                land++;
                if (CELL(tree, row, col))
                    trees++;
                continue;
            }
            CHECK_EQ(CELL(tree, row, col), 0);
            for (i = -1; i <= 1; i++)
                for (j = -1; j <= 1; j++)
                    if (row + i >= 0 && row + i < island.cells && col + j >= 0
                        && col + j < island.cells
                        && CELL(kind, row + i, col + j) == ISLAND_LAND)
                        near_land = 1;
            CHECK_EQ(CELL(kind, row, col),
                     near_land ? ISLAND_SHALLOW : ISLAND_DEEP);
            shallow += near_land;
        }
    /* Sea all round, and enough land for hills and trees. */
    for (i = 0; i < island.cells; i++) {
        CHECK_EQ(CELL(kind, 0, i), ISLAND_DEEP);
        CHECK_EQ(CELL(kind, island.cells - 1, i), ISLAND_DEEP);
        CHECK_EQ(CELL(kind, i, 0), ISLAND_DEEP);
        CHECK_EQ(CELL(kind, i, island.cells - 1), ISLAND_DEEP);
    }
    CHECK_EQ(land > 100 && shallow > 20 && trees >= 8, 1);
    /* The camera can pass over the top, 3 above the ground. */
    CHECK_EQ(top > FIX(9) && top <= FIX(ISLAND_TOP), 1);
    CHECK_EQ(top + FIX(3) <= CAMERA_HIGH, 1);
}

static void test_ground(void)
{
    int half = FIX(ISLAND_CELL) / 2;
    int row = island.cells / 2;
    int col = island.cells / 2;
    int x = FIX(col * ISLAND_CELL - island.half);
    int z = FIX(row * ISLAND_CELL - island.half);
    int sum = at(row, col) + at(row, col + 1) + at(row + 1, col)
              + at(row + 1, col + 1);

    CHECK_EQ(island_ground(&island, x, z), at(row, col));
    CHECK_NEAR(island_ground(&island, x + half, z),
               (at(row, col) + at(row, col + 1)) / 2, 4);
    CHECK_NEAR(island_ground(&island, x, z + half / 2),
               (at(row, col) * 3 + at(row + 1, col)) / 4, 4);
    CHECK_NEAR(island_ground(&island, x + half, z + half), sum / 4, 4);
    CHECK_EQ(island_kind(&island, x, z), ISLAND_LAND);
    /* At the edge of the grid and beyond it. */
    CHECK_EQ(island_ground(&island, FIX(island.half), 0), 0);
    CHECK_EQ(island_ground(&island, FIX(-island.half) - 1, 0), 0);
    CHECK_EQ(island_ground(&island, 0, FIX(island.half + 19)), 0);
    CHECK_EQ(island_kind(&island, FIX(island.half), 0), ISLAND_DEEP);
    CHECK_EQ(island_kind(&island, 0, FIX(-island.half)), ISLAND_DEEP);
}

static void check_order(int eye, int a, int b, int c, int d)
{
    int order[4];

    strips_order(order, 4, FIX(-20), FIX(10), eye);
    CHECK_EQ(order[0], a);
    CHECK_EQ(order[1], b);
    CHECK_EQ(order[2], c);
    CHECK_EQ(order[3], d);
}

static void test_order(void)
{
    check_order(FIX(-90), 3, 2, 1, 0);
    check_order(FIX(-15), 3, 2, 1, 0);
    check_order(FIX(-10), 0, 3, 2, 1); /* on the line between two */
    check_order(FIX(5), 0, 1, 3, 2);
    check_order(FIX(90), 0, 1, 2, 3);
}

/* 1 if a point is on the screen and nearer than far. */
static int in_view(int axes[3][3], const int eye[3], const int pos[3], int far)
{
    int p[3];
    int i;
    int k;

    for (i = 0; i < 3; i++) {
        p[i] = 0;
        for (k = 0; k < 3; k++)
            p[i] += fix_mul(pos[k] - eye[k], axes[i][k]);
        p[i] >>= 8;
    }
    if (p[2] < VIEW_NEAR >> 8 || p[2] >= far >> 8)
        return 0;
    for (i = 0; i < 2; i++)
        if (p[i] < 0)
            p[i] = -p[i];
    return p[0] * VIEW_DIST <= p[2] * (SCREEN_W / 2)
           && p[1] * VIEW_DIST <= p[2] * (SCREEN_H / 2);
}

/* No strip that shows is left out, whichever way the eye looks, and there are
 * never more than 8. As in the overworld: 16 strips of 20 units. */
static void test_strips_in_view(void)
{
    int axes[3][3];
    int eye[3];
    int pos[3];
    int first[3];
    int count[3];
    int far = FIX(56);
    int most = 0;
    int shown = 0;
    int lost = 0;
    int yaw;
    int pitch;
    int axis;
    int strip;
    int i;

    eye[1] = CAMERA_HIGH;
    for (yaw = 0; yaw < ANGLE_FULL; yaw += 128)
        for (pitch = -CAMERA_PITCH; pitch <= CAMERA_PITCH; pitch += 170) {
            eye[0] = FIX(yaw % 325 - 162);
            eye[2] = FIX((yaw + pitch + 680) % 325 - 162);
            rotate_axes(axes, yaw, pitch);
            for (axis = 0; axis < 3; axis += 2) {
                count[axis] = strips_in_view(axes, axis, eye[axis], far, -160,
                                             20, 16, &first[axis]);
                if (count[axis] > most)
                    most = count[axis];
                CHECK_EQ(count[axis] >= 0, 1);
                if (count[axis] > 0)
                    CHECK_EQ(first[axis] >= 0
                             && first[axis] + count[axis] <= 16, 1);
            }
            for (i = 0; i < 80 * 80 * 3; i++) {
                pos[0] = eye[0] + FIX(i % 80 * 2 - 79);
                pos[2] = eye[2] + FIX(i / 80 % 80 * 2 - 79);
                pos[1] = FIX(i / 6400 * 8);
                if (pos[0] < FIX(-160) || pos[0] >= FIX(160)
                    || pos[2] < FIX(-160) || pos[2] >= FIX(160)
                    || !in_view(axes, eye, pos, far))
                    continue;
                shown++;
                for (axis = 0; axis < 3; axis += 2) {
                    strip = ((pos[axis] >> 16) + 160) / 20;
                    lost += count[axis] == 0 || strip < first[axis]
                            || strip >= first[axis] + count[axis];
                }
            }
        }
    CHECK_EQ(lost, 0);
    CHECK_EQ(shown > 10000, 1);
    CHECK_EQ(most >= 5 && most <= 8, 1);
}

static void test_sea_row(void)
{
    int axes[3][3];
    int pitch;
    int last;
    int row;
    int i;

    rotate_axes(axes, 700, 0);
    CHECK_EQ(sea_row(axes, FIX(10), 0), SCREEN_H / 2);
    /* 10 down at 40 away is 50 pixels at 200 to the screen. */
    CHECK_NEAR(sea_row(axes, FIX(10), FIX(40)), SCREEN_H / 2 + 50, 1);
    /* 45 degrees down: straight ahead is as far as it is high. */
    rotate_axes(axes, 0, -ANGLE_FULL / 8);
    CHECK_NEAR(sea_row(axes, FIX(10), 0), SCREEN_H / 2 - 200, 1);
    CHECK_NEAR(sea_row(axes, FIX(10), FIX(10)), SCREEN_H / 2, 1);
    /* Up: the horizon sinks, by 200 * tan(16.9 degrees). */
    rotate_axes(axes, 0, 192);
    CHECK_NEAR(sea_row(axes, FIX(10), 0), SCREEN_H / 2 + 61, 1);
    rotate_axes(axes, 0, CAMERA_PITCH);
    /* Not held at the edge, or the haze above it would stay in sight. By
     * 200 * tan(59.8 degrees). */
    CHECK_NEAR(sea_row(axes, FIX(10), 0), SCREEN_H / 2 + 343, 2);
    CHECK_EQ(sea_row(axes, CAMERA_HIGH, FIX(18)) > SCREEN_H, 1);
    /* Whatever the pitch, nearer is never higher on the screen. */
    for (pitch = -CAMERA_PITCH; pitch <= CAMERA_PITCH; pitch += 8) {
        rotate_axes(axes, 0, pitch);
        last = sea_row(axes, CAMERA_HIGH, 0);
        for (i = 200; i > 0; i -= 7) {
            row = sea_row(axes, CAMERA_HIGH, FIX(i));
            CHECK_EQ(row >= last, 1);
            last = row;
        }
    }
}

/* 1 if a point at sea level is on the screen. */
static int on_screen(int axes[3][3], const int eye[3], int x, int z)
{
    int d[3];
    int p[3];
    int i;

    d[0] = x - eye[0];
    d[1] = -eye[1];
    d[2] = z - eye[2];
    for (i = 0; i < 3; i++)
        p[i] = (fix_mul(d[0], axes[i][0]) + fix_mul(d[1], axes[i][1])
                + fix_mul(d[2], axes[i][2])) >> 8;
    if (p[2] < VIEW_NEAR >> 8)
        return 0;
    for (i = 0; i < 2; i++)
        if (p[i] < 0)
            p[i] = -p[i];
    return p[0] * VIEW_DIST <= p[2] * (SCREEN_W / 2)
           && p[1] * VIEW_DIST <= p[2] * (SCREEN_H / 2);
}

/* 1 if any part of the widest wave shows. */
static int wave_shows(int axes[3][3], const int eye[3], int x, int z)
{
    int part;

    for (part = -4; part <= 4; part++)
        if (on_screen(axes, eye, x + part * FIX_ONE / 2, z + FIX_ONE / 4)
            || on_screen(axes, eye, x + part * FIX_ONE / 2, z - FIX_ONE / 4))
            return 1;
    return 0;
}

/* No wave that shows is left out, at any pitch. Looking down along one, its
 * end can show although its middle is behind the eye. */
static void test_waves(void)
{
    int axes[3][3];
    int eye[3];
    int pitch;
    int yaw;
    int x;
    int z;
    int i;
    int kept;
    int lost = 0;
    int behind = 0;
    int left_out = 0;

    eye[0] = FIX(7);
    eye[2] = FIX(-20);
    for (eye[1] = FIX(3); eye[1] <= CAMERA_HIGH; eye[1] += FIX(8))
        for (yaw = 0; yaw < ANGLE_FULL; yaw += 171)
            for (pitch = -CAMERA_PITCH; pitch <= CAMERA_PITCH; pitch += 85) {
                rotate_axes(axes, yaw, pitch);
                for (i = 0; i < 31 * 31; i++) {
                    x = eye[0] + FIX(i % 31 * 2 - 30) + FIX_ONE / 3;
                    z = eye[2] + FIX(i / 31 * 2 - 30) + FIX_ONE / 5;
                    kept = wave_may_show(axes, eye, x, z);
                    left_out += !kept;
                    if (!wave_shows(axes, eye, x, z))
                        continue;
                    lost += !kept;
                    behind += fix_mul(x - eye[0], axes[2][0])
                                  + fix_mul(z - eye[2], axes[2][2])
                              < 0;
                }
            }
    CHECK_EQ(lost, 0);
    CHECK_EQ(behind > 0, 1);
    CHECK_EQ(left_out > 0, 1);
}

/* The cell is right at both ends of each, for every one. */
static void test_cells(void)
{
    int row;
    int col;
    int x;
    int z;

    for (row = 0; row < island.cells; row++)
        for (col = 0; col < island.cells; col++) {
            x = FIX(col * ISLAND_CELL - island.half);
            z = FIX(row * ISLAND_CELL - island.half);
            CHECK_EQ(island_kind(&island, x, z), CELL(kind, row, col));
            x += FIX(ISLAND_CELL) - 1;
            CHECK_EQ(island_kind(&island, x, z), CELL(kind, row, col));
            z += FIX(ISLAND_CELL) - 1;
            CHECK_EQ(island_kind(&island, x, z), CELL(kind, row, col));
        }
}

/* 1 if a point is in a ball. In 24.8, so with a little room. */
static int in_ball(const int middle[3], int radius, int x, int y, int z)
{
    int a = (x - middle[0]) >> 8;
    int b = (y - middle[1]) >> 8;
    int c = (z - middle[2]) >> 8;

    radius = (radius >> 8) + 2;
    return a * a + b * b + c * c <= radius * radius;
}

static void test_ball(void)
{
    int middle[3];
    int radius;
    int row;
    int col;
    int i;
    int j;
    int k;
    int y;
    int some;
    int small = 0;

    for (row = 0; row < island.cells; row += 4)
        for (col = 0; col < island.cells; col += 4) {
            radius = island_ball(&island, NULL, row, col, 4, FIX(3), middle);
            some = 0;
            for (i = row; i < row + 4; i++)
                for (j = col; j < col + 4; j++) {
                    if (CELL(kind, i, j) == ISLAND_DEEP)
                        continue;
                    some = 1;
                    for (k = 0; k < 4; k++) {
                        y = at(i + (k >> 1), j + (k & 1));
                        if (CELL(tree, i, j))
                            y += FIX(3);
                        CHECK_EQ(in_ball(middle, radius,
                                         FIX((j + (k & 1)) * ISLAND_CELL
                                             - island.half), y,
                                         FIX((i + (k >> 1)) * ISLAND_CELL
                                             - island.half)), 1);
                    }
                }
            CHECK_EQ(radius > 0, some);
            /* 10 to two sides, and half the height. */
            CHECK_EQ(radius < FIX(17), 1);
            small += radius > 0 && radius < FIX(12);
        }
    CHECK_EQ(small > 0, 1);
}

/* With the coarse land, all of its cells and trees are in the ball too. */
static void test_coarse_ball(void)
{
    int middle[3];
    int radius;
    int row;
    int col;
    int i;
    int j;
    int k;
    int half;

    for (row = 0; row < island.cells; row += 4)
        for (col = 0; col < island.cells; col += 4) {
            radius = island_ball(&island, &coarse, row, col, 4, FIX(3),
                                 middle);
            for (k = 0; k < 4; k++) {
                i = row + (k & 2);
                j = col + (k & 1) * 2;
                if (coarse.kind[(i >> 1) * coarse.cells + (j >> 1)]
                    == ISLAND_DEEP)
                    continue;
                for (half = 0; half < 4; half++)
                    CHECK_EQ(in_ball(middle, radius,
                                     FIX(((j >> 1) + (half & 1)) * 10
                                         - island.half),
                                     coarse.height[((i >> 1) + (half >> 1))
                                                       * (coarse.cells + 1)
                                                   + (j >> 1) + (half & 1)],
                                     FIX(((i >> 1) + (half >> 1)) * 10
                                         - island.half)), 1);
            }
            for (i = row; i < row + 4; i++)
                for (j = col; j < col + 4; j++)
                    if (CELL(tree, i, j))
                        CHECK_EQ(in_ball(middle, radius,
                                         FIX(j * ISLAND_CELL - island.half)
                                             + FIX(ISLAND_CELL) / 2,
                                         island_coarse_ground(&coarse, i, j)
                                             + FIX(3),
                                         FIX(i * ISLAND_CELL - island.half)
                                             + FIX(ISLAND_CELL) / 2), 1);
        }
}

/* 1 if none of the cells that meet at a grid point is land. */
static int is_open(int row, int col)
{
    int i;

    if (row == 0 || col == 0 || row == island.cells || col == island.cells)
        return 1; /* sea all round */
    for (i = 0; i < 4; i++)
        if (CELL(kind, row - (i >> 1), col - (i & 1)) == ISLAND_LAND)
            return 0;
    return 1;
}

/* What the pictures go by. */
static void test_grounds(void)
{
    int faded = 0;
    int seen = 0;
    int row;
    int col;
    int ground;

    for (row = 0; row < island.cells; row++)
        for (col = 0; col < island.cells; col++) {
            if (CELL(kind, row, col) == ISLAND_DEEP)
                continue;
            ground = CELL(ground, row, col);
            CHECK_EQ(ground >= ISLAND_WATER,
                     CELL(kind, row, col) == ISLAND_SHALLOW);
            if (ground >= ISLAND_WATER) {
                CHECK_EQ(ground - ISLAND_WATER,
                         is_open(row + 1, col) * ISLAND_OPEN_TOP_LEFT
                             + is_open(row + 1, col + 1)
                                   * ISLAND_OPEN_TOP_RIGHT
                             + is_open(row, col + 1)
                                   * ISLAND_OPEN_BOTTOM_RIGHT
                             + is_open(row, col) * ISLAND_OPEN_BOTTOM_LEFT);
                /* It touches land, so it is never open all round. */
                CHECK_EQ(ground < ISLAND_GROUNDS - 1, 1);
                faded += ground > ISLAND_WATER;
                ground = ISLAND_WATER;
            }
            seen |= 1 << ground;
            CHECK_EQ(CELL(shade, row, col) >= 1, 1);
            CHECK_EQ(CELL(shade, row, col) <= 8, 1);
            if (CELL(tree, row, col))
                CHECK_EQ(ground == ISLAND_GRASS || ground == ISLAND_WOODS, 1);
        }
    CHECK_EQ(seen, (1 << (ISLAND_WATER + 1)) - 1);
    CHECK_EQ(faded > 20, 1);
}

/* The height of the coarse ground at a point of the detailed grid. */
static int coarse_at(int row, int col)
{
    const int *h = &coarse.height[(row >> 1) * (coarse.cells + 1)
                                  + (col >> 1)];
    int down = row & 1 ? coarse.cells + 1 : 0;
    int across = col & 1;

    return (h[0] + h[down] + h[across] + h[down + across]) >> 2;
}

/* The most common ground, rock counting double, or the largest of those. */
static int commonest(const int *list, int count)
{
    int best = -1;
    int most = 0;
    int same;
    int i;
    int j;

    for (i = 0; i < count; i++) {
        same = 0;
        for (j = 0; j < count; j++)
            same += (list[j] == list[i]) * (list[i] == ISLAND_ROCK ? 2 : 1);
        if (same > most || (same == most && list[i] > best)) {
            most = same;
            best = list[i];
        }
    }
    return best;
}

/* A coarse cell against the four from row and col on. */
static void check_merged(int cell, int row, int col)
{
    int grounds[4];
    int land = 0;
    int trees = 0;
    int shades = 0;
    int highest = 0;
    int open = 0;
    int i;
    int r;
    int c;

    for (i = 0; i < 4; i++) {
        r = row + (i >> 1);
        c = col + (i & 1);
        trees += CELL(tree, r, c);
        if (CELL(kind, r, c) == ISLAND_LAND) {
            grounds[land++] = CELL(ground, r, c);
            shades += CELL(shade, r, c);
        }
        if (at(row + (i & 2), col + (i & 1) * 2) > highest)
            highest = at(row + (i & 2), col + (i & 1) * 2);
    }
    CHECK_EQ(coarse.tree[cell], 0);
    if (trees > 0) /* they need ground */
        CHECK_EQ(coarse.kind[cell], ISLAND_LAND);
    if (land >= 3 || highest > FIX_ONE) {
        CHECK_EQ(coarse.kind[cell], ISLAND_LAND);
        CHECK_EQ(coarse.ground[cell], commonest(grounds, land));
        CHECK_EQ(coarse.shade[cell], (shades * 2 + land) / (land * 2));
        CHECK_EQ(coarse.colour[cell] != 0, 1);
        return;
    }
    open = is_open(row, col) * ISLAND_OPEN_BOTTOM_LEFT
           + is_open(row, col + 2) * ISLAND_OPEN_BOTTOM_RIGHT
           + is_open(row + 2, col) * ISLAND_OPEN_TOP_LEFT
           + is_open(row + 2, col + 2) * ISLAND_OPEN_TOP_RIGHT;
    if (open == 15) {
        CHECK_EQ(coarse.kind[cell], ISLAND_DEEP);
        return;
    }
    CHECK_EQ(coarse.kind[cell], ISLAND_SHALLOW);
    CHECK_EQ(coarse.ground[cell], ISLAND_WATER + open);
    CHECK_EQ(coarse.shade[cell], 8);
    CHECK_EQ(coarse.colour[cell] != 0, 1);
}

/* Points that no other edge has, on it or back on the ground, and no others. */
static void test_bend(void)
{
    static const int ends[4][4] = { /* the row and column of both */
        { 0, 0, 0, 4 }, { 4, 0, 4, 4 }, { 0, 0, 4, 0 }, { 0, 4, 4, 4 }
    };
    int points[25][3];
    int want[25];
    int row = island.cells / 2;
    int col = island.cells / 2 - 4;
    int moved = 0;
    int edges;
    int edge;
    int n;
    int i;
    int j;

    for (n = 0; n < 25; n++)
        points[n][1] = at(row + n / 5, col + n % 5);
    for (edges = 0; edges <= 16; edges++) { /* and none again */
        island_bend(&island, row, col, 4, edges & 15, points);
        for (n = 0; n < 25; n++)
            want[n] = at(row + n / 5, col + n % 5);
        for (edge = 0; edge < 4; edge++)
            for (n = 1; n < 4 && (edges & 15) >> edge & 1; n += 2) {
                i = ends[edge][0] + (ends[edge][2] - ends[edge][0]) / 4 * n;
                j = ends[edge][1] + (ends[edge][3] - ends[edge][1]) / 4 * n;
                want[i * 5 + j] = coarse_at(row + i, col + j);
            }
        for (n = 0; n < 25; n++) {
            CHECK_NEAR(points[n][1], want[n], 1);
            moved += want[n] != at(row + n / 5, col + n % 5);
        }
    }
    CHECK_EQ(moved > 20, 1);
}

static void test_coarse_from(void)
{
    int row;
    int col;
    int i;
    int from;
    int gap; /* in pixels at the distance from the eye */
    int shore;
    int kinds[3] = { 0, 0, 0 };

    for (row = 0; row < island.cells; row += 4)
        for (col = 0; col < island.cells; col += 4) {
            shore = 0;
            for (i = 0; i < 16; i++)
                shore |= CELL(kind, row + i / 4, col + i % 4)
                         == ISLAND_SHALLOW;
            from = island_coarse_from(&island, row, col, 4);
            CHECK_EQ(from >= (shore ? 40 : 28), 1);
            gap = (island_rough(&island, row, col, 4) >> 8) * VIEW_DIST / from;
            CHECK_EQ(gap <= (8 << 8) + 80, 1);
            if (from == (shore ? 40 : 28))
                kinds[shore]++;
            else /* no farther than it must be */
                CHECK_NEAR(gap, 8 << 8, 80);
            kinds[2] += from > 40;
        }
    if (island.cells == WORLD_CELLS) /* the small one lacks a kind */
        for (i = 0; i < 3; i++)
            CHECK_EQ(kinds[i] > 0, 1);
}

static void test_coarse(void)
{
    int counts[3] = { 0, 0, 0 };
    int row;
    int col;
    int cell;
    int gap;
    int most;
    int i;
    int part;

    island_coarsen(&coarse, &island, coarse_memory);
    CHECK_EQ(coarse.cells, island.cells / 2);
    CHECK_EQ(coarse.half, island.half);
    for (row = 0; row <= coarse.cells; row++)
        for (col = 0; col <= coarse.cells; col++)
            CHECK_EQ(coarse.height[row * (coarse.cells + 1) + col],
                     at(row * 2, col * 2));
    for (row = 0; row < coarse.cells; row++)
        for (col = 0; col < coarse.cells; col++) {
            cell = row * coarse.cells + col;
            counts[coarse.kind[cell]]++;
            check_merged(cell, row * 2, col * 2);
        }
    for (i = 0; i < 3; i++)
        CHECK_EQ(counts[i] > 0, 1);
    /* In the middle of each cell. */
    for (row = 0; row < island.cells; row++)
        for (col = 0; col < island.cells; col++)
            CHECK_NEAR(island_coarse_ground(&coarse, row, col),
                       (coarse_at(row, col) + coarse_at(row, col + 1)
                        + coarse_at(row + 1, col)
                        + coarse_at(row + 1, col + 1)) / 4, 4);
    for (i = 0; i < island.cells * island.cells; i += 4 * island.cells + 4) {
        row = i / island.cells;
        col = i % island.cells;
        most = 0;
        for (part = 0; part < 25; part++) {
            gap = at(row + part / 5, col + part % 5)
                  - coarse_at(row + part / 5, col + part % 5);
            if (gap < 0)
                gap = -gap;
            if (gap > most)
                most = gap;
        }
        CHECK_NEAR(island_rough(&island, row, col, 4), most, 1);
    }
}

static void test_map(int cells, IslandShape shape)
{
    CHECK_EQ(ISLAND_BYTES(cells) <= (int)sizeof(memory), 1);
    island_make(&island, cells, memory, shape, to_light);
    test_shape();
    test_ground();
    test_grounds();
    test_cells();
    test_ball();
    test_coarse();
    test_coarse_ball();
    test_bend();
    test_coarse_from();
}

int main(void)
{
    test_map(WORLD_CELLS, world_height);
    test_map(ISLAND_CELLS, island_height);
    test_order();
    test_strips_in_view();
    test_sea_row();
    test_waves();
    return check_done("test_island");
}
