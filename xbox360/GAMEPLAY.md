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

## Modes

- **Start Game**: a deterministic demo course with an original generated 120-BPM music loop for playing without a music CD.
- **Tutorial**: four pages introducing the ribbon, road controls, combined shapes, and Vibri's forms.
- **Play Audio CD**: scans the inserted disc, lets the player select an audio track, derives a road chart from its audio, and plays the track while Vibri runs the course.

Bronze, Silver, and Gold demo/course difficulty settings adjust speed and obstacle density.

## Gameplay rules

- Vibri runs automatically along a single ribbon.
- The four single roads are block, pit, loop, and wave. Six combined roads are formed from pairs of those actions.
- The input timing window is approximately 0.2 seconds either side of the obstacle's target point.
- Pressing the correct road early can earn a press bonus. Up to two early presses are counted for the next road.
- A single road is worth one base point; a combined road is worth three. A hit also adds the early-press bonus and a chain bonus, up to ten. Queen form doubles the hit score.
- Vibri starts in Rabbit form. Eighteen consecutive successful hits evolve Rabbit/Frog/Worm upward toward Queen form. Queen form is lost immediately on a miss.
- In Rabbit, Frog, and Worm forms, every three misses advance a stage; after the final Worm stage, another three misses end the run.
- The controller vibrates on a miss. Hit and miss feedback sounds are synthesized by the Xbox backend.
- The results screen shows score, best chain, misses, and a rank based on Vibri's final form.

## Audio-driven courses

The audio-CD analyzer scans sectors and estimates total RMS energy, positive energy changes, and low-/high-frequency energy. Those features choose single or combined roads and timestamp them in the track. During playback, the chart is scheduled from XAudio2's sample clock so obstacle timing follows the music.

This is an independent approximation of the original music-to-road generation. The proprietary original signal-analysis routine and original licensed audio are not included in this repository.
