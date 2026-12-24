/* What points.s does, in C, to compare with in debug builds. */
#include "platform/points.h"

#ifdef DEBUG

#include "platform/log.h"

void points_check_place(const s32 *to, const int *from, int count,
                        const int by[3])
{
    int i;

    for (i = 0; i < count * 3; i++)
        if (to[i] != (s32)from[i] + by[i % 3]) {
            kprintf(LOG "points_place is wrong at %d\n", i);
            return;
        }
}

static int pixels(const s32 *from, int *to_x, int *to_y, int count,
                  unsigned char *outside)
{
    int shared = 0xFF;
    int i;
    int x;
    int y;
    int out;

    for (i = 0; i < count; i++, from += 3) {
        x = (int)(from[0] >> 16);
        y = (int)(from[1] >> 16);
        if (from[2] < VIEW_NEAR || x < -VIEW_GUARD_PIXELS
            || x > VIEW_GUARD_PIXELS || y < -VIEW_GUARD_PIXELS
            || y > VIEW_GUARD_PIXELS)
            break;
        x = SCREEN_W / 2 + x;
        y = SCREEN_H / 2 - y;
        to_x[i] = x;
        to_y[i] = y;
        out = x < 0 ? OUT_LEFT : x >= SCREEN_W ? OUT_RIGHT : 0;
        out |= y < 0 ? OUT_TOP : y >= SCREEN_H ? OUT_BOTTOM : 0;
        outside[i] = (unsigned char)out;
        shared &= out;
    }
    return i | shared << 8;
}

void points_check_pixels(int result, const s32 *from, const int *to_x,
                         const int *to_y, int count,
                         const unsigned char *outside)
{
    int x[POINTS_MOST];
    int y[POINTS_MOST];
    unsigned char out[POINTS_MOST];
    int n;
    int i;

    n = pixels(from, x, y, count, out);
    if (n != result) {
        kprintf(LOG "points_pixels gave %x, not %x\n", result, n);
        return;
    }
    for (i = 0; i < (n & 0xFF); i++)
        if (to_x[i] != x[i] || to_y[i] != y[i] || outside[i] != out[i]) {
            kprintf(LOG "points_pixels is wrong at %d\n", i);
            return;
        }
}

#endif
