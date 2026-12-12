# Building the Xbox 360 Vib-Ribbon port

## Project

Open `vib360_xbox360.sln` in Visual Studio 2010 with the full Microsoft Xbox 360 XDK installed. Select `Debug | Xbox 360` or `Release | Xbox 360`.

The XDK project is separate from the original MIPS/PSY-Q decompilation Makefile. It compiles the native game loop, vector renderer, game rules, CD-DA backend, and TOC parser. The link settings include the XDK graphics, XAPI, and XAudio2 libraries.

## What the current native target contains

- 720p vector-rendered title, menu, tutorial, analysis, gameplay, pause, and results screens.
- Block, loop, wave, pit, and combined obstacles with Xbox controller mappings.
- Score/combo and Vibri form progression.
- Demo course with generated music and music-CD course selection.\n- Synthesized hit/miss feedback tones.
- CD track analysis, raw-sector streaming, and XAudio2 playback source code.

This is an in-progress native port/reimplementation. It is not yet a verified complete recreation of the original game. The original `MAIN_G` / `MAIN_K` code and original licensed song assets are not present in the public source.

## Automatic Neighborhood copy

Every successful build runs `xbox360/deploy-neighborhood.cmd`. It uses the XDK's `xbcp.exe` to copy the generated XEX to:

```
Hdd1:\VibRibbon360.xex
```

The script intentionally does not reboot or launch the console. Open Neighborhood and launch the copied XEX when ready.

### Required console setup

- Your Xbox must be a JTAG/RGH console or a development kit that can run unsigned development XEX files.
- On an RGH console, `xbdm.xex` must be loaded as a DashLaunch plugin and the console rebooted.
- Add the console in Xbox 360 Neighborhood and set it as the default console.
- PC and console must be reachable on the same network.
- Ensure the XDK tools are available under `%XEDK%\bin\win32`.

## Verification status

The Visual Studio project and Neighborhood deployment hook have not been built with the proprietary XDK in this environment, and the game has not been run on the user's Xbox. The first local build will verify the project/toolchain integration; subsequent hardware testing will verify D3D rendering, controls, CD-drive commands, XAudio2 playback, and synchronization.

The intended workflow is to finish the port's feature implementation before beginning that hardware-debugging phase.
