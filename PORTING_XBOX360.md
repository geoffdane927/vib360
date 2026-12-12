# Xbox 360 port status

This branch now contains a native Xbox 360 game implementation under `xbox360/src/`. It is no longer just a D3D/controller smoke test. It is still an **in-progress port/reimplementation**, not a verified release: the public PS1 decompilation does not contain the original gameplay executable, tutorial executable, or all of the assets needed for a bit-faithful port.

## Source limitation

The original repository is a PAL PlayStation decompilation. Its Makefile builds a little-endian MIPS R3000 executable through PSY-Q. The public source still contains many `INCLUDE_ASM` placeholders; `MAIN_K` (tutorial) and `MAIN_G` (menu/gameplay) are not decompiled. Original executable/data files are not in this repository.

The Xbox target therefore has its own native game loop and platform services. It preserves the recognizable Vib-Ribbon rules and presentation while the original game code/data remain unavailable. It does not compile PlayStation SDK calls into the Xbox executable.

## Native game implementation

The Xbox project now includes:

- 720p Direct3D 9 vector rendering with a batched line/quad renderer and a small bitmap font.
- Title, mode menu, four-page controller tutorial, analysis screen, gameplay, pause, and results screens.
- Vibri-style auto-running line course with block, loop, wave, and pit obstacles.
- Correct Xbox mappings: **LB = block, RB = loop, X = wave, D-pad Down = pit**. Combined obstacles require both inputs on the same frame.
- Timing windows, score/combo, Queen Vibri bonus form, rabbit-to-frog-to-worm degradation, recovery, and game-over on a hit while in worm form.
- A deterministic demo course with an original generated 120-BPM loop and synthesized hit/miss tones when no CD track is selected.
- Audio-CD track selection and waveform-derived obstacle charts for the selected audio track.\n- Demo and CD playback clocks based on XAudio2 sample counts, with pause/resume.

The CD course analyzer reads the selected track before playback and builds timed events from per-sector RMS level, positive energy change, and a simple high-frequency/brightness estimate. Events are placed ahead of Vibri so the obstacle reaches the player on the corresponding music time. This is a native approximation of the game's music-to-course behavior; it is not claimed to reproduce NanaOn-Sha's original proprietary analysis algorithm.

## Audio-CD backend

The Xbox backend is now implemented in `xbox360/src/audio_cd.cpp`:\n\nThe native game also includes an original, generated 120-BPM demo music loop with synthesized hit/miss feedback tones. The demo-course event clock is driven by the XAudio2 voice sample count, so the obstacle chart and music loop stay aligned while paused or resumed.

1. Open `\\Device\\CdRom0`.
2. Issue MMC `READ TOC` (opcode `0x43`) through the Xbox kernel's `NtDeviceIoControlFile` export and `IOCTL_SCSI_PASS_THROUGH_DIRECT`.
3. Parse the TOC and expose audio tracks only, excluding data tracks.
4. Pre-analyze the selected track in small per-frame steps so the menu can show progress rather than blocking for the entire scan.
5. Stream raw CD-DA sectors using MMC `READ CD` (opcode `0xBE`) into four aligned buffers.
6. Feed the buffers to an XAudio2 PCM source voice from a worker thread.
7. Support track start, stop, pause, resume, and a playback clock based on XAudio2's played sample count.

CD-DA is 44.1 kHz, stereo, signed 16-bit PCM. Each 2,352-byte sector contains **588 stereo sample frames**; 75 sectors are one second. The playback clock uses 44,100 sample frames per second.

The implementation follows the publicly available Xbox 360 optical-drive approach demonstrated by [360DiscScan](https://github.com/belomaxorka/360DiscScan), but this branch has its own implementation. The low-level drive commands, XAudio2 queue, and audio timing have **not yet been verified on the user's physical Xbox 360**. Disc removal and read failures stop playback; complete hot-removal recovery and exhaustive underrun behavior remain outstanding.

## Project and deployment

- `vib360_xbox360.sln`: Visual Studio 2010 solution.
- `xbox360/VibRibbon360.vcxproj`: Microsoft Xbox 360 XDK project.
- `xbox360/src/main.cpp`: native vector renderer and application loop.
- `xbox360/src/game.cpp/.h`: gameplay state and rules.
- `xbox360/src/audio_cd.cpp/.h`: CD-DA access, analysis, and XAudio2 streaming.
- `xbox360/audio_cd/audio_toc.cpp/.h`: platform-independent TOC parser.
- `xbox360/deploy-neighborhood.cmd`: post-build XEX copy using `xbcp`.

The project has not been built with the proprietary XDK in this environment and has not been run on hardware. Do not treat the project file or source code as proof of a successful XEX build. See [xbox360/BUILDING.md](xbox360/BUILDING.md).

## Remaining port work before hardware debugging

- Replace the approximate player drawing/animation with the complete Vibri animation set and improve the original ribbon/obstacle geometry.
- Recreate the original title/menu flow, course/difficulty selection, and all tutorial dialogue/art from authorized source material.
- Add the original built-in song courses and their course data if legally supplied; they are not present in this public repository.
- Improve the audio-to-obstacle analysis and difficulty mapping against reference gameplay.
- Add original-style voice/sound effects and score/result presentation.
- Complete drive removal/reinsert recovery, error handling, and audio underrun recovery.
- Finish the native XDK build configuration and then verify a complete audio-CD run on a real Xbox 360.

The user's requested order is to complete the port first and debug afterward. This branch is being developed toward that goal; no hardware-debugging success is claimed.

## Host parser test

The independent TOC parser test can be run with a C compiler:

```sh
cc -std=c11 -Wall -Wextra -Werror xbox360/audio_cd/audio_toc.c xbox360/audio_cd/tests/test_audio_toc.c -o test_audio_toc
./test_audio_toc
```
