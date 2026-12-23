# Audio

Sources: [N] devkit notes, [S] SDK manuals, [T] 3DO's talks, [M] measured. See SKILL.md.

- Sound is made by a DSP that you program by loading ready-made **instruments** (`.dsp` files, on the disc in `System/Audio/dsp`) and connecting them. There's currently no tool for writing new DSP programs. [N]
- Output is 44,100 Hz, 16-bit stereo. [S]

## Formats

| Format | Ratio | Notes | Use for |
| --- | --- | --- | --- |
| **SDX2** (the manuals say "SQXD") | 2:1 | Better than raw 8-bit. Mono or stereo. Decoded by the DSP, at no CPU cost | Music, and most effects |
| ADP4 (Intel/DVI ADPCM) | 4:1 | Mono only, audibly worse | Many short effects, when memory is tight |
| 16-bit raw | 1:1 | | Very short or very clean sounds |

- 22,050 Hz mono SDX2 takes about 22 KB a second. It suits most effects. Use 11,025 Hz for rumbles and explosions. [M]
- **`ffmpeg` can't encode SDX2 or ADP4.** Use [3at](https://github.com/trapexit/3at), trapexit's audio tool. It is not in the devkit, so add it to `container/Dockerfile` at a pinned version when you need it. [N]

## Instruments

`SelectSamplePlayer()` in the Music library picks the right instrument for a loaded sample. Prefer it to guessing. [S] Common ones:

| Sample | Fixed 22,050 Hz | Fixed 44,100 Hz | Variable rate |
| --- | --- | --- | --- |
| SDX2 mono | `dcsqxdhalfmono.dsp` | `dcsqxdmono.dsp` | `dcsqxdvarmono.dsp` |
| SDX2 stereo | `dcsqxdhalfstereo.dsp` | `dcsqxdstereo.dsp` | |
| 16-bit mono | `halfmonosample.dsp` | `fixedmonosample.dsp` | `sampler.dsp` |

Variable-rate instruments cost more of the DSP. Use them only when pitch must change.

The DSP has 512 words of code, 256 variables and 13 input channels for samples, shared by everything that is playing. [T]

**Effects without samples.** Instruments such as `rednoise.dsp`, `filterednoise.dsp` and `sawenvsvfenv.dsp` make sound without a sample. They save RAM and never audibly loop, but take more of the DSP, which usually runs out first. `triangle_lfo.dsp` and `svfilter.dsp` shape other sounds. Low noise suits engines, wind and rockets; a slow oscillator on a filter's frequency gives helicopters. [T]

## Practice

- Order: `OpenAudioFolio`, load a mixer, load instruments, load samples, attach, connect to the mixer, start the mixer, start notes.
- **Keep the sum of all mixer gains within range.** Mixers add up and clip at 0x7FFF, which sounds terrible. With N voices, start each at 1/N. [S]
- **Clicks come from sudden changes in volume.** Ramp it with `envelope.dsp` instead of setting it. [T]
- Load every voice at start-up and reuse them. Decide what happens when all are busy; stopping the oldest works well. DSP resources run out before memory does, so check each load for errors.
- Load effects into RAM. Don't touch the disc for them in play.
- Stream long music (`soundspooler.h`, `soundfile.h`), and don't read other files while it plays.
- Give the thread that feeds the audio a higher priority than the game. It must never wait on drawing.
- To see DSP use on screen, turn on `sysload` in `AppStartup` (see `disc/README.md`). [N]
- Example: `$TDO_DEVKIT_PATH/src/bounce/bounce_sound.c`.
