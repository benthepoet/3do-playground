#include "core/fix.h"

int fix_mul(int a, int b)
{
    /* Split each into a signed high half and an unsigned low half, because
     * there is no 64-bit product. Unsigned sums wrap as they should. */
    int ah = a >> 16;
    int bh = b >> 16;
    unsigned int al = (unsigned int)a & 0xffff;
    unsigned int bl = (unsigned int)b & 0xffff;

    return (int)(((unsigned int)(ah * bh) << 16)
                 + (unsigned int)ah * bl
                 + al * (unsigned int)bh
                 + ((al * bl) >> 16));
}

int fix_unit_dot(const int a[3], const int b[3])
{
    /* 15 bits of fraction each, so a product is at most 2^30, and so is the
     * sum: the vectors are no longer than 1. */
    return ((a[0] >> 1) * (b[0] >> 1) + (a[1] >> 1) * (b[1] >> 1)
            + (a[2] >> 1) * (b[2] >> 1)) >> 14;
}

int fix_ratio(int num, int den)
{
    unsigned int n = (unsigned int)num;
    unsigned int d = (unsigned int)den;
    unsigned int q = 0;
    int i = 16;

    if (n >= d)
        return FIX_ONE;
    do {
        n <<= 1; /* n < d < 2^31, so this fits */
        q <<= 1;
        if (n >= d) {
            n -= d;
            q |= 1;
        }
    } while (--i);
    return (int)q;
}
