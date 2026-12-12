# Xbox 360 audio-CD backend

This directory is the first isolated piece of the Xbox 360 port. It deliberately does not modify the PS1 decompilation build.

## Playback design

The Xbox 360 drive can expose audio-CD tracks to a homebrew title. A recent, hardware-tested Xbox 360 project, [360DiscScan](https://github.com/belomaxorka/360DiscScan), demonstrates the important low-level path:

1. Query XAM media information and identify audio-CD media (media type 7).
2. Open `\\Device\\CdRom0`.
3. Send MMC `READ TOC` (SCSI opcode `0x43`) through `IOCTL_SCSI_PASS_THROUGH_DIRECT`.
4. Parse the track descriptors and exclude data tracks.
5. Read raw CD-DA sectors with MMC `READ CD` (opcode `0xBE`), using a DMA-aligned buffer.

This is a better foundation for Vib-Ribbon than relying on a PC-style CD audio mixer command. The title can stream the actual 2,352-byte CD-DA sectors from the disc into an Xbox audio source voice. CD-DA is 44.1 kHz, stereo, signed 16-bit PCM (1,176 stereo frames per sector). The stream must be converted/resampled as required by the console audio voice format; do not assume the drive's analog CD audio output is routed to the game.

## Timing model

The game must use the disc's absolute sector position as its music clock. At 75 sectors/second, sector position gives a stable timeline independent of buffering. The backend should:

- retain each audio track's start and end LBA from the TOC;
- queue a small number of aligned sector buffers to the audio voice;
- track submitted and completed buffers, accounting for queued audio latency;
- derive the current musical position from the playing buffer and sample offset;
- pause/resume without losing the sector position;
- stop cleanly on disc removal, read failure, or mixed-mode track boundaries.

The renderer/gameplay should receive a single monotonic CD clock in samples or sectors. It must not use wall-clock time while the audio stream is underrunning.

## What is implemented here

- `audio_toc.c/.h`: platform-independent validation and parsing of a standard MSF-format READ TOC response into track start/end LBAs and audio/data classification.
- `tests/test_audio_toc.c`: host-side parser tests.

## Not implemented or verified yet

- Xbox kernel SCSI pass-through and DMA buffer allocation.
- XAM media detection and hot-removal handling.
- XAudio2 streaming voice, buffer callbacks, resampling and volume control.
- End-to-end audio/gameplay synchronization on a physical Xbox 360.

Those pieces require the XDK headers/libraries and testing on the user's RGH/JTAG console. A passing host parser test is not proof of drive playback. The project must not report CD support as complete until an actual audio CD plays through the console's game audio path and the gameplay clock is verified against it.

## Reference implementation

The low-level Xbox 360 optical-drive technique above was independently confirmed against the public [360DiscScan source](https://github.com/belomaxorka/360DiscScan), especially `src/audio_cd.c` and `src/audio_toc.c`. That project is MIT-licensed; this directory is a separate implementation and does not copy its source files.
