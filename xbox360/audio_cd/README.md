# Xbox 360 audio-CD backend

This directory contains the host-testable CD table-of-contents parser. The Xbox-specific drive, course-analysis, and playback implementation lives in `../src/audio_cd.cpp`.

## Hardware path

The Xbox implementation:

1. Queries XAM media information and checks for audio-CD media when that API is available.
2. Opens `\\Device\\CdRom0`.
3. Issues MMC `READ TOC` (SCSI opcode `0x43`) through `IOCTL_SCSI_PASS_THROUGH_DIRECT`.
4. Parses the TOC and exposes only audio tracks, safely excluding data tracks on mixed-mode CDs.
5. Reads raw CD-DA sectors with MMC `READ CD` (opcode `0xBE`).
6. Streams the PCM to an XAudio2 source voice using four DMA-aligned buffers and a worker thread.

The low-level Xbox 360 drive technique is demonstrated by the public [360DiscScan](https://github.com/belomaxorka/360DiscScan) project. This repository has a separate implementation.

## Format and timing

CD-DA is 44.1 kHz, stereo, signed 16-bit PCM. A sector contains 2,352 bytes, or 588 stereo sample frames. The disc has 75 sectors per second.

The game clock is derived from XAudio2's `SamplesPlayed` count at 44,100 sample frames per second. The TOC parser converts MSF addresses to LBAs and stores exclusive track end LBAs.

## Music-to-course analysis

The selected audio track is scanned in bounded chunks while the menu displays progress. For each sector the analyzer estimates RMS amplitude, block-based onset peak detection on 22.05 kHz mono audio (128-sample blocks, short-term versus background power), with low-/high-frequency energy selecting road types. Those features select one of the four obstacle types or a two-shape combination. Each event is timestamped in the track and scheduled ahead of the player so the obstacle reaches Vibri at the intended music time.

This is an original approximation of the game's music-driven course generation, not a claim to reproduce the original proprietary algorithm.

## Current implementation and verification status

Implemented in source:

- XAM audio-CD media check, with TOC-read fallback.
- Xbox kernel SCSI pass-through for READ TOC and READ CD.
- TOC parsing and audio/data track classification.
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


## Xbox 360 PCM byte order

The raw READ CD sectors are treated as little-endian CD-DA PCM by the analyzer, which decodes each sample explicitly. Before a sector buffer is submitted to the Xbox 360 XAudio2 voice, its 16-bit samples are byte-swapped into the console's expected sample order. The conversion is applied only to playback buffers; the analyzer always sees the original sector bytes.
