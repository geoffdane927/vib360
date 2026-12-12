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
to Block/Pit/Loop/Wave, as the previous Xbox heuristic did, cannot reproduce
the PS1 output.

References:
- https://github.com/PawiX25/revib (decompiled PAL game source)
- https://open-ribbon.github.io/documentation/file-types/fsl/ (SYSTEM3.FSL
  format notes)
- https://open-ribbon.github.io/documentation/file-types/tmd/ (model format)

## Updated Xbox implementation

The Xbox branch now ports the important structure of the decompiled PS1
`OnsetModule` / `PeakPicker` instead of using bass/treble heuristics:

- Samples are processed in 128-sample blocks at 22,050 Hz.
- The rolling history is 32 blocks. The short accumulator subtracts the block
  four positions behind; the long accumulator subtracts the oldest history
  block, matching the decompiled ring-buffer indexing.
- Each selection window retains its strongest short/long energy ratio.
- The candidate replacement rule uses the original 1.5x comparison.
- A pending cue is committed once it is more than twice its road-part period
  behind the analysis position.
- Obstacle values use the documented FSL enum order: Block, Pit, Loop, Wave,
  then the six two-obstacle combinations.
- Distribution selection uses the original LCG constants
  (1664525 and 1013904223) and the original high-32-bit weighted-pick method.
- Fixed patterns repeat in order; distribution patterns retain deterministic
  per-pattern random state.

Because the actual custom-CD FSL table data is unavailable, the new
`xbox360/src/custom_course.cpp` supplies twelve estimated difficulty tiers.
Each tier has its own road period, selection window, obstacle-speed scale,
fixed/distribution selector, and obstacle probabilities. The per-event speed
scale is applied to the obstacle's travel speed and hit-window calculation. A deterministic seed derived from the
disc track's TOC boundaries chooses the starting difficulty tier, then the
course progresses toward harder tiers over the duration of the track. This
makes the same disc track produce the same chart on each run.

The estimated tables are intentionally data-driven and isolated in
`custom_course.cpp`, so they can be replaced later if verified FSL values
become available. The Xbox project now compiles this module as part of
`VibRibbon360.vcxproj`.

This is a much closer structural approximation than the previous energy-band
classifier, but it is not a byte-for-byte reconstruction of SYSTEM3.FSL.
The retail script's exact segment boundaries, fixed patterns, cumulative
probabilities, speed curves, event effects, random start-time range, and
multi-track start-index assignment remain estimated. The Xbox offline
analysis also analyses the whole track before playback rather than using the
PS1's verified eight-second delayed analysis/playback pipeline.

## What the Xbox branch currently does

The Xbox implementation reads Red Book CD-DA sectors, converts stereo
samples to mono at 22,050 samples/second, and processes 128-sample blocks.
Its onset detector follows the decompiled PS1 rolling-energy and peak-picker
control flow. Obstacle selection now uses the estimated fixed-pattern and
weighted-distribution tables in `custom_course.cpp`, with deterministic
per-track seeding and a twelve-tier difficulty progression. The implementation
does not load the original SYSTEM3.FSL data, and offline analysis is completed
before playback rather than using the PS1's eight-second delayed stream.

The generated wireframe character assets are separate from the CD chart
system. They are original prototypes based on public visual references, not
the original TMD models.

## Local selector regression check

The estimated course selector is intentionally independent of the XDK, so its
profile progression and deterministic obstacle selection can be checked with
the desktop Visual C++ compiler from the `xbox360` directory:

```bat
cl /nologo /EHsc /I src tools\test_custom_course.cpp src\custom_course.cpp
test_custom_course.exe
```

The test checks that difficulty tiers progress monotonically, road periods do
not increase, speed scales do not decrease as difficulty rises, obstacle masks
stay within the documented
ten FSL values, and resetting the same seed reproduces the same sequence.
The selector and test were compiled and run successfully with GCC in C++98
mode using `-Wall -Wextra -Werror`. This verifies the standalone selector's
syntax, deterministic output, obstacle masks, and tier progression. It does
not replace a full XDK build or console test.

## What is required for exact PS1-identical custom-CD levels

1. The exact PAL `SCRIPT/SYSTEM3.FSL` data (or an independently verified
   reconstruction of every custom-CD segment, pattern and distribution).
2. The exact custom-CD track selection/start-position logic, including its
   random seed and track-order rules.
3. The original `OnsetModule` processing is now ported structurally; the
   remaining gap is the exact cue-specific periods and PS1 fixed-point/integer
   rounding supplied by the unavailable retail FSL tables.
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
- Playable custom-track chart: implemented using a deterministic estimated FSL-style course table.
- Original 128-sample onset-analysis and peak-picker control flow: ported from the public decompilation, with estimated road-part periods.
- Original custom-CD FSL data: not present in this repository; the twelve-tier table in `custom_course.cpp` is an explicit approximation.
- Exact PS1-identical custom-CD level generation: **not yet achieved**.
