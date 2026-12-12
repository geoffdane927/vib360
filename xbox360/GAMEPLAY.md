# Native Xbox 360 gameplay

This branch currently contains an independent Xbox 360 game loop and platform backend. It is not yet a direct build of the PS1 decompilation; the original PlayStation executables, animation files, and title assets are not included in this repository.

## Controls

| Xbox 360 control | Original road action |
|---|---|
| LB or LT | Block |
| RB or RT | Loop |
| D-pad Up or Down | Pit |
| Y or A | Wave |
| Combined shapes | Press each required action during the timing window |
| A / Start | Confirm / advance in menus |
| B | Back |
| Back during a run | Pause / resume |

Shoulders and triggers are aliases, as are the two directions on the D-pad and the Y/A face buttons. A combined obstacle can be cleared by pressing its two required actions sequentially within the same timing window; they do not have to be on exactly the same frame.

## Course modes

- **Bronze, Silver, Gold**: automatic showcase courses that play the corresponding pair of audio-CD tracks when present; if those tracks are unavailable, use generated demo music. The three modes progressively increase speed and road density.
- **One Track**: play the selected audio-CD track.
- **All Tracks**: play every audio-CD track in shuffled order.
- **Speed Course 1, 2, 3**: play the selected track while the ribbon accelerates toward progressively higher target speeds.
- **In Order**: play every audio-CD track in its original order, with normal player-controlled road inputs.
- **Tutorial**: five illustrated pages introducing the ribbon, all road controls, combined shapes, scoring, and Vibri's evolution.

The game rescans the disc when starting a course. In the menu, use X to rescan manually; use left/right to choose a track in One Track and Speed Course modes.
 
## Gameplay rules

- Vibri runs automatically along a single ribbon.
- The four single roads are block, pit, loop, and wave. Six combined roads are formed from pairs of those actions.
- The input timing window is approximately 0.2 seconds either side of the obstacle's target point.
- Pressing the correct road early can earn a press bonus. Up to two early presses are counted for the next road.
- A single road is worth one base point; a combined road is worth three. A hit also adds the early-press bonus and a chain bonus, up to ten. Queen form doubles the hit score. The end-of-course form bonus is 30% in Queen, 20% in Rabbit, 15% in Frog, and 0% in Worm.
- Vibri starts in Rabbit form. Eighteen consecutive successful hits evolve Rabbit/Frog/Worm upward toward Queen form. Queen form is lost immediately on a miss.
- In Rabbit, Frog, and Worm forms, every three misses advance a stage; after the final Worm stage, another three misses end the run.
- The controller vibrates on a miss. Hit and miss feedback sounds are synthesized by the Xbox backend.
- The tutorial explains that 18 consecutive hits reach Queen form; misses break the chain and reverse evolution.
- The results screen shows score, form bonus, total, best chain, misses, and a rank based on Vibri's final form. Each course keeps a top-three score table saved to `Hdd1:\VibRibbon360.sav`, with `Usb0:\VibRibbon360.sav` as a fallback when the HDD path is unavailable.

## Audio-driven courses

The audio-CD analyzer downsamples CD-DA to 22.05 kHz mono, processes 128-sample blocks, and selects onset peaks by comparing recent power against a longer background window. Low-/high-frequency energy at each selected peak chooses a single or combined road. During playback, the chart is scheduled from XAudio2's sample clock so obstacle timing follows the music.

This is an independent approximation of the original music-to-road generation. It uses block-based onset peak selection and a local road-type mapper, but the original `system3.fsl` analysis script and licensed audio are not included in this repository.


## Input buffering and course fallback

Correct road inputs made just before an obstacle reaches the hit window are buffered on that specific obstacle. A complete early chord is accepted when the obstacle reaches the player; partial chords can be completed inside the window. Incorrect early inputs do not award score or leak into later obstacles, while incorrect in-window inputs still count as misses.

If CD onset analysis produces no usable events (for example, a very quiet or heavily compressed track), the selected track still plays and a tempo-based fallback chart is generated for its duration. The gameplay HUD also shows the current evolution stage, misses accumulated in that stage, and speed-course progress.
