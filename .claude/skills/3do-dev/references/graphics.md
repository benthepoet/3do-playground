# Graphics

Sources: [N] devkit notes, [S] SDK manuals, [P] Portfolio's source, [H] hardware documents, [T] 3DO's talks, [M] measured. See SKILL.md.

## The model

- The cel engine draws textured quads by walking the **source** and placing each texel (forward mapping). There are no UVs: a quad always shows its whole cel. [N]
- It reads a linked list of Cel Control Blocks (CCBs). Position, scale, rotation and skew are the CCB's vectors.
- It does **not** run in parallel with the CPU. Frame time is your code plus all drawing. [N]
- At 60 Hz a frame is 16.7 ms (20 ms on PAL). Miss it by a little and you drop to 30.

## Drawing fast

1. **One `DrawCels` call.** Chain the cels, set `CCB_LAST` on the last, draw once. [N]
2. **Build the list once and reuse it.** Each frame, change only what moved. To hide a few cels, set `CCB_SKIP`. It isn't free: 3DO's engineers put it at about 40 µs a cel [T], where Opera charges 2 [M]. If many are hidden, leave them out of the list.
3. **Fewer bytes in.** A large cel scaled down still costs its full size, so store smaller versions for distant objects. [N] Prefer 4-bit coded, then 6-bit, then 8-bit, then 16-bit uncoded. A coded cel's palette has **32 entries**: 16 colours at 4 bits, 32 at 6 or 8 bits. [M, Opera]
4. **Packed cels for transparency.** The engine skips runs of transparent pixels at once; "black is transparent" tests each one. [N][S]
5. **Cel data in DRAM.** Drawing from VRAM is slower. [N]
6. **Load a shared palette once.** For neighbours in the list with the same palette, leave `CCB_LDPLUT` off all but the first. It saved 0.3 ms a frame on an FZ-1; Opera shows no gain. [M]
7. **Don't blend with the screen over large areas.** The engine must read the frame buffer back. Two see-through bars (320x68 in all) cost 4.8 ms on an FZ-1 against 3.1 solid, and missed every frame; Opera showed no difference. A darkened copy of the palette for whatever is behind looks the same and costs almost nothing. [M]
8. **Cull and clip yourself** as well as setting the hardware's flags. [N] Of those, `CCB_ALSC` (line super clipping) works only if the bitmap also has `ASCALL` set, with `SetCEControl(bitmapItem, ASCALL, ASCALL)`; the default control word doesn't. `CCB_ACSC` isn't available. [S] Never use super clipping on a cel in left/right form (`PRE1_LRFORM`): the 1993 specification says that a fault in the chip of that time hangs the engine. [H] In Opera `CCB_ALSC` makes no difference to the time. [M]
9. **Draw close to the art's own size.** Up to about 1.2 times enlargement, the engine uses a fast table. Beyond that it uses a slower method, whose cost levels out at about 4 times. [T] Flat colours are the exception: see [3d.md](3d.md).
10. **Leave `CCB_ACE` set**, as `CreateCel` does. Without it, one of the two corner engines stands idle. [H]
11. A coded cel can flash, fade or change colour through its palette alone, with no new pixels. [T]

## Clearing

- Don't clear what cels will cover. A full-screen `FillRect` each frame halved one game's scrolling speed at the map's edges. [M] Clear only the strips that will show.
- If you must clear it all, use `SetVRAMPages`, as `src/platform/display.c` does. It uses a VRAM hardware mode and is very fast. [S]

## Turning a cel about its centre

A cel's position is its top left corner, so it moves as the cel turns. For a `w` by `h` cel, scaled by `s`, with its centre at `cx`, `cy` [T]:

```
HDX =  cos * s    HDY = sin * s      (then << 4, as these two are 12.20)
VDX = -sin * s    VDY = cos * s
XPos = cx - (w * HDX + h * VDX) / 2
YPos = cy - (w * HDY + h * VDY) / 2  (with HDX and HDY as 16.16)
```

A growing angle turns it clockwise on the screen. `HDDX` and `HDDY` are 0.

## CCB pitfalls

- Fill in **every** field. `ccb_NextPtr` must be valid or NULL even when `CCB_LAST` is set. [N][S] `CreateCel` and `LoadCel` do this for you.
- **Pointers may be relative.** `CCB_NPABS`, `CCB_SPABS` and `CCB_PPABS` say that next, source and palette pointers are absolute. Set the flag if you store a real address.
- **Every source row is word-aligned and at least 2 words (8 bytes)**, used or not. [N] A 4-pixel-wide 4-bit cel still needs 8 bytes a row.
- `ccb_XPos`, `ccb_YPos`, `VDX`, `VDY` are 16.16. `HDX` and `HDY` are 12.20: unscaled is `HDX = 1 << 20`, `VDY = 1 << 16`.
- `MapCel`, `FastMapCel` and `MapP2Cel` are **not** interchangeable. `FastMapCelInit` rewrites `ccb_Width` and `ccb_Height`, so call it exactly once for a cel and never use `MapCel` on that cel after. [N][S] [3d.md](3d.md) has their costs, corner order and rounding.
- `CCB_LDSIZE`, `CCB_LDPRS` and `CCB_LDPPMP` must stay set, as `CreateCel` leaves them. Without one, the engine expects a shorter CCB than the C struct. [S]
- **Black.** The display shows a frame-buffer pixel of exactly 0 as the background colour, so the engine turns black into near-black (red 1 of 31). Set `CCB_NOBLK` for true 0. In a cel without `CCB_BGND`, value 0 is transparent. [M]
- A list that loops, or bad cel data, hangs the engine until its watchdog fires, after about a second. [S]
- `CreateBitmap` has a bug: it sets clipping from the bitmap's size, not the clip values you give. [N] It also refuses some widths: 288 failed, 320 worked. [M]
- 16-bit frame buffers and bitmaps store **pairs of rows interleaved** (left/right form). A cel that reads one needs `PRE1_LRFORM`. Don't index a frame buffer as `y * width + x`; use `GetPixelAddress`.

## Text

- Best for a game: a bitmap font drawn as cels, in the same list as everything else.
- Lib3DO's TextLib (`CreateTextCel`) is good for styled text. [N]
- **The system font ignores the pens.** `DrawText8` with the default font is always light grey on a dark grey box, whatever `SetFGPen` says. It has A-Z (lower case is drawn as upper), 0-9, space and `! * ( ) - + = : , . ? /`. Anything else leaves a gap, with no error. [P][M, Opera]
- `DrawText8` is for debugging. Drawing 70 characters a frame halved one game's scrolling speed. [M]
- For a panel or HUD: draw the text into a bitmap only when it changes, and show that as one cel. [M]

## Designing for a CRT

- **Safe area.** Overscan hides the edges. Keep text and anything vital within x 16 to 295, y 12 to 223. [M, one CRT] Art should still reach the screen's edges.
- Composite video turns fine horizontal dithering and one-pixel checkerboards into rainbows. Use flat colours. [M]
- Make upright strokes in fonts 2 pixels wide. [M]
- Never let colour alone carry meaning.
- `CreateBasicDisplay` turns on hardware interpolation. For crisp pixels, call `DisableHAVG` and `DisableVAVG` on each screen.

## Double buffering

Draw on the hidden screen, `DisplayScreen` it, `WaitVBL`, then swap. Without the wait you draw on the screen still being shown.
