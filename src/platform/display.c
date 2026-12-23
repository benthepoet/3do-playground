#include "platform/display.h"

#include "displayutils.h"

#define ALL_BITS (-1)

static ScreenContext sc;
static Item vram_io;
static Item vbl_io;
static int back; /* the screen being drawn */

Err display_open(void)
{
    Err err;

    err = OpenGraphicsFolio();
    if (err < 0)
        return err;
    err = CreateBasicDisplay(&sc, DI_TYPE_DEFAULT, DISPLAY_SCREENS);
    if (err < 0)
        return err;
    vram_io = CreateVRAMIOReq();
    if (vram_io < 0)
        return vram_io;
    vbl_io = CreateVBLIOReq();
    if (vbl_io < 0)
        return vbl_io;
    back = 0;
    return 0;
}

Err display_clear(unsigned int rgb15)
{
    /* The VRAM hardware clears whole pages, far faster than FillRect. */
    return SetVRAMPages(vram_io, sc.sc_Bitmaps[back]->bm_Buffer,
                        ((s32)rgb15 << 16) | (s32)rgb15,
                        (s32)sc.sc_NumBitmapPages, ALL_BITS);
}

Err display_draw(CCB *cels)
{
    return DrawCels(sc.sc_BitmapItems[back], cels);
}

Err display_text(int x, int y, const char *text)
{
    static GrafCon gc; /* zeroed */

    MoveTo(&gc, x, y);
    return DrawText8(&gc, sc.sc_BitmapItems[back], (const u8 *)text);
}

Err display_flip(void)
{
    Err err;

    /* The new screen appears at the next vertical blank. Wait for it before
     * drawing on the other one, which is on show until then. */
    err = DisplayScreen(sc.sc_ScreenItems[back], 0);
    if (err < 0)
        return err;
    back = !back;
    return WaitVBL(vbl_io, 1);
}
