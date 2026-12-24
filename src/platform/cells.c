/* What cells.s does, in C, to compare with in debug builds. */
#include "platform/cells.h"

#ifdef DEBUG

#include "platform/log.h"

static int size_of(int v)
{
    return v < 0 ? -v : v;
}

/* One direction of two opposite corners' move. */
static void reach(int way, int other, int *corner, int *opposite)
{
    if (size_of(way) * 2 < size_of(other))
        return;
    if (way > 0) {
        *corner += CELL_MORE;
        *opposite -= CELL_LESS;
    } else if (way < 0) {
        *corner -= CELL_LESS;
        *opposite += CELL_MORE;
    }
}

static int place_cell(s32 place[8], const int *sx, const int *sy, int side)
{
    int x[4];
    int y[4];
    int down_x; /* from corner 0 to 2, and from 1 to 3 */
    int down_y;
    int up_x;
    int up_y;
    int length;

    x[3] = sx[0];
    x[2] = sx[1];
    x[0] = sx[side];
    x[1] = sx[side + 1];
    y[3] = sy[0];
    y[2] = sy[1];
    y[0] = sy[side];
    y[1] = sy[side + 1];
    down_x = x[2] - x[0];
    down_y = y[2] - y[0];
    up_x = x[3] - x[1];
    up_y = y[3] - y[1];
    length = size_of(down_x);
    if (size_of(down_y) > length)
        length = size_of(down_y);
    if (size_of(up_x) > length)
        length = size_of(up_x);
    if (size_of(up_y) > length)
        length = size_of(up_y);
    if (down_x * up_y - up_x * down_y <= CELL_THIN * length)
        return 0;
    /* Move each corner out, at right angles to the diagonal between its two
     * neighbours. (Moving them all right and down, as view_widen does, moves
     * an edge that slopes that way along itself, and leaves holes.) A
     * diagonal that is nearly level or upright moves them one way only. */
    reach(down_y, down_x, &x[1], &x[3]);
    reach(-down_x, down_y, &y[1], &y[3]);
    reach(up_y, up_x, &x[2], &x[0]);
    reach(-up_x, up_y, &y[2], &y[0]);
    /* As place_cel in render3d.c. */
    place[0] = (s32)x[0] << 16;
    place[1] = (s32)y[0] << 16;
    place[2] = ((s32)x[1] - x[0]) << (20 - CELL_BITS);
    place[3] = ((s32)y[1] - y[0]) << (20 - CELL_BITS);
    place[4] = ((s32)x[3] - x[0]) << (16 - CELL_BITS);
    place[5] = ((s32)y[3] - y[0]) << (16 - CELL_BITS);
    place[6] = ((s32)x[2] - x[3] - x[1] + x[0]) << (20 - 2 * CELL_BITS);
    place[7] = ((s32)y[2] - y[3] - y[1] + y[0]) << (20 - 2 * CELL_BITS);
    return length;
}

void cells_check_place(int result, const s32 place[8], const int *sx,
                       const int *sy, int side)
{
    s32 want[8];
    int length = place_cell(want, sx, sy, side);
    int i;

    if (length != result) {
        kprintf(LOG "cells_place gave %d, not %d\n", result, length);
        return;
    }
    for (i = 0; i < 8 && length != 0; i++)
        if (place[i] != want[i]) {
            kprintf(LOG "cells_place is wrong at %d\n", i);
            return;
        }
}

#endif
