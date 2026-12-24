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

/* How much the pixels of two columns, or two rows, differ. Colour numbers go
 * round for water, so take the shorter way for all. */
static int step_between(const Texture *t, int a, int b, int rows)
{
    int sum = 0;
    int d;
    int i;

    for (i = 0; i < TEXTURE_SIZE; i++) {
        d = rows ? texture_pixel(t, 0, i, a) - texture_pixel(t, 0, i, b)
                 : texture_pixel(t, 0, a, i) - texture_pixel(t, 0, b, i);
        d &= 15;
        sum += d > 8 ? 16 - d : d;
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

static void test_water(void)
{
    static Texture a;
    static Texture b;
    int differ = 0;
    int first;
    int now;
    int i;

    texture_water(&a);
    texture_water(&b);
    texture_ripple(&b, ANGLE_FULL / 2);
    for (i = 0; i < TEXTURE_WORDS; i++)
        CHECK_EQ(a.words[i] == b.words[i], 1);
    for (i = 0; i < 16; i++) {
        /* Half way round, the bright ones are the opposite ones. */
        CHECK_EQ(a.colours[i], b.colours[(i + 8) & 15]);
        differ += a.colours[i] != b.colours[i];
    }
    CHECK_EQ(differ > 0, 1);
    /* Blocks of 2 by 2, so the middle size is the same picture. */
    for (i = 0; i < 32 * 32; i++)
        CHECK_EQ(texture_pixel(&a, 0, i & 31, i >> 5),
                 texture_pixel(&a, 1, (i & 31) >> 1, i >> 6));
    /* The smaller sizes take single pixels of the largest. */
    for (i = 0; i < 16 * 16; i++)
        CHECK_EQ(texture_pixel(&a, 1, i & 15, i >> 4),
                 texture_pixel(&a, 0, (i & 15) * 2, (i >> 4) * 2));
    for (i = 0; i < 8 * 8; i++)
        CHECK_EQ(texture_pixel(&a, 2, i & 7, i >> 3),
                 texture_pixel(&a, 0, (i & 7) * 4, (i >> 3) * 4));
    /* Colour 0 is the brightest now, and 15 is as near to it as 1. */
    for (i = 1; i < 8; i++)
        CHECK_EQ(a.colours[i], a.colours[16 - i]);
    CHECK_EQ(a.colours[15] != a.colours[8], 1);
    /* It stays about as light all the time, even at the smallest size. */
    first = (int)texture_average(&a);
    for (i = 0; i < 16; i++) {
        texture_ripple(&b, i * (ANGLE_FULL / 16));
        now = (int)texture_average(&b);
        CHECK_NEAR(now >> 10, first >> 10, 2);
        CHECK_NEAR(now >> 5 & 31, first >> 5 & 31, 2);
        CHECK_NEAR(now & 31, first & 31, 2);
    }
    texture_ripple(&b, ANGLE_FULL); /* all the way round */
    for (i = 0; i < 16; i++)
        CHECK_EQ(a.colours[i], b.colours[i]);
}

static void test_average(void)
{
    static Texture t;
    int i;

    texture_grass(&t);
    for (i = 0; i < 16; i++)
        t.colours[i] = 10 << 10 | 20 << 5 | 30;
    CHECK_EQ(texture_average(&t), 10 << 10 | 20 << 5 | 30);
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
    check_ground(texture_water);
    test_water();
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
