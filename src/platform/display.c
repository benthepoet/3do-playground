#include "platform/display.h"

#include "displayutils.h"
#include "mem.h"

#include "core/pages.h"
#include "core/screen.h"

#define ALL_BITS (-1)

/* For fewer rows a cel is as fast. In Opera, 5 to 12 here make no difference,
 * and 24 is slower. */
#define FILL_ROWS 8
#define PAGE_BYTES 2048 /* pages_between counts on this */

static ScreenContext sc;
static Item vram_io;
static Item vbl_io;
static int back; /* the screen being drawn */
static int can_fill; /* pages and rows are as pages_between expects */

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
    can_fill = GetPageSize(MEMTYPE_VRAM) == PAGE_BYTES
               && sc.sc_Bitmaps[0]->bm_Width == SCREEN_W;
    return 0;
}

Err display_clear(unsigned int rgb15)
{
    /* The VRAM hardware clears whole pages, far faster than FillRect. */
    return SetVRAMPages(vram_io, sc.sc_Bitmaps[back]->bm_Buffer,
                        ((s32)rgb15 << 16) | (s32)rgb15,
                        (s32)sc.sc_NumBitmapPages, ALL_BITS);
}

Err display_fill(int *top, int *bottom, unsigned int rgb15)
{
    u8 *pixels = (u8 *)sc.sc_Bitmaps[back]->bm_Buffer;
    int first;
    int count;

    if (!can_fill || *bottom - *top < FILL_ROWS) {
        *bottom = *top;
        return 0;
    }
    count = pages_between(top, bottom, &first);
    if (count == 0)
        return 0;
    return SetVRAMPages(vram_io, pixels + first * PAGE_BYTES,
                        ((s32)rgb15 << 16) | (s32)rgb15, (s32)count,
                        ALL_BITS);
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
