#ifndef CORE_ISLAND_H
#define CORE_ISLAND_H

/* Land as a square grid of heights around 0, 0, with the sea at height 0. One
 * island, or many. Row 0 is at the smallest z, and column 0 at the smallest x.
 */

#define ISLAND_CELLS 16 /* along each side of the single island */
#define ISLAND_CELL  5  /* units */
#define ISLAND_TOP   16 /* units: nothing is higher */

#define ISLAND_DEEP    0 /* open sea: nothing to draw */
#define ISLAND_SHALLOW 1 /* the ring of sea around the land */
#define ISLAND_LAND    2

/* What lies on a cell that isn't deep sea. */
#define ISLAND_SAND    0
#define ISLAND_GRASS   1
#define ISLAND_WOODS   2
#define ISLAND_ROCK    3
#define ISLAND_WATER   4 /* plus the corners at the open sea: see below */
#define ISLAND_GROUNDS (ISLAND_WATER + 16)

/* A cell of water has these added for each corner that no land touches. The
 * top is at the larger z. The numbers are those of texture_waters. */
#define ISLAND_OPEN_TOP_LEFT     1
#define ISLAND_OPEN_TOP_RIGHT    2
#define ISLAND_OPEN_BOTTOM_RIGHT 4
#define ISLAND_OPEN_BOTTOM_LEFT  8

typedef struct Island {
    int cells; /* along each side; even, and at most 64 */
    int half;  /* the length of half a side, in units */
    int *height; /* 16.16, never below the sea; cells + 1 to a row */
    /* The rest have cells to a row. */
    unsigned short *colour; /* RGB15, lit */
    unsigned char *kind;
    unsigned char *tree; /* 1 where one stands */
    unsigned char *ground;
    unsigned char *shade; /* as shade_eighths */
} Island;

/* The memory that island_make fills. */
#define ISLAND_BYTES(cells) \
    (((cells) + 1) * ((cells) + 1) * 4 + (cells) * (cells) * 6)

/* The ground at x and z in units, 16.16, with the sea bed below 0. */
typedef int (*IslandShape)(int x, int z);

/* The single island. */
int island_height(int x, int z);

/* A smooth hill, for a shape: tall at its middle, and 0 from radius on, all in
 * units. x and z are from its middle. The result is 16.16. */
int island_hill(int x, int z, int radius, int tall);

/* The same land every time. The grid's edge is always sea. to_light is a 16.16
 * unit vector. */
void island_make(Island *island, int cells, int *memory, IslandShape shape,
                 const int to_light[3]);

/* The height of the ground, or 0 at sea, at any x and z, 16.16. */
int island_ground(const Island *island, int x, int z);

/* ISLAND_DEEP outside the grid. */
int island_kind(const Island *island, int x, int z);

/* The same land with half as many cells to a side, each twice as long, to draw
 * from far off. Such a cell has the look of the four that it covers, and to has
 * no trees: they stand where they did. to is only for its arrays: the calls
 * here that take a place are for cells of the usual size. */
void island_coarsen(Island *to, const Island *from, int *memory);

/* The coarse ground's height in the middle of a cell of the detailed grid. */
int island_coarse_ground(const Island *coarse, int row, int col);

/* The most that the coarse ground is above or below the detailed one, 16.16,
 * in a square of cells of the detailed grid. All three are even. */
int island_rough(const Island *island, int row, int col, int cells);

/* How far off, in units, a square of cells may be drawn coarse: from
 * COARSE_FROM, or farther where the ground would move by more than
 * COARSE_PIXELS on the screen, or where a shore would, by a whole cell. */
#define COARSE_FROM   28
#define COARSE_SHORE  40
#define COARSE_PIXELS 8
int island_coarse_from(const Island *island, int row, int col, int cells);

/* Coarse ground lacks every other point along an edge. So that a detailed
 * square of cells leaves no holes beside it, this puts such points of its own
 * halfway between their neighbours, on the edges that edges names, and back on
 * the ground on the others. points has those of the square's cells first, row
 * by row, 16.16. */
#define EDGE_ROW    1 /* the one with the smallest row */
#define EDGE_ROW_UP 2
#define EDGE_COL    4
#define EDGE_COL_UP 8
void island_bend(const Island *island, int row, int col, int cells, int edges,
                 int (*points)[3]);

/* A ball around what there is to draw in a square of cells, each side cells
 * long, with tall above the ground wherever a tree stands. Sets its middle and
 * returns its radius, 16.16, or 0 if there is only deep sea. coarse is the
 * same land coarsened, which the ball holds too, or NULL. */
int island_ball(const Island *island, const Island *coarse, int row, int col,
                int cells, int tall, int middle[3]);

/* An order to draw count strips in, each size wide and the first starting at
 * lo: from both ends towards the one with the eye, or nearest to it. Rows
 * in this order, and columns in this order within each, never paint a cell
 * of a height map over one that hides it. */
void strips_order(int *order, int count, int lo, int size, int eye);

/* Which of count strips, along the axis x (0) or z (2), can hold anything in
 * view that is less than far deep. Returns how many, and sets the first. lo
 * and size are as for strips_order, but in units. eye is the eye's place on
 * the axis, and far a depth, both 16.16. axes comes from rotate_axes. */
int strips_in_view(int axes[3][3], int axis, int eye, int far, int lo,
                   int size, int count, int *first);

/* The screen row at which a level sea lies distance away, straight ahead of
 * an eye that is height above it. 16.16. A distance of 0 means the horizon.
 * axes comes from rotate_axes. The row may be far above or below the screen,
 * so that what is drawn beside it leaves the screen with it. */
int sea_row(int axes[3][3], int height, int distance);

/* 0 if a wave centred on x and z, at sea level, can't be in view: it is too
 * far behind the eye or to the side. A wave reaches at most 2 units from its
 * centre. eye is above the sea. */
int wave_may_show(int axes[3][3], const int eye[3], int x, int z);

#endif
