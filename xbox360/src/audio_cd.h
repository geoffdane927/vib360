#ifndef VIB360_AUDIO_CD_H
#define VIB360_AUDIO_CD_H
#include <xtl.h>
#include "audio_toc.h"

bool VibAudio_Initialize();
void VibAudio_Shutdown();
bool VibAudio_DiscPresent();
unsigned VibAudio_GetTrackCount();
const VibCdTrack *VibAudio_GetTrack(unsigned index);
bool VibAudio_PlayTrack(unsigned index);
void VibAudio_Stop();
void VibAudio_Pause();
void VibAudio_Resume();
bool VibAudio_GetFeatures(float *energy, float *flux, float *brightness);
void VibAudio_Update();
bool VibAudio_IsPlaying();
float VibAudio_GetPositionSeconds();
float VibAudio_GetDurationSeconds();
#endif
