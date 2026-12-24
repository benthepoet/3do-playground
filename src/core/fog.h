#ifndef CORE_FOG_H
#define CORE_FOG_H

#include "core/fix.h"
#include "core/shade.h"

/* Things fade with distance into one colour, in steps, because each step needs
 * a palette of its own. The first step is clear and the last is all fog, so
 * the fade shows from 4 units after FOG_START to 4 before FOG_END. Nothing from
 * FOG_END on needs to be drawn. For fog that ends nearer than that, add the
 * difference to z. */
#define FOG_LEVELS 8
#define FOG_START  FIX(24)
#define FOG_END    FIX(56)
#define FOG_RGB15  RGB15(20, 25, 30)

/* 0 for clear, to FOG_LEVELS - 1 for nothing but fog. z is 16.16. */
int fog_level(int z);

/* An RGB15 faded that much. 0 is see-through in a palette, and stays 0. */
unsigned int fog_colour(unsigned int rgb15, int level);

/* The shade for a picture that has faded, from 1 to 8: see shade_eighths. The
 * fog isn't in the shade. */
int fog_shade(int shade, int level);

/* Where fog should end in the next picture, 16.16, if it ended at end in one
 * that took usec microseconds: a little nearer if that was nearly too long for
 * 30 pictures a second, down to FOG_NEAREST, and a little farther if there is
 * time to spare, up to wanted, where the player has it. */
#define FOG_NEAREST FIX(40)
int fog_adapt(int end, int wanted, unsigned int usec);

#endif
