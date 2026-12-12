# Original Vib-Ribbon asset requirements for a faithful Xbox 360 port

The current Xbox renderer draws substitute line art. It does not yet contain the complete original character, road, font, title, or tutorial assets. A visually one-to-one port cannot be completed from source code alone.

## What I located publicly

These are useful public resources, but they are not a complete replacement for the original game disc:

- [Murugo's io_vib_ribbon Blender importer](https://github.com/Murugo/Misc-Game-Research/tree/main/PS1/Vib-Ribbon) imports Vib-Ribbon TMD models, ANM character animations, and ANC camera animations. I vendored this MIT-licensed importer (with its license and attribution) into [xbox360/tools/blender_io_vib_ribbon](tools/blender_io_vib_ribbon/README.md). It is an import tool, not a bundle of game assets.
- [The Models Resource - Vibri](https://models.spriters-resource.com/playstation/vibribbon/asset/330867/) provides a small community-exported OBJ/DAE Vibri model. It is a single community model export, not the full set of title/menu/gameplay variants, not a full rigged animation set, and not a source for the original road/font assets.
- [Vib-Ribbon August 2000 press kit](https://hiddenpalace.org/Assets/Vib-Ribbon/August_2000_Press_Kit) lists original promotional artwork and screenshots (TIF files). These are promotional materials, not the in-game vector model/font archive.
- [PawiX25/revib](https://github.com/PawiX25/revib) contains the disc/PAK/TMD/ANM extraction and preview tools. Its README explicitly says the original game files are not included.
- [Open-Ribbon format documentation](https://open-ribbon.github.io/documentation/) documents the original formats and file organization.

I have not copied the copyrighted game model or press-kit image files into this public repository. The importer source is MIT-licensed and includes its license; the game data remains © Sony Interactive Entertainment / NanaOn-Sha.

## Required source data

To obtain the actual in-game originals, use a legally obtained PAL copy of Vib-Ribbon (SCES-02873) and work on a copy of its disc image. Extract the following with the public revib tools:

- Original executables: `SCES_028.73`, `MAIN_T.EXE`, `MAIN_K.EXE`, and `MAIN_G.EXE` for exact title, kiosk/tutorial, and gameplay behavior.
- Title archive: `TITLE/FILES.PAK`, including original title/menu models, animations, fonts, and title assets.
- Gameplay archive for the selected PAL language (English is `02_FILES.PAK`), including the Vibri forms, animation sets, road models, scoring/evolution meters, messages, and gameplay fonts.
- Kiosk archive for the same language, including the tutorial model, animations, and tutorial content.
- Original course-analysis script data (including `system3.fsl` and its referenced course/road pattern data).
- Original game-disc CD-DA tracks and their track order.

The exact model files referenced by the decompilation include `chara/Peeloo/model.tmd`, `chara/Frog/model.tmd`, `chara/Snake/model.tmd`, `chara/Super/model.tmd`, the corresponding `.anm` move files, `road/road.tmd`, `road/mark.tmd`, `road/point.tmd`, and `meters/evo.tmd` / `meters/evo.anm`. Title, tutorial, and gameplay variants are not interchangeable.

## Extraction workflow

From a copy of the disc image, run the revib tools:

```sh
python3 tools/mod/psxdisc.py list "Track 1.bin"
python3 tools/mod/psxdisc.py extract "Track 1.bin" out "GAME/*"
python3 tools/mod/psxdisc.py extract "Track 1.bin" out "TITLE/*"
python3 tools/mod/psxdisc.py extract "Track 1.bin" out "KIOSK/*"
python3 tools/mod/pak.py list out/GAME/02_FILES.PAK
```

Use `pak.py list` to find the exact case-sensitive member names in your regional archive, then extract the TMD/ANM/ANC files. The vendored Blender importer is documented at [tools/blender_io_vib_ribbon/README.md](tools/blender_io_vib_ribbon/README.md). It was written for Blender 2.8.x and is a conversion aid; it does not yet create Xbox runtime assets.

## Current Xbox-port gap

The Blender importer gives us a path to inspect and convert the actual source models and animations, but the Xbox project still needs a converter/runtime that preserves TMD line primitives, per-object ANM visibility/transforms, ANC camera motion, original jitter, and the correct draw ordering. The current D3D renderer has not yet been replaced with that runtime. Promotional press-kit artwork and the community Vibri OBJ are useful references only; they do not satisfy original in-game asset parity.

## Faithfulness gate

The Xbox port is not one-to-one until all of the following are true:

1. Original title/menu, gameplay, and tutorial models and animations are imported and rendered.
2. The original font and all user-facing text/layout are reproduced.
3. The original ribbon, all ten road models, camera motion, jitter, evolution meter, speed labels, round signs, and gameplay effects are reproduced.
4. The original course scripts and road-generation behavior are used instead of the procedural fallback.
5. Original audio, voice samples, and sound-effect assets are used where present.
6. Course selection, options, track swapping, replay/again flow, score tables, and title/kiosk transitions match the original.
7. The native XDK project builds and the result is verified on the Xbox 360.

Until the disc data has been imported and these checks pass, the branch is an independently written gameplay approximation, not a completed one-to-one port. Do not begin the debugging stage on the assumption that visual or feature parity has been achieved.
