#ifndef VIB360_AUDIO_CD_H
#define VIB360_AUDIO_CD_H
#include <xtl.h>
#include "audio_toc.h"

typedef struct VibAudioEvent { float timeSeconds; int obstacleType; float speedScale; } VibAudioEvent;

bool VibAudio_Initialize();
void VibAudio_Shutdown();
bool VibAudio_DiscPresent();
unsigned VibAudio_GetTrackCount();
const VibCdTrack *VibAudio_GetTrack(unsigned index);
bool VibAudio_BeginAnalysis(unsigned index);
bool VibAudio_AnalyzeStep(unsigned maxSectors);
bool VibAudio_AnalysisComplete();
bool VibAudio_AnalysisSucceeded();
float VibAudio_AnalysisProgress();
void VibAudio_CancelAnalysis();
bool VibAudio_AnalyzeTrack(unsigned index);
unsigned VibAudio_GetEventCount();
const VibAudioEvent *VibAudio_GetEvent(unsigned index);
bool VibAudio_PlayTrack(unsigned index);
void VibAudio_Stop();
void VibAudio_Pause();
void VibAudio_Resume();
void VibAudio_Update();
void VibAudio_PlayEffect(bool success, unsigned combo);
bool VibAudio_PlayDemoMusic();
void VibAudio_StopDemoMusic();
bool VibAudio_IsDemoPlaying();
float VibAudio_GetDemoPositionSeconds();
bool VibAudio_IsPlaying();
bool VibAudio_HasError();
float VibAudio_GetPositionSeconds();
float VibAudio_GetDurationSeconds();
#endif
