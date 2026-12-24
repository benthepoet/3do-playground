/* The menu, and the loop that runs the chosen experiment. Rules are in
 * src/core (tested on the PC), hardware in src/platform. */
#include "types.h"
#include "graphics.h"

#include "core/menu.h"
#include "core/pad.h"
#include "core/screen.h"
#include "experiments/experiment.h"
#include "platform/clock.h"
#include "platform/display.h"
#include "platform/input.h"
#include "platform/log.h"
#include "platform/memory.h"

/* In the order the menu shows them. */
static const Experiment *const experiments[] = {
    &moving_square,
    &flat_3d,
    &textured_3d,
    &collision_3d,
    &island_3d,
    &textured_island,
    &overworld
};

#define EXPERIMENTS ((int)(sizeof(experiments) / sizeof(experiments[0])))

#define LINE_H   12
#define TITLE_Y  (SAFE_TOP + 4)
#define LIST_Y   (TITLE_Y + 2 * LINE_H)
#define HELP_Y   (SAFE_BOTTOM - 2 * LINE_H)
#define MARKER_W 16

/* Refuses to compile when the list would run into the help text. */
typedef char list_fits[EXPERIMENTS <= (HELP_Y - LIST_Y) / LINE_H ? 1 : -1];

static void draw_menu(const Menu *menu)
{
    Err err;
    int i;
    int y;

    check(display_clear(0), "display_clear");
    err = display_text(SAFE_LEFT, TITLE_Y, "3DO PLAYGROUND");
    for (i = 0; i < menu->count && err >= 0; i++) {
        y = LIST_Y + i * LINE_H;
        if (i == menu->selected)
            err = display_text(SAFE_LEFT, y, "*");
        if (err >= 0)
            err = display_text(SAFE_LEFT + MARKER_W, y,
                               experiments[i]->name);
    }
    if (err >= 0)
        err = display_text(SAFE_LEFT, HELP_Y, "A       Start");
    if (err >= 0)
        err = display_text(SAFE_LEFT, HELP_Y + LINE_H,
                           "L+R+X   Back to this menu");
    check(err, "display_text");
}

static void run_menu(Menu *menu, Pad *pad)
{
    int stale = DISPLAY_SCREENS; /* screens that show something else */

    kprintf(LOG "menu\n");
    for (;;) {
        check(input_read(pad), "input_read");
        if (pad->pressed & PAD_A)
            return; /* before menu_step: start the entry on show */
        if (menu_step(menu, pad))
            stale = DISPLAY_SCREENS;
        if (stale > 0) {
            draw_menu(menu);
            stale--;
        }
        check(display_flip(), "display_flip");
    }
}

static void run_experiment(const Experiment *ex, Pad *pad)
{
    s32 before = memory_free();

    check(ex->open(), ex->name);
    kprintf(LOG "open %s\n", ex->name);
    pad_ignore_held(pad); /* the A that chose it */
    for (;;) {
        check(input_read(pad), "input_read");
        if (pad_wants_menu(pad))
            break;
        check(ex->frame(pad), ex->name);
        check(display_flip(), "display_flip");
    }
    ex->close();
    /* Every scenario that leaves an experiment expects 0 here. */
    kprintf(LOG "closed %s, lost %d bytes\n", ex->name,
            before - memory_free());
}

int main(void)
{
    Menu menu;
    Pad pad;

    check(input_open(), "input_open");
    check(display_open(), "display_open");
    check(clock_open(), "clock_open");
    pad_init(&pad);
    menu_init(&menu, EXPERIMENTS);
    for (;;) {
        run_menu(&menu, &pad);
        run_experiment(experiments[menu.selected], &pad);
    }
}
