# Building with the official Microsoft Xbox 360 XDK

## Project

Open `vib360_xbox360.sln` in **Visual Studio 2010** with the full Microsoft Xbox 360 XDK installed. Select `Debug | Xbox 360` or `Release | Xbox 360`.

The project uses the XDK's `2010-01` platform toolset and XDK headers/libraries. It is intentionally separate from the repository's existing MIPS/PSY-Q decompilation Makefile.

The current executable is a platform bootstrap, not the ported Vib-Ribbon game. It initializes an Xbox 360 Direct3D device, polls controller 1, and presents a simple status colour. Press Back to exit. This gives the project a small first XEX target while the game and CD audio layers are being ported.

## Automatic Neighborhood copy

Every successful build runs `xbox360/deploy-neighborhood.cmd`. It uses the XDK's `xbcp.exe` to copy the generated XEX to:

```
Hdd1:\VibRibbon360.xex
```

The script intentionally does not reboot or launch the console automatically. It only copies the new XEX, avoiding interruption of whatever is currently running. Open Neighborhood and launch `Hdd1:\VibRibbon360.xex` when ready.

### Required console setup

- Your Xbox must be a JTAG/RGH console or a development kit that can run unsigned development XEX files.
- On an RGH console, `xbdm.xex` must be loaded as a DashLaunch plugin and the console rebooted.
- Add the console in Xbox 360 Neighborhood and set it as the **default console**.
- PC and console must be reachable on the same network.
- Ensure the XDK tools are available under `%XEDK%\bin\win32`.

If deployment fails, the post-build step returns a non-zero error and Visual Studio reports the failure. The compiled XEX remains in `build\Xbox360\$(Configuration)\default.xex`.

## Important status

The XDK project and deployment hook have been added, but they have not been compiled in this environment because the Microsoft XDK and Visual Studio 2010 toolchain are installed on your PC, not this build runner. The exact XDK compiler/linker and XEX image step must be verified by your local first build. The current source does not yet contain the Vib-Ribbon game logic, original assets, tutorial, or CD-DA streaming backend.
