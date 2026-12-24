#include "core/solid.h"

int solid_sweep(const Solid *solids, int count, const Solid *body, int axis,
                int distance, unsigned int *touched)
{
    int j = axis == 0 ? 1 : 0; /* the other two axes */
    int k = axis == 2 ? 1 : 2;
    int best = distance;
    unsigned int by = 0;
    const Solid *s = solids;
    int gap;
    int i;

    if (distance == 0)
        return 0;
    for (i = 0; i < count; i++, s++) {
        if (s->lo[j] >= body->hi[j] || s->hi[j] <= body->lo[j]
            || s->lo[k] >= body->hi[k] || s->hi[k] <= body->lo[k])
            continue;
        if (distance > 0) {
            gap = s->lo[axis] - body->hi[axis];
            if (gap < 0 || gap >= distance || gap > best)
                continue;
        } else {
            gap = s->hi[axis] - body->lo[axis];
            if (gap > 0 || gap <= distance || gap < best)
                continue;
        }
        if (gap != best)
            by = 0; /* nearer than those before */
        best = gap;
        by |= 1u << i;
    }
    *touched |= by;
    return best;
}

/* A bit for each solid that a may hide part of. It can't hide one that lies
 * beyond a side of it that the eye is beyond too. */
static unsigned int hidden_by(const Solid *solids, const Solid *a,
                              const int *order, int count, const int eye[3])
{
    unsigned int all = 0;
    unsigned int bit;
    int side;
    int i;
    int k;

    for (k = 0; k < 3; k++) {
        if (a->hi[k] <= eye[k]) {
            side = a->hi[k];
            for (i = 0, bit = 1; i < count; i++, bit <<= 1)
                if (solids[order[i]].lo[k] >= side)
                    all |= bit;
        } else if (a->lo[k] >= eye[k]) {
            side = a->lo[k];
            for (i = 0, bit = 1; i < count; i++, bit <<= 1)
                if (solids[order[i]].hi[k] <= side)
                    all |= bit;
        }
    }
    return ~all;
}

void solid_sort(const Solid *solids, int *order, int count,
                const int eye[3])
{
    /* Every pair is compared once, and the rest is done with bits. Comparing
     * again for each place took up to 5.9 ms for 15 solids, in Opera, and
     * this takes 2.8. */
    unsigned int hidden[SOLIDS_MAX];
    int from[SOLIDS_MAX];
    unsigned int left = 0;
    int place;
    int i;

    for (i = 0; i < count; i++) {
        from[i] = order[i];
        left |= 1u << i;
    }
    for (i = 0; i < count; i++)
        hidden[i] = hidden_by(solids, &solids[from[i]], from, count, eye)
                    & ~(1u << i);
    for (place = 0; place < count; place++) {
        /* One that hides none of the others left goes next. */
        for (i = 0; i < count; i++)
            if ((left >> i & 1) && (hidden[i] & left) == 0)
                break;
        if (i == count) /* a ring: any that is left */
            for (i = 0; !(left >> i & 1); i++)
                ;
        order[place] = from[i];
        left &= ~(1u << i);
    }
}
