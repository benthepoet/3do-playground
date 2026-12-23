/* PC tests for src/core/readout.c. */
#include <string.h>

#include "check.h"
#include "core/readout.h"

#define CHECK_TEXT(usec, want) \
    (readout_format(text, usec), CHECK_EQ(strcmp(text, want), 0))

int main(void)
{
    char text[READOUT_SIZE];

    CHECK_TEXT(0, "00.0 MS");
    CHECK_TEXT(13899, "13.8 MS");
    CHECK_TEXT(5000, "05.0 MS");
    CHECK_TEXT(99999, "99.9 MS");
    CHECK_TEXT(4000000000u, "99.9 MS");
    return check_done("test_readout");
}
