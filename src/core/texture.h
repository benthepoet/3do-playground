#ifndef CORE_TEXTURE_H
#define CORE_TEXTURE_H

/* Square pictures for faces, in 16 colours, made by the code below. Each
 * comes in three sizes, because a far face costs less, and shimmers less,
 * when its picture is about as small as it looks. */

#define TEXTURE_LEVELS 3 /* 32, 16 and 8 pixels a side */
#define TEXTURE_SIZE   32
#define TEXTURE_WORDS  (32 * 4 + 16 * 2 + 8 * 2 + 32 * 4)

/* After the three sizes comes the largest again, moved 4 pixels to the left.
 * A piece of a picture must start on a word, which is 8 pixels, so this is
 * where a piece that starts halfway along a word comes from. */
#define TEXTURE_MOVED  3

/* The cel engine reads this as it is, so it must be in memory for cels.
 * Pixels are 4 bits, the leftmost in a word's highest bits. */
typedef struct Texture {
    unsigned int words[TEXTURE_WORDS];
    unsigned short colours[16]; /* RGB15, never 0 */
    unsigned int average;       /* RGB15 */
} Texture;

/* Where the pixels of a size, or of TEXTURE_MOVED, start in words, and the
 * words in each row. A cel's row is never shorter than 2. */
int texture_start(int level);
int texture_stride(int level);

/* The colour number of a pixel. */
int texture_pixel(const Texture *t, int level, int x, int y);

void texture_brick(Texture *t);
void texture_paving(Texture *t);
void texture_crate(Texture *t);

#endif
