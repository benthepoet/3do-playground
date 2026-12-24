#ifndef CORE_WORLD_H
#define CORE_WORLD_H

/* A group of islands, for island_make. From the shore of each, the next is
 * near enough to show through the fog, or nearly. */

#define WORLD_CELLS 64

/* The ground at x and z in units, 16.16, with the sea bed below 0. */
int world_height(int x, int z);

#endif
