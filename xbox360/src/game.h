#ifndef VIB360_GAME_H
#define VIB360_GAME_H

#include <xtl.h>

enum VibScreen { VIB_SCREEN_TITLE, VIB_SCREEN_MENU, VIB_SCREEN_TUTORIAL, VIB_SCREEN_ANALYZING, VIB_SCREEN_PLAY, VIB_SCREEN_RESULTS, VIB_SCREEN_OPTIONS };
enum VibCourseMode { VIB_COURSE_BRONZE, VIB_COURSE_SILVER, VIB_COURSE_GOLD, VIB_COURSE_ONE_TRACK, VIB_COURSE_ALL_TRACKS, VIB_COURSE_SPEED_1, VIB_COURSE_SPEED_2, VIB_COURSE_SPEED_3, VIB_COURSE_IN_ORDER, VIB_COURSE_TUTORIAL, VIB_COURSE_OPTIONS, VIB_COURSE_COUNT };
enum VibObstacleType { VIB_OBS_BLOCK=1, VIB_OBS_LOOP=2, VIB_OBS_WAVE=4, VIB_OBS_PIT=8 };

struct VibObstacle {
    float x;
    float width;
    float height;
    float hitWindow;
    float eventTimeSeconds;
    float speedScale;
    int type;
    int passed;
    unsigned pressed;
};

struct VibGame {
    VibScreen screen;
    VibObstacle obstacles[32];
    int obstacleCount;
    int score;
    int courseBonus;
    int finalScore;
    int resultTimeSeconds;
    int highScores[9][3];
    int highScoreRank;
    bool newHighScore;
    bool resultsRecorded;
    int combo;
    int bestCombo;
    int misses;
    int missesInStage;
    int level;
    int chain;
    int pressCount;
    int pressBonus;
    DWORD pressRoads[2];
    int selectedCourse;
    int courseMode;
    int trackQueue[100];
    int trackQueueCount;
    int trackQueueIndex;
    bool courseAuto;
    bool speedCourse;
    float speedMin;
    float speedMax;
    int speedPoints;
    int speedScored;
    int difficulty;
    int cdTrackIndex;
    unsigned cdTrackCount;
    int audioError;
    bool cdReady;
    bool audioMode;
    bool demoMusicMode;
    int beatIndex;
    unsigned nextAudioEvent;
    int tutorialPage;
    int playerForm;
    unsigned playerMove;
    int actionTimer;
    int stumbleTimer;
    int rumbleTimer;
    WORD rumbleStrength;
    int resultTimer;
    float speed;
    float distance;
    float beatClock;
    float beatPeriod;
    float animationClock;
    DWORD previousButtons;
    DWORD pressed;
    DWORD previousRoadButtons;
    DWORD roadPressed;
    bool paused;
    bool gameOver;
    bool running;
    bool soundEffectsEnabled;
    bool vibrationEnabled;
    int optionSelection;
};

void VibGame_Init(VibGame *game);
void VibGame_Update(VibGame *game, const XINPUT_GAMEPAD *pad, float dt);
void VibGame_ResetLevel(VibGame *game);
void VibGame_SetAudioDisc(VibGame *game, bool ready, unsigned tracks);

#endif
