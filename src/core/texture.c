#include "core/texture.h"

#include "core/shade.h"

int texture_start(int level)
{
    static const int starts[TEXTURE_LEVELS + 1] = {
        0, 32 * 4, 32 * 4 + 16 * 2, 32 * 4 + 16 * 2 + 8 * 2
    };

    return starts[level];
}

int texture_stride(int level)
{
    return level == 0 || level == TEXTURE_MOVED ? 4 : 2;
}

int texture_pixel(const Texture *t, int level, int x, int y)
{
    unsigned int word = t->words[texture_start(level)
                                 + y * texture_stride(level) + (x >> 3)];

    return (int)(word >> (28 - 4 * (x & 7)) & 15);
}

static void put(Texture *t, int level, int x, int y, int colour)
{
    t->words[texture_start(level) + y * texture_stride(level) + (x >> 3)]
        |= (unsigned int)colour << (28 - 4 * (x & 7));
}

/* 0 to 3, the same every time, with no pattern that shows. */
static int speckle(int x, int y)
{
    unsigned int n = (unsigned int)(x * 73 + y * 179 + 41);

    n = n * n + (n >> 3) * 57;
    return (int)(n >> 7 & 3);
}

static int square(int n)
{
    return n * n;
}

static int nearest(const Texture *t, int r, int g, int b)
{
    int best = 0;
    int best_d = 32 * 32 * 3;
    int d;
    int i;

    for (i = 0; i < 16; i++) {
        d = square((t->colours[i] >> 10 & 31) - r)
            + square((t->colours[i] >> 5 & 31) - g)
            + square((t->colours[i] & 31) - b);
        if (d < best_d) {
            best_d = d;
            best = i;
        }
    }
    return best;
}

/* Sixteen steps from one colour to another. */
static void ramp(Texture *t, unsigned int from, unsigned int to)
{
    int c[3];
    int i;
    int k;
    int a;
    int b;

    for (i = 0; i < 16; i++) {
        for (k = 0; k < 3; k++) {
            a = (int)(from >> (k * 5) & 31);
            b = (int)(to >> (k * 5) & 31);
            /* Weighted by 17 / 256, which is close to 1 / 15. */
            c[k] = (a * 256 + (b - a) * i * 17 + 128) >> 8;
        }
        t->colours[i] = (unsigned short)RGB15(c[2], c[1], c[0]);
    }
}

static void start(Texture *t)
{
    int i;

    for (i = 0; i < TEXTURE_WORDS; i++)
        t->words[i] = 0;
}

/* The smaller sizes, the moved copy and the average, from the full size. */
static void finish(Texture *t)
{
    int level;
    int size;
    int x;
    int y;
    int i;
    int c;
    int r;
    int g;
    int b;

    for (level = 1; level < TEXTURE_LEVELS; level++) {
        size = TEXTURE_SIZE >> level;
        for (y = 0; y < size; y++)
            for (x = 0; x < size; x++) {
                r = g = b = 2; /* to round */
                for (i = 0; i < 4; i++) {
                    c = t->colours[texture_pixel(t, level - 1,
                                                 x * 2 + (i & 1),
                                                 y * 2 + (i >> 1))];
                    r += c >> 10 & 31;
                    g += c >> 5 & 31;
                    b += c & 31;
                }
                put(t, level, x, y, nearest(t, r >> 2, g >> 2, b >> 2));
            }
    }
    for (y = 0; y < TEXTURE_SIZE; y++)
        for (x = 4; x < TEXTURE_SIZE; x++)
            put(t, TEXTURE_MOVED, x - 4, y, texture_pixel(t, 0, x, y));
    r = g = b = 32;
    for (y = 0; y < 8; y++)
        for (x = 0; x < 8; x++) {
            c = t->colours[texture_pixel(t, 2, x, y)];
            r += c >> 10 & 31;
            g += c >> 5 & 31;
            b += c & 31;
        }
    t->average = RGB15(r >> 6, g >> 6, b >> 6);
}

/* Four courses, each 8 high, with every other one half a brick along. */
void texture_brick(Texture *t)
{
    int x;
    int y;
    int along;
    int c;

    start(t);
    ramp(t, RGB15(8, 4, 4), RGB15(27, 14, 10));
    t->colours[0] = RGB15(17, 16, 15); /* mortar */
    for (y = 0; y < TEXTURE_SIZE; y++)
        for (x = 0; x < TEXTURE_SIZE; x++) {
            along = (x + (y >> 3 & 1) * 8) & 31;
            if ((y & 7) == 7 || (along & 15) == 15)
                c = 0;
            else {
                c = 7 + speckle(along >> 4, y >> 3) + (speckle(x, y) >> 1);
                if ((y & 7) == 0)
                    c += 2;
                if ((y & 7) == 6)
                    c -= 3;
            }
            put(t, 0, x, y, c);
        }
    finish(t);
}

/* Four slabs, with half of each dark joint on either side, so that some of it
 * shows where a neighbour overlaps this tile. */
void texture_paving(Texture *t)
{
    int x;
    int y;
    int c;

    start(t);
    ramp(t, RGB15(6, 7, 8), RGB15(24, 24, 22));
    for (y = 0; y < TEXTURE_SIZE; y++)
        for (x = 0; x < TEXTURE_SIZE; x++) {
            if (((x + 1) & 15) < 2 || ((y + 1) & 15) < 2)
                c = 1;
            else {
                c = 7 + ((x >> 4 ^ y >> 4) & 1) * 3 + (speckle(x, y) >> 1);
                if ((x & 15) == 1 || (y & 15) == 1)
                    c += 2;
            }
            put(t, 0, x, y, c);
        }
    finish(t);
}

/* Upright planks in a frame, with one brace across. */
void texture_crate(Texture *t)
{
    int x;
    int y;
    int c;
    int edge;
    int brace;

    start(t);
    ramp(t, RGB15(6, 3, 1), RGB15(29, 21, 12));
    for (y = 0; y < TEXTURE_SIZE; y++)
        for (x = 0; x < TEXTURE_SIZE; x++) {
            edge = x < 31 - x ? x : 31 - x;
            if (y < edge)
                edge = y;
            if (31 - y < edge)
                edge = 31 - y;
            brace = x + y - 31;
            if (brace < 0)
                brace = -brace;
            if (edge == 0)
                c = 5;
            else if (edge < 4)
                c = 12 + (speckle(x, y) >> 1);
            else if (edge == 4)
                c = 2; /* the frame's shadow */
            else if (brace < 3)
                c = 11 + (speckle(x, y) >> 1);
            else if (brace == 3)
                c = 3;
            else if ((x & 7) == 0)
                c = 3;
            else
                c = 7 + (speckle(x >> 3, 5) >> 1) + (speckle(x, y >> 2) >> 1);
            put(t, 0, x, y, c);
        }
    finish(t);
}
