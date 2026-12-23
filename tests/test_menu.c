/* PC tests for src/core/menu.c. Run with `make test`. */
#include "check.h"
#include "core/menu.h"

static int step(Menu *menu, unsigned int pressed)
{
    Pad pad;

    pad.held = pressed;
    pad.pressed = pressed;
    return menu_step(menu, &pad);
}

int main(void)
{
    Menu menu;
    Pad pad;

    menu_init(&menu, 3);
    CHECK_EQ(menu.selected, 0);
    CHECK_EQ(step(&menu, 0), 0);
    CHECK_EQ(step(&menu, PAD_DOWN), 1);
    CHECK_EQ(menu.selected, 1);
    CHECK_EQ(step(&menu, PAD_DOWN), 1);
    CHECK_EQ(step(&menu, PAD_DOWN), 1);
    CHECK_EQ(menu.selected, 0);
    CHECK_EQ(step(&menu, PAD_UP), 1);
    CHECK_EQ(menu.selected, 2);
    CHECK_EQ(step(&menu, PAD_UP | PAD_DOWN), 0);
    CHECK_EQ(menu.selected, 2);

    /* Holding a direction doesn't repeat. */
    pad.held = PAD_UP;
    pad.pressed = 0;
    CHECK_EQ(menu_step(&menu, &pad), 0);

    /* With one entry there's nowhere to go. */
    menu_init(&menu, 1);
    CHECK_EQ(step(&menu, PAD_DOWN), 0);
    CHECK_EQ(step(&menu, PAD_UP), 0);
    CHECK_EQ(menu.selected, 0);

    return check_done("test_menu");
}
