# Working on this 3DO project

Rules for every agent and person. `README.md` explains the setup in full.

## Before writing code

Load the **3do-dev** skill (`.claude/skills/3do-dev/SKILL.md`; if your tool has no skills, read that file) and the reference it points to for your task. The 3DO breaks many normal assumptions. The skill builds on the 3do-devkit's development notes, which you should also read: https://github.com/trapexit/3do-devkit/tree/master/docs/devnotes (in the container: `$TDO_DEVKIT_PATH/docs/devnotes/README.md`).

## Layout

- `src/core/`: game logic in C89. No 3DO includes, no OS calls. Every rule here has a PC test in `tests/`.
- `src/platform/`: the display, pad, memory and other hardware code that experiments share.
- `src/experiments/`: one file for each experiment on the disc. It may call Portfolio for its own cels and data. README.md, under "Adding an experiment", has the steps. Each must free everything when it closes, Items too.
- `src/main.c`: the menu, and the loop that runs the chosen experiment.
- `disc/`: files copied onto the disc.
- `container/`: the pinned build image. `build.mk`: the build rules. `project.mk`: name and stack size.
- `tools/emu/`: the headless emulator test.

## Building

- **Everything builds and runs in the container.** Use `make` from the repo root, which forwards there. For any other tool: `container/run.sh <command>`. Never install or call a compiler or a 3DO tool on the host.
- `make check` runs all that CI runs. After a drawing change, look at `build/smoke/*.png` too.
- To add a tool, edit `container/Dockerfile` and pin the version.

## Git workflow

1. **Never commit to `main`, and never push to it.** Every change arrives by pull request.
2. Start each task with its own branch and worktree:
   ```sh
   scripts/worktree new feat/title-screen   # prints the new directory
   ```
   Work only in that directory. Don't switch branches in an existing worktree, and don't touch another agent's.
3. Name branches `feat/`, `fix/`, `perf/`, `docs/` or `chore/`, then a short name. One purpose each. If you find something unrelated, note it in the pull request rather than fixing it there.
4. Before opening a pull request, rebase on `origin/main` and run `make check`.
5. Push the branch, and open the pull request with `gh pr create`, filling in the template. Report failures and skipped steps as they are.
6. Run the **pr-reviewer** agent on it and post its report as a comment, unedited. Fix each high finding. Fix or answer each of the others in writing. After three rounds with high findings still open, stop and ask the owner.
7. **Don't merge.** The owner merges.
8. After the merge: `scripts/worktree done feat/title-screen`.

Never force-push to `main`, and never use `--no-verify` or weaken a check to get past it. After a rebase, `git push --force-with-lease` on your own branch is fine.

**Changes to the rules get their own pull request**, with nothing else in it: `AGENTS.md`, `CLAUDE.md`, `.claude/`, `.githooks/`, `.github/`, `container/`.

## Code

- C89 everywhere: declarations first, `/* */` comments. Warnings in our code fail the build.
- `#include "stdio.h"`, never `<stdio.h>`, in anything built for the 3DO.
- No `float`, `double` or `long long`.
- Check every `Item`, `Err` and pointer that the OS returns.
- Comments say why, or what a number is based on.

## Never commit

- Portfolio OS or SDK files, such as the devkit's `takeme/System/`, headers or libraries. The image provides them.
- A 3DO BIOS, an ISO, or anything in `build/`.
- Art, sound or code without a licence that allows it.
