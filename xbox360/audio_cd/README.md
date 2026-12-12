# Xbox 360 audio-CD backend

This directory contains the host-testable CD table-of-contents parser. The Xbox-specific drive, course-analysis, and playback implementation lives in `../src/audio_cd.cpp`.

## Hardware path

The Xbox implementation:\n\nThe backend also checks XAM media information (audio-CD media type) before scanning the TOC. The demo game has its own generated loop and synthesized hit/miss tones; these do not require a disc.

1. Opens `\\Device\\CdRom0`.
2. Issues MMC `READ TOC` (SCSI opcode `0x43`) through `IOCTL_SCSI_PASS_THROUGH_DIRECT`.
3. Parses the TOC and exposes only audio tracks, safely excluding data tracks on mixed-mode CDs.
4. Reads raw CD-DA sectors with MMC `READ CD` (opcode `0xBE`).
6. Streams the PCM to an XAudio2 source voice using four DMA-aligned buffers and a worker thread.

The low-level Xbox 360 drive technique is demonstrated by the public [360DiscScan](https://github.com/belomaxorka/360DiscScan) project. This repository has a separate implementation.

## Format and timing

CD-DA is 44.1 kHz, stereo, signed 16-bit PCM. A sector contains 2,352 bytes, or 588 stereo sample frames. The disc has 75 sectors per second.

The game clock is derived from XAudio2's `SamplesPlayed` count at 44,100 sample frames per second. The TOC parser converts MSF addresses to LBAs and stores exclusive track end LBAs.

## Music-to-course analysis

The selected audio track is scanned in bounded chunks while the menu displays progress. For each sector the analyzer estimates RMS amplitude, positive energy change, and a simple brightness measure based on adjacent-sample differences. Those features select one of the four obstacle types or a two-shape combination. Each event is timestamped in the track and scheduled ahead of the player so the obstacle reaches Vibri at the intended music time.

This is an original approximation of the game's music-driven course generation, not a claim to reproduce the original proprietary algorithm.

## Current implementation and verification status

Implemented in source:

- TOC parsing and audio/data track classification.
- Xbox kernel SCSI pass-through for READ TOC and READ CD.
- Aligned raw-sector buffers.
- Incremental track analysis with progress reporting.
- XAudio2 PCM source voice and background streaming worker.
- Track selection, start/stop, pause/resume, and sample-based playback position.
- Audio-derived obstacle chart consumed by the game loop.

Not yet verified:

- Successful READ TOC / READ CD operations on a physical Xbox 360 DVD drive.
- XAudio2 CD-DA output on RGH/JTAG hardware.
- Real-time queue stability, underrun recovery, and disc removal/reinsert behavior.
- Timing accuracy against reference gameplay.

A host parser test does not validate the optical-drive or XAudio2 path. The hardware path must be tested on the user's console after the native XDK project is built.
