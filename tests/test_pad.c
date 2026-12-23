/* PC tests for src/core/pad.c. Run with `make test`. */
#include "check.h"
#include "core/pad.h"

int main(void)
{
    Pad pad;

    pad_init(&pad);
    CHECK_EQ(pad.held, 0);
    CHECK_EQ(pad.pressed, 0);

    /* A press reports once, however long it's held. */
    pad_update(&pad, PAD_A);
    CHECK_EQ(pad.pressed, PAD_A);
    pad_update(&pad, PAD_A | PAD_LEFT);
    CHECK_EQ(pad.pressed, PAD_LEFT);
    CHECK_EQ(pad.held, PAD_A | PAD_LEFT);
    pad_update(&pad, 0);
    CHECK_EQ(pad.pressed, 0);
    pad_update(&pad, PAD_A);
    CHECK_EQ(pad.pressed, PAD_A);

    /* The way back to the menu needs all three, and X last. */
    pad_init(&pad);
    pad_update(&pad, PAD_X);
    CHECK_EQ(pad_wants_menu(&pad), 0);
    pad_update(&pad, PAD_X | PAD_L | PAD_R);
    CHECK_EQ(pad_wants_menu(&pad), 0);
    pad_update(&pad, PAD_L);
    pad_update(&pad, PAD_L | PAD_X);
    CHECK_EQ(pad_wants_menu(&pad), 0);
    pad_update(&pad, PAD_R);
    pad_update(&pad, PAD_R | PAD_X);
    CHECK_EQ(pad_wants_menu(&pad), 0);
    pad_update(&pad, PAD_L | PAD_R);
    CHECK_EQ(pad_wants_menu(&pad), 0);
    pad_update(&pad, PAD_L | PAD_R | PAD_X);
    CHECK_EQ(pad_wants_menu(&pad), 1);
    pad_update(&pad, PAD_L | PAD_R | PAD_X);
    CHECK_EQ(pad_wants_menu(&pad), 0);

    /* A button that was down when the screen changed counts again only after
     * it has been let go. The others work at once. */
    pad_init(&pad);
    pad_update(&pad, PAD_A);
    pad_ignore_held(&pad);
    CHECK_EQ(pad.held, 0);
    CHECK_EQ(pad.pressed, 0);
    pad_update(&pad, PAD_A);
    CHECK_EQ(pad.held, 0);
    CHECK_EQ(pad.pressed, 0);
    pad_update(&pad, PAD_A | PAD_UP);
    CHECK_EQ(pad.held, PAD_UP);
    CHECK_EQ(pad.pressed, PAD_UP);
    pad_update(&pad, PAD_UP);
    pad_update(&pad, PAD_UP | PAD_A);
    CHECK_EQ(pad.held, PAD_UP | PAD_A);
    CHECK_EQ(pad.pressed, PAD_A);

    return check_done("test_pad");
}
