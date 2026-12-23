---
name: 3do-dev
description: Best practices for writing, building, testing and optimising software for the 3DO Interactive Multiplayer (Opera, ARM60, Portfolio OS) with trapexit's 3do-devkit. Use it whenever you write or review C, C++ or ARM assembly for the 3DO, draw with cels or CCBs, load files from disc, play audio, save to NVRAM, choose data formats, convert art or sound with 3it or 3at, change compiler flags or the disc build, debug a crash or a black screen in Opera, or look into slow frames or running out of memory, even if the request does not say "3DO".
---

# 3DO development

The 3DO is a 12.5 MHz ARM60 with no caches, no FPU and no divide instruction, 2 MB of DRAM, 1 MB of VRAM, a 2x CD drive, and a preemptive multitasking OS (Portfolio) that you can't bypass. Drawing is done by a cel engine that shares the bus: **the CPU waits while it draws**. Habits from modern C, and from other consoles, are often wrong here.

## Before you write code

1. Read the reference below that matches the task. They're short.
2. Look the API up. Don't write a Portfolio call from memory: many names have near twins that behave differently.
   ```sh
   container/run.sh python3 tools/sdkdoc.py MapCel        # find a manual page by title
   container/run.sh python3 tools/sdkdoc.py -t "busy wait" # or by text
   container/run.sh sh -c 'grep -n "MapCel" $TDO_DEVKIT_PATH/include/3do/*.h'
   container/run.sh sh -c 'grep -rln "MapCel" $TDO_DEVKIT_PATH/src'
   ```
   The header is the truth about a signature. The manuals use old type names (`int32`, `uint32`); the devkit's headers use `s32`, `u32`.
3. Build and test only through `make`, which runs in the container.

| Task | Read |
| --- | --- |
| C style, types, division, fixed point, memory, stack | [references/cpu-and-memory.md](references/cpu-and-memory.md) |
| Cels, CCBs, text, clearing, frame time, CRT safe area | [references/graphics.md](references/graphics.md) |
| 3D: matrices, projection, polygons, shading, sorting | [references/3d.md](references/3d.md) |
| Disc reads, file layout, NVRAM saves | [references/storage.md](references/storage.md) |
| Sound formats, instruments, music | [references/audio.md](references/audio.md) |
| Items, errors, waiting, threads, input, timing | [references/portfolio.md](references/portfolio.md) |
| Compiler flags, C dialect, C++, libraries, tools | [references/toolchain.md](references/toolchain.md) |
| Scenarios and approved pictures, Opera, real hardware, debugging, measuring | [references/testing.md](references/testing.md) |

## The rules that matter most

**CPU**
- Use `int` or `unsigned int` for locals. `char` and `short` need extra instructions after every operation, and 16-bit memory access is slow.
- No `float`, `double` or `long long`: they compile, then fail to link. Use fixed point, usually 16.16.
- No `/` or `%` by a variable in a hot loop: 20 to 140 cycles each.
- Up to 4 arguments and about 5 live locals stay in registers. Beyond that each use is a memory access, and there's no cache to hide it.

**Graphics**
- Link cels into one list and call `DrawCels` once. Every call costs a trip into the OS.
- Cost follows source data size and pixels written. Use the fewest bits per pixel that look right, and packed cels for art with transparency.
- Keep cel data in DRAM, not VRAM.
- Never redraw or clear what hasn't changed or will be covered.
- There is no Z-buffer. Sort back to front yourself.
- For quads that touch, use cels of the same power-of-2 size, or gaps show between them.

**Memory and OS**
- Check every return value. An `Item` or `Err` below 0 is an error; print it with `PrintfSysErr`. A null pointer read may appear to work and fail on other consoles.
- Allocate CCBs, cel data and audio buffers with `AllocMem` and the right `MEMTYPE_`. Fill in every field, `ccb_NextPtr` above all.
- `FreeMem` needs the size. Keep it.
- Never spin. Use `WaitVBL`, `WaitIO`, `WaitSignal` or `GetControlPad` with wait set.

**Disc**
- Read in chunks of 32 KB or more, from few files, in order. A seek can cost more than the read.
- Never assume a data rate. Survive a pause of 150 ms.

**Toolchain**
- `#include "stdio.h"`, never `<stdio.h>`: angle brackets pick up ARM's own headers.
- C89: declarations first, `/* */` comments. A warning in our code fails the build.
- Keep `-za1`.

## Working method

1. Put rules and maths in `src/core/`, with no 3DO includes, and test them on the PC (`make test`). Put hardware code in `src/platform/`.
2. Add or update a scenario in `tests/scenarios/` for what the player sees, run `make smoke`, and **look at the pictures** in `build/smoke/`. Only then run `make approve`: approving a wrong picture makes the test pass. See [references/testing.md](references/testing.md).
3. For anything that draws or runs each frame, measure the worst case before and after. See [references/testing.md](references/testing.md).
4. Opera is not the console. It is close for CPU time, but it undercharges for blending and palette loads, and probably for each cel in a list, and accepts builds that real hardware rejects. Say which one a result came from.

## Where this comes from

- **[N]** the 3do-devkit's [development notes](https://github.com/trapexit/3do-devkit/tree/master/docs/devnotes), collected from the homebrew community. In the container: `$TDO_DEVKIT_PATH/docs/devnotes/README.md`. **Read them in full once**, and check them again when the devkit's commit is updated.
- **[S]** the 3DO SDK manuals, in `$TDO_DEVKIT_PATH/docs/3dosdk`, and online at https://3dodev.com/documentation.
- **[P]** the source of Portfolio itself, at https://github.com/trapexit/portfolio_os. It settles what the manuals leave vague.
- **[H]** hardware documents: 3DO's own Opera specification (August 1993, a draft with gaps) and the ARM60 data sheet, plus ARM's application note on efficient C. In [3do-docs](https://github.com/trapexit/3do-docs), under `hardware/` and `software/arm/`.
- **[T]** talks that 3DO's engineers gave to developers in 1993 and 1994. Same repository, under `presentations/`: slides only, as pictures, so a figure there has no more context than it has here.
- **[M]** measured: in an earlier project (a Micropolis port), on an FZ-1 unless it says Opera, and elsewhere with small benchmarks in Opera. Real numbers, but from few programs and one console: measure your own.

When they disagree, trust a measurement on hardware, then [N] and [P], then [H], [S] and [T]. When you learn something new on hardware, add it to the reference file with its source, in its own pull request.
