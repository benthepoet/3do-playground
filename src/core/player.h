#ifndef CORE_PLAYER_H
#define CORE_PLAYER_H

/* Example of game logic kept free of 3DO includes, so that it can be tested
 * on the PC (tests/test_player.c). */

#define SCREEN_W 320
#define SCREEN_H 240

/* CRTs hide the picture's edges. Keep anything the player must see inside. */
#define SAFE_LEFT   16
#define SAFE_TOP    12
#define SAFE_RIGHT  296 /* one past the last safe column */
#define SAFE_BOTTOM 224 /* one past the last safe row */

#define PLAYER_SIZE  16
#define PLAYER_SPEED 2 /* pixels a step */

#define MOVE_LEFT  1
#define MOVE_RIGHT 2
#define MOVE_UP    4
#define MOVE_DOWN  8

typedef struct Player {
    int x;
    int y;
} Player;

void player_init(Player *p);

/* Advance one step. moves is a mask of MOVE_*. */
void player_step(Player *p, unsigned int moves);

#endif
