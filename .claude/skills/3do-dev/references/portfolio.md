# Portfolio OS, input and timing

Sources: [N] devkit notes, [S] SDK manuals, [T] 3DO's talks, [M] measured. See SKILL.md.

Portfolio is a real preemptive OS with memory protection. You can't replace it, and user programs can't touch hardware registers. [N]

## Items and errors

- Most resources are **Items**: a positive handle for a screen, thread, I/O request, semaphore and so on. Below 0 it is an error.
- `Err` below 0 is an error. `PrintfSysErr(err)` prints what it means. Do this from the first day; "black screen" is nearly always an ignored error.
- Every call into the OS has a cost. Create Items once at start-up, not each frame. [N]
- A task only fully owns the Items it created. Calls on your own Items are also faster. [N]
- Free what you allocate, in reverse order, when a mode or level ends. [S]

## Waiting

A tight loop starves lower-priority tasks and can stall the disc or audio code you depend on. [S]

| To wait for | Use |
| --- | --- |
| The next frame | `WaitVBL(req, 1)` |
| A time | `SleepMSec`, `SleepUSec` (`timerutils.h`) |
| Input, in a menu | `GetControlPad(1, TRUE, &data)` (`event.h`) |
| I/O | `WaitIO`, or `SendIO` and a signal |
| Another thread | `WaitSignal`, `WaitPort`, a semaphore |

`CreateVBLIOReq` makes a new Item each time. Make one and keep it.

## Input

- `InitControlPad(n)` once, then `DoControlPad(pad, &buttons, continuous)` each frame. Buttons in `continuous` are reported while held; the rest once for each press.
- Buttons: D-pad, A, B, C, L, R, X (stop) and P (play/pause). Players expect P to pause.
- Read the pad once a frame, turn it into game actions, and pass those to `src/core/`. Don't let `Control*` constants into the core.
- **Read the pad as late as you can**, just before you use it. New data arrives part of the way through each field, as early as line 40, and later with more devices attached. Reading it straight after the flip gives you the previous field's, and players can feel that 1/60 s. [T]
- When your program regains the input focus, ignore buttons that were already down. When it loses it, act as if all were released. [T] This matters only if you listen to the Event Broker yourself.
- A pad may be unplugged. Handle an error from the call.
- Pads daisy-chain, and other devices exist (mouse, light gun). `event.h` covers them.

## Timing

- NTSC runs at 60 fields a second and PAL at 50. [S] Don't write 60 into game speed without deciding what PAL does.
- Choose deliberately what a missed frame does. A fixed step for each drawn frame slows down; stepping by the vertical blanks that passed keeps speed but looks less smooth.
- Never use a CPU loop as a delay. [S]
- `GetUSecTime` is good for measuring.
- For work too long for one frame, split it over several, with a budget. A whole second of simulation in one step is a visible freeze.

## Threads

Most games need one main task, and a thread only for audio or streaming.

- A thread shares memory with its parent but **not Item ownership**. It must open the folios and devices it uses itself, such as `OpenGraphicsFolio`, `OpenAudioFolio`. [N]
- To pass arguments, use `CREATETASK_TAG_ARGC` and `CREATETASK_TAG_ARGP` with `CreateItem`; `CreateThread` has no parameter for them. [N]
- With `CREATETASK_TAG_SP`, pass the **top** of the stack: `(char *)stack + size`. [N]
- Set priorities explicitly. Never rely on the order tasks happen to run in. [S]
- Protect shared data with semaphores or messages. To say only "it's ready", a signal is quicker than a message. [T]
- One signal can stand for several messages, so empty the port each time you wake. [T]

## Also

- Don't modify running code, jump into the OS, or read low memory. [S]
- `LoadProgram` starts another executable from the disc. It's a clean way to split a large title and get all its memory back.
