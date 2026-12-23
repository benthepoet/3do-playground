/* A square that moves with the D-pad. It shows the split this starter uses:
 * rules in src/core (tested on the PC), hardware in src/platform, and this
 * loop between them. Press A to log the position. */
#include "types.h"
#include "celutils.h"
#include "controlpad.h"
#include "debug.h"
#include "event.h"
#include "graphics.h"
#include "operror.h"

#include "core/player.h"
#include "platform/display.h"

#define HELD (ControlUp | ControlDown | ControlLeft | ControlRight)

/* tests/scenarios/ looks for these lines in the debug output. */
#define LOG "game: "

/* Report and stop. Err values are negative and name the exact failure. */
static void check(Err err, const char *what)
{
    if (err >= 0)
        return;
    kprintf(LOG "FAILED %s\n", what);
    PrintfSysErr(err);
    for (;;)
        WaitVBL(CreateVBLIOReq(), 60);
}

static CCB *make_square(void)
{
    CCB *cel;
    u16 *px;
    int i;

    /* CreateCel allocates the CCB and its pixels in memory the cel engine
     * can reach, and fills in every field. */
    cel = CreateCel(PLAYER_SIZE, PLAYER_SIZE, 16, CREATECEL_UNCODED, NULL);
    if (cel == NULL)
        return NULL;
    px = (u16 *)cel->ccb_SourcePtr;
    for (i = 0; i < PLAYER_SIZE * PLAYER_SIZE; i++)
        px[i] = (u16)MakeRGB15(31, 20, 4);
    cel->ccb_Flags |= CCB_LAST;
    cel->ccb_NextPtr = NULL;
    return cel;
}

static unsigned int moves_from(u32 buttons)
{
    unsigned int moves = 0;

    if (buttons & ControlLeft)
        moves |= MOVE_LEFT;
    if (buttons & ControlRight)
        moves |= MOVE_RIGHT;
    if (buttons & ControlUp)
        moves |= MOVE_UP;
    if (buttons & ControlDown)
        moves |= MOVE_DOWN;
    return moves;
}

int main(void)
{
    Player player;
    CCB *square;
    u32 buttons;

    check(InitControlPad(1), "InitControlPad");
    check(display_open(), "display_open");
    square = make_square();
    if (square == NULL)
        check(-1, "CreateCel");
    player_init(&player);
    kprintf(LOG "ready\n");

    for (;;) {
        /* Bits in HELD repeat while held; the others report once a press. */
        buttons = 0;
        check(DoControlPad(1, &buttons, HELD), "DoControlPad");
        if (buttons & ControlA)
            kprintf(LOG "pos %d %d\n", player.x, player.y);
        player_step(&player, moves_from(buttons));

        square->ccb_XPos = (Coord)player.x << 16; /* 16.16 fixed point */
        square->ccb_YPos = (Coord)player.y << 16;

        check(display_clear(), "display_clear");
        check(display_draw(square), "display_draw");
        check(display_flip(), "display_flip");
    }
}
