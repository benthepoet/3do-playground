# 3DO project starter

A starting point for 3DO games written with AI agents. It gives you:

- a small working program: a square you move with the D-pad,
- a **Docker build** with [trapexit's 3do-devkit](https://github.com/trapexit/3do-devkit) and everything else pinned,
- **tests** on the PC and in a headless 3DO emulator, so an agent can see what it made,
- a **pull request workflow** with one branch and one worktree for each task,
- a **3DO skill** that teaches agents how the machine works.

## Quick start

You need Docker, `git`, `make` and, for pull requests, the [GitHub CLI](https://cli.github.com) (`gh`). You don't need a compiler, Wine or a 3DO BIOS.

```sh
scripts/setup    # git hooks, and the container image (several minutes, once)
make             # tests, then build/release/3do-starter.iso
make check       # everything CI runs
```

Then open `build/smoke/move-right.moved.png` to see the game running.

## Starting your own project

1. This repo is a GitHub template. On its page, press **Use this template** and create your repo. The steps below call it `my-game`; use your own name in its place.
2. If your `gh` login uses a fine-grained token, give it access to the new repo: write for Contents, Pull requests and Workflows, and read for Actions.
3. Clone the repo and run `scripts/setup` in it. A clone doesn't turn the git hooks on, so do this in every fresh clone.
4. `main` already has its first commit, so everything you change goes through a pull request, even the first change:
   ```sh
   scripts/worktree new chore/name-project
   cd ../my-game-chore-name-project
   ```
   Set `NAME` in `project.mk`, then commit, push and open the pull request, as in [Workflow](#workflow).
5. Once CI has run on that pull request, add a ruleset for `main` on GitHub: require a pull request and the `check` job, and block force pushes. The template doesn't bring one with it. The local hooks are only a reminder; the ruleset is the real protection. On GitHub Free, rulesets work only in public repos. A private repo needs a paid plan, or else only the hooks guard `main`.
6. Replace the example in `src/`, and `tests/`, including `tests/scenarios/`, with your game. Choose your game's licence: see [Licences](#licences).

## Layout

| Path | What it is |
| --- | --- |
| `src/core/` | Game logic. No 3DO code, so it's tested on the PC |
| `src/platform/` | Display, input, sound, storage: all that touches the 3DO |
| `src/main.c` | The main loop, joining the two |
| `tests/` | PC tests. Each `test_*.c` is one program |
| `tests/scenarios/` | Emulator tests, each with its approved pictures |
| `disc/` | Files copied onto the disc. See [disc/README.md](disc/README.md) |
| `project.mk` | The project's name and stack size |
| `Makefile`, `build.mk` | `Makefile` forwards into the container, where `build.mk` does the work |
| `container/` | The Docker image and the scripts that build and run it |
| `tools/emu/` | The headless emulator, and the program that plays the scenarios |
| `tools/sdkdoc.py` | Searches the 3DO SDK manuals |
| `tools/armcc.sh` | Runs the compiler, and turns our warnings into errors |
| `scripts/` | `setup` and `worktree` |
| `AGENTS.md` | The rules agents follow. `CLAUDE.md` loads it |
| `.claude/skills/3do-dev/` | The 3DO skill |
| `.claude/agents/pr-reviewer.md` | The reviewer agent |
| `.githooks/`, `.github/` | Guards for `main`, CI, and the pull request template |

New `.c` files in `src/` or one directory below it are picked up by themselves.

## Building

Run `make` on the host. It starts the container and runs the same target there. The build refuses to run outside it.

| Command | Does |
| --- | --- |
| `make` | PC tests, then the ISO |
| `make iso` | The ISO only |
| `make iso DEBUG=1` | Unoptimised, with stack checks, in `build/debug/` |
| `make test` | PC tests, and the tests of the scenario runner |
| `make smoke` | Plays every scenario in headless Opera, and compares the screens with the approved pictures. Leaves logs and pictures in `build/smoke/` |
| `make approve` | Saves the current screens as the approved pictures |
| `make repro` | Builds twice and requires identical ISOs |
| `make lint` | Checks the shell scripts |
| `make check` | Everything CI runs: `lint`, `test`, `iso`, `smoke` and `repro` |
| `make run` | Opens the ISO in RetroArch on your own machine. Needs RetroArch with the Opera core |
| `make shell` | A shell in the container |
| `make clean` | Deletes `build/` |

For any other tool, use `container/run.sh`:

```sh
container/run.sh 3it to-cel --help
container/run.sh python3 tools/sdkdoc.py DrawCels
```

### The container

`container/Dockerfile` pins the base image by digest, the Debian packages by date, and the devkit and emulator by commit. The image's tag is a hash of that file, so changing it makes a new image, and an old one is never used by mistake. `container/run.sh` builds the image if it's missing.

It holds:

- the 3do-devkit: Norcroft ARM C 4.91, the Portfolio 2.5 libraries and headers, `3it`, `3dt`, `3ct`, `modbin`, all the manuals, and sample code,
- the Opera emulator, with an open boot ROM built in,
- gcc for the PC tests.

It's an x86-64 image. On an Apple silicon Mac Docker has to emulate it, which is slower and hasn't been tried.

**Don't push the image to a public registry.** It contains Portfolio OS and SDK files, and so does every ISO. This repo holds none of them, and CI uploads only logs and pictures.

To update the devkit, change `DEVKIT_COMMIT` in its own pull request, then test on a real console.

### Messages you can ignore

`3dt pack` warns that `ns.privdevice`, `debugger.privfolio` and `what` have development signatures. They're debugging files from the devkit's base disc, not part of your program.

## Workflow

Each task gets one branch, one worktree and one pull request. Several agents can then work at once without getting in each other's way.

```sh
scripts/worktree new feat/title-screen
cd ../3do-project-starter-feat-title-screen
# work, commit, and check
make check
git push -u origin feat/title-screen
gh pr create
# review, fix, and the owner merges
scripts/worktree done feat/title-screen
```

- `new` branches from the latest `main` into a directory beside this one.
- `done` removes the worktree and the branch, but only if the work is in `main`. It recognises squash merges by asking GitHub.
- `list` shows all worktrees.
- Each worktree has its own `build/`. They share the container image.

Who does what:

| Role | Does |
| --- | --- |
| Agent | Builds the change, runs `make check`, opens the pull request |
| `pr-reviewer` agent | Tries to find what's wrong, and reports. Never edits |
| CI | Runs `make check` in the same container |
| You | Decide, test on hardware, and merge |

### With Claude Code

Start `claude` in the repo and give it a task, such as "Add a title screen". `CLAUDE.md` loads the rules, and the skill loads itself for 3DO work. For a review, say "Run the pr-reviewer agent on PR 12".

### With other agents

`AGENTS.md` is plain Markdown that many tools read by themselves. The skill and the reviewer are Markdown too: point your tool at the files.

## The 3DO skill

[`.claude/skills/3do-dev/`](.claude/skills/3do-dev/SKILL.md) has the rules that matter most, and a reference for each topic: [CPU and memory](.claude/skills/3do-dev/references/cpu-and-memory.md), [graphics](.claude/skills/3do-dev/references/graphics.md), [storage](.claude/skills/3do-dev/references/storage.md), [audio](.claude/skills/3do-dev/references/audio.md), [Portfolio OS](.claude/skills/3do-dev/references/portfolio.md), [toolchain](.claude/skills/3do-dev/references/toolchain.md) and [testing](.claude/skills/3do-dev/references/testing.md). It's good reading for people too.

Its main sources are marked in the text:

- the **[3do-devkit development notes](https://github.com/trapexit/3do-devkit/tree/master/docs/devnotes)**, the community's collected knowledge. **Read these first.**
- the original 3DO SDK manuals, also [online at 3dodev.com](https://3dodev.com/documentation),
- measurements from a Micropolis port, many on a real FZ-1.

When you learn something on real hardware, add it to the skill in a pull request.

## Emulator tests

A scenario plays the real disc in headless Opera, presses buttons, and checks what's on the screen and in the debug log. Each is a text file in `tests/scenarios/`:

```
# Hold right for half a second. The square moves 2 pixels a frame.
shot 950 start
shot 951 start-next
press 1000:5:a
press 1100:30:right
press 1200:5:a
shot 1250 moved
press 1300:5:a

expect game: ready
expect game: pos 152 112
expect game: pos 212 112
expect game: pos 212 112
```

| Line | Means |
| --- | --- |
| `press FRAME:LENGTH:BUTTONS` | Hold these buttons. Names: `up down left right a b c p x l r`, with commas between |
| `shot FRAME LABEL` | The screen must match `<scenario>.LABEL.png`, pixel for pixel |
| `expect game: TEXT` | The game must log this line with `kprintf`. Together, the `expect` lines must be all the `game: ` lines it logs, in order |

Frames count from power-on, 60 a second. The starter is running by frame 300; a game that loads more starts later, so leave a margin. Runs repeat exactly, so any difference comes from a change to the game, the devkit or the emulator.

To add one, write the file, run `make smoke SCENARIO=<name>`, and look at the new pictures in `build/smoke/`. If they're right, run `make approve SCENARIO=<name>` and commit them.

When a picture differs, `make smoke` says how many pixels and where, and saves a `.diff.png` with the changes in white. If the change is what you wanted, approve it. The pull request then shows the old and new pictures side by side, so **look at them before you merge**: approving a wrong picture makes the test pass.

- Take shots when the screen is still, or at a moment that always comes on the same frame. After a change to loading times, a shot of something moving will differ.
- For each kind of still screen, have one scenario take two shots, one game loop apart, while the game keeps flipping buffers. The display has two buffers, and a fault in one shows only on every other loop. One loop is 1 frame if the game runs at 60 loops a second, as the starter does, 2 at 30 and 3 at 20.
- End with a press that makes the game log something. A game that hung on the last screen would otherwise pass.
- Start other debug output with something else than `game: `, and scenarios ignore it.
- This compares what Opera draws. It can't show overscan, colours on a CRT, or frame times on a console. It may also miss flicker and tearing from drawing on the screen that is on show, because a shot shows only one moment.

## Testing on a console

Opera is close to the hardware, but it isn't the hardware. It undercharges for some drawing, and it has run a build that a real FZ-1 would not load. Before a release, and after changes to drawing, loading or the toolchain, run `build/release/<NAME>.iso` on a console from an optical drive emulator or a disc. The build signs it, as retail consoles need.

## When something fails

| Problem | Try |
| --- | --- |
| `permission denied` from Docker | Add yourself to the `docker` group, or use Docker Desktop |
| `Undefined symbol '_dmul'`, `'_ll_mul'` at link | The code uses `float`, `double` or `long long`. The devkit has no support for them. Use fixed point |
| `warnings are errors here` | Fix the warning above that line |
| A scenario fails | Read its message, then `build/smoke/<scenario>.log.txt` and the pictures beside it. See [Emulator tests](#emulator-tests) |
| `no commits on main` | Work on a branch: `scripts/worktree new <branch>` |
| `git` fails inside the container | Expected in a worktree. Use `git` on the host |

More symptoms and causes are in [testing.md](.claude/skills/3do-dev/references/testing.md).

## Licences

- **The starter is under the [MIT licence](LICENSE)**, except for the file below. MIT puts no limits on how you license your own game.
- **`tools/emu/oprun.c` is GPL-3.0-or-later** ([text](tools/emu/COPYING)). It comes from [micropolis-3do](https://github.com/benthepoet/micropolis-3do). It's a test tool that runs on the PC, and no part of it goes into your game or onto the disc.

Neither licence covers what the container brings in. None of it is in this repo:

- **The devkit, its libraries and Portfolio OS belong to their owners, and parts of them are on every disc you build.** This repo gives you no right to distribute or sell those discs. That's a separate question, so get advice before you release one.
- **The Opera emulator** has its own licence, which forbids commercial use without its owners' approval. Read `/opt/opera/LICENSE` in the container before using it for a commercial game. Its built-in boot ROM is GPL-2.0. Neither goes on the disc.

For your own game:

1. Move the starter's MIT text to another file, such as `LICENSE.starter`, and put your own licence in `LICENSE`.
2. Update this section to match.
3. Keep the MIT notice with the source, and include it with the built game too, for example in a text file on the disc. The game contains the starter's code for as long as you use any of it.

## Links

- [3do-devkit](https://github.com/trapexit/3do-devkit) and its [development notes](https://github.com/trapexit/3do-devkit/tree/master/docs/devnotes)
- [3dodev.com](https://3dodev.com): documentation, tools and file formats
- [Portfolio OS source](https://github.com/trapexit/portfolio_os)
- [Opera emulator](https://github.com/libretro/opera-libretro)
- [The 3DO Community Discord](https://discord.com/invite/kvM9cQG)
