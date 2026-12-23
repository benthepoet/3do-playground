/* A square that moves with the D-pad. Press A to log its position. The
 * smallest experiment: copy it to start another. */
#include "experiments/experiment.h"

#include "celutils.h"
#include "graphics.h"
#include "operror.h"

#include "core/player.h"
#include "platform/display.h"
#include "platform/log.h"

static CCB *square;
static Player player;

static Err square_open(void)
{
    u16 *px;
    int i;

    /* CreateCel allocates the CCB and its pixels in memory the cel engine
     * can reach, and fills in every field. */
    square = CreateCel(PLAYER_SIZE, PLAYER_SIZE, 16, CREATECEL_UNCODED, NULL);
    if (square == NULL)
        return NOMEM;
    px = (u16 *)square->ccb_SourcePtr;
    for (i = 0; i < PLAYER_SIZE * PLAYER_SIZE; i++)
        px[i] = (u16)MakeRGB15(31, 20, 4);
    square->ccb_Flags |= CCB_LAST;
    square->ccb_NextPtr = NULL;
    player_init(&player);
    return 0;
}

static Err square_frame(const Pad *pad)
{
    Err err;

    if (pad->pressed & PAD_A)
        kprintf(LOG "pos %d %d\n", player.x, player.y);
    player_step(&player, pad->held);

    square->ccb_XPos = (Coord)player.x << 16; /* 16.16 fixed point */
    square->ccb_YPos = (Coord)player.y << 16;

    err = display_clear(0);
    if (err < 0)
        return err;
    return display_draw(square);
}

static void square_close(void)
{
    DeleteCel(square);
    square = NULL;
}

const Experiment moving_square = {
    "Moving square", square_open, square_frame, square_close
};
