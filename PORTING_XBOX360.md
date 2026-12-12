# Xbox 360 port status

This branch contains a native Xbox 360 game implementation under `xbox360/src/`. It is no longer a D3D/controller smoke test. It remains an **in-progress reimplementation**, not a verified one-to-one port: the original disc assets, course scripts, and full presentation are not included in this branch.

## Source limitation

The `open-ribbon/open-ribbon` base repository is a PAL PlayStation decompilation with many `INCLUDE_ASM` placeholders; `MAIN_K` (tutorial) and `MAIN_G` (menu/gameplay) are not decompiled there. A separate public project, [PawiX25/revib](https://github.com/PawiX25/revib), now decompiles all four executables byte-identically and is used as a behavioral reference. Its repository has no declared license, so no source code has been copied. Neither source repository includes the user's licensed game-disc asset data.

The Xbox target therefore has its own native game loop and platform services. The full decompilation is used only as a behavioral reference for controls, scoring, form progression, and course modes. Its code is not copied into this branch; the Xbox implementation is independently written and does not compile PlayStation SDK calls into the Xbox executable.

## Native game implementation

The Xbox project includes:

- 720p Direct3D 9 shader-based vector rendering with a batched line/quad renderer and a small bitmap font. The pre-build step compiles the vertex/pixel shaders with the XDK `fxc.exe`.
- Title, course menu, five-page controller tutorial with an Xbox controller diagram, sound/vibration options, audio-analysis screen, gameplay, pause, results, and replay screens.
- An animated Vibri-style line character with Rabbit, Queen, Frog, and Worm forms.
- A ribbon course with block, loop, wave, pit, and combined obstacles.
- Xbox mappings: **LB/LT = block, RB/RT = loop, D-pad Up/Down = pit, Y/A = wave**. Combined obstacles accept their required actions sequentially within the timing window.
- Approximately 0.2-second timing windows, early-press bonuses, single/double road scoring, a ten-hit chain bonus, Queen-form score doubling, 18-hit evolution, staged form degradation, and game-over after the final Worm stage.
- Nine course modes: Bronze, Silver, Gold, One Track, All Tracks (shuffled), Speed Courses 1–3, and In Order (automatic play), plus the five-page tutorial and an Options screen. Bronze/Silver/Gold are player-controlled home-course tiers; generated demo music and procedural charts are placeholders for the original game-disc tracks and `system3.fsl` course scripts. All Tracks and One Track are player-controlled; only In Order is autoplay.
- Speed courses accelerate toward their course-specific target speeds and rank by fastest completion time; In Order plays the disc tracks sequentially and automatically hits the charted roads.
- Controller vibration on misses, toggleable sound effects and vibration options, and a three-place high-score table per course retained for the running game session.
- A deterministic demo course with an original generated 120-BPM music loop and synthesized hit/miss tones.
- Audio-CD track selection, PS1-structured onset analysis, and deterministic estimated FSL-style obstacle charts for the selected audio track.
- Demo and CD playback clocks based on XAudio2 sample counts, with pause/resume.

The CD course analyzer reads the selected track before playback on a dedicated worker thread and builds timed events from 22.05 kHz mono audio in 128-sample blocks. Its rolling short/long energy accumulators, strongest-peak selection per script window, 1.5x candidate replacement rule, and two-road-period cue delay follow the decompiled PS1 `OnsetModule` / `PeakPicker` control flow. Road types are no longer guessed from bass/treble energy: `custom_course.cpp` supplies twelve estimated difficulty tiers with fixed repeating patterns, cumulative weighted distributions, deterministic LCG selection, per-track starting difficulty, and progressive obstacle-speed scaling. The obstacle enum mapping and weighted-pick mechanics follow the documented FSL format. The actual retail `SYSTEM3.FSL` table values are not included, so periods, patterns, probabilities, speed curves, and random start selection are approximations rather than PS1-identical data. Analysis is completed before playback; the PS1's eight-second delayed stream is not reproduced.

## Audio-CD backend

The Xbox backend is implemented in `xbox360/src/audio_cd.cpp`:

1. Open `\\Device\\CdRom0` and use the MMC table of contents as the authoritative source for audio-track discovery.
3. Issue MMC `READ TOC` (opcode `0x43`) through the Xbox kernel's `NtDeviceIoControlFile` export and `IOCTL_SCSI_PASS_THROUGH_DIRECT`.
4. Parse the TOC and expose audio tracks only, excluding data tracks.
5. Pre-analyze the selected track on a dedicated worker thread so the menu can show progress without blocking rendering or input.
6. Stream raw CD-DA sectors using MMC `READ CD` (opcode `0xBE`) into four aligned buffers.
7. Feed the buffers to an XAudio2 PCM source voice from a worker thread.
8. Support track selection, start, stop, pause, resume, and a playback clock based on XAudio2's played sample count.

CD-DA is 44.1 kHz, stereo, signed 16-bit PCM. Each 2,352-byte sector contains **588 stereo sample frames**; 75 sectors are one second. The playback clock uses 44,100 sample frames per second.

The implementation follows the publicly available Xbox 360 optical-drive approach demonstrated by [360DiscScan](https://github.com/belomaxorka/360DiscScan), but this branch has its own implementation. The low-level drive commands, XAudio2 queue, and audio timing have **not yet been verified on the physical Xbox 360**. Disc read failures stop playback; full hot-removal/reinsert recovery and exhaustive underrun behavior remain outstanding. The game loop no longer performs full-track analysis or blocking sector batches on the render/input thread.

## Project and deployment

- `vib360_xbox360.sln`: Visual Studio 2010 solution.
- `xbox360/VibRibbon360.vcxproj`: Microsoft Xbox 360 XDK project.
- `xbox360/src/main.cpp`: native vector renderer and application loop.
- `xbox360/src/game.cpp/.h`: gameplay state and rules.
- `xbox360/src/audio_cd.cpp/.h`: CD-DA access, PS1-structured onset analysis, demo music, and XAudio2 streaming.
- `xbox360/src/custom_course.cpp/.h`: estimated FSL-style difficulty tiers, fixed patterns, and deterministic weighted obstacle selectors.
- `xbox360/tools/test_custom_course.cpp`: standalone regression test for deterministic course selection and monotonic difficulty.
- `xbox360/audio_cd/audio_toc.cpp/.h`: platform-independent TOC parser.
- `xbox360/deploy-neighborhood.cmd`: post-build XEX copy using `xbcp`.

The project has not been built with the proprietary XDK in this environment and has not been run on hardware. Do not treat the project file or source code as proof of a successful XEX build. See [xbox360/BUILDING.md](xbox360/BUILDING.md).

## Remaining port work before hardware debugging

- Replace the approximate character drawing with the original Vibri models and complete animation set; add the original ribbon/obstacle geometry. The model and animation formats are documented and the full `revib` decompilation provides code-level reference, but the actual model, animation, font, course, and `system3.fsl` data must be extracted from a user-supplied copy of the original game disc.
- Recreate the original title/menu artwork and tutorial dialogue/art from authorized source material.
- Add original built-in song courses and course data if legally supplied; they are not present in this public repository.
- Tune the estimated custom-CD FSL tables against reference PS1 gameplay; the onset/peak-picker logic is ported structurally, but the retail table values and eight-second playback delay are still missing.
- Add the original voice samples and full original sound-effect set; current hit/miss tones are generated.
- Complete drive removal/reinsert recovery and exhaustive audio underrun handling.
- Finish the native XDK build configuration before beginning the hardware-debugging phase.
- The three-place per-course high-score table is retained in memory for the running game session, matching the original loader's in-session game record; it is not written to HDD/USB.

The requested order is implementation first, debugging second. The current branch is not yet at the debugging stage: original graphics, animation, course scripts, audio assets, full title/menu flow, and verified XDK integration remain outstanding. No hardware-debugging success is claimed.

## Host parser test

The independent TOC parser test can be run with a C compiler:

```sh
cc -std=c11 -Wall -Wextra -Werror xbox360/audio_cd/audio_toc.c xbox360/audio_cd/tests/test_audio_toc.c -o test_audio_toc
./test_audio_toc
```
