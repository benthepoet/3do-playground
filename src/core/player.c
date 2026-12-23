#include "core/player.h"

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

void player_step(Player *p, unsigned int moves)
{
    int x = p->x;
    int y = p->y;

    if (moves & MOVE_LEFT)
        x -= PLAYER_SPEED;
    if (moves & MOVE_RIGHT)
        x += PLAYER_SPEED;
    if (moves & MOVE_UP)
        y -= PLAYER_SPEED;
    if (moves & MOVE_DOWN)
        y += PLAYER_SPEED;

    p->x = clamp(x, SAFE_LEFT, SAFE_RIGHT - PLAYER_SIZE);
    p->y = clamp(y, SAFE_TOP, SAFE_BOTTOM - PLAYER_SIZE);
}
