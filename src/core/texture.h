#ifndef CORE_TEXTURE_H
#define CORE_TEXTURE_H

#include "core/fog.h"
#include "core/rotate.h"

/* Square pictures for faces, in 16 colours, made by the code below. Each
 * comes in three sizes, because a far face costs less, and shimmers less,
 * when its picture is about as small as it looks. */

#define TEXTURE_LEVELS 3 /* 32, 16 and 8 pixels a side */
#define TEXTURE_SIZE   32
#define TEXTURE_BITS   5 /* 1 << 5 is 32 */
#define TEXTURE_WORDS  (32 * 4 + 16 * 2 + 8 * 2 + 32 * 4)

/* After the three sizes comes the largest again, moved 4 pixels to the left.
 * A piece of a picture must start on a word, which is 8 pixels, so this is
 * where a piece that starts halfway along a word comes from. */
#define TEXTURE_MOVED  3

/* The cel engine reads this as it is, so it must be in memory for cels.
 * Pixels are 4 bits, the leftmost in a word's highest bits. */
typedef struct Texture {
    unsigned int words[TEXTURE_WORDS];
    unsigned short colours[16]; /* RGB15; 0 is see-through */
    /* For fog, by fog_level, in memory for cels too. Whoever turns fog on
     * points these at 16 colours each. */
    const unsigned short *faded[FOG_LEVELS];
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

/* Ground. Each picture runs on into itself at every edge, so that it can cover
 * a field of cells. The largest size is in blocks of 2 by 2, so that it looks
 * the same as the middle one: see render_grid_picture. That goes for water
 * too. */
void texture_grass(Texture *t);
void texture_woods(Texture *t); /* darker grass */
void texture_sand(Texture *t);
void texture_rock(Texture *t);

/* A fir tree, see-through around it, that fills the picture. */
void texture_tree(Texture *t);

/* Shallow water. Its colour numbers are heights that go round, so moving the
 * bright ones in the palette moves the ripples. Call texture_ripple for each
 * frame: the pixels stay as they are. phase is an angle, ANGLE_FULL to a
 * round.
 *
 * There is a picture for each set of corners where the open sea starts: add 1
 * for the top left, 2 for the top right, 4 for the bottom right and 8 for the
 * bottom left. Towards those it gets darker, and more and more of it is
 * see-through, colour number 0. Two that share an edge fit together if they
 * agree on its ends. */
#define TEXTURE_WATERS 16
void texture_waters(Texture waters[TEXTURE_WATERS]);
void texture_ripple(Texture *t, int phase);

/* The palettes that texture_ripple makes, and which one it makes for a phase.
 * TEXTURE_RIPPLE_PHASE gives the first phase for a number, so it rounds up. */
#define TEXTURE_RIPPLES 10
#define TEXTURE_RIPPLE(phase) \
    (((phase) & ANGLE_MASK) * TEXTURE_RIPPLES / ANGLE_FULL)
#define TEXTURE_RIPPLE_PHASE(ripple) \
    (((ripple) * ANGLE_FULL + TEXTURE_RIPPLES - 1) / TEXTURE_RIPPLES)

/* The average colour, RGB15, for a face drawn without the picture. behind is
 * the colour that shows where the picture is see-through. */
unsigned int texture_average(const Texture *t, unsigned int behind);

#endif
