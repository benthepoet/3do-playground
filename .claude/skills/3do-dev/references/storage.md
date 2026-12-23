# Disc and saves

Sources: [N] devkit notes, [S] SDK manuals, [T] 3DO's talks, [M] measured. See SKILL.md.

## Reading the disc

It's a 2x drive: about 300 KB/s at best, and seeks are slow. Load times are a design matter from the first day.

- Read **32 KB or more** at a time. [N][S]
- **A seek takes at least 100 ms, and up to a second.** [T]
- **Opening a file can need seeks of its own**, to find it in its directory, and your task waits. Open files a second or two before you need them. [T]
- For a large world, let neighbouring areas overlap, and start loading the next one when the player enters the overlap. (Patent US 5,577,180, in 3do-docs.)
- **Few files.** Join small files into one with a table of contents, read it whole, and split it in memory. [N][S]
- **Don't alternate between open files.** Each switch is a seek. To stream sound and data together, interleave them in one file (the DataStreamer libraries do this). [N][S]
- **Never assume a rate.** Buffer enough to ride out one lost rotation, 150 ms. Handle a late read as a glitch, not a crash. [N][S]
- Keep files that are used together in one directory. Name files that are read in sequence in ascending order. [S]
- Show something within a second or two, and let the player see progress on longer loads.
- Data that packs well loads faster compressed. `3ct` compresses on the PC, and the Compression folio (`compression.h`) unpacks on the 3DO. Time it: unpacking costs CPU.

Helpers: `LoadFile` in `blockfile.h` reads a whole file into memory of the type you name. `LoadCel` reads a cel. For async reads use `OpenDiskFile`, `CreateIOReq`, `SendIO`, `WaitIO`.

After an I/O call, check **both** results: [S]

```c
IOReq *io = (IOReq *)LookupItem(req);

err = DoIO(req, &info);
if (err >= 0)
    err = io->io_Error;
```

Disc reads go in whole blocks: ask the file for its block size (`CMD_STATUS`), and round buffers up to it. Allocate them as `MEMTYPE_DMA`.

Use **relative paths** (`gfx/hero.cel`). Never name a device. [S]

There's no Redbook (CD audio) access from Portfolio. Stream music from a file. [N]

## NVRAM saves

All games share one volume, `/NVRAM`, of **32 KB**. It's flat (no directories), and names are at most 31 characters. [S]

- Keep a save small, a few KB at most, and compress it.
- Name it `<Title> <save name>`, so that players can tell whose it is. [S]
- Start the file with a magic number, a version and a checksum. Check all three on load, and treat a bad save as missing, not as a crash.
- You can't ask for free space beforehand reliably. Try to create the file, and if that fails, delete the partial file, tell the player, and offer to delete old saves. [S]
- **Never delete another title's file without asking the player.** List only your own files on the load screen. [S]
- Never fail silently. [S]
- **Overwrite safely.** The devkit's `SaveDataFile` example deletes the old file first, so losing power in the middle loses both. Write a new file, read it back and check it, then delete the old one.
- After writing, set the file's length with `FILECMD_SETEOF`. Writing doesn't do it for you. [T] Ask for the block size with `CMD_STATUS`; don't assume that it's 1.
- Writes go in whole blocks, so pad the last. See `$TDO_DEVKIT_PATH/src/nvram/main.c`.
- Don't write during automated tests on a real console: NVRAM holds the owner's saves.
