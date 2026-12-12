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
| Disc music | A dedicated CD-audio source/player, if the supported XDK drive/media APIs expose track playback or PCM reads; otherwise an explicitly selected user-provided audio source is required |
| Timing | Fixed-step game update driven by the Xbox 360 frame/timer APIs |
| Files | XContent/device storage for settings and any user-selected media |

Do not compile the PlayStation SDK calls into the Xbox target. Replace them behind narrow interfaces (input, graphics, sound, timing, and media) while retaining the original game rules.

## Disc-music requirements

The defining feature is music from an inserted audio CD, not merely playing a bundled soundtrack. The implementation must:

1. Detect whether an audio CD is present.
2. Enumerate audio tracks and their lengths.
3. Start, stop, pause, resume, and seek the selected track.
4. Obtain a stable playback position for level timing.
5. Handle disc removal, track changes, and unsupported/mixed-mode discs without crashing.

This is a research/implementation gate: do not claim CDDA support until it has been tested on a real Xbox 360 with the intended XDK/homebrew runtime. Playing an extracted WAV/MP3 file is a fallback, not equivalent disc-music support.

## Xbox 360 instruction graphics

When the tutorial/menu assets and their logic are available, replace PlayStation controller glyphs with Xbox 360 glyphs and update the text/layout for a 16:9 720p presentation. The artwork should explain the same original actions, not invent new gameplay controls. The current branch cannot make this change in the original tutorial yet because `MAIN_K` is not present/decompiled in this repository.

## Build and test gates

A port is not considered complete until all of these pass:

- Build a native Xbox 360 XEX using the Xbox 360 XDK (not the MIPS Makefile).
- Boot and reach the title/menu on a real Xbox 360.
- Verify controller prompts and every gameplay action.
- Complete a full level with stable audio/gameplay synchronization.
- Test audio-CD insertion, track selection, playback position, pause/resume, and disc removal on hardware.
- Verify the updated instruction screens show Xbox 360 controls.
- Retain a reproducible build script and deployment instructions for Xbox 360 Neighborhood.

## Important

This branch is an engineering plan and separation point only. It does not include copyrighted PS1 executable data, original music, or extracted game assets. Supply data only from a copy you own and follow the applicable rights and project licensing.
