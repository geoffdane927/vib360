# Vib-Ribbon TMD / ANM / ANC Blender importer

This folder vendors **io_vib_ribbon** by Murugo under its MIT license. Original project:
https://github.com/Murugo/Misc-Game-Research/tree/main/PS1/Vib-Ribbon

It is an import/conversion aid, not a source of game assets. It reads extracted
Vib-Ribbon files from a copy of the game you own. It was written for Blender
2.8.x; newer Blender versions may need API fixes.

## Install

1. Use Blender 2.8.x.
2. Copy this folder's `io_vib_ribbon` package into Blender's
   `2.80/scripts/addons/` directory (or zip the package folder and install it
   through Preferences > Add-ons > Install).
3. Enable **Vib-Ribbon**.
4. Use File > Import > Vib-Ribbon Model (.tmd).
5. Select all objects created by the TMD import, then File > Import >
   Vib-Ribbon Animation (.anm).
6. Use File > Import > Vib-Ribbon Camera Animation (.anc) for camera clips.

## Getting the original files

The original models and animation clips are not stored in this repository.
Extract them from your own PAL SCES-02873 disc image with the tools in the
public `revib` project:

```sh
python3 tools/mod/psxdisc.py extract "Track 1.bin" extracted "GAME/*"
python3 tools/mod/psxdisc.py extract "Track 1.bin" extracted "TITLE/*"
python3 tools/mod/psxdisc.py extract "Track 1.bin" extracted "KIOSK/*"
python3 tools/mod/pak.py list extracted/GAME/02_FILES.PAK
python3 tools/mod/pak.py get extracted/GAME/02_FILES.PAK CHARA/PEELOO/MODEL.TMD vibri_rabbit.tmd
python3 tools/mod/pak.py get extracted/GAME/02_FILES.PAK CHARA/FROG/MODEL.TMD vibri_frog.tmd
python3 tools/mod/pak.py get extracted/GAME/02_FILES.PAK CHARA/SNAKE/MODEL.TMD vibri_worm.tmd
python3 tools/mod/pak.py get extracted/GAME/02_FILES.PAK CHARA/SUPER/MODEL.TMD vibri_super.tmd
```

Use `pak.py list` to locate the matching ANM files for each form and the
title/tutorial-specific models. File names vary by archive/version; do not
substitute a title or kiosk model for the gameplay model.

## Important limitations

- The original game primarily uses vector line models, not conventional
  textured character meshes. TMD files can contain multiple separate objects.
- This community importer intentionally supports only the TMD primitive modes
  used by Vib-Ribbon and is not a general PlayStation TMD importer.
- The ANM importer assumes Blender's selected-object order matches the TMD
  object order. Keep all imported model objects selected and do not rename or
  reorder them before importing an animation.
- The ANC importer creates a camera rig and approximates the original camera
  lens conversion. Verify framing against the original game.
- Blender export is an intermediate conversion step. The Xbox 360 renderer
  still needs an asset converter/runtime implementation before these files
  can replace its placeholder renderer.

## Credits

- TMD/ANM/ANC Blender importer: Murugo, MIT License (see LICENSE).
- Format research and extraction workflow: Open-Ribbon / PawiX25 revib.
- Vib-Ribbon game data remains © Sony Interactive Entertainment / NanaOn-Sha.
