#ifndef CORE_SOLID_H
#define CORE_SOLID_H

/* Boxes that things bump into, with sides along the axes. 16.16. Two may
 * touch, but never overlap. */
typedef struct Solid {
    int lo[3];
    int hi[3];
} Solid;

#define SOLIDS_MAX 32 /* a bit each in a mask */

/* How far a body can go along one axis (0, 1, 2 for x, y, z), up to distance,
 * before it meets a solid. It covers the whole way, so nothing is too fast or
 * too thin. A body that only touches a solid's side can slide along it. Sets
 * the bit in *touched of each solid that stops it, and clears none. */
int solid_sweep(const Solid *solids, int count, const Solid *body, int axis,
                int distance, unsigned int *touched);

/* An order to draw count solids in, SOLIDS_MAX at most, so that none is painted over one that
 * hides it. order holds their numbers, and is rearranged. Three or more that
 * each hide part of the next, in a ring, have no such order: don't build
 * one. */
void solid_sort(const Solid *solids, int *order, int count,
                const int eye[3]);

#endif
