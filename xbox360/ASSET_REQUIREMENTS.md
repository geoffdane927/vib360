# Original Vib-Ribbon asset requirements for a faithful Xbox 360 port

The current Xbox renderer draws substitute line art. It does not contain Sony/NanaOn-Sha's original character, road, font, title, or tutorial assets. These files are not part of this GitHub repository. A visually one-to-one port cannot be completed from source code alone.

## Required source data

Use a legally obtained PAL copy of Vib-Ribbon (SCES-02873) and work on a copy of its disc image. The public [revib project](https://github.com/PawiX25/revib) documents the disc layout and includes extraction/modding tools; its source repository does not include the game data.

Required data includes:

- The original executables: `SCES_028.73`, `MAIN_T.EXE`, `MAIN_K.EXE`, and `MAIN_G.EXE`. These are needed to verify the exact title, kiosk/tutorial, and gameplay variants.
- The title archive: `TITLE/FILES.PAK`, including original title/menu models, animations, fonts, and screen artwork.
- The gameplay archive for the selected PAL language (English is `02_FILES.PAK`), including the four Vibri models, their animation sets, road models, scoring/evolution meters, messages, and gameplay fonts.
- The kiosk archive for the same language, including the tutorial model, animations, and tutorial content.
- The original course-analysis script data (including `system3.fsl` and its referenced course/road pattern data).
- The original game-disc CD-DA tracks and their track order.

The exact model files referenced by the decompilation include `chara/Peeloo/model.tmd`, `chara/Frog/model.tmd`, `chara/Snake/model.tmd`, `chara/Super/model.tmd`, the corresponding `.anm` move files, `road/road.tmd`, `road/mark.tmd`, `road/point.tmd`, and `meters/evo.tmd` / `meters/evo.anm`. The original title, tutorial, and gameplay versions are not interchangeable.

## Extraction reference

The revib README documents the following workflow using its own tools:

```sh
python3 tools/mod/psxdisc.py list "Track 1.bin"
python3 tools/mod/psxdisc.py extract "Track 1.bin" out "GAME/*"
python3 tools/mod/psxdisc.py extract "Track 1.bin" out "TITLE/*"
python3 tools/mod/psxdisc.py extract "Track 1.bin" out "KIOSK/*"
python3 tools/mod/pak.py list out/GAME/02_FILES.PAK
```

The TMD, ANM, ANC, and PAK file layouts are documented in the [open-ribbon format documentation](https://github.com/open-ribbon/documentation/tree/main/docs/file-types). TMD contains the original polyline models; ANM contains per-object keyframes; ANC contains camera keyframes. These formats need a proper Xbox-side loader/converter and runtime animation/camera support before the substitute renderer can be replaced.

## Faithfulness gate

The Xbox port is not considered one-to-one until all of the following are true:

1. Original title/menu, gameplay, and tutorial models and animations are imported and rendered.
2. The original font and all user-facing text/layout are reproduced.
3. The original ribbon, all ten road models, camera motion, jitter, evolution meter, speed labels, round signs, and gameplay effects are reproduced.
4. The original course scripts and road-generation behavior are used instead of the procedural fallback.
5. Original audio, voice samples, and sound-effect assets are used where present.
6. Course selection, options, track swapping, replay/again flow, score tables, and title/kiosk transitions match the original.
7. The native XDK project builds and the result is verified on the Xbox 360.

Until the disc data has been imported and these checks pass, the branch is an independently written gameplay approximation, not a completed one-to-one port. Do not begin the debugging stage on the assumption that visual or feature parity has been achieved.
