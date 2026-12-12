# Xbox 360 porting status

This branch is a porting work area. It does **not** yet contain a playable Xbox 360 build.

## What the current source actually contains

The repository is a PAL PlayStation decompilation. The current Makefile targets a little-endian MIPS R3000 executable and links PSY-Q/PlayStation APIs. The checked-in C sources still contain many `INCLUDE_ASM` placeholders. In particular:

- `MAIN_T` is the only executable selected by the current Makefile.
- The README marks `MAIN_K` (tutorial) and `MAIN_G` (menu/gameplay) as not decompiled.
- Input, CD, audio, and video code still depend on PlayStation-specific routines.
- The original executable/data files are not in this repository; the upstream build workflow obtains encrypted binaries from a separate private repository.

A native Xbox 360 port therefore needs a separate platform layer and the missing original game code/data. The existing PS1 build must remain intact so decompilation work can continue.

## Port architecture

Keep the reverse-engineered game logic separate from platform services:

| Subsystem | Xbox 360 implementation target |
|---|---|
| Controller | XDK controller input; translate to the game's logical actions |
| Rendering | Xbox 360 Direct3D 9 / XDK graphics path; preserve the original vector/2D presentation |
| Audio effects | XAudio2 voices and buffers |
| Disc music | Read CD-DA sectors from the DVD drive and stream the PCM through an Xbox audio source voice |
| Timing | Fixed-step game update driven by the CD playback clock during a music level |
| Files | XContent/device storage for settings and any user-selected media |

Do not compile the PlayStation SDK calls into the Xbox target. Replace them behind narrow interfaces (input, graphics, sound, timing, and media) while retaining the original game rules.

## Disc-music implementation

**The intended feature is real audio-CD playback from the console's optical drive.** The Xbox backend will not depend on analog CD audio output or ask the dashboard to play a separate song.

A recent public Xbox 360 homebrew project, [360DiscScan](https://github.com/belomaxorka/360DiscScan), demonstrates a low-level path on modded hardware: query XAM media information, open `\\Device\\CdRom0`, issue MMC `READ TOC` (`0x43`) through `IOCTL_SCSI_PASS_THROUGH_DIRECT`, then read raw CD-DA sectors with MMC `READ CD` (`0xBE`). Its source is useful evidence that track enumeration and raw CD-DA sector reads are possible on an Xbox 360 homebrew runtime.

The new `xbox360/audio_cd/` directory starts an independent backend:

- `audio_toc.c/.h` validates the READ TOC response, converts MSF addresses to LBAs, identifies audio versus data tracks, and records exclusive track end LBAs.
- `tests/test_audio_toc.c` exercises a mixed-mode disc, track boundaries, invalid TOC headers, and malformed lead-out data.
- `README.md` documents the streaming and timing design plus the still-unimplemented hardware layer.

CD-DA sectors contain 2,352 bytes each: 44.1 kHz, stereo, signed 16-bit PCM, or 1,176 stereo frames per sector. The next backend step is to read a few sectors ahead into DMA-aligned buffers and queue them to an Xbox audio source voice. The game clock must be derived from the playing audio buffer/sample offset and the 75-sector-per-second disc timeline, with queued-buffer latency accounted for. This clock—not an unrelated wall timer—must drive beat/obstacle timing.

### Disc-music completion gates

1. Detect an inserted audio CD and retrieve its TOC.
2. List only audio tracks; safely skip data tracks on mixed-mode discs.
3. Stream raw CD-DA sectors from the DVD drive into the Xbox audio mixer.
4. Implement track selection, start/stop, pause/resume, and seek.
5. Derive a monotonic music position from the actual stream, including queued audio latency.
6. Handle drive errors, disc removal, end-of-track, and underruns.
7. Verify all of the above with physical audio CDs on a real Xbox 360.

The TOC parser is host-tested, but the SCSI pass-through, DMA allocation, XAM hot-removal detection, XAudio2 streaming, resampling, and hardware playback are **not implemented or verified yet**. Do not report CDDA as complete until the full path plays a CD through the game's audio output and gameplay timing is checked against it.

## Xbox 360 instruction graphics

When the tutorial/menu assets and their logic are available, replace PlayStation controller glyphs with Xbox 360 glyphs and update the text/layout for a 16:9 720p presentation. The artwork should explain the same original actions, not invent new gameplay controls. The current branch cannot make this change in the original tutorial yet because `MAIN_K` is not present/decompiled in this repository.

## Microsoft XDK project bootstrap

The repository now includes `vib360_xbox360.sln` and `xbox360/VibRibbon360.vcxproj`, using the Visual Studio 2010 / Microsoft XDK `Xbox 360` platform and its `2010-01` toolset. The first bootstrap title initializes the XDK Direct3D device and polls the Xbox controller. It is a toolchain/deployment smoke-test app, **not** the Vib-Ribbon game.

The post-build event calls `xbox360/deploy-neighborhood.cmd`. That script uses the XDK's `xbcp.exe` to copy the generated `default.xex` to `Hdd1:\\VibRibbon360.xex`, optionally specifying the XDK `DefaultConsole` value. It does not reboot or launch the console. See [xbox360/BUILDING.md](xbox360/BUILDING.md) for setup.

This project has not yet been compiled with the user's installed XDK, because that proprietary toolchain and console are not available in this environment. Its first local build must confirm the exact XDK linker/XEX-image settings and Neighborhood transfer. Do not treat the project file existing as proof of a successful XEX build.

## Build and test gates

A port is not considered complete until all of these pass:

- Build a native Xbox 360 XEX using the Xbox 360 XDK (not the MIPS Makefile).
- Boot and reach the title/menu on a real Xbox 360.
- Verify controller prompts and every gameplay action.
- Complete a full level with stable audio/gameplay synchronization.
- Test audio-CD insertion, track selection, playback position, pause/resume, and disc removal on hardware.
- Verify the updated instruction screens show Xbox 360 controls.
- Retain a reproducible build script and deployment instructions for Xbox 360 Neighborhood.

The host-side TOC parser test can be run with a C compiler:

```sh
cc -std=c11 -Wall -Wextra -Werror xbox360/audio_cd/audio_toc.c xbox360/audio_cd/tests/test_audio_toc.c -o test_audio_toc
./test_audio_toc
```

## Important

This branch is an engineering plan and separation point only. It does not include copyrighted PS1 executable data, original music, or extracted game assets. Supply data only from a copy you own and follow the applicable rights and project licensing.
