/* For results that rounding may move a little. */
#ifndef TESTS_CHECK_NEAR_H
#define TESTS_CHECK_NEAR_H

#include "check.h"

#define CHECK_NEAR(got, want, by) \
    check_near((int)(got), (int)(want), (by), #got, __FILE__, __LINE__)

static void check_near(int got, int want, int by, const char *what,
                       const char *file, int line)
{
    if (got >= want - by && got <= want + by)
        return;
    printf("%s:%d: %s is %d, expected %d within %d\n", file, line, what, got,
           want, by);
    failures++;
}

#endif
