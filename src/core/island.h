#ifndef CORE_ISLAND_H
#define CORE_ISLAND_H

/* An island as a square grid of heights around 0, 0, with the sea at height 0.
 * Row 0 is at the smallest z, and column 0 at the smallest x. */

#define ISLAND_CELLS 16 /* along each side */
#define ISLAND_SIDE  (ISLAND_CELLS + 1)
#define ISLAND_CELL  5  /* units */
#define ISLAND_HALF  (ISLAND_CELLS / 2 * ISLAND_CELL)
#define ISLAND_TOP   16 /* units: nothing is higher, trees included */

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
    int height[ISLAND_SIDE][ISLAND_SIDE]; /* 16.16, never below the sea */
    unsigned char kind[ISLAND_CELLS][ISLAND_CELLS];
    unsigned char tree[ISLAND_CELLS][ISLAND_CELLS]; /* 1 where one stands */
    unsigned char ground[ISLAND_CELLS][ISLAND_CELLS];
    unsigned char shade[ISLAND_CELLS][ISLAND_CELLS]; /* as shade_eighths */
    unsigned short colour[ISLAND_CELLS][ISLAND_CELLS]; /* RGB15, lit */
} Island;

/* The same island every time. to_light is a 16.16 unit vector. */
void island_make(Island *island, const int to_light[3]);

/* The height of the ground, or 0 at sea, at any x and z, 16.16. */
int island_ground(const Island *island, int x, int z);

/* ISLAND_DEEP outside the grid. */
int island_kind(const Island *island, int x, int z);

/* A ball around what there is to draw in a square of cells, each side cells
 * long, with tall above the ground wherever a tree stands. Sets its middle and
 * returns its radius, 16.16, or 0 if there is only deep sea. */
int island_ball(const Island *island, int row, int col, int cells, int tall,
                int middle[3]);

/* An order to draw count strips in, each size wide and the first starting at
 * lo: from both ends towards the one with the eye, or nearest to it. Rows
 * in this order, and columns in this order within each, never paint a cell
 * of a height map over one that hides it. */
void strips_order(int *order, int count, int lo, int size, int eye);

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
