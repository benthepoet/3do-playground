/* Green islands in the sea, from a map of heights, and the same camera as the
 * other 3D experiments, which stays above the ground. It is three experiments:
 * one island in flat colours, the same with pictures on the ground, and an
 * overworld of many islands with pictures, which starts in fog.
 *
 * P: stop the waves, or start them; with C, turn the camera a sixteenth of a
 * circle. X: show or hide the time that a frame takes; with C, on the one
 * island with pictures, change the trees between cards and solid ones. P with L
 * and R, and with pictures: fog, or none, and in the overworld fog that ends
 * nearer or farther. The rest is in core/camera.h. */
#include "experiments/experiment.h"

#include "mem.h"
#include "operror.h"
#include "string.h"

#include "core/camera.h"
#include "core/fix.h"
#include "core/fog.h"
#include "core/island.h"
#include "core/rotate.h"
#include "core/screen.h"
#include "core/shade.h"
#include "core/texture.h"
#include "core/ticks.h"
#include "core/view.h"
#include "core/world.h"
#include "experiments/frame_time.h"
#include "platform/clock.h"
#include "platform/display.h"
#include "platform/log.h"
#include "platform/render3d.h"

#define MAX_CELS 384
#define SKY      RGB15(11, 18, 28)

#define EDGE  2      /* units that the camera can go past the grid */
#define CLEAR FIX(3) /* over the ground and the sea */

/* The grid is drawn in square blocks, whose points fit one render_points
 * together with those of a few trees. */
#define BLOCK        4 /* cells a side */
#define BLOCK_UNITS  (BLOCK * ISLAND_CELL)
#define BLOCK_SIDE   (BLOCK + 1)
#define BLOCK_POINTS (BLOCK_SIDE * BLOCK_SIDE)
#define TREE_POINTS  5
#define CARD_POINTS  2 /* a tree as a card */

/* A block far off in the overworld is COARSE cells a side, twice as long. That
 * starts at COARSE_FROM units, or farther where the ground is so uneven that
 * it would move by more than COARSE_PIXELS on the screen. */
#define COARSE        (BLOCK / 2)
#define COARSE_SIDE   (COARSE + 1)
#define COARSE_FROM   28
#define COARSE_SHORE  40 /* with a shore, whose line moves by a whole cell */
#define COARSE_PIXELS 8

#define TREE_TALL FIX(3)
#define TREE_WIDE (FIX_ONE * 5 / 4) /* half: inside its cell */
#define TREE_LIT  RGB15(4, 17, 5)
#define TREE_DIM  RGB15(2, 10, 4)

#define WAVE_GAP   10 /* units from one wave to the next */
#define WAVES      5  /* along each side of the square around the eye */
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

/* In fog, the sea fades about as the ground does, and there is more haze over
 * it, for the tops of hills to fade into. */
static const Band fog_sea[SEA_BANDS] = {
    { 0, FOG_RGB15 },
    { FOG_END, RGB15(18, 23, 29) },
    { FIX(48), RGB15(14, 20, 27) },
    { FIX(40), RGB15(10, 16, 24) },
    { FIX(32), RGB15(4, 11, 21) }
};

#define FOG_ROWS 30

/* To the left, up and towards where the camera starts: (-6, 6, -7) / 11. */
static const int to_light[3] = { -35747, 35747, -41705 };
static const int origin[3] = { 0, 0, 0 };

/* Only the blocks near the eye are drawn, and only those need points. A block
 * keeps them for as long as no other needs its place. */
#define NEAR       8 /* blocks a side that have a place; a power of 2 */
#define NEAR_PLACE(row, col) \
    (((row) & (NEAR - 1)) * NEAR + ((col) & (NEAR - 1)))

typedef struct Ball { /* around what there is to draw in a block */
    int middle[3];
    int radius; /* 0 if there is only deep sea */
    int coarse; /* the square of the distance, in units, that this is from */
} Ball;

typedef struct Block {
    int row; /* which one has this place; -1 for none */
    int col;
    int coarse;
    int bent;  /* the edges that meet a coarse block: EDGE_ bits */
    int count; /* of the points */
    unsigned char trees[BLOCK][BLOCK]; /* the first point, or 0 */
    int points[RENDER_MAX_POINTS][3];
} Block;

/* What draw_island does with a block, and its edges, by the smaller and the
 * larger row, then column. */
#define SKIP        0
#define DETAILED    1
#define FAR_OFF     2
#define EDGE_ROW    1
#define EDGE_ROW_UP 2
#define EDGE_COL    4
#define EDGE_COL_UP 8

/* By ISLAND_SAND and so on, up to ISLAND_WATER. */
static void (*const makers[ISLAND_WATER])(Texture *) = {
    texture_sand, texture_grass, texture_woods, texture_rock
};

/* The grounds, then the tree. */
#define PICTURE_TREE ISLAND_GROUNDS
#define PICTURES     (ISLAND_GROUNDS + 1)

/* Every palette in the fog, by fog_level. The water's change with its
 * ripples. */
typedef struct Faded {
    unsigned short ground[ISLAND_WATER][FOG_LEVELS][16];
    unsigned short tree[FOG_LEVELS][16];
    unsigned short water[TEXTURE_RIPPLES][FOG_LEVELS][16];
} Faded;

typedef struct World {
    int cells;
    IslandShape shape;
    int start_z; /* units; the camera starts at x = 0, and looks along z */
    int far;     /* 0, or blocks from here on aren't drawn, in fog or not */
    int fogs[4]; /* where it ends, for each press of the button; 0 is none */
} World;

static const World small_world = {
    ISLAND_CELLS, island_height, -42, 0, { 0, FOG_END, 0, FOG_END }
};
static const World large_world = {
    WORLD_CELLS, world_height, -150, FOG_END,
    { FIX(48), FOG_END, FIX(40), 0 }
};

static const World *world;
static Island island;
static Island coarse_island; /* only in the overworld */
static int *map; /* the memory of both */
static Ball *balls; /* one for each block, row by row */
static int block_rows; /* of the whole grid, and as many columns */
static Texture *pictures; /* PICTURES of them, or NULL: flat colours */
static Faded *faded; /* with pictures */
static int fog_choice; /* of world->fogs */
static int fog; /* where it ends, or 0 */
static int cards; /* the trees are cards, not solid */
static Block *blocks; /* NEAR rows of NEAR */
static int wave_points[WAVE_BATCH * 4][3];
static Camera camera;
static Ticks ticks;
static int rolling;
static int phase; /* of the waves */
static int was_dropped;

/* The top, then the foot, clockwise from above, or its middle for a card. n is
 * the first point, and y the ground. */
static void place_tree(int (*points)[3], int n, int row, int col, int y)
{
    static const int around[4][2] = {
        { -1, 1 }, { 1, 1 }, { 1, -1 }, { -1, -1 }
    };
    int x = FIX(col * ISLAND_CELL - island.half) + FIX(ISLAND_CELL) / 2;
    int z = FIX(row * ISLAND_CELL - island.half) + FIX(ISLAND_CELL) / 2;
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

static void set_point(int point[3], const Island *from, int row, int col,
                      int cell)
{
    point[0] = FIX(col * cell - from->half);
    point[1] = from->height[row * (from->cells + 1) + col];
    point[2] = FIX(row * cell - from->half);
}

/* The points of a coarse block, whose trees stand on its own ground. */
static void make_coarse_block(Block *b, int block_row, int block_col)
{
    int n = 0;
    int i;
    int j;
    int row;
    int col;

    for (i = 0; i < COARSE_SIDE; i++)
        for (j = 0; j < COARSE_SIDE; j++)
            set_point(b->points[n++], &coarse_island, block_row * COARSE + i,
                      block_col * COARSE + j, 2 * ISLAND_CELL);
    for (i = 0; i < BLOCK; i++)
        for (j = 0; j < BLOCK; j++) {
            row = block_row * BLOCK + i;
            col = block_col * BLOCK + j;
            b->trees[i][j] = 0;
            if (!island.tree[row * island.cells + col])
                continue;
            place_tree(b->points, n, row, col,
                       island_coarse_ground(&coarse_island, row, col));
            b->trees[i][j] = (unsigned char)n;
            n += CARD_POINTS;
        }
    b->count = n;
}

static void make_block(Block *b, int block_row, int block_col)
{
    int first_row = block_row * BLOCK;
    int first_col = block_col * BLOCK;
    int tree_points = cards ? CARD_POINTS : TREE_POINTS;
    int n = 0;
    int i;
    int j;
    int x;
    int z;

    for (i = 0; i < BLOCK_SIDE; i++)
        for (j = 0; j < BLOCK_SIDE; j++) {
            set_point(b->points[n], &island, first_row + i, first_col + j,
                      ISLAND_CELL);
            n++;
        }
    for (i = 0; i < BLOCK; i++)
        for (j = 0; j < BLOCK; j++) {
            b->trees[i][j] = 0;
            if (!island.tree[(first_row + i) * island.cells + first_col + j])
                continue;
            if (n + tree_points > RENDER_MAX_POINTS) {
                /* Scenarios fail on a line that they don't expect. */
                kprintf(LOG "no room for a tree\n");
            } else {
                x = b->points[i * BLOCK_SIDE + j][0] + FIX(ISLAND_CELL) / 2;
                z = b->points[i * BLOCK_SIDE + j][2] + FIX(ISLAND_CELL) / 2;
                place_tree(b->points, n, first_row + i, first_col + j,
                           island_ground(&island, x, z));
                b->trees[i][j] = (unsigned char)n;
                n += tree_points;
            }
        }
    b->count = n;
}

static Block *get_block(int block_row, int block_col, int coarse)
{
    Block *b = &blocks[NEAR_PLACE(block_row, block_col)];

    if (b->row == block_row && b->col == block_col && b->coarse == coarse)
        return b;
    if (coarse)
        make_coarse_block(b, block_row, block_col);
    else
        make_block(b, block_row, block_col);
    b->row = block_row;
    b->col = block_col;
    b->coarse = coarse;
    b->bent = 0;
    return b;
}

/* A coarse block has every other point of an edge. The ones between go halfway
 * for as long as such a block is on the other side, or there would be holes. */
static void bend_edges(Block *b, int edges)
{
    static const struct {
        int first; /* point */
        int step;
    } lines[4] = {
        { 0, 1 }, { BLOCK * BLOCK_SIDE, 1 }, { 0, BLOCK_SIDE },
        { BLOCK, BLOCK_SIDE }
    };
    int (*p)[3];
    int line;
    int step;
    int n;

    if (b->bent == edges)
        return;
    for (line = 0; line < 4; line++) {
        step = lines[line].step;
        for (n = 1; n < BLOCK; n += 2) {
            p = &b->points[lines[line].first + n * step];
            if (edges >> line & 1)
                p[0][1] = (p[-step][1] + p[step][1]) >> 1;
            else
                p[0][1] = island.height[(b->row * BLOCK
                                         + (line < 2 ? (line & 1) * BLOCK : n))
                                            * (island.cells + 1)
                                        + b->col * BLOCK
                                        + (line < 2 ? n : (line & 1) * BLOCK)];
        }
    }
    b->bent = edges;
}

static void forget_blocks(void)
{
    int i;

    for (i = 0; i < NEAR * NEAR; i++)
        blocks[i].row = -1;
}

static int has_shore(int row, int col)
{
    int i;

    for (i = 0; i < BLOCK * BLOCK; i++)
        if (island.kind[(row + i / BLOCK) * island.cells + col + i % BLOCK]
            == ISLAND_SHALLOW)
            return 1;
    return 0;
}

static void make_balls(void)
{
    Ball *b = balls;
    int away;
    int i;
    int j;

    for (i = 0; i < block_rows; i++)
        for (j = 0; j < block_rows; j++) {
            b->radius = island_ball(&island, i * BLOCK, j * BLOCK, BLOCK,
                                    TREE_TALL, b->middle);
            if (world->far) {
                away = (island_rough(&island, i * BLOCK, j * BLOCK, BLOCK)
                        >> 8) * VIEW_DIST / COARSE_PIXELS >> 8;
                if (away < COARSE_FROM)
                    away = COARSE_FROM;
                if (away < COARSE_SHORE && has_shore(i * BLOCK, j * BLOCK))
                    away = COARSE_SHORE;
                b->coarse = away * away;
            }
            b++;
        }
}

static s32 blocks_size(void)
{
    return NEAR * NEAR * (s32)sizeof(Block);
}

static s32 balls_size(void)
{
    s32 rows = block_rows;

    return rows * rows * (s32)sizeof(Ball);
}

static s32 map_size(void)
{
    s32 cells = world->cells;
    s32 size = ISLAND_BYTES(cells);

    if (world->far)
        size += ISLAND_BYTES(cells / 2);
    return size;
}

static s32 pictures_size(void)
{
    return (s32)(PICTURES * sizeof(Texture));
}

static void fade(unsigned short to[FOG_LEVELS][16], Texture *t)
{
    int level;
    int i;

    for (level = 0; level < FOG_LEVELS; level++) {
        for (i = 0; i < 16; i++)
            to[level][i] = (unsigned short)fog_colour(t->colours[i], level);
        t->faded[level] = to[level];
    }
}

static void make_faded(void)
{
    int i;

    for (i = 0; i < ISLAND_WATER; i++)
        fade(faded->ground[i], &pictures[i]);
    fade(faded->tree, &pictures[PICTURE_TREE]);
    for (i = 0; i < TEXTURE_RIPPLES; i++) {
        texture_ripple(&pictures[ISLAND_WATER], TEXTURE_RIPPLE_PHASE(i));
        fade(faded->water[i], &pictures[ISLAND_WATER]);
    }
}

/* A cell seen nearly edge-on is drawn plain, so give it the colour that its
 * picture has on average. */
static void average_colours(Island *of, const unsigned int *average)
{
    int i;

    for (i = 0; i < of->cells * of->cells; i++)
        if (of->kind[i] != ISLAND_DEEP)
            of->colour[i] = (unsigned short)shade_colour(
                average[of->ground[i]], of->shade[i] * (FIX_ONE / 8));
}

static void make_pictures(void)
{
    unsigned int average[ISLAND_GROUNDS];
    int i;

    for (i = 0; i < ISLAND_WATER; i++)
        makers[i](&pictures[i]);
    texture_waters(&pictures[ISLAND_WATER]);
    texture_tree(&pictures[PICTURE_TREE]);
    for (i = 0; i < ISLAND_GROUNDS; i++)
        average[i] = texture_average(&pictures[i], SEA_FAR);
    average_colours(&island, average);
    if (world->far)
        average_colours(&coarse_island, average);
}

static void island_close(void)
{
    if (faded != NULL)
        FreeMem(faded, (s32)sizeof(Faded));
    if (pictures != NULL)
        FreeMem(pictures, pictures_size());
    if (blocks != NULL)
        FreeMem(blocks, blocks_size());
    if (balls != NULL)
        FreeMem(balls, balls_size());
    if (map != NULL)
        FreeMem(map, map_size());
    faded = NULL;
    pictures = NULL;
    blocks = NULL;
    balls = NULL;
    map = NULL;
    render_close();
}

static Err open_island(const World *which, int with_pictures)
{
    u32 now;
    Err err;

    world = which;
    block_rows = world->cells / BLOCK;
    err = render_open(MAX_CELS);
    if (err < 0)
        return err;
    map = (int *)AllocMem(map_size(), MEMTYPE_ANY);
    balls = (Ball *)AllocMem(balls_size(), MEMTYPE_ANY);
    blocks = (Block *)AllocMem(blocks_size(), MEMTYPE_ANY);
    if (with_pictures) {
        pictures = (Texture *)AllocMem(pictures_size(), MEMTYPE_CEL);
        faded = (Faded *)AllocMem((s32)sizeof(Faded), MEMTYPE_CEL);
    }
    if (map == NULL || balls == NULL || blocks == NULL
        || (with_pictures && (pictures == NULL || faded == NULL))) {
        island_close();
        return NOMEM;
    }
    island_make(&island, world->cells, map, world->shape, to_light);
    if (world->far)
        island_coarsen(&coarse_island, &island,
                       map + ISLAND_BYTES(world->cells) / 4);
    if (with_pictures) {
        make_pictures();
        make_faded();
    }
    fog_choice = 0;
    fog = world->fogs[0];
    cards = pictures != NULL; /* the flat island has no picture for them */
    make_balls();
    forget_blocks();
    camera_init(&camera, FIX(island.half + EDGE), CLEAR);
    camera.pos[1] = FIX(9);
    camera.pos[2] = FIX(world->start_z);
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
    const Band *bands = fog ? fog_sea : sea;
    int nearer = fog ? FOG_END - fog : 0;
    int haze = fog ? FOG_ROWS : HAZE_ROWS;
    int row = sea_row(axes, camera.pos[1], 0);
    int next;
    int i;
    Err err;

    err = draw_band(row - 2 * haze, row - haze, HAZE_HIGH);
    if (err >= 0)
        err = draw_band(row - haze, row, HAZE_LOW);
    for (i = 0; i < SEA_BANDS && err >= 0; i++) {
        next = i + 1 < SEA_BANDS
                   ? sea_row(axes, camera.pos[1],
                             bands[i + 1].distance - nearer)
                   : SCREEN_H;
        err = draw_band(row, next, bands[i].rgb15);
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
            render_paint(render_faded(i, WAVE_TINT));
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
                  - WAVES / 2;
    int first_z = gap_below(camera.pos[2] + axes[2][2] * WAVE_AHEAD)
                  - WAVES / 2;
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
            render_paint(render_faded(n, i >= 2 ? TREE_LIT : TREE_DIM));
    }
}

static void draw_cell(int first, int cell)
{
    if (pictures == NULL)
        render_grid_cell(first, BLOCK_SIDE, island.colour[cell]);
    else
        render_grid_picture(first, BLOCK_SIDE, &pictures[island.ground[cell]],
                            island.shade[cell], island.colour[cell]);
}

/* The trees in the four small cells of a coarse one, whose first is at row and
 * col in the block, the farthest first. */
static void draw_coarse_trees(const Block *b, int row, int col, int row_first,
                              int col_first)
{
    int i;
    int n;

    for (i = 0; i < 4; i++) {
        n = b->trees[row + ((i >> 1) ^ row_first)][col + ((i & 1) ^ col_first)];
        if (n != 0)
            draw_tree(n);
    }
}

static void draw_coarse_block(int block_row, int block_col)
{
    int rows[COARSE];
    int cols[COARSE];
    const Block *b = get_block(block_row, block_col, 1);
    int first_cell = (block_row * coarse_island.cells + block_col) * COARSE;
    const int *corner;
    int cell;
    int i;
    int j;
    int first;

    if (!render_points((const int (*)[3])b->points, b->count, origin, NULL))
        return;
    strips_order(rows, COARSE, b->points[0][2], FIX(2 * ISLAND_CELL),
                 camera.pos[2]);
    strips_order(cols, COARSE, b->points[0][0], FIX(2 * ISLAND_CELL),
                 camera.pos[0]);
    for (i = 0; i < COARSE; i++)
        for (j = 0; j < COARSE; j++) {
            cell = first_cell + rows[i] * coarse_island.cells + cols[j];
            if (coarse_island.kind[cell] == ISLAND_DEEP)
                continue;
            first = rows[i] * COARSE_SIDE + cols[j];
            render_grid_picture(first, COARSE_SIDE,
                                &pictures[coarse_island.ground[cell]],
                                coarse_island.shade[cell],
                                coarse_island.colour[cell]);
            corner = b->points[first];
            draw_coarse_trees(b, rows[i] * 2, cols[j] * 2,
                              camera.pos[2] < corner[2] + FIX(ISLAND_CELL),
                              camera.pos[0] < corner[0] + FIX(ISLAND_CELL));
        }
}

static void draw_block(int block_row, int block_col, int edges)
{
    int rows[BLOCK];
    int cols[BLOCK];
    Block *b = get_block(block_row, block_col, 0);
    int first_cell = (block_row * island.cells + block_col) * BLOCK;
    int cell;
    int i;
    int j;
    int row;
    int col;

    bend_edges(b, edges);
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
            cell = first_cell + row * island.cells + col;
            if (island.kind[cell] == ISLAND_DEEP)
                continue;
            draw_cell(row * BLOCK_SIDE + col, cell);
            if (b->trees[row][col] != 0) /* it stands inside this cell */
                draw_tree(b->trees[row][col]);
        }
}

/* The blocks along x (0) or z (2) that may be drawn, NEAR of them at most.
 * Returns how many, and sets the first. */
static int near_blocks(int axes[3][3], int axis, int far, int *first)
{
    if (!world->far) { /* a small grid: all */
        *first = 0;
        return block_rows;
    }
    return strips_in_view(axes, axis, camera.pos[axis], far, -island.half,
                          BLOCK_UNITS, block_rows, first);
}

static int how_to_draw(const Ball *b, int far)
{
    int depth;
    int x;
    int z;

    if (b->radius == 0 || !render_sees(b->middle, b->radius, &depth)
        || (far && depth - b->radius >= far))
        return SKIP;
    if (!world->far)
        return DETAILED;
    /* By the distance, not the depth, or the ground would change as the camera
     * turns. */
    x = (b->middle[0] - camera.pos[0]) >> 16;
    z = (b->middle[2] - camera.pos[2]) >> 16;
    return x * x + z * z < b->coarse ? DETAILED : FAR_OFF;
}

static void draw_island(int axes[3][3])
{
    /* With a border, so that every block has neighbours. */
    unsigned char how[NEAR + 2][NEAR + 2];
    unsigned char *h;
    int rows[NEAR];
    int cols[NEAR];
    int first_row;
    int first_col;
    int far = fog ? fog : world->far;
    int row_count = near_blocks(axes, 2, far, &first_row);
    int col_count = near_blocks(axes, 0, far, &first_col);
    int edges;
    int i;
    int j;

    memset(how, SKIP, sizeof(how));
    for (i = 0; i < row_count; i++)
        for (j = 0; j < col_count; j++)
            how[i + 1][j + 1] = (unsigned char)how_to_draw(
                &balls[(first_row + i) * block_rows + first_col + j], far);
    strips_order(rows, row_count, FIX(first_row * BLOCK_UNITS - island.half),
                 FIX(BLOCK_UNITS), camera.pos[2]);
    strips_order(cols, col_count, FIX(first_col * BLOCK_UNITS - island.half),
                 FIX(BLOCK_UNITS), camera.pos[0]);
    for (i = 0; i < row_count; i++)
        for (j = 0; j < col_count; j++) {
            h = &how[rows[i] + 1][cols[j] + 1];
            if (*h == FAR_OFF) {
                draw_coarse_block(first_row + rows[i], first_col + cols[j]);
            } else if (*h == DETAILED) {
                edges = 0;
                if (h[-(NEAR + 2)] == FAR_OFF)
                    edges |= EDGE_ROW;
                if (h[NEAR + 2] == FAR_OFF)
                    edges |= EDGE_ROW_UP;
                if (h[-1] == FAR_OFF)
                    edges |= EDGE_COL;
                if (h[1] == FAR_OFF)
                    edges |= EDGE_COL_UP;
                draw_block(first_row + rows[i], first_col + cols[j], edges);
            }
        }
}

/* All the pictures of water have the same palette. */
static void ripple(void)
{
    int i;
    int level;

    if (fog) {
        for (i = ISLAND_WATER; i < ISLAND_GROUNDS; i++)
            for (level = 0; level < FOG_LEVELS; level++)
                pictures[i].faded[level] =
                    faded->water[TEXTURE_RIPPLE(phase)][level];
        return;
    }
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
    } else if ((pad->pressed & PAD_P) && (pad->held & PAD_L)
               && (pad->held & PAD_R) && pictures != NULL) {
        fog_choice = (fog_choice + 1) & 3;
        fog = world->fogs[fog_choice];
        kprintf(LOG "fog %d\n", fog >> 16);
    } else if (pad->pressed & PAD_P) {
        rolling = !rolling;
        kprintf(LOG "waves %d\n", rolling);
        kprintf(LOG "camera %d %d %d\n", camera.pos[0] >> 16,
                camera.pos[1] >> 16, camera.pos[2] >> 16);
    }
    if ((pad->pressed & PAD_X) && (pad->held & PAD_C) && pictures != NULL
        && !world->far) { /* its woods are too thick for solid ones */
        cards = !cards;
        forget_blocks();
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
    render_fog(fog);
    err = draw_sea(axes);
    if (err < 0)
        return err;
    if (pictures != NULL)
        ripple();
    draw_waves(axes);
    draw_island(axes);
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
    return open_island(&small_world, 0);
}

static Err textured_open(void)
{
    return open_island(&small_world, 1);
}

static Err overworld_open(void)
{
    return open_island(&large_world, 1);
}

const Experiment island_3d = {
    "3D island", flat_open, island_frame, island_close
};

const Experiment textured_island = {
    "Textured island", textured_open, island_frame, island_close
};

const Experiment overworld = {
    "Overworld", overworld_open, island_frame, island_close
};
