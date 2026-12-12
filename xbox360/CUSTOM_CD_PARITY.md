# Custom CD course-generation parity

## What the Xbox branch currently does

The Xbox implementation reads Red Book CD-DA sectors, converts the stereo samples
to a mono analysis stream, measures short/long energy and a low/high-frequency
split, and creates obstacle events from peaks. It then plays the selected CD
track and schedules those events against the CD playback position. This is a
working *approximation* of the original idea, not a reproduction of the PS1
algorithm.

## What is known about the original

Public technical/reference material describes Vib-Ribbon as looking ahead at
the music and selecting interesting frequency/energy changes to create road
events. The original game's executable and its course-generation scripts are
the authoritative source for exact thresholds, filters, timing, event
classification, and track difficulty ordering. Public descriptions are not
detailed enough to recover those constants or every state transition.

## Why exact matching cannot honestly be promised yet

The branch does not contain the original MAIN_G executable, course-generation
scripts, or a verified set of reference CD tracks with their generated event
charts. Without those, we cannot compare the Xbox chart event-for-event against
the PS1. Matching sample rate and reading the same CD sectors is necessary but
not sufficient: filter coefficients, fixed-point rounding, look-ahead,
thresholds, peak suppression, event spacing, and track-order scoring all affect
the resulting level.

In particular, the current Xbox analyser uses its own thresholds and
heuristics. Its obstacle chart must not be described as bit-identical or
one-to-one with a real PS1 level. The built-in Bronze/Silver/Gold course
adjustments are separate from the custom-track analysis.

## Parity work required

1. Recover/reverse-engineer the original analysis routine and script data from
   a legally obtained game executable/disc, or obtain a sufficiently detailed
   public disassembly.
2. Record exact generated obstacle charts from the PS1 for several known CD
   tracks, including quiet, percussive, sustained, and highly dynamic material.
3. Implement the original fixed-point signal path and timing on Xbox 360.
4. Compare every event timestamp/type and the difficulty/track ordering against
   the reference output; add regression fixtures.
5. Verify CD-DA TOC, sector reading, playback synchronization, and track
   boundaries on the actual Xbox 360 optical drive.

Until those tests pass, custom CDs should play and generate playable courses,
but exact PS1-identical levels remain unverified.
