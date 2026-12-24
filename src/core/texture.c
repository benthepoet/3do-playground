#include "core/texture.h"

#include "core/rotate.h"
#include "core/shade.h"

#include "string.h"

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
    unsigned int *word = &t->words[texture_start(level)
                                   + y * texture_stride(level) + (x >> 3)];
    int shift = 28 - 4 * (x & 7);

    *word = (*word & ~(15u << shift)) | (unsigned int)colour << shift;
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
        if (t->colours[i] == 0)
            continue;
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
    for (i = 0; i < FOG_LEVELS; i++)
        t->faded[i] = t->colours;
}

/* The smaller sizes and the moved copy, from the full size. A pixel is
 * see-through if more than half of what it covers is. */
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
    int seen;

    for (level = 1; level < TEXTURE_LEVELS; level++) {
        size = TEXTURE_SIZE >> level;
        for (y = 0; y < size; y++)
            for (x = 0; x < size; x++) {
                r = g = b = 0;
                seen = 0;
                for (i = 0; i < 4; i++) {
                    c = t->colours[texture_pixel(t, level - 1,
                                                 x * 2 + (i & 1),
                                                 y * 2 + (i >> 1))];
                    seen += c != 0;
                    r += c >> 10 & 31;
                    g += c >> 5 & 31;
                    b += c & 31;
                }
                if (seen < 2)
                    put(t, level, x, y, 0);
                else
                    put(t, level, x, y,
                        nearest(t, (r + seen / 2) / seen,
                                (g + seen / 2) / seen,
                                (b + seen / 2) / seen));
            }
    }
    for (y = 0; y < TEXTURE_SIZE; y++)
        for (x = 4; x < TEXTURE_SIZE; x++)
            put(t, TEXTURE_MOVED, x - 4, y, texture_pixel(t, 0, x, y));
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

/* 0 to 255, at the corners of squares, the same at both ends of the picture.
 * The squares' side is 1 << bits: these run so often that divisions took most
 * of the time to make a picture. */
static int lattice(int x, int y, int bits, int seed)
{
    int across = (x & (TEXTURE_SIZE - 1)) >> bits;
    int down = (y & (TEXTURE_SIZE - 1)) >> bits;
    unsigned int n = (unsigned int)(across * 89 + down * 157 + seed * 61 + 23);

    n = n * n + (n >> 3) * 419;
    return (int)(n >> 6 & 255);
}

/* The same, smoothly in between. */
static int noise(int x, int y, int bits, int seed)
{
    int step = 1 << bits;
    int u = x & (step - 1);
    int v = y & (step - 1);
    int top = lattice(x, y, bits, seed) * (step - u)
              + lattice(x + step, y, bits, seed) * u;
    int bottom = lattice(x, y + step, bits, seed) * (step - u)
                 + lattice(x + step, y + step, bits, seed) * u;

    return (top * (step - v) + bottom * v) >> (2 * bits);
}

static int limit(int c)
{
    return c < 0 ? 0 : c > 15 ? 15 : c;
}

/* Make the largest size, and its moved copy, out of blocks of 2 by 2, each a
 * pixel of the middle size. Then a cell can always be drawn from the middle
 * one, with a quarter of the pixels to read, and looks the same. */
static void coarsen(Texture *t)
{
    int x;
    int y;
    int c;

    for (y = 0; y < TEXTURE_SIZE; y++)
        for (x = 0; x < TEXTURE_SIZE; x++) {
            c = texture_pixel(t, 1, x >> 1, y >> 1);
            put(t, 0, x, y, c);
            if (x >= 4)
                put(t, TEXTURE_MOVED, x - 4, y, c);
        }
}

/* Patches, with short upright blades. */
static void grass(Texture *t, unsigned int dark, unsigned int light)
{
    int x;
    int y;
    int c;

    start(t);
    ramp(t, dark, light);
    for (y = 0; y < TEXTURE_SIZE; y++)
        for (x = 0; x < TEXTURE_SIZE; x++) {
            c = 3 + (noise(x, y, 3, 1) * 2 + noise(x, y, 2, 2)) / 128;
            c += speckle(x, y >> 1);
            if (lattice(x, y >> 1, 0, 3) > 225)
                c += 3;
            put(t, 0, x, y, limit(c));
        }
    finish(t);
    coarsen(t);
}

void texture_grass(Texture *t)
{
    grass(t, RGB15(5, 15, 3), RGB15(18, 31, 11));
}

void texture_woods(Texture *t)
{
    grass(t, RGB15(3, 12, 3), RGB15(15, 28, 10));
}

/* Low ridges, as the wind leaves them. */
void texture_sand(Texture *t)
{
    int x;
    int y;
    int c;

    start(t);
    ramp(t, RGB15(21, 17, 9), RGB15(31, 29, 20));
    for (y = 0; y < TEXTURE_SIZE; y++)
        for (x = 0; x < TEXTURE_SIZE; x++) {
            c = angle_sin(y * (ANGLE_FULL / 8) + noise(x, y, 4, 4) * 24);
            c = 6 + (c * 3 >> 16) + speckle(x, y);
            put(t, 0, x, y, limit(c));
        }
    finish(t);
    coarsen(t);
}

/* Lumps, with dark cracks between them. */
void texture_rock(Texture *t)
{
    int x;
    int y;
    int c;
    int crack;

    start(t);
    ramp(t, RGB15(6, 6, 6), RGB15(28, 27, 25));
    for (y = 0; y < TEXTURE_SIZE; y++)
        for (x = 0; x < TEXTURE_SIZE; x++) {
            crack = noise(x, y, 3, 5) - 128;
            if (crack < 0)
                crack = -crack;
            c = 4 + noise(x, y, 2, 6) / 32 + (speckle(x, y) >> 1);
            if (crack < 12)
                c -= 4;
            put(t, 0, x, y, limit(c));
        }
    finish(t);
    coarsen(t);
}

/* Three skirts of branches, one over the next, on a short trunk. */
void texture_tree(Texture *t)
{
    static const int first[4] = { 0, 9, 18, 28 }; /* row of each, and the end */
    int skirt = 0;
    int x;
    int y;
    int c;
    int side; /* from the middle, in half pixels */
    int wide;
    int down;

    start(t);
    ramp(t, RGB15(1, 6, 3), RGB15(8, 22, 7));
    t->colours[0] = 0;
    t->colours[15] = RGB15(9, 6, 3); /* the trunk */
    for (y = 0; y < TEXTURE_SIZE; y++) {
        if (skirt < 3 && y == first[skirt + 1])
            skirt++;
        down = y - first[skirt];
        for (x = 0; x < TEXTURE_SIZE; x++) {
            side = x * 2 - (TEXTURE_SIZE - 1);
            wide = skirt == 3 ? 3 : 2 + skirt * 7 + down * 2 - (y & 1) * 2;
            if (side > wide || side < -wide)
                continue; /* see-through */
            if (skirt == 3)
                c = 15;
            else
                /* Dark under the skirt above, and light on the left. */
                c = limit(3 + down * 2 / 3 + speckle(x, y)
                          + (side < 0 ? 3 : 0) - (down == 0 ? 2 : 0));
            if (c == 0 || (c == 15 && skirt < 3))
                c = c == 0 ? 1 : 14;
            put(t, 0, x, y, c);
        }
    }
    finish(t);
}

/* The colour numbers of water: 0 is see-through, then the light heights, then
 * the dark ones, each of which is two light ones. */
#define LIGHT TEXTURE_RIPPLES
#define DARK  (LIGHT / 2)

/* Colour a block of 2 by 2, at x and y in the middle size, in every size and
 * the moved copy. */
static void put_block(Texture *t, int x, int y, int colour)
{
    int i;

    for (i = 0; i < 4; i++) {
        put(t, 0, x * 2 + (i & 1), y * 2 + (i >> 1), colour);
        if (x >= 2)
            put(t, TEXTURE_MOVED, x * 2 - 4 + (i & 1), y * 2 + (i >> 1),
                colour);
    }
    put(t, 1, x, y, colour);
    if (!((x | y) & 1))
        put(t, 2, x >> 1, y >> 1, colour);
}

/* All at once, because the noise takes the 3DO long to work out.
 *
 * In blocks of 2 by 2, or its smooth curves look finer than the other
 * grounds, which are all grain. */
void texture_waters(Texture waters[TEXTURE_WATERS])
{
    int near_corner[4]; /* 256 together */
    int x;
    int y;
    int i;
    int c;
    int k;
    int open;
    int most;
    int dark;

    start(waters);
    texture_ripple(waters, 0); /* finish needs some colours */
    for (y = 0; y < TEXTURE_SIZE; y += 2)
        for (x = 0; x < TEXTURE_SIZE; x += 2) {
            c = noise(x, y, 3, 7) / 8 + speckle(x >> 1, y >> 1) * 2;
            for (i = 0; i < 4; i++)
                put(waters, 0, x + (i & 1), y + (i >> 1), 1 + c % LIGHT);
        }
    finish(waters);
    /* The average of two heights that go round means nothing, so the smaller
     * sizes take single pixels instead. */
    for (i = 1; i < TEXTURE_LEVELS; i++)
        for (y = 0; y < TEXTURE_SIZE >> i; y++)
            for (x = 0; x < TEXTURE_SIZE >> i; x++)
                put(waters, i, x, y, texture_pixel(waters, 0, x << i, y << i));

    for (i = 1; i < TEXTURE_WATERS; i++)
        memcpy(&waters[i], waters, sizeof(Texture));
    for (y = 0; y < 16; y++)
        for (x = 0; x < 16; x++) {
            near_corner[0] = (16 - x) * (16 - y);
            near_corner[1] = x * (16 - y);
            near_corner[2] = x * y;
            near_corner[3] = (16 - x) * y;
            /* A block is there up to this openness, 40 to 230: patches, with
             * ragged edges. */
            most = 40 + (noise(x * 2, y * 2, 3, 8)
                         + lattice(x * 2, y * 2, 1, 9) * 2) / 4;
            dark = 1 + LIGHT + (texture_pixel(waters, 1, x, y) - 1) / 2;
            for (i = 1; i < TEXTURE_WATERS; i++) {
                open = 0;
                for (k = 0; k < 4; k++)
                    if (i >> k & 1)
                        open += near_corner[k];
                if (open > most)
                    put_block(&waters[i], x, y, 0);
                else if (open * 3 > most * 2)
                    put_block(&waters[i], x, y, dark);
            }
        }
}

void texture_ripple(Texture *t, int phase)
{
    /* From the brightest to the darkest, half way round, with no sharp step,
     * so that no lines show. The dark ones lie between the others and the open
     * sea as it is at about 40 units, so that they leave no rim there. */
    static const unsigned short light[LIGHT / 2 + 1] = {
        RGB15(11, 24, 28), RGB15(10, 23, 27), RGB15(9, 21, 27),
        RGB15(8, 20, 26), RGB15(7, 19, 26), RGB15(7, 18, 25)
    };
    static const unsigned short dark[DARK / 2 + 1] = {
        RGB15(8, 18, 26), RGB15(7, 17, 25), RGB15(6, 16, 25)
    };
    int turn = TEXTURE_RIPPLE(phase);
    int away;
    int i;

    t->colours[0] = 0;
    for (i = 0; i < LIGHT; i++) {
        away = i < turn ? turn - i : i - turn;
        t->colours[1 + i] = light[away > LIGHT / 2 ? LIGHT - away : away];
    }
    turn >>= 1;
    for (i = 0; i < DARK; i++) {
        away = i < turn ? turn - i : i - turn;
        t->colours[1 + LIGHT + i] = dark[away > DARK / 2 ? DARK - away : away];
    }
}

unsigned int texture_average(const Texture *t, unsigned int behind)
{
    unsigned int r = 32;
    unsigned int g = 32;
    unsigned int b = 32;
    unsigned int c;
    int i;

    for (i = 0; i < 64; i++) { /* the smallest size */
        c = t->colours[texture_pixel(t, TEXTURE_LEVELS - 1, i & 7, i >> 3)];
        if (c == 0)
            c = behind;
        r += c >> 10 & 31;
        g += c >> 5 & 31;
        b += c & 31;
    }
    return RGB15(r >> 6, g >> 6, b >> 6);
}
