#ifndef VIB360_GAME_H
#define VIB360_GAME_H

#include <xtl.h>

enum VibScreen { VIB_SCREEN_TITLE, VIB_SCREEN_MENU, VIB_SCREEN_TUTORIAL, VIB_SCREEN_ANALYZING, VIB_SCREEN_PLAY, VIB_SCREEN_RESULTS };
enum VibObstacleType { VIB_OBS_BLOCK=1, VIB_OBS_LOOP=2, VIB_OBS_WAVE=4, VIB_OBS_PIT=8 };

struct VibObstacle {
    float x;
    float width;
    float height;
    float hitWindow;
    int type;
    int passed;
};

struct VibGame {
    VibScreen screen;
    VibObstacle obstacles[32];
    int obstacleCount;
    int score;
    int combo;
    int bestCombo;
    int misses;
    int level;
    int selectedTrack;
    int cdTrackIndex;
    unsigned cdTrackCount;
    bool cdReady;
    bool audioMode;
    int beatIndex;
    unsigned nextAudioEvent;
    int tutorialPage;
    int playerForm;
    int playerPose;
    int playerJump;
    int playerDuck;
    int playerFlip;
    int resultTimer;
    float playerY;
    float speed;
    float distance;
    float beatClock;
    float beatPeriod;
    float spawnClock;
    float animationClock;
    DWORD previousButtons;
    DWORD pressed;
    bool paused;
    bool running;
};

void VibGame_Init(VibGame *game);
void VibGame_Update(VibGame *game, const XINPUT_GAMEPAD *pad, float dt);
void VibGame_ResetLevel(VibGame *game);
void VibGame_SetAudioDisc(VibGame *game, bool ready, unsigned tracks);

#endif
