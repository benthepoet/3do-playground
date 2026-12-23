#ifndef CORE_MENU_H
#define CORE_MENU_H

#include "core/pad.h"

typedef struct Menu {
    int count; /* at least 1 */
    int selected;
} Menu;

void menu_init(Menu *menu, int count);

/* Move the selection, which wraps at both ends. True if it changed. */
int menu_step(Menu *menu, const Pad *pad);

#endif
