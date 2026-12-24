#include "core/island.h"

#include "core/fix.h"
#include "core/rotate.h"
#include "core/screen.h"
#include "core/shade.h"
#include "core/view.h"

/* By ISLAND_SAND and so on, up to ISLAND_WATER. */
static const unsigned int colours[ISLAND_WATER + 1] = {
    RGB15(28, 25, 15), RGB15(11, 24, 7), RGB15(9, 21, 7), RGB15(18, 17, 15),
    RGB15(9, 23, 25)
};

/* 0 to 255, the same every time, with no pattern that shows. */
static int scatter(int a, int b)
{
    unsigned int n = (unsigned int)(a * 113 + b * 271 + 97);

    n = n * n + (n >> 4) * 1031;
    return (int)(n >> 9 & 255);
}

/* A smooth hill: tall at its middle, and 0 from radius on. 16.16. */
static int hill(int x, int z, int radius, int tall)
{
    int left = radius * radius - x * x - z * z;
    int k;

    if (left <= 0)
        return 0;
    k = fix_ratio(left, radius * radius);
    return fix_mul(fix_mul(k, k), FIX(tall));
}

/* The ground at a grid point, in units, with the sea bed below 0. */
static int raw_height(int x, int z)
{
    /* A low dome with an uneven shore, two hills, and a bay cut out of the
     * side where the camera starts. */
    int h = FIX(6) - (x * x + z * z) * (FIX(6) / (31 * 31));

    h += angle_sin(x * 110 + 500) * 2 + angle_sin(z * 130 + x * 40) * 2;
    h += hill(x + 7, z - 7, 20, 8);
    h += hill(x - 14, z - 2, 13, 4);
    h -= hill(x - 5, z + 27, 15, 9);
    return h;
}

/* Rounded down. For numbers under 2^30. */
static int root(int n)
{
    int r = 0;
    int bit;

    for (bit = 1 << 14; bit > 0; bit >>= 1)
        if ((r + bit) * (r + bit) <= n)
            r += bit;
    return r;
}

static int signed_ratio(int num, int den)
{
    return num < 0 ? -fix_ratio(-num, den) : fix_ratio(num, den);
}

/* How much light a cell gets. Its four corners needn't lie in one plane, so
 * this takes the average slope along each axis. */
static int cell_light(int a, int b, int c, int d, const int to_light[3],
                      int *steep)
{
    int normal[3];
    int gx = ((b + d) - (a + c)) / (2 * ISLAND_CELL);
    int gz = ((c + d) - (a + b)) / (2 * ISLAND_CELL);
    int length; /* of (-gx, 1, -gz), 16.16 */

    *steep = (gx < 0 ? -gx : gx) + (gz < 0 ? -gz : gz);
    length = root(FIX_ONE + fix_mul(gx, gx) + fix_mul(gz, gz)) << 8;
    normal[0] = signed_ratio(-gx, length);
    normal[1] = fix_ratio(FIX_ONE, length);
    normal[2] = signed_ratio(-gz, length);
    return shade_light(normal, to_light);
}

static void make_cell(Island *island, int row, int col, const int to_light[3])
{
    int a = island->height[row][col];
    int b = island->height[row][col + 1];
    int c = island->height[row + 1][col];
    int d = island->height[row + 1][col + 1];
    int middle = (a + b + c + d) >> 2;
    int chance = scatter(row, col);
    int steep;
    int light = cell_light(a, b, c, d, to_light, &steep);
    int ground;

    island->tree[row][col] = 0;
    if (middle == 0) {
        island->kind[row][col] = ISLAND_DEEP;
        return;
    }
    island->kind[row][col] = ISLAND_LAND;
    if (middle < FIX(1) + FIX_ONE / 4) {
        ground = ISLAND_SAND;
    } else if (steep > FIX_ONE * 3 / 2 || middle > FIX(12)) {
        ground = ISLAND_ROCK;
    } else {
        ground = chance & 1 ? ISLAND_GRASS : ISLAND_WOODS;
        if (middle > FIX(2) && middle < FIX(9) && steep < FIX_ONE * 3 / 4
            && chance < 110)
            island->tree[row][col] = 1;
    }
    /* A little lighter or darker, so that the grid's cells show. */
    light -= (chance >> 1 & 7) << 10;
    light += (FIX_ONE - light) >> 2; /* the sea and sky light up the shade */
    island->ground[row][col] = (unsigned char)ground;
    island->shade[row][col] = (unsigned char)shade_eighths(light);
    island->colour[row][col] = (unsigned short)shade_colour(colours[ground],
                                                            light);
}

/* 1 if any of the four cells around a grid point is land. Not for points on
 * the grid's edge. */
static int touches_land(const Island *island, int row, int col)
{
    return island->kind[row - 1][col - 1] == ISLAND_LAND
           || island->kind[row - 1][col] == ISLAND_LAND
           || island->kind[row][col - 1] == ISLAND_LAND
           || island->kind[row][col] == ISLAND_LAND;
}

static int open_corners(const Island *island, int row, int col)
{
    int open = 0;

    if (!touches_land(island, row + 1, col))
        open += ISLAND_OPEN_TOP_LEFT;
    if (!touches_land(island, row + 1, col + 1))
        open += ISLAND_OPEN_TOP_RIGHT;
    if (!touches_land(island, row, col + 1))
        open += ISLAND_OPEN_BOTTOM_RIGHT;
    if (!touches_land(island, row, col))
        open += ISLAND_OPEN_BOTTOM_LEFT;
    return open;
}

/* Sea next to land, corners included. */
static void make_shallows(Island *island)
{
    int row;
    int col;
    int i;
    int j;

    for (row = 1; row < ISLAND_CELLS - 1; row++)
        for (col = 1; col < ISLAND_CELLS - 1; col++) {
            if (island->kind[row][col] != ISLAND_DEEP)
                continue;
            for (i = -1; i <= 1; i++)
                for (j = -1; j <= 1; j++)
                    if (island->kind[row + i][col + j] == ISLAND_LAND)
                        island->kind[row][col] = ISLAND_SHALLOW;
            island->ground[row][col] = (unsigned char)(
                ISLAND_WATER + open_corners(island, row, col));
            island->shade[row][col] = 8;
            island->colour[row][col] = (unsigned short)colours[ISLAND_WATER];
        }
}

void island_make(Island *island, const int to_light[3])
{
    int row;
    int col;
    int h;

    for (row = 0; row < ISLAND_SIDE; row++)
        for (col = 0; col < ISLAND_SIDE; col++) {
            h = raw_height(col * ISLAND_CELL - ISLAND_HALF,
                           row * ISLAND_CELL - ISLAND_HALF);
            /* Two cells of sea all round: one for the shallows, and one so
             * that the grid's edge never shows. */
            if (h < 0 || row < 3 || row > ISLAND_CELLS - 3 || col < 3
                || col > ISLAND_CELLS - 3)
                h = 0;
            island->height[row][col] = h;
        }
    for (row = 0; row < ISLAND_CELLS; row++)
        for (col = 0; col < ISLAND_CELLS; col++)
            make_cell(island, row, col, to_light);
    make_shallows(island);
}

/* The cell along one axis, or -1 outside the grid. */
static int cell_of(int v)
{
    v += FIX(ISLAND_HALF);
    if (v < 0 || v >= FIX(2 * ISLAND_HALF))
        return -1;
    /* v / FIX(ISLAND_CELL), without the division, for each wave: 3277 / 65536
     * is close enough to 1 / 20 for numbers this small. */
    return (v >> 14) * 3277 >> 16;
}

int island_kind(const Island *island, int x, int z)
{
    int row = cell_of(z);
    int col = cell_of(x);

    return row < 0 || col < 0 ? ISLAND_DEEP : island->kind[row][col];
}

int island_ground(const Island *island, int x, int z)
{
    int row = cell_of(z);
    int col = cell_of(x);
    int along; /* 0 to 1 across the cell */
    int up;
    int near_h;
    int far_h;

    if (row < 0 || col < 0)
        return 0;
    along = (x + FIX(ISLAND_HALF - col * ISLAND_CELL)) / ISLAND_CELL;
    up = (z + FIX(ISLAND_HALF - row * ISLAND_CELL)) / ISLAND_CELL;
    near_h = island->height[row][col];
    near_h += fix_mul(island->height[row][col + 1] - near_h, along);
    far_h = island->height[row + 1][col];
    far_h += fix_mul(island->height[row + 1][col + 1] - far_h, along);
    return near_h + fix_mul(far_h - near_h, up);
}

int island_ball(const Island *island, int row, int col, int cells, int tall,
                int middle[3])
{
    int lo[3];
    int hi[3];
    int at[3];
    int sum = 0;
    int half;
    int i;
    int j;
    int k;

    for (k = 0; k < 3; k++) {
        lo[k] = FIX(2 * ISLAND_HALF);
        hi[k] = -lo[k];
    }
    for (i = row; i < row + cells; i++)
        for (j = col; j < col + cells; j++) {
            if (island->kind[i][j] == ISLAND_DEEP)
                continue;
            for (k = 0; k < 4; k++) { /* its corners */
                at[0] = FIX((j + (k & 1)) * ISLAND_CELL - ISLAND_HALF);
                at[1] = island->height[i + (k >> 1)][j + (k & 1)];
                at[2] = FIX((i + (k >> 1)) * ISLAND_CELL - ISLAND_HALF);
                if (at[0] < lo[0])
                    lo[0] = at[0];
                if (at[0] > hi[0])
                    hi[0] = at[0];
                if (at[1] < lo[1])
                    lo[1] = at[1];
                if (island->tree[i][j])
                    at[1] += tall;
                if (at[1] > hi[1])
                    hi[1] = at[1];
                if (at[2] < lo[2])
                    lo[2] = at[2];
                if (at[2] > hi[2])
                    hi[2] = at[2];
            }
        }
    if (lo[0] > hi[0])
        return 0;
    for (k = 0; k < 3; k++) {
        middle[k] = lo[k] + ((hi[k] - lo[k]) >> 1);
        half = ((hi[k] - lo[k]) >> 9) + 1; /* 24.8, rounded up */
        sum += half * half;
    }
    return (root(sum) + 1) << 8;
}

void strips_order(int *order, int count, int lo, int size, int eye)
{
    int own = 0;
    int n = 0;
    int i;

    while (own < count - 1 && eye >= lo + size) {
        lo += size;
        own++;
    }
    for (i = 0; i < own; i++)
        order[n++] = i;
    for (i = count - 1; i >= own; i--)
        order[n++] = i;
}

/* At most 200 units down at 1 away, which is 40,000 pixels. */
#define SEA_ROW_BELOW 65536

int sea_row(int axes[3][3], int height, int distance)
{
    int down;  /* the sine of the angle that the eye looks up by */
    int level; /* its cosine */
    int y;
    int z;

    down = axes[2][1];
    level = axes[1][1];
    if (distance == 0) {
        y = -down;
        z = level;
    } else {
        y = -fix_mul(distance, down) - fix_mul(height, level);
        z = fix_mul(distance, level) - fix_mul(height, down);
        if (z < VIEW_NEAR) /* looking up, it is below any other row */
            return SEA_ROW_BELOW;
    }
    /* Shifted, so that 200 times 200 units fits. */
    return SCREEN_H / 2 - (y >> 6) * VIEW_DIST / (z >> 6);
}

#define WAVE_ROOM (4 << 8) /* for a wave's size, and for rounding: 24.8 */

int wave_may_show(int axes[3][3], const int eye[3], int x, int z)
{
    /* In units, 24.8: how far ahead of the eye on the level, and to the
     * side. */
    int dx = (x - eye[0]) >> 16;
    int dz = (z - eye[2]) >> 16;
    int ahead = dz * (axes[0][0] >> 8) - dx * (axes[0][2] >> 8);
    int aside = dx * (axes[0][0] >> 8) + dz * (axes[0][2] >> 8);

    if (aside < 0)
        aside = -aside;
    /* The view is 0.8 of the depth to each side. The depth is never more
     * than the distance ahead and the eye's height together. */
    return ahead >= -WAVE_ROOM
           && (aside - WAVE_ROOM) * 5 <= (ahead + (eye[1] >> 8)) * 4;
}
