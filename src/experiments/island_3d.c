/* A green island in the sea, from a map of heights, and the same camera as the
 * other 3D experiments, which stays above the ground. It is two experiments:
 * in flat colours, and with pictures on the ground.
 *
 * P: stop the waves, or start them; with C, turn the camera a sixteenth of a
 * circle. X: show or hide the time that a frame takes; with C, and with
 * pictures, change the trees between cards and solid ones. The rest is in
 * core/camera.h. */
#include "experiments/experiment.h"

#include "mem.h"
#include "operror.h"
#include "string.h"

#include "core/camera.h"
#include "core/fix.h"
#include "core/island.h"
#include "core/rotate.h"
#include "core/screen.h"
#include "core/shade.h"
#include "core/texture.h"
#include "core/ticks.h"
#include "experiments/frame_time.h"
#include "platform/clock.h"
#include "platform/display.h"
#include "platform/log.h"
#include "platform/render3d.h"

#define MAX_CELS 384
#define SKY      RGB15(11, 18, 28)

#define REACH FIX(42) /* just past the grid; the far corner is 118 away */
#define CLEAR FIX(3)  /* over the ground and the sea */

/* The grid is drawn in square blocks, whose points fit one render_points
 * together with those of a few trees. */
#define BLOCK        4 /* cells a side */
#define BLOCKS       (ISLAND_CELLS / BLOCK)
#define BLOCK_SIDE   (BLOCK + 1)
#define BLOCK_POINTS (BLOCK_SIDE * BLOCK_SIDE)
#define BLOCK_SIZE   (BLOCK * ISLAND_CELL)
#define TREE_POINTS  5
#define CARD_POINTS  2 /* a tree as a card */

/* Around the middle of any block: 10 to each side and ISLAND_TOP / 2 up. */
#define BLOCK_RADIUS FIX(17)

#define TREE_TALL FIX(3)
#define TREE_WIDE (FIX_ONE * 5 / 4) /* half: inside its cell */
#define TREE_LIT  RGB15(4, 17, 5)
#define TREE_DIM  RGB15(2, 10, 4)

#define WAVE_GAP   10 /* units from one wave to the next */
#define WAVES      6  /* along each side of the square around the eye */
#define WAVE_AHEAD 20 /* and its middle is this far in front */
#define WAVE_SPEED 24 /* of ANGLE_FULL a tick: 2.8 s from crest to crest */
#define WAVE_BATCH (RENDER_MAX_POINTS / 4)
#define WAVE_TINT  RGB15(17, 25, 30)

/* What a frame's sea and sky are made of, from the top down. A distance is
 * where the band starts. */
typedef struct Band {
    int distance; /* 16.16; 0 is the horizon */
    unsigned int rgb15;
} Band;

static const Band sea[] = {
    { 0, RGB15(14, 22, 28) },
    { FIX(150), RGB15(10, 19, 27) },
    { FIX(75), RGB15(7, 16, 25) },
    { FIX(38), RGB15(5, 13, 23) },
    { FIX(18), RGB15(4, 11, 21) }
};

/* Behind the water of cells so far off that they are drawn plain. */
#define SEA_FAR   sea[2].rgb15
#define SEA_BANDS ((int)(sizeof(sea) / sizeof(sea[0])))
#define HAZE_ROWS 12
#define HAZE_LOW  RGB15(20, 25, 30)
#define HAZE_HIGH RGB15(15, 21, 29)

/* To the left, up and towards where the camera starts: (-6, 6, -7) / 11. */
static const int to_light[3] = { -35747, 35747, -41705 };
static const int origin[3] = { 0, 0, 0 };

/* Nothing on the island moves, so its points are worked out once. */
typedef struct Block {
    int count; /* of the points; 0 if there is only deep sea */
    unsigned char trees[BLOCK][BLOCK]; /* the first point, or 0 */
    int points[RENDER_MAX_POINTS][3];
} Block;

/* By ISLAND_SAND and so on, up to ISLAND_WATER. */
static void (*const makers[ISLAND_WATER])(Texture *) = {
    texture_sand, texture_grass, texture_woods, texture_rock
};

/* The grounds, then the tree. */
#define PICTURE_TREE ISLAND_GROUNDS
#define PICTURES     (ISLAND_GROUNDS + 1)

static Island island;
static Texture *pictures; /* PICTURES of them, or NULL: flat colours */
static int cards; /* the trees are cards, not solid */
static Block *blocks; /* BLOCKS rows of BLOCKS */
static int wave_points[WAVE_BATCH * 4][3];
static Camera camera;
static Ticks ticks;
static int rolling;
static int phase; /* of the waves */
static int was_dropped;

/* The top, then the foot, clockwise from above, or its middle for a card. n is
 * the first point. */
static void place_tree(int (*points)[3], int n, int row, int col)
{
    static const int around[4][2] = {
        { -1, 1 }, { 1, 1 }, { 1, -1 }, { -1, -1 }
    };
    int x = FIX(col * ISLAND_CELL - ISLAND_HALF) + FIX(ISLAND_CELL) / 2;
    int z = FIX(row * ISLAND_CELL - ISLAND_HALF) + FIX(ISLAND_CELL) / 2;
    int y = island_ground(&island, x, z);
    int i;

    points[n][0] = x;
    points[n][1] = y + TREE_TALL;
    points[n][2] = z;
    if (cards) {
        points[n + 1][0] = x;
        points[n + 1][1] = y;
        points[n + 1][2] = z;
        return;
    }
    for (i = 0; i < 4; i++) {
        n++;
        points[n][0] = x + around[i][0] * TREE_WIDE;
        points[n][1] = y;
        points[n][2] = z + around[i][1] * TREE_WIDE;
    }
}

static void make_block(Block *b, int first_row, int first_col)
{
    int tree_points = cards ? CARD_POINTS : TREE_POINTS;
    int shows = 0;
    int n = 0;
    int i;
    int j;

    for (i = 0; i < BLOCK_SIDE; i++)
        for (j = 0; j < BLOCK_SIDE; j++) {
            b->points[n][0] = FIX((first_col + j) * ISLAND_CELL
                                  - ISLAND_HALF);
            b->points[n][1] = island.height[first_row + i][first_col + j];
            b->points[n][2] = FIX((first_row + i) * ISLAND_CELL
                                  - ISLAND_HALF);
            n++;
        }
    for (i = 0; i < BLOCK; i++)
        for (j = 0; j < BLOCK; j++) {
            if (island.kind[first_row + i][first_col + j] != ISLAND_DEEP)
                shows = 1;
            b->trees[i][j] = 0;
            if (!island.tree[first_row + i][first_col + j])
                continue;
            if (n + tree_points > RENDER_MAX_POINTS) {
                /* Scenarios fail on a line that they don't expect. */
                kprintf(LOG "no room for a tree\n");
            } else {
                place_tree(b->points, n, first_row + i, first_col + j);
                b->trees[i][j] = (unsigned char)n;
                n += tree_points;
            }
        }
    b->count = shows ? n : 0;
}

static void make_blocks(void)
{
    int i;
    int j;

    for (i = 0; i < BLOCKS; i++)
        for (j = 0; j < BLOCKS; j++)
            make_block(&blocks[i * BLOCKS + j], i * BLOCK, j * BLOCK);
}

static s32 blocks_size(void)
{
    return (s32)(BLOCKS * BLOCKS * sizeof(Block));
}

static s32 pictures_size(void)
{
    return (s32)(PICTURES * sizeof(Texture));
}

/* A cell seen nearly edge-on is drawn plain, so give it the colour that its
 * picture has on average. */
static void make_pictures(void)
{
    unsigned int average[ISLAND_GROUNDS];
    int i;
    int j;

    for (i = 0; i < ISLAND_WATER; i++)
        makers[i](&pictures[i]);
    texture_waters(&pictures[ISLAND_WATER]);
    texture_tree(&pictures[PICTURE_TREE]);
    for (i = 0; i < ISLAND_GROUNDS; i++)
        average[i] = texture_average(&pictures[i], SEA_FAR);
    for (i = 0; i < ISLAND_CELLS; i++)
        for (j = 0; j < ISLAND_CELLS; j++)
            if (island.kind[i][j] != ISLAND_DEEP)
                island.colour[i][j] = (unsigned short)shade_colour(
                    average[island.ground[i][j]],
                    island.shade[i][j] * (FIX_ONE / 8));
}

static void island_close(void)
{
    if (pictures != NULL)
        FreeMem(pictures, pictures_size());
    if (blocks != NULL)
        FreeMem(blocks, blocks_size());
    pictures = NULL;
    blocks = NULL;
    render_close();
}

static Err open_island(int with_pictures)
{
    u32 now;
    Err err;

    err = render_open(MAX_CELS);
    if (err < 0)
        return err;
    blocks = (Block *)AllocMem(blocks_size(), MEMTYPE_ANY);
    if (with_pictures)
        pictures = (Texture *)AllocMem(pictures_size(), MEMTYPE_CEL);
    if (blocks == NULL || (with_pictures && pictures == NULL)) {
        island_close();
        return NOMEM;
    }
    island_make(&island, to_light);
    if (with_pictures)
        make_pictures();
    cards = pictures != NULL; /* the flat island has no picture for them */
    make_blocks();
    camera_init(&camera, REACH, CLEAR);
    camera.pos[1] = FIX(9);
    camera.pos[2] = -REACH;
    err = clock_read(&now); /* the island took a while */
    if (err < 0) {
        island_close();
        return err;
    }
    ticks_init(&ticks, (unsigned int)now);
    rolling = 1;
    phase = 0;
    was_dropped = 0;
    frame_time_open();
    return 0;
}

static void draw_rows(int top, int bottom, unsigned int rgb15)
{
    if (render_band(top, bottom))
        render_paint(rgb15);
}

/* The bands fill most of the screen, and as cels they took a third of the
 * frame. So pages of VRAM do what they can, and cels only the edges. */
static Err draw_band(int top, int bottom, unsigned int rgb15)
{
    int from;
    int to;
    Err err;

    if (top < 0)
        top = 0;
    if (bottom > SCREEN_H)
        bottom = SCREEN_H;
    if (top >= bottom)
        return 0;
    from = top;
    to = bottom;
    err = display_fill(&from, &to, rgb15);
    draw_rows(top, from, rgb15);
    draw_rows(to, bottom, rgb15);
    return err;
}

/* The camera never rolls, so the horizon, and any line on the sea that is
 * level with it, is a row of the screen. That makes the sea a few flat bands
 * that never overlap. */
static Err draw_sea(int axes[3][3])
{
    int row = sea_row(axes, camera.pos[1], 0);
    int next;
    int i;
    Err err;

    err = draw_band(row - 2 * HAZE_ROWS, row - HAZE_ROWS, HAZE_HIGH);
    if (err >= 0)
        err = draw_band(row - HAZE_ROWS, row, HAZE_LOW);
    for (i = 0; i < SEA_BANDS && err >= 0; i++) {
        next = i + 1 < SEA_BANDS
                   ? sea_row(axes, camera.pos[1], sea[i + 1].distance)
                   : SCREEN_H;
        err = draw_band(row, next, sea[i].rgb15);
        row = next;
    }
    return err;
}

static void draw_wave_batch(int count)
{
    unsigned char c[4];
    int i;

    if (count == 0)
        return;
    if (!render_points((const int (*)[3])wave_points, count * 4, origin, NULL))
        return;
    for (i = 0; i < count * 4; i += 4) {
        c[0] = (unsigned char)i;
        c[1] = (unsigned char)(i + 1);
        c[2] = (unsigned char)(i + 2);
        c[3] = (unsigned char)(i + 3);
        if (render_face(c))
            render_paint(WAVE_TINT);
    }
}

/* The largest whole number of gaps below v, 16.16. */
static int gap_below(int v)
{
    v >>= 16;
    return v >= 0 ? v / WAVE_GAP : -((WAVE_GAP - 1 - v) / WAVE_GAP);
}

/* Short light strips that grow, drift and shrink. They stand in fixed places,
 * so that the sea seems to pass below you. */
static void draw_waves(int axes[3][3])
{
    int first_x = gap_below(camera.pos[0] + axes[2][0] * WAVE_AHEAD)
                  - WAVES / 2 + 1;
    int first_z = gap_below(camera.pos[2] + axes[2][2] * WAVE_AHEAD)
                  - WAVES / 2 + 1;
    int (*p)[3];
    int count = 0;
    int row;
    int col;
    int i;
    int k;
    int s;
    int x;
    int z;
    int wide;

    for (row = first_z; row < first_z + WAVES; row++)
        for (col = first_x; col < first_x + WAVES; col++) {
            k = (row * 1237 + col * 2311) & ANGLE_MASK; /* any mix will do */
            s = angle_sin(phase + k);
            if (s < -FIX_ONE / 2)
                continue;
            x = FIX(col * WAVE_GAP + (k & 7));
            z = FIX(row * WAVE_GAP + (k >> 3 & 7)) + s;
            /* Before the work of placing it. */
            if (!wave_may_show(axes, camera.pos, x, z)
                || island_kind(&island, x, z) != ISLAND_DEEP)
                continue;
            wide = FIX_ONE + s;
            p = &wave_points[count * 4];
            for (i = 0; i < 4; i++)
                p[i][1] = 0;
            p[0][0] = p[3][0] = x - wide;
            p[1][0] = p[2][0] = x + wide;
            p[0][2] = p[1][2] = z + FIX_ONE / 4;
            p[2][2] = p[3][2] = z - FIX_ONE / 4;
            if (++count == WAVE_BATCH) {
                draw_wave_batch(count);
                count = 0;
            }
        }
    draw_wave_batch(count);
}

static void draw_tree(int n)
{
    unsigned char c[4];
    int i;

    if (cards) {
        render_card(n, n + 1, TREE_WIDE, &pictures[PICTURE_TREE], 8);
        return;
    }
    for (i = 0; i < 4; i++) {
        c[0] = (unsigned char)n;
        c[1] = (unsigned char)(n + 1 + i);
        c[2] = c[3] = (unsigned char)(n + 1 + (i + 1) % 4);
        if (render_face(c)) /* the far, right, near and left side */
            render_paint(i >= 2 ? TREE_LIT : TREE_DIM);
    }
}

static void draw_cell(int first, int row, int col)
{
    if (pictures == NULL)
        render_grid_cell(first, BLOCK_SIDE, island.colour[row][col]);
    else
        render_grid_picture(first, BLOCK_SIDE,
                            &pictures[island.ground[row][col]],
                            island.shade[row][col], island.colour[row][col]);
}

static void draw_block(int block_row, int block_col)
{
    int rows[BLOCK];
    int cols[BLOCK];
    const Block *b = &blocks[block_row * BLOCKS + block_col];
    int first_row = block_row * BLOCK;
    int first_col = block_col * BLOCK;
    int i;
    int j;
    int row;
    int col;

    if (!render_points((const int (*)[3])b->points, b->count, origin, NULL))
        return;
    strips_order(rows, BLOCK, b->points[0][2], FIX(ISLAND_CELL),
                 camera.pos[2]);
    strips_order(cols, BLOCK, b->points[0][0], FIX(ISLAND_CELL),
                 camera.pos[0]);
    for (i = 0; i < BLOCK; i++)
        for (j = 0; j < BLOCK; j++) {
            row = rows[i];
            col = cols[j];
            if (island.kind[first_row + row][first_col + col] == ISLAND_DEEP)
                continue;
            draw_cell(row * BLOCK_SIDE + col, first_row + row,
                      first_col + col);
            if (b->trees[row][col] != 0) /* it stands inside this cell */
                draw_tree(b->trees[row][col]);
        }
}

static void draw_island(void)
{
    int rows[BLOCKS];
    int cols[BLOCKS];
    int middle[3];
    int depth;
    int i;
    int j;

    strips_order(rows, BLOCKS, FIX(-ISLAND_HALF), FIX(BLOCK_SIZE),
                 camera.pos[2]);
    strips_order(cols, BLOCKS, FIX(-ISLAND_HALF), FIX(BLOCK_SIZE),
                 camera.pos[0]);
    middle[1] = FIX(ISLAND_TOP) / 2;
    for (i = 0; i < BLOCKS; i++) {
        middle[2] = FIX(rows[i] * BLOCK_SIZE - ISLAND_HALF + BLOCK_SIZE / 2);
        for (j = 0; j < BLOCKS; j++) {
            middle[0] = FIX(cols[j] * BLOCK_SIZE - ISLAND_HALF
                            + BLOCK_SIZE / 2);
            if (blocks[rows[i] * BLOCKS + cols[j]].count > 0
                && render_sees(middle, BLOCK_RADIUS, &depth))
                draw_block(rows[i], cols[j]);
        }
    }
}

/* All the pictures of water have the same palette. */
static void ripple(void)
{
    int i;

    texture_ripple(&pictures[ISLAND_WATER], phase);
    for (i = ISLAND_WATER + 1; i < ISLAND_GROUNDS; i++)
        memcpy(pictures[i].colours, pictures[ISLAND_WATER].colours,
               sizeof(pictures[i].colours));
}

static void read_pad(const Pad *pad, int steps)
{
    int low;

    camera_step(&camera, pad->held, steps);
    low = island_ground(&island, camera.pos[0], camera.pos[2]) + CLEAR;
    if (camera.pos[1] < low)
        camera.pos[1] = low;
    if ((pad->pressed & PAD_P) && (pad->held & PAD_C)) {
        camera.yaw = (camera.yaw + ANGLE_FULL / 16) & ANGLE_MASK;
        kprintf(LOG "yaw %d\n", camera.yaw);
    } else if (pad->pressed & PAD_P) {
        rolling = !rolling;
        kprintf(LOG "waves %d\n", rolling);
        kprintf(LOG "camera %d %d %d\n", camera.pos[0] >> 16,
                camera.pos[1] >> 16, camera.pos[2] >> 16);
    }
    if ((pad->pressed & PAD_X) && (pad->held & PAD_C) && pictures != NULL) {
        cards = !cards;
        make_blocks();
        kprintf(LOG "tree cards %d\n", cards);
    } else if (pad->pressed & PAD_X) {
        frame_time_toggle();
    }
    /* Stopped, the waves always lie the same, as scenarios need. */
    phase = rolling ? (phase + steps * WAVE_SPEED) & ANGLE_MASK : 0;
}

static Err island_frame(const Pad *pad)
{
    int axes[3][3];
    u32 now;
    Err err;
    int steps;
    int dropped;

    err = clock_read(&now);
    if (err < 0)
        return err;
    steps = ticks_step(&ticks, (unsigned int)now);
    read_pad(pad, steps);

    err = display_clear(SKY);
    if (err < 0)
        return err;
    rotate_axes(axes, camera.yaw, camera.pitch);
    render_begin(camera.pos, axes);
    err = draw_sea(axes);
    if (err < 0)
        return err;
    if (pictures != NULL)
        ripple();
    draw_waves(axes);
    draw_island();
    err = render_end(&dropped);
    if (err < 0)
        return err;
    if (dropped > 0 && !was_dropped) {
        was_dropped = 1;
        kprintf(LOG "no room for %d cels\n", dropped);
    }
    return frame_time_draw(now, steps);
}

static Err flat_open(void)
{
    return open_island(0);
}

static Err textured_open(void)
{
    return open_island(1);
}

const Experiment island_3d = {
    "3D island", flat_open, island_frame, island_close
};

const Experiment textured_island = {
    "Textured island", textured_open, island_frame, island_close
};
