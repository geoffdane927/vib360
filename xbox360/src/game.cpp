#include "game.h"
#include <string.h>
#include "audio_cd.h"

static const float VIB_SCREEN_WIDTH = 1280.0f;
static const float VIB_PLAYER_X = 260.0f;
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
    o->width = (type & (type - 1)) ? 104.0f : 70.0f;
    o->height = 78.0f;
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
    g->beatIndex = 0;
    g->nextAudioEvent = 0;
    g->beatPeriod = 0.5f;
    g->speed = 330.0f;
    g->playerForm = 0;
    g->actionTimer = 0;
    g->stumbleTimer = 0;
    g->rumbleTimer = 0;
    g->rumbleStrength = 0;
    g->audioMode = false;
    g->audioError = 0;
    g->demoMusicMode = false;
    g->paused = false;
    g->gameOver = false;
}

void VibGame_SetAudioDisc(VibGame *g, bool ready, unsigned tracks)
{
    g->cdReady=ready;
    g->cdTrackCount=tracks;
    if(g->cdTrackCount==0)g->cdTrackIndex=0;
    else if(g->cdTrackIndex>=(int)g->cdTrackCount)g->cdTrackIndex=0;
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
    g->stumbleTimer=28;g->actionTimer=0;g->rumbleTimer=10;g->rumbleStrength=0x7000;
    VibAudio_PlayEffect(false,0);
    if(g->playerForm==1)g->playerForm=0;
    else if(g->playerForm==0)g->playerForm=2;
    else if(g->playerForm==2)g->playerForm=3;
    else {g->gameOver=true;g->screen=VIB_SCREEN_RESULTS;}
}

static void judge(VibGame *g, VibObstacle *o)
{
    DWORD required = 0;
    if (o->type & VIB_OBS_BLOCK) required |= XINPUT_GAMEPAD_LEFT_SHOULDER;
    if (o->type & VIB_OBS_LOOP) required |= XINPUT_GAMEPAD_RIGHT_SHOULDER;
    if (o->type & VIB_OBS_WAVE) required |= XINPUT_GAMEPAD_X;
    if (o->type & VIB_OBS_PIT) required |= XINPUT_GAMEPAD_DPAD_DOWN;
    if (required && (g->pressed & required) == required) {
        g->score += (g->playerForm == 1 ? 200 : 100) + (g->combo * 10);
        ++g->combo;
        g->actionTimer=18;g->stumbleTimer=0;g->rumbleTimer=2;g->rumbleStrength=0x1800;
        VibAudio_PlayEffect(true,(unsigned)g->combo);
        if ((g->playerForm == 2 || g->playerForm == 3) && g->combo >= 4) g->playerForm = 0;
        if (g->playerForm == 0 && g->combo >= 20) g->playerForm = 1;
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
    if(g->actionTimer>0)--g->actionTimer;
    if(g->stumbleTimer>0)--g->stumbleTimer;
    if(g->rumbleTimer>0)--g->rumbleTimer;

    if (pressed(g, XINPUT_GAMEPAD_BACK)) {
        if (g->screen == VIB_SCREEN_PLAY) { g->paused = !g->paused; if(g->paused)VibAudio_Pause();else VibAudio_Resume(); }
        else if (g->screen == VIB_SCREEN_ANALYZING) { VibAudio_CancelAnalysis();g->screen=VIB_SCREEN_MENU; }
        else if (g->screen == VIB_SCREEN_TITLE) g->running = false;
        else g->screen = VIB_SCREEN_TITLE;
    }

    switch (g->screen) {
    case VIB_SCREEN_TITLE:
        if (pressed(g, XINPUT_GAMEPAD_A) || pressed(g, XINPUT_GAMEPAD_START))
            g->screen = VIB_SCREEN_MENU;
        break;
    case VIB_SCREEN_MENU:
        {
            int previousSelection=g->selectedTrack;
            if (pressed(g, XINPUT_GAMEPAD_DPAD_UP)) g->selectedTrack=(g->selectedTrack+2)%3;
            if (pressed(g, XINPUT_GAMEPAD_DPAD_DOWN)) g->selectedTrack=(g->selectedTrack+1)%3;
            if(g->selectedTrack==2&&(previousSelection!=2||pressed(g,XINPUT_GAMEPAD_X))){
                bool discReady=VibAudio_DiscPresent();
                unsigned trackCount=VibAudio_GetTrackCount();
                VibGame_SetAudioDisc(g,discReady,trackCount);
                g->audioError=discReady?0:1;
            }
        }
        if(g->selectedTrack==0){
            if(pressed(g,XINPUT_GAMEPAD_DPAD_LEFT))g->difficulty=(g->difficulty+2)%3;
            if(pressed(g,XINPUT_GAMEPAD_DPAD_RIGHT))g->difficulty=(g->difficulty+1)%3;
        }
        if(g->selectedTrack==2 && pressed(g,XINPUT_GAMEPAD_Y))g->difficulty=(g->difficulty+1)%3;
        if(g->selectedTrack==2 && g->cdTrackCount){
            if(pressed(g,XINPUT_GAMEPAD_DPAD_LEFT))g->cdTrackIndex=(g->cdTrackIndex+(int)g->cdTrackCount-1)%(int)g->cdTrackCount;
            if(pressed(g,XINPUT_GAMEPAD_DPAD_RIGHT))g->cdTrackIndex=(g->cdTrackIndex+1)%(int)g->cdTrackCount;
        }
        if (pressed(g, XINPUT_GAMEPAD_A) || pressed(g, XINPUT_GAMEPAD_START)) {
            if (g->selectedTrack == 1) {
                g->tutorialPage = 0;
                g->screen = VIB_SCREEN_TUTORIAL;
            } else if(g->selectedTrack==2) {
                {
                    bool discReady=VibAudio_DiscPresent();
                    unsigned trackCount=VibAudio_GetTrackCount();
                    VibGame_SetAudioDisc(g,discReady,trackCount);
                }
                if(!g->cdReady)g->audioError=1;
                else if(VibAudio_BeginAnalysis((unsigned)g->cdTrackIndex)){g->audioError=0;g->screen=VIB_SCREEN_ANALYZING;}
                else g->audioError=2;
            } else {
                VibGame_ResetLevel(g);
                g->speed=300.0f+(float)g->difficulty*35.0f;
                g->demoMusicMode=VibAudio_PlayDemoMusic();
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
                g->speed=300.0f+(float)g->difficulty*35.0f;
                g->demoMusicMode=VibAudio_PlayDemoMusic();
                g->screen = VIB_SCREEN_PLAY;
            }
        }
        if (pressed(g, XINPUT_GAMEPAD_B) || pressed(g, XINPUT_GAMEPAD_DPAD_LEFT)) {
            if (g->tutorialPage > 0) --g->tutorialPage;
            else g->screen = VIB_SCREEN_MENU;
        }
        break;
    case VIB_SCREEN_ANALYZING:
        if(pressed(g,XINPUT_GAMEPAD_B)){VibAudio_CancelAnalysis();g->screen=VIB_SCREEN_MENU;break;}
        VibAudio_AnalyzeStep(16);
        if(VibAudio_AnalysisComplete()){
            if(VibAudio_AnalysisSucceeded()&&VibAudio_PlayTrack((unsigned)g->cdTrackIndex)){
                VibGame_ResetLevel(g);g->speed=300.0f+(float)g->difficulty*35.0f;g->audioMode=true;g->screen=VIB_SCREEN_PLAY;
            }else {g->audioError=2;g->screen=VIB_SCREEN_MENU;}
        }
        break;
    case VIB_SCREEN_PLAY:
        if (g->paused) break;

        if(g->audioMode){
            const float lead=(1280.0f-VIB_PLAYER_X)/g->speed;
            const VibAudioEvent *event;
            VibAudio_Update();
            if(!VibAudio_IsPlaying() && (VibAudio_GetPositionSeconds()>0.0f||VibAudio_HasError())){if(VibAudio_HasError())g->audioError=3;VibAudio_Stop();g->screen=VIB_SCREEN_RESULTS;break;}
            g->beatClock=VibAudio_GetPositionSeconds();
            while(g->nextAudioEvent<VibAudio_GetEventCount()){
                float remaining;
                event=VibAudio_GetEvent(g->nextAudioEvent);
                if(!event)break;
                remaining=event->timeSeconds-g->beatClock;
                if(remaining>lead)break;
                {
                    int type=event->obstacleType;
                    unsigned ordinal=g->nextAudioEvent;
                    if(g->difficulty==0 && (ordinal%4)==0){++g->nextAudioEvent;continue;}
                    if(g->difficulty==0 && (type&(type-1))){
                        if(type&VIB_OBS_BLOCK)type=VIB_OBS_BLOCK;
                        else if(type&VIB_OBS_LOOP)type=VIB_OBS_LOOP;
                        else if(type&VIB_OBS_WAVE)type=VIB_OBS_WAVE;
                        else type=VIB_OBS_PIT;
                    }
                    if(g->difficulty==2 && !(type&(type-1)) && (ordinal%3)==0){
                        if(type==VIB_OBS_BLOCK)type|=VIB_OBS_LOOP;
                        else if(type==VIB_OBS_LOOP)type|=VIB_OBS_WAVE;
                        else type|=VIB_OBS_PIT;
                    }
                    if(g->obstacleCount<32){
                        spawn(g,type);
                        g->obstacles[g->obstacleCount-1].x=VIB_PLAYER_X+g->speed*remaining;
                    }
                }
                ++g->nextAudioEvent;
            }
        } else if(g->demoMusicMode){
            static const int demoPhrase[16]={
                -1,VIB_OBS_BLOCK,-1,VIB_OBS_WAVE,VIB_OBS_LOOP,-1,VIB_OBS_PIT,-1,
                VIB_OBS_BLOCK|VIB_OBS_PIT,-1,VIB_OBS_LOOP|VIB_OBS_WAVE,-1,VIB_OBS_WAVE,VIB_OBS_BLOCK|VIB_OBS_LOOP,-1,VIB_OBS_PIT
            };
            const float demoPosition=VibAudio_GetDemoPositionSeconds();
            const float lead=(1280.0f-VIB_PLAYER_X)/g->speed;
            g->beatClock=demoPosition;
            while((float)g->nextAudioEvent*g->beatPeriod<=demoPosition+lead){
                unsigned ordinal=g->nextAudioEvent;
                int type=demoPhrase[ordinal&15];
                if(g->difficulty==0 && (ordinal%4)==0)type=-1;
                if(g->difficulty==0 && type>0 && (type&(type-1))){
                    if(type&VIB_OBS_BLOCK)type=VIB_OBS_BLOCK;
                    else if(type&VIB_OBS_LOOP)type=VIB_OBS_LOOP;
                    else if(type&VIB_OBS_WAVE)type=VIB_OBS_WAVE;
                    else type=VIB_OBS_PIT;
                }
                if(g->difficulty==2 && type>0 && !(type&(type-1)) && (ordinal%3)==0){
                    if(type==VIB_OBS_BLOCK)type|=VIB_OBS_LOOP;
                    else if(type==VIB_OBS_LOOP)type|=VIB_OBS_WAVE;
                    else type|=VIB_OBS_PIT;
                }
                if(type>0 && g->obstacleCount<32){
                    spawn(g,type);
                    g->obstacles[g->obstacleCount-1].x=VIB_PLAYER_X+g->speed*((float)ordinal*g->beatPeriod-demoPosition);
                }
                ++g->nextAudioEvent;
            }
        } else {
            g->beatClock += dt;
        }
        g->distance += g->speed * dt;
        if (!g->audioMode && !g->demoMusicMode && (int)(g->beatClock/g->beatPeriod) > g->beatIndex) {
            g->beatIndex=(int)(g->beatClock/g->beatPeriod);
            {
                static const int phrase[16] = {
                    -1, VIB_OBS_BLOCK, -1, VIB_OBS_WAVE, VIB_OBS_LOOP, -1, VIB_OBS_PIT, -1,
                    VIB_OBS_BLOCK|VIB_OBS_PIT, -1, VIB_OBS_LOOP|VIB_OBS_WAVE, -1, VIB_OBS_WAVE, VIB_OBS_BLOCK|VIB_OBS_LOOP, -1, VIB_OBS_PIT
                };
                int pattern = phrase[g->beatIndex & 15];
                if (pattern != -1 && g->distance > 350.0f)
                    spawn(g, pattern);
                ++g->beatIndex;
            }
        }
        {
            int i;
            for (i = 0; i < g->obstacleCount; ++i) {
                VibObstacle *o = &g->obstacles[i];
                o->x -= g->speed * dt;
                if (!o->passed && o->x <= VIB_PLAYER_X + o->hitWindow &&
                    o->x >= VIB_PLAYER_X - o->hitWindow && g->pressed)
                    judge(g, o);
                else if (!o->passed && o->x < VIB_PLAYER_X - o->hitWindow) {
                    miss(g); o->passed = 1;
                }
                if(g->screen==VIB_SCREEN_RESULTS)break;
            }
            for (i = g->obstacleCount - 1; i >= 0; --i)
                if (g->obstacles[i].x + g->obstacles[i].width < 0.0f)
                    remove_obstacle(g, i);
        }
        if (!g->audioMode && g->screen == VIB_SCREEN_PLAY && g->distance > 18000.0f)
            g->screen = VIB_SCREEN_RESULTS;
        if (g->screen == VIB_SCREEN_RESULTS) {
            if(g->audioMode)VibAudio_Stop();else if(g->demoMusicMode)VibAudio_StopDemoMusic();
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
