/* PC tests for src/core/texture.c. */
#include "check_near.h"
#include "core/rotate.h"
#include "core/texture.h"

static void check_texture(void (*make)(Texture *))
{
    static Texture t;
    int seen = 0;
    int i;
    int x;
    int y;

    make(&t);
    /* A colour of 0 would be see-through. */
    for (i = 0; i < 16; i++) {
        CHECK_EQ(t.colours[i] != 0, 1);
        CHECK_EQ(t.colours[i] >> 15, 0);
    }
    for (y = 0; y < TEXTURE_SIZE; y++)
        for (x = 0; x < TEXTURE_SIZE; x++)
            seen |= 1 << texture_pixel(&t, 0, x, y);
    CHECK_EQ((seen & (seen - 1)) != 0, 1); /* more than one colour */
    for (y = 0; y < TEXTURE_SIZE; y++)
        for (x = 4; x < TEXTURE_SIZE; x++)
            CHECK_EQ(texture_pixel(&t, TEXTURE_MOVED, x - 4, y),
                     texture_pixel(&t, 0, x, y));
    /* An 8-pixel row has a second word that nothing shows. */
    for (y = 0; y < 8; y++)
        CHECK_EQ(t.words[texture_start(2) + y * 2 + 1], 0);
}

/* How much the pixels of two columns, or two rows, differ. */
static int step_between(const Texture *t, int a, int b, int rows)
{
    int sum = 0;
    int d;
    int i;

    for (i = 0; i < TEXTURE_SIZE; i++) {
        d = rows ? texture_pixel(t, 0, i, a) - texture_pixel(t, 0, i, b)
                 : texture_pixel(t, 0, a, i) - texture_pixel(t, 0, b, i);
        sum += d < 0 ? -d : d;
    }
    return sum;
}

/* Ground covers many cells, so the step from the last column or row to the
 * first is no greater than the greatest inside the picture. */
static void check_ground(void (*make)(Texture *))
{
    static Texture t;
    int most;
    int step;
    int rows;
    int i;

    check_texture(make);
    make(&t);
    /* Blocks of 2 by 2, so the middle size is the same picture. */
    for (i = 0; i < 32 * 32; i++)
        CHECK_EQ(texture_pixel(&t, 0, i & 31, i >> 5),
                 texture_pixel(&t, 1, (i & 31) >> 1, i >> 6));
    for (rows = 0; rows < 2; rows++) {
        most = 0;
        for (i = 1; i < TEXTURE_SIZE; i++) {
            step = step_between(&t, i - 1, i, rows);
            if (step > most)
                most = step;
        }
        CHECK_EQ(step_between(&t, TEXTURE_SIZE - 1, 0, rows) <= most, 1);
    }
}

/* A card has only its see-through part to give the tree its shape. */
static void test_tree(void)
{
    static Texture t;
    int level;
    int size;
    int x;
    int y;
    int seen;
    int above;

    texture_tree(&t);
    CHECK_EQ(t.colours[0], 0);
    for (x = 1; x < 16; x++)
        CHECK_EQ(t.colours[x] != 0, 1);
    for (level = 0; level < TEXTURE_LEVELS; level++) {
        size = TEXTURE_SIZE >> level;
        /* Clear at both sides of the top and of the trunk, and there from the
         * top to the ground, or it would float. */
        CHECK_EQ(texture_pixel(&t, level, 0, 0), 0);
        CHECK_EQ(texture_pixel(&t, level, size - 1, 0), 0);
        CHECK_EQ(texture_pixel(&t, level, 0, size - 1), 0);
        CHECK_EQ(texture_pixel(&t, level, size - 1, size - 1), 0);
        for (y = 0; y < size; y++)
            CHECK_EQ(texture_pixel(&t, level, size / 2, y) != 0, 1);
        /* Wider at the bottom half than at the top. */
        above = seen = 0;
        for (y = 0; y < size; y++)
            for (x = 0; x < size; x++)
                if (texture_pixel(&t, level, x, y) != 0) {
                    seen++;
                    above += y < size / 2;
                }
        CHECK_EQ(above * 2 < seen, 1);
        CHECK_EQ(seen * 3 > size * size, 1);
    }
}

static Texture waters[TEXTURE_WATERS];

static int clear_at(int open, int x, int y)
{
    return texture_pixel(&waters[open], 0, x, y) == 0;
}

static void test_water(void)
{
    const Texture *t;
    int gone[TEXTURE_WATERS];
    int open;
    int more;
    int x;
    int y;
    int i;

    texture_waters(waters);
    for (open = 0; open < TEXTURE_WATERS; open++) {
        t = &waters[open];
        CHECK_EQ(t->colours[0], 0);
        for (i = 1; i < 16; i++)
            CHECK_EQ(t->colours[i] != 0, 1);
        gone[open] = 0;
        for (y = 0; y < TEXTURE_SIZE; y++)
            for (x = 0; x < TEXTURE_SIZE; x++) {
                gone[open] += clear_at(open, x, y);
                /* Blocks of 2 by 2, so the middle size is the same. */
                CHECK_EQ(texture_pixel(t, 0, x, y),
                         texture_pixel(t, 1, x >> 1, y >> 1));
                CHECK_EQ(texture_pixel(t, 2, x >> 2, y >> 2),
                         texture_pixel(t, 0, x & ~3, y & ~3));
                if (x >= 4)
                    CHECK_EQ(texture_pixel(t, TEXTURE_MOVED, x - 4, y),
                             texture_pixel(t, 0, x, y));
            }
        /* An open corner has no water, and any other has. */
        CHECK_EQ(clear_at(open, 0, 0), open & 1);
        CHECK_EQ(clear_at(open, 31, 0), open >> 1 & 1);
        CHECK_EQ(clear_at(open, 31, 31), open >> 2 & 1);
        CHECK_EQ(clear_at(open, 0, 31), open >> 3 & 1);
    }
    CHECK_EQ(gone[0], 0);
    /* With one more open corner, no water comes back. */
    for (open = 0; open < TEXTURE_WATERS; open++)
        for (i = 0; i < 4; i++) {
            more = open | 1 << i;
            if (more == open)
                continue;
            CHECK_EQ(gone[more] > gone[open], 1);
            for (y = 0; y < TEXTURE_SIZE; y++)
                for (x = 0; x < TEXTURE_SIZE; x++)
                    if (clear_at(open, x, y))
                        CHECK_EQ(clear_at(more, x, y), 1);
        }
    /* Open along the top, it thins out all the way up. */
    for (i = 0, y = 0; y < TEXTURE_SIZE; y++)
        for (x = 0; x < TEXTURE_SIZE; x++)
            i += clear_at(3, x, y) ? (y < 16 ? 1 : -1) : 0;
    CHECK_EQ(i > 100, 1);
}

static int light_of(unsigned int c)
{
    return (int)((c >> 10 & 31) + (c >> 5 & 31) + (c & 31));
}

static void test_ripple(void)
{
    static Texture b;
    unsigned int first;
    unsigned int now;
    int phase;
    int differ;
    int i;

    b = waters[0];
    first = texture_average(&b, 0);
    for (phase = 0; phase < ANGLE_FULL; phase += ANGLE_FULL / 64) {
        texture_ripple(&b, phase);
        CHECK_EQ(b.colours[0], 0);
        /* No sharp step from one height to the next, the last one and the
         * first included, in the light ones and in the dark. */
        for (i = 0; i < 10; i++)
            CHECK_NEAR(light_of(b.colours[1 + i]),
                       light_of(b.colours[1 + (i + 1) % 10]), 5);
        for (i = 0; i < 5; i++)
            CHECK_NEAR(light_of(b.colours[11 + i]),
                       light_of(b.colours[11 + (i + 1) % 5]), 5);
        /* It stays about as light all the time. */
        now = texture_average(&b, 0);
        CHECK_NEAR((int)(now >> 10), (int)(first >> 10), 2);
        CHECK_NEAR((int)(now >> 5 & 31), (int)(first >> 5 & 31), 2);
        CHECK_NEAR((int)(now & 31), (int)(first & 31), 2);
    }
    texture_ripple(&b, ANGLE_FULL / 2);
    for (differ = 0, i = 0; i < 16; i++)
        differ += b.colours[i] != waters[0].colours[i];
    CHECK_EQ(differ > 0, 1);
    texture_ripple(&b, ANGLE_FULL); /* all the way round */
    for (i = 0; i < 16; i++)
        CHECK_EQ(b.colours[i], waters[0].colours[i]);
}

/* Fog keeps the palettes that texture_ripple makes, by TEXTURE_RIPPLE. */
static void test_ripple_numbers(void)
{
    static Texture a;
    static Texture b;
    int phase;
    int ripple;
    int differ;
    int i;

    a = b = waters[0];
    for (phase = 0; phase < ANGLE_FULL; phase++) {
        ripple = TEXTURE_RIPPLE(phase);
        CHECK_EQ(ripple >= 0 && ripple < TEXTURE_RIPPLES, 1);
        texture_ripple(&a, phase);
        texture_ripple(&b, TEXTURE_RIPPLE_PHASE(ripple));
        for (differ = 0, i = 0; i < 16; i++)
            differ += a.colours[i] != b.colours[i];
        CHECK_EQ(differ, 0);
    }
    for (ripple = 0; ripple < TEXTURE_RIPPLES; ripple++) {
        CHECK_EQ(TEXTURE_RIPPLE(TEXTURE_RIPPLE_PHASE(ripple)), ripple);
        texture_ripple(&a, TEXTURE_RIPPLE_PHASE(ripple));
        i = (ripple + 1) % TEXTURE_RIPPLES;
        texture_ripple(&b, TEXTURE_RIPPLE_PHASE(i));
        for (differ = 0, i = 0; i < 16; i++)
            differ += a.colours[i] != b.colours[i];
        CHECK_EQ(differ > 0, 1);
    }
}

static void test_average(void)
{
    static Texture t;
    int i;

    texture_grass(&t);
    for (i = 0; i < 16; i++)
        t.colours[i] = 10 << 10 | 20 << 5 | 30;
    CHECK_EQ(texture_average(&t, 0), 10 << 10 | 20 << 5 | 30);
    for (i = 0; i < 16; i++)
        t.colours[i] = 0;
    CHECK_EQ(texture_average(&t, 7 << 10 | 8 << 5 | 9), 7 << 10 | 8 << 5 | 9);
}

int main(void)
{
    static Texture t;

    check_texture(texture_brick);
    check_texture(texture_paving);
    check_texture(texture_crate);
    check_ground(texture_grass);
    check_ground(texture_woods);
    check_ground(texture_sand);
    check_ground(texture_rock);
    test_tree();
    test_water();
    test_ripple();
    test_ripple_numbers();
    test_average();
    CHECK_EQ(texture_start(TEXTURE_MOVED) + 32 * texture_stride(TEXTURE_MOVED),
             TEXTURE_WORDS);

    /* The leftmost pixel is in the highest bits. */
    texture_brick(&t);
    CHECK_EQ(texture_pixel(&t, 0, 0, 0), (int)(t.words[0] >> 28));
    CHECK_EQ(texture_pixel(&t, 0, 31, 1), (int)(t.words[7] & 15));
    CHECK_EQ(texture_pixel(&t, 0, 5, 7), 0); /* mortar */
    CHECK_EQ(texture_pixel(&t, 0, 15, 3), 0);
    CHECK_EQ(texture_pixel(&t, 0, 5, 3) != 0, 1);
    return check_done("test_texture");
}
