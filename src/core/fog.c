#include "core/fog.h"

#define STEP_BITS 18 /* 4 units, which is the way to FOG_END in 8 steps */

int fog_level(int z)
{
    if (z < FOG_START)
        return 0;
    if (z >= FOG_END)
        return FOG_LEVELS - 1;
    return (z - FOG_START) >> STEP_BITS;
}

unsigned int fog_colour(unsigned int rgb15, int level)
{
    unsigned int out = 0;
    int shift;
    int from;
    int to;

    if (rgb15 == 0)
        return 0;
    for (shift = 0; shift < 15; shift += 5) {
        from = (int)(rgb15 >> shift & 31);
        to = (int)(FOG_RGB15 >> shift & 31);
        /* 37 / 256 is close to 1 / 7. */
        from += ((to - from) * level * 37 + 128) >> 8;
        out |= (unsigned int)from << shift;
    }
    return out;
}

int fog_shade(int shade, int level)
{
    if (level == 0)
        return shade;
    return 8 - ((8 - shade) * (FOG_LEVELS - 1 - level) >> 3);
}

/* It closes in 1 s at most, and opens in 4, so that neither shows much. Between
 * the two times nothing changes, or it would never rest. */
#define SLOW   31000 /* microseconds. A picture has 33,333 */
#define QUICK  27000
#define CLOSER (FIX_ONE / 2) /* a picture */
#define WIDER  (FIX_ONE / 8)

int fog_adapt(int end, int wanted, unsigned int usec)
{
    if (usec > SLOW)
        end -= CLOSER;
    else if (usec < QUICK)
        end += WIDER;
    if (end < FOG_NEAREST)
        end = FOG_NEAREST;
    return end > wanted ? wanted : end;
}
