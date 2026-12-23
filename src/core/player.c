#include "core/player.h"

#include "core/pad.h"
#include "core/screen.h"

static int clamp(int v, int lo, int hi)
{
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    return v;
}

void player_init(Player *p)
{
    p->x = (SCREEN_W - PLAYER_SIZE) / 2;
    p->y = (SCREEN_H - PLAYER_SIZE) / 2;
}

void player_step(Player *p, unsigned int held)
{
    int x = p->x;
    int y = p->y;

    if (held & PAD_LEFT)
        x -= PLAYER_SPEED;
    if (held & PAD_RIGHT)
        x += PLAYER_SPEED;
    if (held & PAD_UP)
        y -= PLAYER_SPEED;
    if (held & PAD_DOWN)
        y += PLAYER_SPEED;

    p->x = clamp(x, SAFE_LEFT, SAFE_RIGHT - PLAYER_SIZE);
    p->y = clamp(y, SAFE_TOP, SAFE_BOTTOM - PLAYER_SIZE);
}
