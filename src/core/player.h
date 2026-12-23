#ifndef CORE_PLAYER_H
#define CORE_PLAYER_H

/* The rules of the moving square, tested in tests/test_player.c. */

#define PLAYER_SIZE  16
#define PLAYER_SPEED 2 /* pixels a step */

typedef struct Player {
    int x;
    int y;
} Player;

void player_init(Player *p);

/* Advance one step. held is a mask of PAD_*. */
void player_step(Player *p, unsigned int held);

#endif
