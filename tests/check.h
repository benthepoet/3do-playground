/* The little that every PC test needs. Each test is one program. */
#ifndef TESTS_CHECK_H
#define TESTS_CHECK_H

#include <stdio.h>

static int failures;

#define CHECK_EQ(got, want) \
    check_eq((int)(got), (int)(want), #got, __FILE__, __LINE__)

static void check_eq(int got, int want, const char *what, const char *file,
                     int line)
{
    if (got == want)
        return;
    printf("%s:%d: %s is %d, expected %d\n", file, line, what, got, want);
    failures++;
}

/* Return this from main. */
static int check_done(const char *name)
{
    if (failures == 0)
        printf("%s: ok\n", name);
    return failures != 0;
}

#endif
