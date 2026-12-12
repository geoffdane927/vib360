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

- **Bronze, Silver, Gold**: the three original home-course tiers. They are player-controlled (not autoplay). The original uses the game's own two-track rounds and per-track course scripts; this branch currently substitutes generated demo music and a procedural chart when the original disc assets are unavailable.
- **One Track**: play the selected audio-CD track.
- **All Tracks**: play every audio-CD track in shuffled order, with player-controlled road inputs.
- **Speed Course 1, 2, 3**: play the selected audio-CD track while the ribbon accelerates toward the course-specific target speed. The leaderboard is ranked by fastest completion time.
- **In Order**: play every audio-CD track in original order with the game automatically hitting the charted roads.
- **Tutorial**: five illustrated pages introducing the ribbon, all road controls, combined shapes, scoring, and Vibri's evolution.
- **Options**: toggle sound effects and controller vibration. Both are enabled by default.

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
- The results screen shows score, form bonus, total, best chain, misses, and a rank based on Vibri's final form; speed courses show elapsed time and rank by fastest time. Press A to replay the course or B to return to the course list. Each course keeps a top-three score table saved to `Hdd1:\VibRibbon360.sav`, with `Usb0:\VibRibbon360.sav` as a fallback when the HDD path is unavailable.

## Audio-driven courses

The audio-CD analyzer downsamples CD-DA to 22.05 kHz mono, processes 128-sample blocks, and selects onset peaks by comparing recent power against a longer background window. Low-/high-frequency energy at each selected peak chooses a single or combined road. During playback, the chart is scheduled from XAudio2's sample clock so obstacle timing follows the music.

This is an independent approximation of the original music-to-road generation. It uses block-based onset peak selection and a local road-type mapper, but the original `system3.fsl` analysis script and licensed audio are not included in this repository.


## Input buffering and course fallback

Early presses are recorded as score bonuses, not as completed obstacle inputs. Up to two early presses count toward the next obstacle: a matching or repeated road adds 1 point, a wrong road before a single obstacle adds 2, and a wrong road before a combined obstacle adds 4. The player must still press the required road buttons during the obstacle's hit window. In-window inputs are accepted only after the character's move animation has passed its halfway point. Incorrect in-window inputs count as misses.

If CD onset analysis produces no usable events (for example, a very quiet or heavily compressed track), the selected track still plays and a tempo-based fallback chart is generated for its duration. The gameplay HUD also shows the current evolution stage, misses accumulated in that stage, and speed-course progress.


## Original-game behavior reference

The native game loop now follows the documented original scoring model: early-press results are 1/2/4 points depending on whether the press matches/repeats, misses a single road, or misses a combined road; early presses do not satisfy the obstacle itself. The original course table marks only **In Order** as autoplay. Bronze, Silver, Gold, One Track, All Tracks, and Speed Courses remain player-controlled.

The reference used for these behavioral corrections is the public [revib decompilation](https://github.com/PawiX25/revib), especially its gameplay and score implementations. No code from that repository is copied into this branch; it has no declared license.


Speed-course records use elapsed completion time, with lower times ranking higher. Other course records use the final score including the form bonus. High scores are held in memory for the current game session, not written to storage.


The options screen is reached from the course list. Use Up/Down to select sound effects or controller vibration, Left/Right or A to toggle, and B to return.
