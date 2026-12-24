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

int island_hill(int x, int z, int radius, int tall)
{
    int left = radius * radius - x * x - z * z;
    int k;

    if (left <= 0)
        return 0;
    k = fix_ratio(left, radius * radius);
    return fix_mul(fix_mul(k, k), FIX(tall));
}

int island_height(int x, int z)
{
    /* A low dome with an uneven shore, two hills, and a bay cut out of the
     * side where the camera starts. */
    int h = FIX(6) - (x * x + z * z) * (FIX(6) / (31 * 31));

    h += angle_sin(x * 110 + 500) * 2 + angle_sin(z * 130 + x * 40) * 2;
    h += island_hill(x + 7, z - 7, 20, 8);
    h += island_hill(x - 14, z - 2, 13, 4);
    h -= island_hill(x - 5, z + 27, 15, 9);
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
    const int *h = &island->height[row * (island->cells + 1) + col];
    int a = h[0];
    int b = h[1];
    int c = h[island->cells + 1];
    int d = h[island->cells + 2];
    int cell = row * island->cells + col;
    int middle = (a + b + c + d) >> 2;
    int chance = scatter(row, col);
    int steep;
    int light;
    int ground;

    island->tree[cell] = 0;
    if (middle == 0) {
        island->kind[cell] = ISLAND_DEEP;
        return;
    }
    light = cell_light(a, b, c, d, to_light, &steep);
    island->kind[cell] = ISLAND_LAND;
    if (middle < FIX(1) + FIX_ONE / 4) {
        ground = ISLAND_SAND;
    } else if (steep > FIX_ONE * 3 / 2 || middle > FIX(12)) {
        ground = ISLAND_ROCK;
    } else {
        ground = chance & 1 ? ISLAND_GRASS : ISLAND_WOODS;
        if (middle > FIX(2) && middle < FIX(9) && steep < FIX_ONE * 3 / 4
            && chance < 110)
            island->tree[cell] = 1;
    }
    /* A little lighter or darker, so that the grid's cells show. */
    light -= (chance >> 1 & 7) << 10;
    light += (FIX_ONE - light) >> 2; /* the sea and sky light up the shade */
    island->ground[cell] = (unsigned char)ground;
    island->shade[cell] = (unsigned char)shade_eighths(light);
    island->colour[cell] = (unsigned short)shade_colour(colours[ground],
                                                            light);
}

/* 1 if any of the four cells around a grid point is land. Not for points on
 * the grid's edge. */
static int touches_land(const Island *island, int row, int col)
{
    const unsigned char *k = &island->kind[row * island->cells + col];

    return k[0] == ISLAND_LAND || k[-1] == ISLAND_LAND
           || k[-island->cells] == ISLAND_LAND
           || k[-island->cells - 1] == ISLAND_LAND;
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
    int cells = island->cells;
    int row;
    int col;
    int cell;
    int i;
    int j;

    for (row = 1; row < cells - 1; row++)
        for (col = 1; col < cells - 1; col++) {
            cell = row * cells + col;
            if (island->kind[cell] != ISLAND_DEEP)
                continue;
            for (i = -cells; i <= cells; i += cells)
                for (j = -1; j <= 1; j++)
                    if (island->kind[cell + i + j] == ISLAND_LAND)
                        island->kind[cell] = ISLAND_SHALLOW;
            if (island->kind[cell] == ISLAND_DEEP)
                continue;
            island->ground[cell] = (unsigned char)(
                ISLAND_WATER + open_corners(island, row, col));
            island->shade[cell] = 8;
            island->colour[cell] = (unsigned short)colours[ISLAND_WATER];
        }
}

static void lay_out(Island *island, int cells, int *memory)
{
    island->cells = cells;
    island->height = memory;
    memory += (cells + 1) * (cells + 1);
    island->colour = (unsigned short *)memory;
    island->kind = (unsigned char *)(island->colour + cells * cells);
    island->tree = island->kind + cells * cells;
    island->ground = island->tree + cells * cells;
    island->shade = island->ground + cells * cells;
}

void island_make(Island *island, int cells, int *memory, IslandShape shape,
                 const int to_light[3])
{
    int *height = memory;
    int row;
    int col;
    int h;

    lay_out(island, cells, memory);
    island->half = cells / 2 * ISLAND_CELL;
    for (row = 0; row <= cells; row++)
        for (col = 0; col <= cells; col++) {
            /* Two cells of sea all round: one for the shallows, and one so
             * that the grid's edge never shows. */
            h = 0;
            if (row >= 3 && row <= cells - 3 && col >= 3 && col <= cells - 3)
                h = shape(col * ISLAND_CELL - island->half,
                          row * ISLAND_CELL - island->half);
            *height++ = h < 0 ? 0 : h;
        }
    for (row = 0; row < cells; row++)
        for (col = 0; col < cells; col++)
            make_cell(island, row, col, to_light);
    make_shallows(island);
}

/* What the four cells from row and col on look like as one. */
static void merge_cells(Island *to, int cell, const Island *from, int row,
                        int col, int highest)
{
    static const int corner[4] = { /* of the sea, by the cell that has it */
        ISLAND_OPEN_BOTTOM_LEFT, ISLAND_OPEN_BOTTOM_RIGHT,
        ISLAND_OPEN_TOP_LEFT, ISLAND_OPEN_TOP_RIGHT
    };
    int counts[ISLAND_WATER];
    int ground = 0;
    int land = 0;
    int shade = 0;
    int trees = 0;
    int open = 0;
    int part;
    int i;

    for (i = 0; i < ISLAND_WATER; i++)
        counts[i] = 0;
    for (i = 0; i < 4; i++) {
        part = (row + (i >> 1)) * from->cells + col + (i & 1);
        if (from->kind[part] == ISLAND_LAND) {
            land++;
            shade += from->shade[part];
            trees += from->tree[part];
            counts[from->ground[part]]++;
        } else if (from->kind[part] == ISLAND_DEEP
                   || ((from->ground[part] - ISLAND_WATER) & corner[i])) {
            open += corner[i];
        }
    }
    to->tree[cell] = 0;
    if (land >= 3 || trees > 0 || highest > FIX(1)) {
        counts[ISLAND_ROCK] *= 2; /* or most summits would turn green */
        for (i = 1; i < ISLAND_WATER; i++)
            if (counts[i] >= counts[ground])
                ground = i;
        to->kind[cell] = ISLAND_LAND;
        to->ground[cell] = (unsigned char)ground;
        to->shade[cell] = (unsigned char)((shade + (land >> 1)) / land);
    } else if (open < ISLAND_GROUNDS - 1 - ISLAND_WATER) {
        to->kind[cell] = ISLAND_SHALLOW;
        to->ground[cell] = (unsigned char)(ISLAND_WATER + open);
        to->shade[cell] = 8;
    } else {
        to->kind[cell] = ISLAND_DEEP;
        return;
    }
    to->colour[cell] = (unsigned short)shade_colour(
        colours[to->ground[cell] < ISLAND_WATER ? ground : ISLAND_WATER],
        to->shade[cell] * (FIX_ONE / 8));
}

void island_coarsen(Island *to, const Island *from, int *memory)
{
    int cells = from->cells / 2;
    const int *h;
    int highest;
    int row;
    int col;
    int i;

    lay_out(to, cells, memory);
    to->half = from->half;
    for (row = 0; row <= cells; row++)
        for (col = 0; col <= cells; col++)
            to->height[row * (cells + 1) + col] =
                from->height[row * 2 * (from->cells + 1) + col * 2];
    for (row = 0; row < cells; row++)
        for (col = 0; col < cells; col++) {
            h = &to->height[row * (cells + 1) + col];
            highest = 0;
            for (i = 0; i < 4; i++)
                if (h[(i >> 1) * (cells + 1) + (i & 1)] > highest)
                    highest = h[(i >> 1) * (cells + 1) + (i & 1)];
            merge_cells(to, row * cells + col, from, row * 2, col * 2,
                        highest);
        }
}

int island_coarse_ground(const Island *coarse, int row, int col)
{
    /* Three quarters of the way to the corner on its own side. */
    int side = coarse->cells + 1;
    const int *h = &coarse->height[((row + 1) >> 1) * side + ((col + 1) >> 1)];
    int down = row & 1 ? -side : side;
    int across = col & 1 ? -1 : 1;

    return (9 * h[0] + 3 * h[across] + 3 * h[down] + h[down + across]) >> 4;
}

int island_rough(const Island *island, int row, int col, int cells)
{
    int side = island->cells + 1;
    int most = 0;
    int gap;
    int i;
    int j;
    int down;
    int across;
    const int *h;

    for (i = 0; i <= cells; i++)
        for (j = 0; j <= cells; j++) {
            /* A point that the coarse ground lacks lies halfway between two
             * that it has, or in the middle of four. */
            h = &island->height[(row + i) * side + col + j];
            down = i & 1 ? side : 0;
            across = j & 1;
            gap = h[0] - ((h[-down - across] + h[down - across]
                           + h[across - down] + h[across + down]) >> 2);
            if (gap < 0)
                gap = -gap;
            if (gap > most)
                most = gap;
        }
    return most;
}

static int has_shore(const Island *island, int row, int col, int cells)
{
    int i;
    int j;

    for (i = row; i < row + cells; i++)
        for (j = col; j < col + cells; j++)
            if (island->kind[i * island->cells + j] == ISLAND_SHALLOW)
                return 1;
    return 0;
}

int island_coarse_from(const Island *island, int row, int col, int cells)
{
    int rough = island_rough(island, row, col, cells) >> 8;
    int from = rough * VIEW_DIST / COARSE_PIXELS >> 8;

    if (from < COARSE_FROM)
        from = COARSE_FROM;
    if (from < COARSE_SHORE && has_shore(island, row, col, cells))
        from = COARSE_SHORE;
    return from;
}

void island_bend(const Island *island, int row, int col, int cells, int edges,
                 int (*points)[3])
{
    int side = cells + 1;
    int (*p)[3];
    int along; /* from one point to the next */
    int edge;
    int i; /* the point's row and column in the square */
    int j;
    int n;

    for (edge = 0; edge < 4; edge++)
        for (n = 1; n < cells; n += 2) {
            i = edge < 2 ? (edge & 1) * cells : n;
            j = edge < 2 ? n : (edge & 1) * cells;
            along = edge < 2 ? 1 : side;
            p = &points[i * side + j];
            if (edges >> edge & 1)
                p[0][1] = (p[-along][1] + p[along][1]) >> 1;
            else
                p[0][1] = island->height[(row + i) * (island->cells + 1) + col
                                         + j];
        }
}

/* The cell along one axis, or -1 outside the grid. */
static int cell_of(const Island *island, int v)
{
    v += FIX(island->half);
    if (v < 0 || v >= FIX(2 * island->half))
        return -1;
    /* v / FIX(ISLAND_CELL), without the division, for each wave: 3277 / 65536
     * is close enough to 1 / 20 for numbers this small. */
    return (v >> 14) * 3277 >> 16;
}

int island_kind(const Island *island, int x, int z)
{
    int row = cell_of(island, z);
    int col = cell_of(island, x);

    return row < 0 || col < 0 ? ISLAND_DEEP
                              : island->kind[row * island->cells + col];
}

int island_ground(const Island *island, int x, int z)
{
    int row = cell_of(island, z);
    int col = cell_of(island, x);
    const int *h;
    int along; /* 0 to 1 across the cell */
    int up;
    int near_h;
    int far_h;

    if (row < 0 || col < 0)
        return 0;
    along = (x + FIX(island->half - col * ISLAND_CELL)) / ISLAND_CELL;
    up = (z + FIX(island->half - row * ISLAND_CELL)) / ISLAND_CELL;
    h = &island->height[row * (island->cells + 1) + col];
    near_h = h[0] + fix_mul(h[1] - h[0], along);
    h += island->cells + 1;
    far_h = h[0] + fix_mul(h[1] - h[0], along);
    return near_h + fix_mul(far_h - near_h, up);
}

/* If there is anything to draw in a cell, detailed or coarse. */
static int has_something(const Island *island, const Island *coarse, int row,
                         int col)
{
    if (coarse && coarse->kind[(row >> 1) * coarse->cells + (col >> 1)]
                      != ISLAND_DEEP)
        return 1;
    return island->kind[row * island->cells + col] != ISLAND_DEEP;
}

int island_ball(const Island *island, const Island *coarse, int row, int col,
                int cells, int tall, int middle[3])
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
        lo[k] = FIX(2 * island->half);
        hi[k] = -lo[k];
    }
    for (i = row; i < row + cells; i++)
        for (j = col; j < col + cells; j++) {
            if (!has_something(island, coarse, i, j))
                continue;
            for (k = 0; k < 4; k++) { /* its corners */
                at[0] = FIX((j + (k & 1)) * ISLAND_CELL - island->half);
                at[1] = island->height[(i + (k >> 1)) * (island->cells + 1) + j
                                       + (k & 1)];
                at[2] = FIX((i + (k >> 1)) * ISLAND_CELL - island->half);
                if (at[0] < lo[0])
                    lo[0] = at[0];
                if (at[0] > hi[0])
                    hi[0] = at[0];
                if (at[1] < lo[1])
                    lo[1] = at[1];
                if (island->tree[i * island->cells + j])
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

static int magnitude(int v)
{
    return v < 0 ? -v : v;
}

int strips_in_view(int axes[3][3], int axis, int eye, int far, int lo,
                   int size, int count, int *first)
{
    /* The view is a pyramid from the eye. These are the middle of its base,
     * and how far the base reaches to each side of that. */
    int ahead = fix_mul(axes[2][axis], far);
    int aside = fix_mul(magnitude(axes[0][axis]) * (SCREEN_W / 2) / VIEW_DIST
                            + magnitude(axes[1][axis]) * (SCREEN_H / 2)
                                  / VIEW_DIST,
                        far);
    int from = ahead - aside < 0 ? ahead - aside : 0;
    int to = ahead + aside > 0 ? ahead + aside : 0;
    int last;

    /* In units, with one more at each end for rounding. */
    from = ((eye + from) >> 16) - 1 - lo;
    to = ((eye + to) >> 16) + 1 - lo;
    *first = 0;
    if (to < 0 || from >= size * count)
        return 0;
    if (from > 0)
        *first = from / size;
    last = to / size;
    if (last >= count)
        last = count - 1;
    return last - *first + 1;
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
