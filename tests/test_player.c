/* PC tests for src/core/player.c. Run with `make test`. */
#include "check.h"
#include "core/pad.h"
#include "core/player.h"
#include "core/screen.h"

static void step_many(Player *p, unsigned int held, int n)
{
    while (n-- > 0)
        player_step(p, held);
}

int main(void)
{
    Player p;

    player_init(&p);
    CHECK_EQ(p.x, 152);
    CHECK_EQ(p.y, 112);

    player_step(&p, PAD_RIGHT | PAD_UP);
    CHECK_EQ(p.x, 154);
    CHECK_EQ(p.y, 110);

    player_step(&p, PAD_LEFT | PAD_RIGHT);
    CHECK_EQ(p.x, 154);

    step_many(&p, PAD_LEFT | PAD_UP, 500);
    CHECK_EQ(p.x, SAFE_LEFT);
    CHECK_EQ(p.y, SAFE_TOP);

    step_many(&p, PAD_RIGHT | PAD_DOWN, 500);
    CHECK_EQ(p.x + PLAYER_SIZE, SAFE_RIGHT);
    CHECK_EQ(p.y + PLAYER_SIZE, SAFE_BOTTOM);

    return check_done("test_player");
}
