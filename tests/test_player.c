/* PC tests for src/core/player.c. Run with `make test`. */
#include <stdio.h>

#include "core/player.h"

static int failures;

#define CHECK_EQ(got, want) check_eq((got), (want), #got, __LINE__)

static void check_eq(int got, int want, const char *what, int line)
{
    if (got == want)
        return;
    printf("%s:%d: %s is %d, expected %d\n", __FILE__, line, what, got, want);
    failures++;
}

static void step_many(Player *p, unsigned int moves, int n)
{
    while (n-- > 0)
        player_step(p, moves);
}

int main(void)
{
    Player p;

    player_init(&p);
    CHECK_EQ(p.x, 152);
    CHECK_EQ(p.y, 112);

    player_step(&p, MOVE_RIGHT | MOVE_UP);
    CHECK_EQ(p.x, 154);
    CHECK_EQ(p.y, 110);

    player_step(&p, MOVE_LEFT | MOVE_RIGHT);
    CHECK_EQ(p.x, 154);

    step_many(&p, MOVE_LEFT | MOVE_UP, 500);
    CHECK_EQ(p.x, SAFE_LEFT);
    CHECK_EQ(p.y, SAFE_TOP);

    step_many(&p, MOVE_RIGHT | MOVE_DOWN, 500);
    CHECK_EQ(p.x + PLAYER_SIZE, SAFE_RIGHT);
    CHECK_EQ(p.y + PLAYER_SIZE, SAFE_BOTTOM);

    if (failures == 0)
        printf("test_player: ok\n");
    return failures != 0;
}
