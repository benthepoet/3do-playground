#include "core/menu.h"

void menu_init(Menu *menu, int count)
{
    menu->count = count;
    menu->selected = 0;
}

int menu_step(Menu *menu, const Pad *pad)
{
    int s = menu->selected;

    if (pad->pressed & PAD_UP)
        s--;
    if (pad->pressed & PAD_DOWN)
        s++;
    if (s < 0)
        s = menu->count - 1;
    if (s >= menu->count)
        s = 0;
    if (s == menu->selected)
        return 0;
    menu->selected = s;
    return 1;
}
