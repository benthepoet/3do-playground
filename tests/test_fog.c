/* PC tests for src/core/fog.c. */
#include "check.h"
#include "core/fog.h"

static void test_level(void)
{
    int last = 0;
    int seen = 0;
    int z;
    int level;

    CHECK_EQ(fog_level(FIX(-50)), 0);
    CHECK_EQ(fog_level(FOG_START - 1), 0);
    CHECK_EQ(fog_level(FOG_END - 1), FOG_LEVELS - 1);
    CHECK_EQ(fog_level(FIX(200)), FOG_LEVELS - 1);
    for (z = 0; z < FIX(80); z += FIX_ONE / 4) {
        level = fog_level(z);
        CHECK_EQ(level == last || level == last + 1, 1);
        last = level;
        seen |= 1 << level;
    }
    CHECK_EQ(seen, (1 << FOG_LEVELS) - 1);
}

static void test_colour(void)
{
    unsigned int c;
    unsigned int out;
    int level;
    int shift;
    int from;
    int to;
    int last;
    int now;

    for (c = 1; c < 32768; c += 97) {
        CHECK_EQ(fog_colour(c, 0), c);
        CHECK_EQ(fog_colour(c, FOG_LEVELS - 1), FOG_RGB15);
        for (shift = 0; shift < 15; shift += 5) {
            last = from = (int)(c >> shift & 31);
            to = (int)(FOG_RGB15 >> shift & 31);
            for (level = 1; level < FOG_LEVELS; level++) {
                out = fog_colour(c, level);
                CHECK_EQ(out != 0 && out < 32768, 1);
                now = (int)(out >> shift & 31);
                /* Always nearer, never past it. */
                CHECK_EQ(from <= to ? now >= last && now <= to
                                    : now <= last && now >= to, 1);
                last = now;
            }
        }
    }
    for (level = 0; level < FOG_LEVELS; level++)
        CHECK_EQ(fog_colour(0, level), 0); /* still see-through */
}

static void test_shade(void)
{
    int shade;
    int level;

    for (shade = 1; shade <= 8; shade++) {
        CHECK_EQ(fog_shade(shade, 0), shade);
        CHECK_EQ(fog_shade(shade, FOG_LEVELS - 1), 8);
        for (level = 1; level < FOG_LEVELS; level++) {
            CHECK_EQ(fog_shade(shade, level) >= fog_shade(shade, level - 1), 1);
            CHECK_EQ(fog_shade(shade, level) <= 8, 1);
        }
    }
}

int main(void)
{
    test_level();
    test_colour();
    test_shade();
    return check_done("test_fog");
}
