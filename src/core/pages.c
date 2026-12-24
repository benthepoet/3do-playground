#include "core/pages.h"

/* A page holds 8 / 5 of a pair of rows. */
#define PAGE_PART 8
#define PAIR_PART 5

int pages_between(int *top, int *bottom, int *first)
{
    int from = ((*top + 1) / 2 * PAIR_PART + PAGE_PART - 1) / PAGE_PART;
    int to = *bottom / 2 * PAIR_PART / PAGE_PART;
    int low = (from * PAGE_PART + PAIR_PART - 1) / PAIR_PART * 2;
    int high = to * PAGE_PART / PAIR_PART * 2;

    if (to <= from || high <= low) {
        *bottom = *top;
        return 0;
    }
    *top = low;
    *bottom = high;
    *first = from;
    return to - from;
}
