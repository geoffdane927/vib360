# Custom CD course-generation parity

## Reverse-engineering findings

The public PAL decompilation at https://github.com/PawiX25/revib exposes the
original signal-analysis implementation:

- `AudioStream` mixes stereo CD-DA to mono at 22,050 samples/second.
- The game analyses 128-sample blocks.
- `OnsetModule` compares a rolling short energy level (the most recent three
  blocks) against a long background level (the most recent 31 blocks).
- It chooses the strongest onset in each script-defined selection window.
- A later candidate replaces a nearby earlier candidate only when its
  relative level is at least 1.5 times stronger. Otherwise the earlier peak is
  kept. A cue is emitted once it is more than twice its scaled road-part period
  behind the current analysis position.
- The audio stream delays what is heard by eight seconds, so the game can
  analyse ahead of playback.
- The onset detector does not itself choose the obstacle type. It asks the
  active `RoadPart` selector for the next value. The selector, road-part
  period, selection period, tempo and effects are supplied by
  `SCRIPT/SYSTEM3.FSL`.

The Open-Ribbon FSL documentation describes the file as seven sections:
header, fixed-pattern table, distribution-pattern table, control-segment
table, pattern-segment table, event-segment table and track-index table. It
contains six built-in music tracks plus a seventh, very large custom-CD track.
The custom-CD table is ordered by difficulty; the game chooses random start
positions for tracks. This is why simply mapping bass/treble energy directly
to Block/Pit/Loop/Wave, as the current Xbox fallback does, cannot reproduce
the PS1 output.

References:
- https://github.com/PawiX25/revib (decompiled PAL game source)
- https://open-ribbon.github.io/documentation/file-types/fsl/ (SYSTEM3.FSL
  format notes)
- https://open-ribbon.github.io/documentation/file-types/tmd/ (model format)

## What the Xbox branch currently does

The Xbox implementation reads Red Book CD-DA sectors, converts stereo samples
to mono, analyses the complete selected track, and builds a playable obstacle
chart. It currently uses its own fixed selection interval and heuristic
obstacle classification. It does not yet load the original SYSTEM3.FSL custom
track, and its audio delay/playback pipeline is not yet a verified match for
the PS1 eight-second delay.

The generated wireframe character assets are separate from the CD chart
system. They are original prototypes based on public visual references, not
the original TMD models.

## What is required for exact PS1-identical custom-CD levels

1. The exact PAL `SCRIPT/SYSTEM3.FSL` data (or an independently verified
   reconstruction of every custom-CD segment, pattern and distribution).
2. The exact custom-CD track selection/start-position logic, including its
   random seed and track-order rules.
3. The original `OnsetModule` processing, including its cue-specific
   selection windows and periods, with the PS1 fixed-point/integer rounding.
4. The original `RoadSelector` / `RoadSequence` / `RoadOdds` behavior and
   their deterministic random state.
5. The eight-second delayed audio stream and exact relationship between
   captured samples, heard playback position, video delay and obstacle time.
6. Regression tests that compare event timestamps, obstacle IDs, segment
   speeds, gaps, and multi-track ordering against the same CD on a real PS1.

The public decompilation supplies much of the algorithmic source, but the
SYSTEM3.FSL data itself is an asset stored inside the commercial game disc.
The public FSL documentation describes its layout and purpose; it does not
publish the actual table contents. Since this branch does not contain that
file or a reference PS1-generated chart, it would be dishonest to promise
identical levels at this stage.

## Current status

- CD-DA reading/playback: implemented, not verified on the user's Xbox 360.
- Playable custom-track chart: implemented as a fallback approximation.
- Original signal-analysis algorithm: identified in the public decompilation;
  Xbox implementation still needs to be brought into full parity.
- Original custom-CD FSL data and selectors: not present in this repository.
- Exact PS1-identical custom-CD level generation: **not yet achieved**.
