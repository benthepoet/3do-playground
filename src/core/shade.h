#ifndef CORE_SHADE_H
#define CORE_SHADE_H

/* A 15-bit colour, 0 to 31 each. The same as MakeRGB15, but an int. */
#define RGB15(r, g, b) ((unsigned int)((r) << 10 | (g) << 5 | (b)))

#define SHADE_AMBIENT 22938 /* 0.35, for faces turned away from the light */

/* The light that a face gets, SHADE_AMBIENT to 65536. Both are 16.16 unit
 * vectors; to_light points at the light. */
int shade_light(const int normal[3], const int to_light[3]);

/* Light in the steps that a cel's picture can be darkened by: 1 to 8, where
 * 8 leaves it as it is. */
int shade_eighths(int light);

/* An RGB15 times light. */
unsigned int shade_colour(unsigned int rgb15, int light);

#endif
