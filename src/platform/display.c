#include "platform/display.h"

#include "displayutils.h"
#include "mem.h"
#include "timerutils.h"

#include "core/pages.h"
#include "core/screen.h"

#define ALL_BITS (-1)

/* For fewer rows a cel is as fast. In Opera, 5 to 12 here make no difference,
 * and 24 is slower. */
#define FILL_ROWS 8
#define PAGE_BYTES 2048 /* pages_between counts on this */

/* Vertical blanks since a picture was started, for it to be late. Those that are
 * keep the display under 30 pictures a second. One started partway to a blank,
 * after a late one, may count as late sooner, which only starts the next one
 * early too. */
#define LATE 2

static ScreenContext sc;
static Item vram_io;
static Item vbl_io;
static Item timer_io;
static int back; /* the screen being drawn */
static u32 flip_blank;  /* the vertical blanks before the last flip */
static u32 start_blank; /* and before the drawing since then */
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
    timer_io = CreateTimerIOReq();
    if (timer_io < 0)
        return timer_io;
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

static Err wait_blank(u32 *blank)
{
    Err err = WaitVBL(vbl_io, 1);

    return err < 0 ? err : GetVBLTime(timer_io, NULL, blank);
}

/* A new screen appears at the next vertical blank. Until then the one before it
 * is still on show, which leaves the third to draw on. So after a picture that
 * was late, the next one is started at once, to catch up. The others wait for
 * the blank, as with two screens: to start them early too would show pictures
 * for one blank and for two in turn, which looks less smooth than two each. */
Err display_flip(void)
{
    u32 blank;
    int late;
    Err err;

    err = GetVBLTime(timer_io, NULL, &blank);
    if (err < 0)
        return err;
    late = blank - start_blank >= LATE;
    if (blank == flip_blank) { /* the last one isn't on show yet */
        err = wait_blank(&blank);
        if (err < 0)
            return err;
    }
    err = DisplayScreen(sc.sc_ScreenItems[back], 0);
    if (err < 0)
        return err;
    flip_blank = blank;
    back = back + 1 < DISPLAY_SCREENS ? back + 1 : 0;
    if (!late) {
        err = wait_blank(&blank);
        if (err < 0)
            return err;
    }
    start_blank = blank;
    return 0;
}
