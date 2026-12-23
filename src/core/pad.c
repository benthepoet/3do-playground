#include "core/pad.h"

void pad_init(Pad *pad)
{
    pad->held = 0;
    pad->pressed = 0;
    pad->ignored = 0;
}

void pad_update(Pad *pad, unsigned int down)
{
    pad->ignored &= down;
    down &= ~pad->ignored;
    pad->pressed = down & ~pad->held;
    pad->held = down;
}

void pad_ignore_held(Pad *pad)
{
    pad->ignored |= pad->held;
    pad->held = 0;
    pad->pressed = 0;
}

int pad_wants_menu(const Pad *pad)
{
    return (pad->pressed & PAD_X) != 0 && (pad->held & PAD_L) != 0 &&
           (pad->held & PAD_R) != 0;
}
