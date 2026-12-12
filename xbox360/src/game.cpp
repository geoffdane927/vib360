#include "game.h"
#include <string.h>
#include <math.h>
#include "audio_cd.h"

static const float VIB_SCREEN_WIDTH = 1280.0f;
static const float VIB_PLAYER_X = 260.0f;

typedef struct VibSaveData {
    DWORD magic;
    DWORD version;
    DWORD checksum;
    int highScores[9][3];
} VibSaveData;

static DWORD vib_score_checksum(const int scores[9][3])
{
    const BYTE *bytes=(const BYTE *)scores;
    DWORD crc=0xFFFFFFFFu;
    unsigned i;
    for(i=0;i<sizeof(((VibSaveData *)0)->highScores);i++){
        unsigned bit;
        crc^=bytes[i];
        for(bit=0;bit<8;bit++)crc=(crc>>1)^((crc&1)?0xEDB88320u:0u);
    }
    return crc^0xFFFFFFFFu;
}

static bool vib_load_score_file(const WCHAR *path,int scores[9][3])
{
    VibSaveData data;
    DWORD read=0;
    HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    bool valid=false;
    if(file==INVALID_HANDLE_VALUE)return false;
    if(ReadFile(file,&data,sizeof(data),&read,NULL)&&read==sizeof(data)&&
       data.magic==0x56524236u&&data.version==1&&
       data.checksum==vib_score_checksum(data.highScores)){
        memcpy(scores,data.highScores,sizeof(data.highScores));
        valid=true;
    }
    CloseHandle(file);
    return valid;
}

static void vib_load_scores(VibGame *g)
{
    if(vib_load_score_file(L"Hdd1:\\VibRibbon360.sav",g->highScores))return;
    vib_load_score_file(L"Usb0:\\VibRibbon360.sav",g->highScores);
}

static void vib_save_scores(const VibGame *g)
{
    static const WCHAR *paths[]={L"Hdd1:\\VibRibbon360.sav",L"Usb0:\\VibRibbon360.sav"};
    VibSaveData data;
    unsigned i;
    DWORD written=0;
    data.magic=0x56524236u;data.version=1;
    memcpy(data.highScores,g->highScores,sizeof(data.highScores));
    data.checksum=vib_score_checksum(data.highScores);
    for(i=0;i<sizeof(paths)/sizeof(paths[0]);i++){
        HANDLE file=CreateFileW(paths[i],GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
        if(file==INVALID_HANDLE_VALUE)continue;
        if(WriteFile(file,&data,sizeof(data),&written,NULL)&&written==sizeof(data))
            FlushFileBuffers(file);
        CloseHandle(file);
        if(written==sizeof(data))return;
    }
}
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
    o->pressed = 0;
    o->hitWindow = g->speed * 0.20f;
    o->eventTimeSeconds = -1.0f;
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
    g->missesInStage = 0;
    g->level = 3;
    g->chain = 0;
    g->pressCount = 0;
    g->pressBonus = 0;
    g->previousButtons = 0;
    g->pressed = 0;
    g->previousRoadButtons = 0;
    g->roadPressed = 0;
    g->distance = 0.0f;
    g->beatClock = 0.0f;
    g->beatIndex = 0;
    g->nextAudioEvent = 0;
    g->beatPeriod = 0.5f;
    g->speed = 330.0f;
    g->playerForm = 1;
    g->actionTimer = 0;
    g->stumbleTimer = 0;
    g->rumbleTimer = 0;
    g->rumbleStrength = 0;
    g->audioMode = false;
    g->audioError = 0;
    g->demoMusicMode = false;
    g->courseMode = VIB_COURSE_BRONZE;
    g->trackQueueCount = 0;
    g->trackQueueIndex = 0;
    g->courseAuto = false;
    g->speedCourse = false;
    g->speedMin = 0.0f;
    g->speedMax = 0.0f;
    g->speedPoints = 0;
    g->speedScored = 0;
    g->courseBonus=0;g->finalScore=0;g->highScoreRank=-1;g->newHighScore=false;g->resultsRecorded=false;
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
    g->level = 3;
    g->playerForm = 1;
    g->selectedCourse = VIB_COURSE_BRONZE;
    g->running = true;
    g->beatPeriod = 0.5f;
    vib_load_scores(g);
}

static void reset_track_state(VibGame *g)
{
    g->obstacleCount=0;
    g->distance=0.0f;
    g->beatClock=0.0f;
    g->beatIndex=0;
    g->nextAudioEvent=0;
    g->actionTimer=0;
    g->stumbleTimer=0;
    g->playerMove=0;
    g->rumbleTimer=0;g->rumbleStrength=0;
    g->pressCount=0;
    g->pressBonus=0;
    g->paused=false;
    g->roadPressed=0;
}

static void queue_track(VibGame *g,int track)
{
    if(g->trackQueueCount<100)g->trackQueue[g->trackQueueCount++]=track;
}

static bool build_track_queue(VibGame *g,int mode)
{
    int i,start,count;
    g->trackQueueCount=0;
    if(!g->cdReady||!g->cdTrackCount)return false;
    if(mode<=VIB_COURSE_GOLD){
        start=mode*2;
        for(i=start;i<start+2&&(unsigned)i<g->cdTrackCount;i++)queue_track(g,i);
    }else if(mode==VIB_COURSE_ONE_TRACK||g->speedCourse){
        queue_track(g,g->cdTrackIndex);
    }else if(mode==VIB_COURSE_ALL_TRACKS||mode==VIB_COURSE_IN_ORDER){
        count=(int)g->cdTrackCount;if(count>100)count=100;
        for(i=0;i<count;i++)queue_track(g,i);
        if(mode==VIB_COURSE_ALL_TRACKS&&count>1){
            unsigned seed=GetTickCount();
            for(i=count-1;i>0;i--){
                int j;int tmp;
                seed=seed*1664525u+1013904223u;
                j=(int)(seed%(unsigned)(i+1));
                tmp=g->trackQueue[i];g->trackQueue[i]=g->trackQueue[j];g->trackQueue[j]=tmp;
            }
        }
    }
    return g->trackQueueCount>0;
}

static bool begin_queued_track(VibGame *g)
{
    if(g->trackQueueIndex<0||g->trackQueueIndex>=g->trackQueueCount)return false;
    g->cdTrackIndex=g->trackQueue[g->trackQueueIndex];
    reset_track_state(g);
    if(!VibAudio_BeginAnalysis((unsigned)g->cdTrackIndex))return false;
    g->audioMode=true;
    g->demoMusicMode=false;
    g->audioError=0;
    g->screen=VIB_SCREEN_ANALYZING;
    return true;
}

static bool start_course(VibGame *g)
{
    int mode=g->selectedCourse;
    bool useDisc=false;
    bool discReady;
    unsigned tracks;
    VibGame_ResetLevel(g);
    g->courseMode=mode;
    g->courseAuto=(mode<=VIB_COURSE_GOLD);
    g->speedCourse=(mode>=VIB_COURSE_SPEED_1&&mode<=VIB_COURSE_SPEED_3);
    g->difficulty=(mode<=VIB_COURSE_GOLD)?mode:1;
    g->speedMin=0.0f;g->speedMax=0.0f;g->speedPoints=0;g->speedScored=0;
    if(g->speedCourse){
        int tier=mode-VIB_COURSE_SPEED_1;
        static const float maxSpeed[3]={3.5f,5.0f,6.2f};
        static const int points[3]={210,300,372};
        g->speedMin=1.5f;g->speedMax=maxSpeed[tier];g->speedPoints=points[tier];
        g->speed=120.0f*g->speedMin;
    }else g->speed=300.0f+(float)g->difficulty*35.0f;

    discReady=VibAudio_DiscPresent();
    tracks=VibAudio_GetTrackCount();
    VibGame_SetAudioDisc(g,discReady,tracks);
    if(mode<=VIB_COURSE_GOLD)useDisc=discReady;
    else useDisc=true;
    if(useDisc&&build_track_queue(g,mode)){
        g->trackQueueIndex=0;
        if(begin_queued_track(g))return true;
        if(mode<=VIB_COURSE_GOLD){
            g->trackQueueCount=0;g->audioMode=false;g->audioError=0;
            g->demoMusicMode=VibAudio_PlayDemoMusic();g->screen=VIB_SCREEN_PLAY;return true;
        }
        g->audioError=2;g->audioMode=false;g->screen=VIB_SCREEN_MENU;return false;
    }
    if(mode>=VIB_COURSE_ONE_TRACK&&mode<=VIB_COURSE_IN_ORDER){
        g->audioError=1;g->screen=VIB_SCREEN_MENU;return false;
    }
    g->audioMode=false;
    g->demoMusicMode=VibAudio_PlayDemoMusic();
    g->screen=VIB_SCREEN_PLAY;
    return true;
}

static void remove_obstacle(VibGame *g, int index)
{
    int i;
    for (i = index; i < g->obstacleCount - 1; ++i)
        g->obstacles[i] = g->obstacles[i + 1];
    --g->obstacleCount;
}

static void enter_results(VibGame *g,bool recordScore)
{
    static const int rankBonus[4]={30,20,15,0};
    int i;
    if(g->resultsRecorded)return;
    g->courseBonus=g->score*rankBonus[g->playerForm]/100;
    g->finalScore=g->score+g->courseBonus;
    g->highScoreRank=-1;g->newHighScore=false;g->resultsRecorded=true;
    if(recordScore&&g->courseMode>=0&&g->courseMode<9){
        for(i=0;i<3;i++)if(g->finalScore>g->highScores[g->courseMode][i]){
            int j;for(j=2;j>i;j--)g->highScores[g->courseMode][j]=g->highScores[g->courseMode][j-1];
            g->highScores[g->courseMode][i]=g->finalScore;
            g->highScoreRank=i;g->newHighScore=true;break;
        }
        if(g->newHighScore)vib_save_scores(g);
    }
    g->screen=VIB_SCREEN_RESULTS;
}

static void miss(VibGame *g)
{
    ++g->misses;
    g->combo=0;g->chain=0;g->pressCount=0;g->pressBonus=0;
    g->stumbleTimer=28;g->actionTimer=0;g->rumbleTimer=10;g->rumbleStrength=0x7000;
    VibAudio_PlayEffect(false,0);
    if(g->level/3==0){
        g->level=3;
        g->missesInStage=0;
    }else if(++g->missesInStage>=3){
        g->missesInStage=0;
        if(g->level<11)++g->level;
        else g->gameOver=true;
    }
    g->playerForm=g->level/3;
    g->playerMove=0;
    if(g->gameOver)enter_results(g,true);
}

static void judge(VibGame *g, VibObstacle *o)
{
    int form=g->level/3;
    int base=(o->type&(o->type-1))?3:1;
    int bonus=g->pressCount?g->pressBonus:0;
    int times=form==0?2:1;
    g->score+=(base+bonus+g->chain)*times;
    g->pressCount=0;g->pressBonus=0;
    ++g->chain;if(g->chain>10)g->chain=10;
    if(g->chain>g->bestCombo)g->bestCombo=g->chain;
    if(g->speedCourse&&g->speedPoints>0){
        g->speedScored+=base+bonus+g->chain;
        float progress=(float)g->speedScored/(float)g->speedPoints;
        if(progress>1.0f)progress=1.0f;
        if(progress<0.0f)progress=0.0f;
        g->speed=120.0f*(g->speedMin+(g->speedMax-g->speedMin)*sqrtf(progress));
    }
    if(!g->courseAuto&&!g->speedCourse&&form!=0){
        ++g->combo;
        if(g->combo>=18){
            --form;g->level=form*3;g->playerForm=form;
            g->combo=0;g->missesInStage=0;
        }
    }
    g->playerMove=(unsigned)o->type;
    g->actionTimer=30;g->stumbleTimer=0;
    g->rumbleTimer=0;g->rumbleStrength=0;
    VibAudio_PlayEffect(true,(unsigned)g->chain);
    o->passed=1;
}

static DWORD road_buttons(const XINPUT_GAMEPAD *pad)
{
    DWORD result=0;
    if(!pad)return 0;
    if((pad->wButtons&XINPUT_GAMEPAD_LEFT_SHOULDER)||pad->bLeftTrigger>=128)result|=VIB_OBS_BLOCK;
    if((pad->wButtons&XINPUT_GAMEPAD_RIGHT_SHOULDER)||pad->bRightTrigger>=128)result|=VIB_OBS_LOOP;
    if(pad->wButtons&(XINPUT_GAMEPAD_DPAD_UP|XINPUT_GAMEPAD_DPAD_DOWN))result|=VIB_OBS_PIT;
    if(pad->wButtons&(XINPUT_GAMEPAD_Y|XINPUT_GAMEPAD_A))result|=VIB_OBS_WAVE;
    return result;
}

static void record_early_press(VibGame *g,VibObstacle *pending)
{
    static const DWORD order[4]={VIB_OBS_BLOCK,VIB_OBS_PIT,VIB_OBS_LOOP,VIB_OBS_WAVE};
    int i,j;
    /* Early inputs belong to the obstacle they target. Matching inputs are
       buffered on that obstacle, so a clean early chord is accepted as soon
       as it reaches the timing window. Incorrect early presses never earn
       score and cannot leak into the next obstacle. */
    for(i=0;i<4&&g->pressCount<2;i++){
        DWORD road=order[i];
        if(g->roadPressed&road){
            int already=0;
            if(!(pending->type&road))continue;
            if(pending->pressed&road)continue;
            for(j=0;j<g->pressCount;j++)if(g->pressRoads[j]==road)already=1;
            if(!already){
                pending->pressed|=road;
                g->pressBonus+=1;
                g->pressRoads[g->pressCount++]=road;
            }
        }
    }
}
void VibGame_Update(VibGame *g, const XINPUT_GAMEPAD *pad, float dt)
{
    DWORD buttons = pad ? pad->wButtons : 0;
    DWORD down = buttons & ~g->previousButtons;
    DWORD roadDown = road_buttons(pad);
    g->pressed = down;
    g->previousButtons = buttons;
    g->roadPressed = roadDown & ~g->previousRoadButtons;
    g->previousRoadButtons = roadDown;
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
            int previousSelection=g->selectedCourse;
            if(pressed(g,XINPUT_GAMEPAD_DPAD_UP))g->selectedCourse=(g->selectedCourse+VIB_COURSE_COUNT-1)%VIB_COURSE_COUNT;
            if(pressed(g,XINPUT_GAMEPAD_DPAD_DOWN))g->selectedCourse=(g->selectedCourse+1)%VIB_COURSE_COUNT;
            if(g->selectedCourse!=VIB_COURSE_TUTORIAL&&(pressed(g,XINPUT_GAMEPAD_X)||(!g->cdReady&&previousSelection!=g->selectedCourse))){
                bool discReady=VibAudio_DiscPresent();
                unsigned trackCount=VibAudio_GetTrackCount();
                VibGame_SetAudioDisc(g,discReady,trackCount);
                g->audioError=discReady?0:1;
            }
        }
        if((g->selectedCourse==VIB_COURSE_ONE_TRACK||
            (g->selectedCourse>=VIB_COURSE_SPEED_1&&g->selectedCourse<=VIB_COURSE_SPEED_3))&&g->cdTrackCount){
            if(pressed(g,XINPUT_GAMEPAD_DPAD_LEFT))g->cdTrackIndex=(g->cdTrackIndex+(int)g->cdTrackCount-1)%(int)g->cdTrackCount;
            if(pressed(g,XINPUT_GAMEPAD_DPAD_RIGHT))g->cdTrackIndex=(g->cdTrackIndex+1)%(int)g->cdTrackCount;
        }
        if(pressed(g,XINPUT_GAMEPAD_A)||pressed(g,XINPUT_GAMEPAD_START)){
            if(g->selectedCourse==VIB_COURSE_TUTORIAL){g->tutorialPage=0;g->screen=VIB_SCREEN_TUTORIAL;}
            else {start_course(g);g->previousButtons=buttons;g->previousRoadButtons=roadDown;}
        }
        if(pressed(g,XINPUT_GAMEPAD_B))g->screen=VIB_SCREEN_TITLE;
        break;
    case VIB_SCREEN_TUTORIAL:
        if (pressed(g, XINPUT_GAMEPAD_A) || pressed(g, XINPUT_GAMEPAD_START) ||
            pressed(g, XINPUT_GAMEPAD_DPAD_RIGHT)) {
            ++g->tutorialPage;
            if (g->tutorialPage >= 5) g->screen = VIB_SCREEN_MENU;
        }
        if (pressed(g, XINPUT_GAMEPAD_B) || pressed(g, XINPUT_GAMEPAD_DPAD_LEFT)) {
            if (g->tutorialPage > 0) --g->tutorialPage;
            else g->screen = VIB_SCREEN_MENU;
        }
        break;
    case VIB_SCREEN_ANALYZING:
        if(pressed(g,XINPUT_GAMEPAD_B)){
            VibAudio_CancelAnalysis();g->audioMode=false;g->screen=VIB_SCREEN_MENU;break;
        }
        VibAudio_AnalyzeStep(16);
        if(VibAudio_AnalysisComplete()){
            if(VibAudio_AnalysisSucceeded()&&VibAudio_PlayTrack((unsigned)g->cdTrackIndex)){
                reset_track_state(g);
                g->previousButtons=buttons;g->previousRoadButtons=roadDown;
                g->audioMode=true;g->screen=VIB_SCREEN_PLAY;
            }else{
                VibAudio_Stop();g->audioMode=false;
                if(g->courseMode<=VIB_COURSE_GOLD&&g->trackQueueIndex==0){
                    g->audioError=0;g->demoMusicMode=VibAudio_PlayDemoMusic();reset_track_state(g);g->screen=VIB_SCREEN_PLAY;
                }else{
                    g->audioError=2;
                    if(g->trackQueueIndex==0)g->screen=VIB_SCREEN_MENU;else enter_results(g,false);
                }
            }
        }
        break;
    case VIB_SCREEN_PLAY:
        if (g->paused) break;

        if(g->audioMode){
            const float lead=(1280.0f-VIB_PLAYER_X)/g->speed;
            const VibAudioEvent *event;
            VibAudio_Update();
            if(!VibAudio_IsPlaying() && (VibAudio_GetPositionSeconds()>0.0f||VibAudio_HasError())){
                bool failed=VibAudio_HasError();
                VibAudio_Stop();
                if(failed){g->audioError=3;enter_results(g,false);g->resultTimer=0;break;}
                if(g->trackQueueIndex+1<g->trackQueueCount){
                    ++g->trackQueueIndex;
                    if(begin_queued_track(g))break;
                    g->audioError=2;enter_results(g,false);g->resultTimer=0;break;
                }
                enter_results(g,true);g->resultTimer=0;break;
            }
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
                        g->obstacles[g->obstacleCount-1].eventTimeSeconds=event->timeSeconds;
                    }
                }
                ++g->nextAudioEvent;
            }
            /* A very quiet or heavily compressed track can legitimately
               produce no detector peaks. Keep that track playable with a
               tempo fallback instead of presenting an empty course. */
            if(VibAudio_GetEventCount()==0){
                static const int fallbackPhrase[16]={
                    -1,VIB_OBS_BLOCK,-1,VIB_OBS_WAVE,VIB_OBS_LOOP,-1,VIB_OBS_PIT,-1,
                    VIB_OBS_BLOCK|VIB_OBS_PIT,-1,VIB_OBS_LOOP|VIB_OBS_WAVE,-1,VIB_OBS_WAVE,VIB_OBS_BLOCK|VIB_OBS_LOOP,-1,VIB_OBS_PIT
                };
                float duration=VibAudio_GetDurationSeconds();
                while((float)g->nextAudioEvent*g->beatPeriod<=g->beatClock+lead&&
                      (float)g->nextAudioEvent*g->beatPeriod<duration){
                    unsigned ordinal=g->nextAudioEvent;
                    int type=fallbackPhrase[ordinal&15];
                    if(g->difficulty==0&&(ordinal%4)==0)type=-1;
                    if(g->difficulty==0&&type>0&&(type&(type-1))){
                        if(type&VIB_OBS_BLOCK)type=VIB_OBS_BLOCK;
                        else if(type&VIB_OBS_LOOP)type=VIB_OBS_LOOP;
                        else if(type&VIB_OBS_WAVE)type=VIB_OBS_WAVE;
                        else type=VIB_OBS_PIT;
                    }
                    if(g->difficulty==2&&type>0&&!(type&(type-1))&&(ordinal%3)==0){
                        if(type==VIB_OBS_BLOCK)type|=VIB_OBS_LOOP;
                        else if(type==VIB_OBS_LOOP)type|=VIB_OBS_WAVE;
                        else type|=VIB_OBS_PIT;
                    }
                    if(type>0&&g->obstacleCount<32){
                        spawn(g,type);
                        g->obstacles[g->obstacleCount-1].x=VIB_PLAYER_X+g->speed*((float)ordinal*g->beatPeriod-g->beatClock);
                        g->obstacles[g->obstacleCount-1].eventTimeSeconds=(float)ordinal*g->beatPeriod;
                    }
                    ++g->nextAudioEvent;
                }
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
                    g->obstacles[g->obstacleCount-1].eventTimeSeconds=(float)ordinal*g->beatPeriod;
                }
                ++g->nextAudioEvent;
            }
        } else {
            g->beatClock += dt;
        }
        g->distance += g->speed * dt;
        if (!g->audioMode && !g->demoMusicMode) {
            static const int phrase[16] = {
                -1, VIB_OBS_BLOCK, -1, VIB_OBS_WAVE, VIB_OBS_LOOP, -1, VIB_OBS_PIT, -1,
                VIB_OBS_BLOCK|VIB_OBS_PIT, -1, VIB_OBS_LOOP|VIB_OBS_WAVE, -1, VIB_OBS_WAVE, VIB_OBS_BLOCK|VIB_OBS_LOOP, -1, VIB_OBS_PIT
            };
            /* Process every beat crossed by this frame without skipping chart entries. */
            while ((int)(g->beatClock/g->beatPeriod) > g->beatIndex) {
                int pattern;
                ++g->beatIndex;
                pattern = phrase[g->beatIndex & 15];
                if (pattern != -1 && g->distance > 350.0f)
                    spawn(g, pattern);
            }
        }
        {
            int i;
            VibObstacle *current=NULL,*pending=NULL;
            for(i=0;i<g->obstacleCount;i++){
                VibObstacle *o=&g->obstacles[i];
                if(o->eventTimeSeconds>=0.0f&&(g->audioMode||g->demoMusicMode))
                    o->x=VIB_PLAYER_X+g->speed*(o->eventTimeSeconds-g->beatClock);
                else
                    o->x-=g->speed*dt;
                o->hitWindow=g->speed*0.20f;
                if(o->passed)continue;
                if(o->x<VIB_PLAYER_X-o->hitWindow){
                    miss(g);o->passed=1;
                    if(g->screen==VIB_SCREEN_RESULTS)break;
                }else if(o->x<=VIB_PLAYER_X+o->hitWindow){
                    if(!current)current=o;
                }else if(!pending)pending=o;
            }
            if(g->screen!=VIB_SCREEN_RESULTS&&g->courseAuto&&current&&current->x<=VIB_PLAYER_X){
                current->pressed=(unsigned)current->type;
                judge(g,current);
            }else if(g->screen!=VIB_SCREEN_RESULTS&&!g->courseAuto&&g->actionTimer==0){
                if(current){
                    /* A chord may have been completed before the obstacle
                       entered the hit window. Judge that buffered chord first. */
                    if(current->pressed==(unsigned)current->type){
                        judge(g,current);
                    }else if(g->roadPressed){
                        if(g->roadPressed&~(DWORD)current->type){
                            miss(g);current->passed=1;
                        }else{
                            current->pressed|=(unsigned)g->roadPressed;
                            if(current->pressed==(unsigned)current->type)judge(g,current);
                        }
                    }
                }else if(pending&&g->roadPressed){
                    record_early_press(g,pending);
                }
            }
            for(i=g->obstacleCount-1;i>=0;--i)
                if(g->obstacles[i].x+g->obstacles[i].width<0.0f)
                    remove_obstacle(g,i);
        }
        if (!g->audioMode && g->screen == VIB_SCREEN_PLAY && g->distance > 18000.0f)
            enter_results(g,true);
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
