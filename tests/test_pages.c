/* PC tests for src/core/pages.c, against a map of which row owns each byte. */
#include "check.h"
#include "core/pages.h"
#include "core/screen.h"

#define PAGE 2048
#define PAIR (SCREEN_W * 2 * 2) /* bytes in two rows */

int main(void)
{
    int top;
    int bottom;
    int from;
    int to;
    int first;
    int count;
    int row;
    int bad = 0;
    int most_left = 0;

    for (top = 0; top <= SCREEN_H; top++)
        for (bottom = top; bottom <= SCREEN_H; bottom++) {
            from = top;
            to = bottom;
            first = 0;
            count = pages_between(&from, &to, &first);
            if (count == 0) {
                bad += from != to;
                if (bottom - top > most_left)
                    most_left = bottom - top;
                continue;
            }
            /* No byte of a row outside the range is in a page. */
            bad += first * PAGE < (top + 1) / 2 * PAIR;
            bad += (first + count) * PAGE > bottom / 2 * PAIR;
            /* Every byte of the narrowed rows is. */
            bad += from < top || to > bottom || from >= to;
            for (row = from; row < to; row++) {
                bad += row / 2 * PAIR < first * PAGE;
                bad += (row / 2 + 1) * PAIR > (first + count) * PAGE;
            }
            if (from - top + bottom - to > most_left)
                most_left = from - top + bottom - to;
        }
    CHECK_EQ(bad, 0);
    /* Little is left for cels to draw. */
    CHECK_EQ(most_left <= 10, 1);
    top = 0;
    bottom = SCREEN_H;
    CHECK_EQ(pages_between(&top, &bottom, &first), 75);
    CHECK_EQ(first, 0);
    CHECK_EQ(top, 0);
    CHECK_EQ(bottom, SCREEN_H);
    return check_done("test_pages");
}
