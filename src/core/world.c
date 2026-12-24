#include "core/world.h"

#include "core/fix.h"
#include "core/island.h"
#include "core/rotate.h"

typedef struct Hill {
    int x; /* its middle, in units */
    int z;
    int radius;
    int tall;
} Hill;

#define SEA_BED 3 /* units under the sea, between the islands */

/* A wide one for each island, whose shore is at about two thirds of the
 * radius, and mountains on top. A negative one is a bay. */
static const Hill hills[] = {
    { 0, -105, 40, 9 }, { 6, -100, 20, 7 },   /* where the camera starts */
    { 10, 0, 64, 10 }, { 27, 12, 28, 10 }, { -14, -8, 20, 4 },
    { 2, -36, 18, -8 },                       /* the largest, with a bay */
    { -92, -42, 42, 9 }, { -96, -38, 22, 9 },
    { -72, 48, 36, 9 }, { -70, 44, 14, 4 },
    { 0, 102, 46, 9 }, { -14, 104, 18, 5 }, { 14, 100, 20, 8 },
    { 86, 78, 40, 9 }, { 90, 84, 20, 8 },
    { 104, 2, 36, 9 },
    { 80, -88, 42, 9 }, { 72, -92, 16, 5 }, { 92, -84, 18, 9 },
    { -72, -116, 32, 8 },
    { -112, 108, 36, 9 }, { -114, 110, 16, 5 },
    { 44, -72, 20, 7 }, { -36, 72, 20, 7 }, { -132, 14, 22, 8 },
    { 50, 124, 20, 7 }
};

#define HILLS ((int)(sizeof(hills) / sizeof(hills[0])))

int world_height(int x, int z)
{
    int h = FIX(-SEA_BED);
    int i;

    for (i = 0; i < HILLS; i++)
        h += island_hill(x - hills[i].x, z - hills[i].z, hills[i].radius,
                         hills[i].tall);
    /* Uneven shores and slopes, but no land where there is no hill. */
    h += angle_sin(x * 110 + 500) + angle_sin(z * 130 + x * 40);
    return h;
}
