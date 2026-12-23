/* PC tests for src/core/texture.c. */
#include "check.h"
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
    CHECK_EQ(t.average != 0 && t.average < 32768, 1);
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

int main(void)
{
    static Texture t;

    check_texture(texture_brick);
    check_texture(texture_paving);
    check_texture(texture_crate);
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
