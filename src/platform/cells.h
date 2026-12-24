#ifndef PLATFORM_CELLS_H
#define PLATFORM_CELLS_H

#include "types.h"

/* A cell of a grid is drawn from this many pixels of its picture each way, as
 * a power of 2. */
#define CELL_BITS 4

/* Pixels that a cell with a picture reaches over its neighbours: more to the
 * right and down, where the engine leaves off a little early. */
#define CELL_MORE 2
#define CELL_LESS 1

/* On the screen, a cell about this thin is drawn plain. It is on the crest of
 * a hill, where part of a cell that bends may be turned away. The picture would
 * leave that part out, and what is behind the hill would show between it and
 * the next cell. */
#define CELL_THIN 4

/* cells.s has these numbers written out. */
#if CELL_BITS != 4 || CELL_MORE != 2 || CELL_LESS != 1 || CELL_THIN != 4
#error cells.s must change too
#endif

/* How to stretch a picture over a cell: a CCB's words from ccb_XPos to
 * ccb_HDDY. sx and sy are at the cell's first corner, in pixels, in rows of
 * side. Returns about the cell's length on the screen, from its diagonals, or 0
 * if it is thin or turned away, and then place is left alone. */
int cells_place(s32 place[8], const int *sx, const int *sy, int side);

/* In debug builds, log it if that differs from what the same in C gives. A
 * scenario fails on a line that it doesn't expect. */
#ifdef DEBUG
void cells_check_place(int result, const s32 place[8], const int *sx,
                       const int *sy, int side);
#endif

#endif
