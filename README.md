# 3DO playground

Experiments with 2D and 3D game mechanics for the 3DO, on one disc. It boots to a menu: pick an experiment with up, down and A, and hold L and R and press X to come back. It's built on [3do-project-starter](https://github.com/benthepoet/3do-project-starter), which provides:

- a **Docker build** with [trapexit's 3do-devkit](https://github.com/trapexit/3do-devkit) and everything else pinned,
- **tests** on the PC and in a headless 3DO emulator, so an agent can see what it made,
- a **pull request workflow** with one branch and one worktree for each task,
- a **3DO skill** that teaches agents how the machine works.

## Quick start

You need Docker, `git`, `make` and, for pull requests, the [GitHub CLI](https://cli.github.com) (`gh`). You don't need a compiler, Wine or a 3DO BIOS.

```sh
scripts/setup    # git hooks, and the container image (several minutes, once)
make             # tests, then build/release/3do-playground.iso
make check       # everything CI runs
```

Then open `build/smoke/menu.boot.png` to see the menu running.

## Layout

| Path | What it is |
| --- | --- |
| `src/core/` | Game logic. No 3DO code, so it's tested on the PC |
| `src/platform/` | Display, input, time and 3D drawing: what the experiments share of the 3DO |
| `src/experiments/` | One file for each experiment |
| `src/main.c` | The menu, and the loop that runs the chosen experiment |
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

## Experiments

**Moving square.** The D-pad moves it, and A logs its position. The smallest experiment, to copy from.

**Flat-shaded 3D.** Solid shapes over a floor, one colour a face, and a camera to fly.

| Button | What it does |
| --- | --- |
| Up, down | Move forward and back |
| Left, right | Turn |
| L, R | Step sideways |
| A, B | Rise, sink |
| C with up or down | Look up and down |
| P | Spin the shapes, or stop them |
| C with P | Turn the shapes one step |
| X | Show or hide the time a frame takes: the worst of the last second, in milliseconds |

**Textured 3D.** A brick yard with a paved floor and crates, and the same camera. The 3DO can't correct perspective, so a picture on a slanted face bends. Near faces are split into smaller ones to hide that. The buttons are as above, except:

| Button | What it does |
| --- | --- |
| P | Turn the splitting off and on, to see the difference |
| C with P | Turn the camera a sixteenth of a circle |

You can fly through a crate. What is closest to the eye then turns blocky, and a frame can take twice as long. Now and then a piece of a wall close by turns blocky too.

**3D collision.** A yard of solid boxes to walk in, seen through your own eyes. You slide along what you bump into, walk up low steps, jump, and fall. The boxes that you push against or stand on light up. There are two ways up to the bridge: the steps, or two jumps.

| Button | What it does |
| --- | --- |
| Up, down | Walk forward and back |
| Left, right | Turn |
| L, R | Step sideways |
| A | Jump |
| C with up or down | Look up and down |
| P | Go back to the start |
| C with P | Turn a sixteenth of a circle |
| X | Show or hide the time a frame takes, as above |

**3D island.** A green island with a mountain, trees and a beach, and the sea around it. The camera and its buttons are those of the flat-shaded experiment, and it stays above the ground. These differ:

| Button | What it does |
| --- | --- |
| P | Stop the waves, or start them |
| C with P | Turn the camera a sixteenth of a circle |

**Textured island.** The same island with pictures on the ground: grass, sand, rock, and shallow water that ripples while the waves roll. The pictures are made when it opens, by `src/core/texture.c`. The ripples are only a change of palette. Towards the open sea the water gets darker and breaks up into see-through blocks, so that it fades into the sea behind it. A cell seen nearly edge-on is drawn in the picture's average colour.

Hold C and press X to change its trees between cards, one see-through picture each that always turns to face the camera, and solid ones of four flat sides.

Hold L and R and press P for fog, or none. Everything fades with distance, and ground from 56 units on isn't drawn. The 3DO has no fog of its own, so each picture has a palette for each of eight steps (`src/core/fog.c`).

**Overworld.** A group of islands, 320 units across, which is 16 times the area of the single one. It's the same code with a larger map (`src/core/world.c`), and always with tree cards. Only the map is kept for the whole world. The points to draw are worked out in blocks of 4 by 4 cells as they come near, and kept until others need the room. It starts in fog that ends 48 units away. Hold L and R and press P for 56, then 40, then no fog, where land appears a block at a time, from 56 units on. The nearer the end, the faster it runs. When pictures take too long, the fog comes in by itself, to 40 units at most, and goes out again when there is time. While the waves are stopped, it stays where you set it. Blocks whose land is more than 28 units away, measured to its middle, are drawn with cells twice as long, from a second map at half the detail. Uneven ground and shores keep their detail for longer, so you'll see some land change shape as you approach.

`src/platform/render3d.c` does the drawing, for other 3D experiments to use too.

## Adding an experiment

1. Copy `src/experiments/moving_square.c`, and give it a name and the three functions described in `experiment.h`: `open`, `frame` and `close`. Put its rules in `src/core/`, with a PC test.
2. Declare it in `src/experiments/experiment.h`, and add it to the table in `src/main.c`.
3. `close` must free everything. The game logs the bytes that are missing after it, such as `game: closed Moving square, lost 0 bytes`. An Item, such as an IOReq or a thread, may not show there: check by reading that each one is deleted.
4. Add a scenario that opens it, checks its screen, goes back to the menu, and expects 0 bytes lost.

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
| `make check` | Everything CI runs: `lint`, `test`, `iso`, `smoke` in the debug and the release build, and `repro` |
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
cd ../3do-playground-feat-title-screen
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
# Open the moving square and hold right for half a second. It moves 2 pixels a
# frame. The first two shots are one game loop apart (1 frame here, at 60 loops
# a second), so they show both screen buffers.
press 600:5:a
shot 950 start
shot 951 start-next
press 1000:5:a
press 1100:30:right
press 1200:5:a
shot 1250 moved
# The game still answers, so it hasn't hung.
press 1300:5:a

expect game: menu
expect game: open Moving square
expect game: pos 152 112
expect game: pos 212 112
expect game: pos 212 112
```

| Line | Means |
| --- | --- |
| `press FRAME:LENGTH:BUTTONS` | Hold these buttons. Names: `up down left right a b c p x l r`, with commas between |
| `shot FRAME LABEL` | The screen must match `<scenario>.LABEL.png`, pixel for pixel |
| `expect game: TEXT` | The game must log this line with `kprintf`. Together, the `expect` lines must be all the `game: ` lines it logs, in order |

Frames count from power-on, 60 a second. The menu is running by frame 300; a game that loads more starts later, so leave a margin. Runs repeat exactly, so any difference comes from a change to the game, the devkit or the emulator.

To add one, write the file, run `make smoke SCENARIO=<name>`, and look at the new pictures in `build/smoke/`. If they're right, run `make approve SCENARIO=<name>` and commit them.

When a picture differs, `make smoke` says how many pixels and where, and saves a `.diff.png` with the changes in white. If the change is what you wanted, approve it. The pull request then shows the old and new pictures side by side, so **look at them before you merge**: approving a wrong picture makes the test pass.

- Take shots when the screen is still, or at a moment that always comes on the same frame. After a change to loading times, a shot of something moving will differ.
- For each kind of still screen, have one scenario take three shots, one game loop apart, while the game keeps flipping buffers. The display has three buffers, and a fault in one shows only on every third loop. One loop is 1 frame if the game runs at 60 loops a second, as the menu and the moving square do, 2 at 30 and 3 at 20.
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
- [3do-docs](https://github.com/trapexit/3do-docs): the hardware specification, 3DO's developer talks and more
- [Portfolio OS source](https://github.com/trapexit/portfolio_os)
- [Opera emulator](https://github.com/libretro/opera-libretro)
- [The 3DO Community Discord](https://discord.com/invite/kvM9cQG)
