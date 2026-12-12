# Native Xbox 360 gameplay

The native Xbox target is a clean-room gameplay implementation because the public PS1 decompilation does not contain the original menu/gameplay executable or tutorial executable.

## Controls

| Xbox 360 control | Obstacle/action |
|---|---|
| LB | Block |
| RB | Loop |
| X | Wave |
| D-pad Down | Pit |
| Combined presses | Combined obstacles |
| A / Start | Confirm / advance |
| B | Back |
| Back during a run | Pause / resume |

A combined shape requires all of its mapped buttons to be pressed on the same input frame.

## Modes

- **Start Game**: a deterministic demo course with an original generated 120-BPM music loop for playing without a music CD.
- **Tutorial**: four pages introducing the ribbon, the four obstacle controls, combined shapes, and form changes.
- **Play Audio CD**: scans the inserted audio CD, lets the player select an audio track, derives an obstacle chart from the audio, then plays the track while Vibri runs the course.

Bronze, Silver, and Gold difficulties are available. Bronze reduces density and removes combined obstacles; Gold increases speed and introduces more combined obstacles.

## Gameplay rules

- Vibri runs automatically along a single ribbon.
- Obstacles are block, loop, wave, or pit shapes; combinations require simultaneous input.
- Successful clears add score and combo. A long successful streak evolves Rabbit Vibri into Queen Vibri for a score bonus.
- A miss removes Queen form, then degrades Rabbit to Frog and Frog to Worm.
- Successful clears while in Frog or Worm recover Vibri toward Rabbit.
- A hit while in Worm form ends the run.
- The results screen shows final score, best combo, misses, and a performance rank.\n- The controller gives a short rumble on a clear or miss.

The music-CD course generator is an approximation based on per-sector audio energy changes and brightness. It does not reproduce the original proprietary waveform-analysis code.
