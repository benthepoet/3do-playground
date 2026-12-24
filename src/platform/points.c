/* What points.s does, in C, to compare with in debug builds. */
#include "platform/points.h"

#ifdef DEBUG

#include "string.h"

#include "platform/log.h"

#define MOST 64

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
    int x[MOST];
    int y[MOST];
    unsigned char out[MOST];
    int n;

    if (count > MOST)
        count = MOST;
    n = pixels(from, x, y, count, out);
    if (n != result || memcmp(x, to_x, (n & 0xFF) * sizeof(int)) != 0
        || memcmp(y, to_y, (n & 0xFF) * sizeof(int)) != 0
        || memcmp(out, outside, (size_t)(n & 0xFF)) != 0)
        kprintf(LOG "points_pixels is wrong: %x for %x\n", result, n);
}

#endif
