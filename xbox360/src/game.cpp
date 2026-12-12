#include "game.h"
#include <string.h>
#include <stdlib.h>

static const float VIB_SCREEN_WIDTH = 1280.0f;
static const float VIB_PLAYER_X = 260.0f;
static const float VIB_HIT_DISTANCE = 84.0f;

static bool pressed(VibGame *g, DWORD button)
{
    return (g->pressed & button) != 0;
}

static void spawn(VibGame *g, int type)
{
    if (g->obstacleCount >= 32) return;
    VibObstacle *o = &g->obstacles[g->obstacleCount++];
    o->x = VIB_SCREEN_WIDTH + 30.0f;
    o->type = type;
    o->passed = 0;
    o->hitWindow = 26.0f;
    switch (type) {
    case VIB_OBS_HURDLE: o->width = 52.0f; o->height = 68.0f; break;
    case VIB_OBS_GAP:    o->width = 86.0f; o->height = 30.0f; break;
    case VIB_OBS_WAVE:   o->width = 72.0f; o->height = 76.0f; break;
    case VIB_OBS_LOOP:   o->width = 74.0f; o->height = 82.0f; break;
    case VIB_OBS_BLOCK:  o->width = 58.0f; o->height = 86.0f; break;
    default:             o->width = 110.0f; o->height = 72.0f; break;
    }
}

void VibGame_ResetLevel(VibGame *g)
{
    g->obstacleCount = 0;
    g->score = 0;
    g->combo = 0;
    g->bestCombo = 0;
    g->misses = 0;
    g->distance = 0.0f;
    g->beatClock = 0.0f;
    g->beatPeriod = 0.5f;
    g->spawnClock = 1.2f;
    g->speed = 330.0f;
    g->playerY = 0.0f;
    g->playerJump = 0;
    g->playerDuck = 0;
    g->playerFlip = 0;
    g->paused = false;
}

void VibGame_Init(VibGame *g)
{
    memset(g, 0, sizeof(*g));
    g->screen = VIB_SCREEN_TITLE;
    g->running = true;
    g->beatPeriod = 0.5f;
}

static void remove_obstacle(VibGame *g, int index)
{
    int i;
    for (i = index; i < g->obstacleCount - 1; ++i)
        g->obstacles[i] = g->obstacles[i + 1];
    --g->obstacleCount;
}

static void miss(VibGame *g)
{
    g->misses++;
    g->combo = 0;
}

static void judge(VibGame *g, VibObstacle *o)
{
    bool action = false;
    switch (o->type) {
    case VIB_OBS_HURDLE: action = g->playerJump > 0; break;
    case VIB_OBS_GAP:    action = g->playerJump > 0; break;
    case VIB_OBS_WAVE:   action = g->playerDuck > 0; break;
    case VIB_OBS_LOOP:   action = g->playerFlip > 0; break;
    case VIB_OBS_BLOCK:  action = g->playerDuck > 0 || g->playerFlip > 0; break;
    case VIB_OBS_DOUBLE: action = g->playerJump > 0 || g->playerDuck > 0; break;
    }
    if (action) {
        g->score += 100 + (g->combo * 10);
        ++g->combo;
        if (g->combo > g->bestCombo) g->bestCombo = g->combo;
    } else {
        miss(g);
    }
    o->passed = 1;
}

void VibGame_Update(VibGame *g, const XINPUT_GAMEPAD *pad, float dt)
{
    DWORD buttons = pad ? pad->wButtons : 0;
    DWORD down = buttons & ~g->previousButtons;
    g->pressed = down;
    g->previousButtons = buttons;
    if (dt > 0.05f) dt = 0.05f;
    g->animationClock += dt;

    if (pressed(g, XINPUT_GAMEPAD_BACK)) {
        if (g->screen == VIB_SCREEN_PLAY) g->paused = !g->paused;
        else if (g->screen == VIB_SCREEN_TITLE) g->running = false;
        else g->screen = VIB_SCREEN_TITLE;
    }

    switch (g->screen) {
    case VIB_SCREEN_TITLE:
        if (pressed(g, XINPUT_GAMEPAD_A) || pressed(g, XINPUT_GAMEPAD_START))
            g->screen = VIB_SCREEN_MENU;
        break;
    case VIB_SCREEN_MENU:
        if (pressed(g, XINPUT_GAMEPAD_DPAD_UP) || pressed(g, XINPUT_GAMEPAD_DPAD_DOWN))
            g->selectedTrack = 1 - g->selectedTrack;
        if (pressed(g, XINPUT_GAMEPAD_A) || pressed(g, XINPUT_GAMEPAD_START)) {
            if (g->selectedTrack == 0) {
                g->tutorialPage = 0;
                g->screen = VIB_SCREEN_TUTORIAL;
            } else {
                VibGame_ResetLevel(g);
                g->screen = VIB_SCREEN_PLAY;
            }
        }
        if (pressed(g, XINPUT_GAMEPAD_B)) g->screen = VIB_SCREEN_TITLE;
        break;
    case VIB_SCREEN_TUTORIAL:
        if (pressed(g, XINPUT_GAMEPAD_A) || pressed(g, XINPUT_GAMEPAD_START) ||
            pressed(g, XINPUT_GAMEPAD_DPAD_RIGHT)) {
            ++g->tutorialPage;
            if (g->tutorialPage >= 4) {
                VibGame_ResetLevel(g);
                g->screen = VIB_SCREEN_PLAY;
            }
        }
        if (pressed(g, XINPUT_GAMEPAD_B) || pressed(g, XINPUT_GAMEPAD_DPAD_LEFT)) {
            if (g->tutorialPage > 0) --g->tutorialPage;
            else g->screen = VIB_SCREEN_MENU;
        }
        break;
    case VIB_SCREEN_PLAY:
        if (g->paused) break;
        if (pressed(g, XINPUT_GAMEPAD_A)) g->playerJump = 24;
        if (pressed(g, XINPUT_GAMEPAD_B)) g->playerDuck = 30;
        if (pressed(g, XINPUT_GAMEPAD_X)) g->playerFlip = 30;
        if (g->playerJump > 0) --g->playerJump;
        if (g->playerDuck > 0) --g->playerDuck;
        if (g->playerFlip > 0) --g->playerFlip;
        g->distance += g->speed * dt;
        g->beatClock += dt;
        if (g->beatClock >= g->beatPeriod) {
            g->beatClock -= g->beatPeriod;
            /* Deterministic musical phrase; the pattern repeats every 16 beats. */
            {
                static const int phrase[16] = {
                    -1, 0, -1, 2, 1, -1, 3, -1,
                     0, -1, 4, -1, 2, 5, -1, 1
                };
                static int beatIndex = 0;
                int pattern = phrase[beatIndex & 15];
                if (pattern >= 0 && g->distance > 350.0f)
                    spawn(g, pattern);
                ++beatIndex;
            }
        }
        {
            int i;
            for (i = 0; i < g->obstacleCount; ++i) {
                VibObstacle *o = &g->obstacles[i];
                o->x -= g->speed * dt;
                if (!o->passed && o->x <= VIB_PLAYER_X + VIB_HIT_DISTANCE &&
                    o->x + o->width >= VIB_PLAYER_X - 20.0f)
                    judge(g, o);
            }
            for (i = g->obstacleCount - 1; i >= 0; --i)
                if (g->obstacles[i].x + g->obstacles[i].width < 0.0f)
                    remove_obstacle(g, i);
        }
        if (g->distance > 18000.0f || g->misses >= 10) {
            g->screen = VIB_SCREEN_RESULTS;
            g->resultTimer = 0;
        }
        break;
    case VIB_SCREEN_RESULTS:
        ++g->resultTimer;
        if (pressed(g, XINPUT_GAMEPAD_A) || pressed(g, XINPUT_GAMEPAD_START))
            g->screen = VIB_SCREEN_MENU;
        if (pressed(g, XINPUT_GAMEPAD_B)) g->screen = VIB_SCREEN_TITLE;
        break;
    }
}
