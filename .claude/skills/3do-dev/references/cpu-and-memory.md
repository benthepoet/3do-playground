# CPU and memory

Sources: [N] devkit notes, [S] SDK manuals, [P] Portfolio's source, [H] hardware documents, [M] measured. See SKILL.md.

## The CPU

- ARM60 (ARMv3), 12.5 MHz, about 10 MIPS, big-endian, sixteen 32-bit registers. [N]
- **No caches.** Every instruction and every load goes to RAM. Unrolling costs only space, and a table is no faster for being "hot". [N]
- **No 16-bit loads or stores.** The compiler builds each `short` access from byte accesses. Where a loop walks an array of 16-bit values in order, read aligned 32-bit words and split them. [N][M]
- **No divide.** `/` and `%` call `__rt_sdiv` or `__rt_udiv`, 20 to 140 cycles. Unsigned division by a constant power of two is a shift. For other constants, multiply by a reciprocal; [armdbccg](https://github.com/trapexit/armdbccg) generates the code. [N]
- **Multiply exists but is slow, and its cost depends on the numbers.** One of the two operands sets it: 2 or 3 cycles for 0 to 7, about 10 for a 16-bit number, 17 for large **or negative** ones. [H] Opera agrees: 3 is 1.1 µs quicker than -3. [M] The compiler, not the order in your C, decides which operand that is. Keep both small, and in the hottest loop read the listing (`armcc -S`). Multiplying by a constant often becomes a few shifts and adds (10, 1000), but not always: 31337 became a real multiply. [M]
- Step values by adding in loops instead of multiplying them out. [N][M]
- **No FPU, and no soft-float library either.** `float` and `double` compile, then fail to link with `_dadd`, `_dmul` and others undefined. `long long` fails the same way. [M] For 16.16 fixed point use the operamath library (`operamath.h`: `MulSF16`, `DivSF16`, `SqrtF16`, matrices). Its array forms save a library call for each element. [N] Call `OpenMathFolio()` first. Costs, and the matrix calls, are in [3d.md](3d.md).

What instructions cost, from the data sheet's cycles and the memory timing in the specification, with nothing else on the bus [H]:

| Instruction | Time |
| --- | --- |
| Add, compare, shift by a constant; any skipped conditional instruction | 0.08 µs |
| Load one word | 0.36 µs |
| Store one word | 0.40 µs |
| Load or store 8 words at once (`LDM`, `STM`) | 0.92, 0.96 µs |
| Branch taken, or a call | 0.36 µs |
| Multiply | 0.16 to 1.36 µs |

So a load costs as much as four additions. To copy a large block, use `memcpy`, not a loop over words. Don't assign one struct to another: armcc warns about it (`structure assignment`), and a warning fails our build. Copy a small struct field by field.

## C that compiles well

- Locals: `int` or `unsigned int`. A `short` or `char` local is extended again after each change. [N]
- `char` is **unsigned** on ARM. Write `signed char` when you need a sign.
- The ABI passes 4 arguments in registers and keeps about 5 callee-saved ones for locals. Use small functions with few live variables, and pass a struct pointer instead of a fifth argument. [N]
- In a hot loop, copy globals and struct fields into locals first and write them back after. It took one map scan from 27.0 to 20.2 ms. [M, Opera]
- Merging a chain of small functions into one loop was the largest single win: 6.6 to 1.9 ms. [M, Opera] Do it only where a measurement points, and keep the plain version's tests.
- `__inline` works, and suits small functions called in a loop. [H][M] It isn't C89, so hide it behind a macro in anything that the PC tests also compile.
- Test ranges that start at 0 with one comparison: `(unsigned)x < 320`. The compiler does this itself for constants. [H][M]
- Count down to zero, and prefer `do { } while (--n)` when n is at least 1.
- Order struct fields so each is naturally aligned. Word-align all data: an unaligned `LDR` doesn't fault, it returns rotated bytes. [N]

## Byte order and saved data

The 3DO is big-endian and your PC isn't. Write files field by field in big-endian order. Never `fwrite` or `memcpy` a struct into a file or a save, and don't use bitfields there. Give PC conversion scripts explicit byte order (`struct.pack(">I", ...)`).

## Memory

| | Total | Left for a program [M, Opera] |
| --- | --- | --- |
| DRAM | 2 MB | about 1,472 KB, in one block |
| VRAM | 1 MB | about 708 KB after a double-buffered 320x240 display (150 KB a screen) |

- Print `AvailMem` at start-up and after loading, and keep a budget. Opera can give a program up to 16 MB; a console can't. [N]
- `AllocMem(size, MEMTYPE_...)`. Add `MEMTYPE_FILL` to zero it. Check for NULL.

| Data | Type |
| --- | --- |
| CCBs, cel pixels, palettes | `MEMTYPE_CEL` |
| Sound | `MEMTYPE_AUDIO` |
| I/O buffers | `MEMTYPE_DMA` |
| Frame buffers, bitmaps for `SetVRAMPages` | `MEMTYPE_VRAM`, page-aligned |

- An unchanged `AvailMem` doesn't prove that no Item leaked. The Item itself lives in the kernel's own memory: one IOReq that was never deleted left the free total unchanged. [P][M, Opera] Some leaks do show, such as a thread's stack, or many Items, once the kernel has to take another page. [P]
- `FreeMem(ptr, size)` must be given the size that was allocated.
- The SDK says not to put CCBs or DMA buffers in globals or on the stack. [S] Static CCBs do work on an FZ-1 [M], but a CCB on the stack also dies with its function while the list still points to it, so allocate.
- Load long-lived data first, in one block per level, and free the whole block. With 1.4 MB, fragmentation is a real failure.
- VRAM is a good place for short-lived buffers and rarely drawn pictures, and a poor one for cels drawn each frame. [N][M]

## Stack

Set by `STACKSIZE` in `project.mk`. Release builds have no overflow check: too much stack silently corrupts memory. Keep big arrays off the stack, avoid recursion, and run a `DEBUG=1` build, which does check, when a crash makes no sense.
