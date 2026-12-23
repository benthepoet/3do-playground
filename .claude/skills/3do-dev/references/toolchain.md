# Toolchain

Sources: [N] devkit notes, [S] SDK manuals, [M] measured. See SKILL.md.

Everything here is in the container. `make` on the host forwards into it. For anything else: `container/run.sh <command>`. Never install or run these tools on the host.

The devkit is pinned in `container/Dockerfile`. At commit `54c277b`, the starter's release disc ran as expected on an FZ-1 (the owner's report, December 2026). After changing the commit, the flags or the disc build, that has to be tested again, so update this line with the result.

## The compiler: Norcroft ARM C 4.91

- **C89.** No declarations after statements, no `stdint.h`, no `inline`. `armcc` lets `//` comments through, but the PC tests don't: use `/* */` everywhere. Fixed-width types are in `types.h`: `s32`, `u32`, `s16`, `u16`, `u8`.
- **`#include "..."` only.** With `<...>`, `armcc` uses built-in headers meant for ARM's own libc. [N]
- `-fa -fh -fx` turn on many warnings, but the compiler exits 0 all the same. `tools/armcc.sh` hides those from the SDK's headers and fails the build on ours. Fix the cause; don't loosen the script.
- "Warning: structure assignment" on a line with no struct means a `double` or `long long`.
- Manuals: `$TDO_DEVKIT_PATH/docs/compilers/usrguide.pdf` and `refguide.pdf`. The calling standard is `APCS.md` beside them.

### Flags not to change lightly

| Flag | Why |
| --- | --- |
| `-bigend`, `-arch 3`, `-fpu none` | The hardware |
| `-za1` | Loads only from word-aligned addresses. `-za0` is about 5% faster in Opera, but a disc built with it did not load on an FZ-1. trapexit advises against it. [M] |
| `-apcs 3/32/nofp/swst/wide/softfp` | Must match the libraries |
| `-zpno_check_stack` | Release only. Removes the stack check |
| `-aif -reloc -ro-base 0` | Portfolio loads relocatable AIF programs |

`-Otime` gave under 1%. [M, Opera] Look for algorithmic gains.

## Libraries

- The libc is 3DO's, with community changes, and it's incomplete: no `scanf` family, and limited `FILE` support. [N]
- `sprintf` has no bounds check, and there is no `snprintf`. Size buffers for the worst case.
- `kprintf` (`debug.h`) goes straight to the debug output, and is what the scenarios read. `printf` output is buffered and may be lost in a crash. Neither belongs in a frame loop.
- An undefined `_dadd`, `_dmul`, `_ll_...` at link time means a `float`, `double` or `long long` crept in.

## C++

`armcpp` is ARM C++ 1.11, from before the standard. [N]

- No exceptions, no namespaces, only partial RTTI and `static_cast`-style casts. Templates can crash it.
- `delete` does not free memory in the devkit's C++ library. Use `memory_delete(ptr)`.
- `obj->~T()` works only if T declares a destructor.

This starter builds C and assembly only. Use C unless there's a strong reason; for C++, add a rule for `armcpp` to `build.mk`, following the devkit's own Makefile.

## Assembly

`armasm`, in `src/**/*.s`. Write it only after measuring, keep the C version as the reference, and test that both give the same results. Follow `APCS.md`: r0 to r3 are arguments and scratch, r4 to r11 must be preserved, r13 is the stack and r14 the return address.

## Tools

| Tool | For | Example |
| --- | --- | --- |
| `3it` | Pictures to cels, banners, and back | `3it to-cel --help` |
| `3dt` | Discs: `pack`, `list`, `unpack`, `verify` | `3dt list build/release/x.iso` |
| `modbin` | Program name and stack size in the AIF header | in `build.mk` |
| `3ct` | Compression that the 3DO's folio can unpack | `3ct compress --help` |
| `3at` | Audio. **Not in the devkit**, see audio.md | |

- `3dt pack` signs the disc by default, which retail consoles need. Never pass `--unsigned` for a release.
- Convert art and sound in the build, from sources in the repo, rather than committing only the converted files.
- `modbin --time` stores the build time and makes every build different. `make repro` guards against that.

## Updating the devkit

Change `DEVKIT_COMMIT` in `container/Dockerfile`, in its own pull request. Read the devkit's commits and its dev notes for changes, and say what they are. Run `make check`, and try the disc on a console: Opera alone can't clear a toolchain change.
