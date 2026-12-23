#include "core/shade.h"

#include "core/fix.h"

int shade_light(const int normal[3], const int to_light[3])
{
    int d = fix_unit_dot(normal, to_light);

    if (d < 0)
        d = 0;
    if (d > FIX_ONE)
        d = FIX_ONE; /* rounding */
    return SHADE_AMBIENT + FIX_UNIT_MUL(d, FIX_ONE - SHADE_AMBIENT);
}

int shade_eighths(int light)
{
    int n = (light + FIX_ONE / 16) >> 13;

    return n < 1 ? 1 : n > 8 ? 8 : n;
}

unsigned int shade_colour(unsigned int rgb15, int light)
{
    unsigned int k = (unsigned int)light >> 8; /* 0 to 256 */
    unsigned int r = (rgb15 >> 10 & 31) * k >> 8;
    unsigned int g = (rgb15 >> 5 & 31) * k >> 8;
    unsigned int b = (rgb15 & 31) * k >> 8;

    return r << 10 | g << 5 | b;
}
