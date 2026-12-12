#include "audio_cd.h"
#include "custom_course.h"
#include <xaudio2.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <stddef.h>

enum {
    VIB_IOCTL_SCSI_PASS_THROUGH_DIRECT = 0x0004D014,
    VIB_NT_DEVICE_IO_CONTROL_FILE = 217, /* Xbox 360 xboxkrnl NtDeviceIoControlFile */
    VIB_NT_WAIT_FOR_SINGLE_OBJECT_EX = 253, /* Xbox 360 xboxkrnl NtWaitForSingleObjectEx */
    VIB_MMC_READ_TOC = 0x43,
    VIB_MMC_READ_CD = 0xBE,
    VIB_SCSI_DATA_IN = 1,
    VIB_CD_SECTOR_BYTES = 2352,
    VIB_SECTORS_PER_BUFFER = 32,
    VIB_AUDIO_BUFFER_COUNT = 4,
    VIB_DMA_ALIGNMENT = 4096,
    VIB_AUDIO_BUFFER_BYTES = VIB_CD_SECTOR_BYTES * VIB_SECTORS_PER_BUFFER
};

/* Layout-compatible with SCSI_PASS_THROUGH_DIRECT in the Windows/Xbox
   storage headers. Keep the sense buffer in the same allocation so the
   driver can report command failures without touching unrelated memory. */
typedef struct {
    USHORT length;
    UCHAR scsiStatus;
    UCHAR path;
    UCHAR target;
    UCHAR lun;
    UCHAR cdbLength;
    UCHAR senseInfoLength;
    UCHAR dataIn;
    ULONG transferBytes;
    ULONG timeoutSeconds;
    void *data;
    ULONG senseInfoOffset;
    UCHAR cdb[16];
    UCHAR sense[32];
} VibScsiRequest;

/* Xbox 360 is a 32-bit target. These offsets must match the native
   SCSI_PASS_THROUGH_DIRECT ABI used by the CD drive IOCTL. */
typedef char VibScsiCdbOffsetCheck[(offsetof(VibScsiRequest,cdb)==28)?1:-1];
typedef char VibScsiSenseOffsetCheck[(offsetof(VibScsiRequest,sense)==44)?1:-1];

typedef NTSTATUS (NTAPI *VibDeviceIoControl)(HANDLE,HANDLE,PVOID,PVOID,PIO_STATUS_BLOCK,
    ULONG,PVOID,ULONG,PVOID,ULONG);
typedef NTSTATUS (NTAPI *VibWaitForSingleObjectEx)(HANDLE,BOOLEAN,BOOLEAN,PLARGE_INTEGER);

struct VibAudioBuffer {
    BYTE *data;
    volatile LONG free;
    ULONG bytes;
    ULONG firstLba;
};

/* The inline voice callback references this flag, so declare it first. */
static volatile LONG s_callbackError=0;

class VibAudioCallback : public IXAudio2VoiceCallback {
public:
    void STDMETHODCALLTYPE OnVoiceProcessingPassStart(UINT32) {}
    void STDMETHODCALLTYPE OnVoiceProcessingPassEnd() {}
    void STDMETHODCALLTYPE OnStreamEnd() {}
    void STDMETHODCALLTYPE OnBufferStart(void *) {}
    void STDMETHODCALLTYPE OnBufferEnd(void *context) {
        VibAudioBuffer *buffer=(VibAudioBuffer *)context;
        if(buffer) InterlockedExchange(&buffer->free,1);
    }
    void STDMETHODCALLTYPE OnLoopEnd(void *) {}
    void STDMETHODCALLTYPE OnVoiceError(void *,HRESULT) {
        InterlockedExchange(&s_callbackError,1);
    }
};

static IXAudio2 *s_engine=NULL;
static IXAudio2MasteringVoice *s_master=NULL;
static IXAudio2SourceVoice *s_voice=NULL;
static IXAudio2SourceVoice *s_effectVoice=NULL;
static IXAudio2SourceVoice *s_demoVoice=NULL;
static BYTE *s_demoData=NULL;
static volatile LONG s_demoPlaying=0,s_demoPaused=0;
static VibAudioCallback s_callback;
static VibAudioBuffer s_effectSlot;
static SHORT *s_effectPcm=NULL;
static bool s_effectStarted=false;
static VibAudioBuffer s_buffers[VIB_AUDIO_BUFFER_COUNT];
static HANDLE s_drive=NULL;
static VibDeviceIoControl s_deviceIo=NULL;
static VibWaitForSingleObjectEx s_waitForIo=NULL;
static VibCdToc s_toc;
static unsigned s_trackCount=0;
static unsigned s_trackIndex=0;
static ULONG s_nextLba=0;
static ULONG s_endLba=0;
static ULONG s_trackStartLba=0;
static volatile LONG s_paused=0;
static bool s_initialized=false;
static volatile LONG s_playing=0;
static volatile LONG s_audioError=0;
static HANDLE s_worker=NULL;
static volatile LONG s_workerStop=0;
static bool s_discPresent=false;
static VibAudioEvent s_chart[4096];
static unsigned s_chartCount=0;
static unsigned s_chartTrack=0xFFFFFFFF;
static BYTE *s_analysisBuffer=NULL;
static ULONG s_analysisLba=0,s_analysisStart=0,s_analysisEnd=0;
static volatile bool s_analysisActive=false,s_analysisComplete=false,s_analysisSuccess=false;
static HANDLE s_analysisWorker=NULL;
static volatile LONG s_analysisStop=0;

/* PS1 OnsetModule state. The 32-block ring and rolling energy windows
   mirror SignalModule.cpp; course timing/road selection comes from the
   estimated SYSTEM3.FSL replacement in custom_course.cpp. */
static SHORT s_analysisHistory[32][128];
static SHORT s_analysisPending[128];
static unsigned s_analysisPendingCount=0;
static unsigned s_analysisHistoryIndex=0;
static int s_analysisShortLevel=0,s_analysisLongLevel=0;
static int s_analysisSamplePosition=0,s_analysisWindowStart=0,s_analysisWindow=0;
static bool s_analysisCandidateValid=false,s_analysisActiveCueValid=false;
static int s_analysisCandidateTime=0,s_analysisCandidateLevel=0,s_analysisCandidateBackground=1;
static int s_analysisCandidatePeriod=11025,s_analysisCandidateSelectPeriod=11025;
static int s_analysisActiveTime=0,s_analysisActiveLevel=0,s_analysisActiveBackground=1;
static int s_analysisActivePeriod=11025,s_analysisActiveSelectPeriod=11025;
static int s_analysisLastEventSample=-1000000;
static unsigned s_analysisCourseSeed=0;

static DWORD WINAPI vib_audio_worker(LPVOID context);
static DWORD WINAPI vib_analysis_worker(LPVOID context);
static bool vib_analyze_step_internal(unsigned maxSectors);

static DWORD WINAPI vib_audio_worker(LPVOID context);
static DWORD WINAPI vib_analysis_worker(LPVOID context);
static bool vib_analyze_step_internal(unsigned maxSectors);

static bool vib_open_drive()
{
    static const CHAR path[]="\\Device\\CdRom0";
    ANSI_STRING name;
    OBJECT_ATTRIBUTES attributes;
    IO_STATUS_BLOCK io;
    name.Length=(USHORT)(sizeof(path)-1);
    name.MaximumLength=(USHORT)sizeof(path);
    name.Buffer=(PCHAR)path;
    attributes.RootDirectory=NULL;
    attributes.ObjectName=&name;
    attributes.Attributes=0x40;
    attributes.SecurityDescriptor=NULL;
    attributes.SecurityQualityOfService=NULL;
    ZeroMemory(&io,sizeof(io));
    /* CD-DA playback is read-only; requesting write access can cause
       optical-drive handles to be rejected by the device stack. */
    return NT_SUCCESS(NtCreateFile(&s_drive,GENERIC_READ|SYNCHRONIZE,
        &attributes,&io,NULL,0,FILE_SHARE_READ|FILE_SHARE_WRITE,FILE_OPEN,
        FILE_SYNCHRONOUS_IO_NONALERT));
}

static bool vib_scsi(const UCHAR *cdb,ULONG cdbLength,void *data,ULONG bytes)
{
    VibScsiRequest request;
    IO_STATUS_BLOCK io;
    NTSTATUS status;
    if(!s_drive||!s_deviceIo||!data||!bytes||cdbLength>16)return false;
    ZeroMemory(&request,sizeof(request));
    request.length=(USHORT)((BYTE *)request.sense-(BYTE *)&request);
    request.cdbLength=(UCHAR)cdbLength;
    request.senseInfoLength=sizeof(request.sense);
    request.dataIn=VIB_SCSI_DATA_IN;
    request.transferBytes=bytes;
    request.timeoutSeconds=8;
    request.data=data;
    request.senseInfoOffset=(ULONG)((BYTE *)request.sense-(BYTE *)&request);
    memcpy(request.cdb,cdb,cdbLength);
    io.Status=STATUS_PENDING;
    io.Information=0;
    status=s_deviceIo(s_drive,NULL,NULL,NULL,&io,VIB_IOCTL_SCSI_PASS_THROUGH_DIRECT,
        &request,sizeof(request),&request,sizeof(request));
    /* The drive handle is opened for synchronous I/O. Some XDK builds
       nevertheless return STATUS_PENDING; use the completed I/O status
       block rather than treating STATUS_PENDING as a successful command. */
    if(status==STATUS_PENDING){
        NTSTATUS waitStatus;
        /* STATUS_PENDING is not a completed transfer. If the wait export is
           unavailable, fail rather than accepting the untouched request. */
        if(!s_waitForIo)return false;
        waitStatus=s_waitForIo(s_drive,FALSE,FALSE,NULL);
        if(!NT_SUCCESS(waitStatus))return false;
        status=io.Status;
    }
    return NT_SUCCESS(status)&&request.scsiStatus==0&&request.transferBytes==bytes;
}

static bool vib_read_toc()
{
    BYTE *buffer=(BYTE *)MmAllocatePhysicalMemoryEx(0,4096,PAGE_READWRITE,0,0xFFFFFFFF,4096);
    UCHAR cdb[10]={VIB_MMC_READ_TOC,2,0,0,0,0,0,0,4,0};
    ULONG length;
    bool ok=false;
    if(!buffer)return false;
    ZeroMemory(buffer,4096);
    if(vib_scsi(cdb,10,buffer,4)){
        length=(((ULONG)buffer[0]<<8)|buffer[1])+2;
        if(length>=4&&length<=VIB_CD_TOC_MAX_BYTES){
            cdb[7]=(UCHAR)(length>>8);cdb[8]=(UCHAR)length;
            if(vib_scsi(cdb,10,buffer,length))
                ok=vib_cd_toc_parse(&s_toc,buffer,length);
        }
    }
    MmFreePhysicalMemory(0,buffer);
    if(!ok)return false;
    s_trackCount=0;
    {
        unsigned i;
        for(i=0;i<s_toc.count;i++)if(s_toc.tracks[i].is_audio)s_trackCount++;
    }
    return s_trackCount>0;
}

static bool vib_read_sectors(ULONG lba,ULONG sectors,BYTE *buffer)
{
    /* Expected sector type 0 accepts CD-DA; byte 9 requests only the
       2,352-byte user-data/audio payload (no sync/header/subchannel). */
    UCHAR cdb[12]={VIB_MMC_READ_CD,0,(UCHAR)(lba>>24),(UCHAR)(lba>>16),
        (UCHAR)(lba>>8),(UCHAR)lba,0,0,(UCHAR)sectors,0x10,0,0};
    return vib_scsi(cdb,12,buffer,sectors*VIB_CD_SECTOR_BYTES);
}

static void vib_stop_worker()
{
    if(s_worker){
        InterlockedExchange(&s_workerStop,1);
        WaitForSingleObject(s_worker,INFINITE);
        CloseHandle(s_worker);
        s_worker=NULL;
    }
}

static void vib_flush_voice()
{
    vib_stop_worker();
    if(s_voice){
        s_voice->Stop(0,0);
        s_voice->FlushSourceBuffers();
        s_voice->DestroyVoice();
        s_voice=NULL;
    }
    unsigned i;
    for(i=0;i<VIB_AUDIO_BUFFER_COUNT;i++)if(s_buffers[i].data)InterlockedExchange(&s_buffers[i].free,1);
}

bool VibAudio_Initialize()
{
    HANDLE module=NULL;
    void *address=NULL;
    WAVEFORMATEX effectFormat;
    unsigned i;
    if(s_initialized)return true;
    if(FAILED(XAudio2Create(&s_engine,0,XAUDIO2_DEFAULT_PROCESSOR)))goto fail;
    if(FAILED(s_engine->CreateMasteringVoice(&s_master,2,44100,0,0,NULL)))goto fail;
    for(i=0;i<VIB_AUDIO_BUFFER_COUNT;i++){
        s_buffers[i].data=(BYTE *)MmAllocatePhysicalMemoryEx(0,VIB_AUDIO_BUFFER_BYTES,
            PAGE_READWRITE,0,0xFFFFFFFF,VIB_DMA_ALIGNMENT);
        s_buffers[i].free=1;
        if(!s_buffers[i].data)goto fail;
    }
    s_deviceIo=NULL;s_waitForIo=NULL;
    if(XexGetModuleHandle("xboxkrnl.exe",&module)==0&&module){
        if(XexGetProcedureAddress(module,VIB_NT_DEVICE_IO_CONTROL_FILE,&address)==0&&address)
            s_deviceIo=(VibDeviceIoControl)address;
        address=NULL;
        if(XexGetProcedureAddress(module,VIB_NT_WAIT_FOR_SINGLE_OBJECT_EX,&address)==0&&address)
            s_waitForIo=(VibWaitForSingleObjectEx)address;
    }
    s_effectPcm=(SHORT *)MmAllocatePhysicalMemoryEx(0,4410*2*sizeof(SHORT),PAGE_READWRITE,0,0xFFFFFFFF,VIB_DMA_ALIGNMENT);
    s_effectSlot.data=(BYTE *)s_effectPcm;s_effectSlot.free=1;
    if(!s_effectPcm)goto fail;
    ZeroMemory(&effectFormat,sizeof(effectFormat));
    effectFormat.wFormatTag=WAVE_FORMAT_PCM;effectFormat.nChannels=2;effectFormat.nSamplesPerSec=44100;
    effectFormat.nAvgBytesPerSec=176400;effectFormat.nBlockAlign=4;effectFormat.wBitsPerSample=16;
    if(FAILED(s_engine->CreateSourceVoice(&s_effectVoice,&effectFormat,0,XAUDIO2_DEFAULT_FREQ_RATIO,&s_callback,NULL,NULL)))goto fail;
    s_initialized=true;
    return true;
fail:
    /* Release any engine, voice, and DMA buffers acquired before failure. */
    VibAudio_Shutdown();
    return false;
}

bool VibAudio_DiscPresent()
{
    if(s_drive){NtClose(s_drive);s_drive=NULL;}
    s_discPresent=false;s_trackCount=0;s_toc.count=0;
    /* The parsed MMC TOC is authoritative and also handles mixed-mode discs;
       avoid depending on an unrelated XAM media-info export ordinal. */
    if(!vib_open_drive())return false;
    s_discPresent=vib_read_toc();
    if(!s_discPresent){NtClose(s_drive);s_drive=NULL;s_trackCount=0;s_toc.count=0;}
    return s_discPresent;
}

unsigned VibAudio_GetTrackCount(){return s_trackCount;}
const VibCdTrack *VibAudio_GetTrack(unsigned index)
{
    unsigned i,n=0;
    for(i=0;i<s_toc.count;i++)if(s_toc.tracks[i].is_audio){
        if(n==index)return &s_toc.tracks[i];
        ++n;
    }
    return NULL;
}

static bool vib_level_above(int level,int background,int otherLevel,int otherBackground)
{
    if(background<=0)background=1;
    if(otherBackground<=0)otherBackground=1;
    return (long long)otherLevel*background<(long long)level*otherBackground;
}

static void vib_emit_active_cue()
{
    int obstacle;
    if(!s_analysisActiveCueValid)return;
    obstacle=VibCourse_NextObstacle(s_analysisActiveTime);
    if(obstacle!=0 && s_chartCount<4096 &&
       s_analysisActiveTime-s_analysisLastEventSample>=s_analysisActivePeriod){
        s_chart[s_chartCount].timeSeconds=(float)s_analysisActiveTime/22050.0f;
        s_chart[s_chartCount].obstacleType=obstacle;
        ++s_chartCount;
        s_analysisLastEventSample=s_analysisActiveTime;
    }
    s_analysisActiveCueValid=false;
}

/* Port of PeakPicker::TakeCandidate / EndWindow. A later candidate only
   displaces the current cue when it is at least 1.5x stronger, unless the
   earlier cue is already safely more than two scaled road periods behind. */
static void vib_end_analysis_window(int windowEnd)
{
    if(s_analysisCandidateValid){
        if(s_analysisActiveCueValid){
            if(s_analysisCandidateTime-s_analysisActiveTime>2*s_analysisActivePeriod){
                vib_emit_active_cue();
                s_analysisActiveCueValid=true;
                s_analysisActiveTime=s_analysisCandidateTime;
                s_analysisActiveLevel=s_analysisCandidateLevel;
                s_analysisActiveBackground=s_analysisCandidateBackground;
                s_analysisActivePeriod=s_analysisCandidatePeriod;
                s_analysisActiveSelectPeriod=s_analysisCandidateSelectPeriod;
            }else if(vib_level_above(s_analysisCandidateLevel,s_analysisCandidateBackground,
                                    (3*s_analysisActiveLevel)/2,s_analysisActiveBackground)){
                s_analysisActiveTime=s_analysisCandidateTime;
                s_analysisActiveLevel=s_analysisCandidateLevel;
                s_analysisActiveBackground=s_analysisCandidateBackground;
                s_analysisActivePeriod=s_analysisCandidatePeriod;
                s_analysisActiveSelectPeriod=s_analysisCandidateSelectPeriod;
            }
        }else{
            s_analysisActiveCueValid=true;
            s_analysisActiveTime=s_analysisCandidateTime;
            s_analysisActiveLevel=s_analysisCandidateLevel;
            s_analysisActiveBackground=s_analysisCandidateBackground;
            s_analysisActivePeriod=s_analysisCandidatePeriod;
            s_analysisActiveSelectPeriod=s_analysisCandidateSelectPeriod;
        }
        s_analysisCandidateValid=false;
    }
    if(s_analysisActiveCueValid &&
       windowEnd-s_analysisActiveTime>2*s_analysisActivePeriod)
        vib_emit_active_cue();
}

static void vib_process_analysis_block(const SHORT *samples)
{
    unsigned i;
    unsigned writeIndex=s_analysisHistoryIndex;
    unsigned nextIndex=(writeIndex+1u)&31u;
    unsigned recentIndex=(nextIndex+32u-4u)&31u;
    SHORT *recent;
    SHORT *oldest;
    memcpy(s_analysisHistory[writeIndex],samples,128*sizeof(SHORT));
    s_analysisHistoryIndex=nextIndex;
    recent=s_analysisHistory[recentIndex];
    oldest=s_analysisHistory[nextIndex];

    i=0;
    while(i<128){
        int now=s_analysisSamplePosition;
        int end;
        int best=-1,bestShort=0,bestLong=1;
        VibCourseProfile profile;
        if(s_analysisWindow==0 || now-s_analysisWindowStart>=s_analysisWindow){
            if(s_analysisWindow!=0)s_analysisWindowStart+=s_analysisWindow;
            vib_end_analysis_window(s_analysisWindowStart);
            VibCourse_GetProfile(s_analysisWindowStart,&profile);
            if(s_analysisCandidateValid)s_analysisWindow=s_analysisCandidateSelectPeriod;
            else if(s_analysisActiveCueValid)s_analysisWindow=s_analysisActiveSelectPeriod;
            else s_analysisWindow=profile.selectPeriodSamples;
            if(s_analysisWindow<2205)s_analysisWindow=2205;
            while(now-s_analysisWindowStart>=s_analysisWindow){
                s_analysisWindowStart+=s_analysisWindow;
                vib_end_analysis_window(s_analysisWindowStart);
                VibCourse_GetProfile(s_analysisWindowStart,&profile);
                if(s_analysisCandidateValid)s_analysisWindow=s_analysisCandidateSelectPeriod;
                else if(s_analysisActiveCueValid)s_analysisWindow=s_analysisActiveSelectPeriod;
                else s_analysisWindow=profile.selectPeriodSamples;
                if(s_analysisWindow<2205)s_analysisWindow=2205;
            }
        }
        end=s_analysisWindowStart+s_analysisWindow-s_analysisSamplePosition;
        if(end>128)end=128;
        if(end<=(int)i)end=(int)i+1;
        for(;i<(unsigned)end;i++){
            int power=(int)samples[i]*(int)samples[i];
            s_analysisShortLevel-=((int)recent[i]*(int)recent[i])>>9;
            s_analysisShortLevel+=power>>9;
            s_analysisLongLevel-=((int)oldest[i]*(int)oldest[i])>>12;
            s_analysisLongLevel+=power>>12;
            if(s_analysisShortLevel>999999 &&
               vib_level_above(s_analysisShortLevel,s_analysisLongLevel,bestShort,bestLong)){
                best=(int)i;
                bestShort=s_analysisShortLevel;
                bestLong=s_analysisLongLevel>0?s_analysisLongLevel:1;
            }
            ++s_analysisSamplePosition;
        }
        if(best>=0){
            VibCourseProfile candidateProfile;
            if(!s_analysisCandidateValid ||
               vib_level_above(bestShort,bestLong,s_analysisCandidateLevel,s_analysisCandidateBackground)){
                VibCourse_GetProfile(s_analysisSamplePosition-(int)(end-(unsigned)best),&candidateProfile);
                s_analysisCandidateValid=true;
                s_analysisCandidateTime=s_analysisSamplePosition-(int)(end-(unsigned)best);
                s_analysisCandidateLevel=bestShort;
                s_analysisCandidateBackground=bestLong;
                s_analysisCandidatePeriod=candidateProfile.periodSamples;
                s_analysisCandidateSelectPeriod=candidateProfile.selectPeriodSamples;
            }
        }
    }
}

/* The real game flushes pending cues as its delayed audio stream catches up.
   The offline CD analyser has no further samples, so advance the peak picker
   by two road periods to commit the final candidate deterministically. */
static void vib_finish_analysis()
{
    int period=11025;
    VibCourseProfile profile;
    VibCourse_GetProfile(s_analysisSamplePosition,&profile);
    period=profile.periodSamples;
    if(s_analysisCandidateValid)period=s_analysisCandidatePeriod;
    vib_end_analysis_window(s_analysisSamplePosition+2*period+2);
    if(s_analysisCandidateValid){
        s_analysisActiveCueValid=true;
        s_analysisActiveTime=s_analysisCandidateTime;
        s_analysisActiveLevel=s_analysisCandidateLevel;
        s_analysisActiveBackground=s_analysisCandidateBackground;
        s_analysisActivePeriod=s_analysisCandidatePeriod;
        s_analysisCandidateValid=false;
    }
    if(s_analysisActiveCueValid)
        vib_end_analysis_window(s_analysisActiveTime+2*s_analysisActivePeriod+2);
}

static void vib_reset_analysis_state()
{
    memset(s_analysisPending,0,sizeof(s_analysisPending));
    memset(s_analysisHistory,0,sizeof(s_analysisHistory));
    s_analysisPendingCount=0;s_analysisHistoryIndex=0;
    s_analysisShortLevel=0;s_analysisLongLevel=0;
    s_analysisSamplePosition=0;s_analysisWindowStart=0;s_analysisWindow=0;
    s_analysisCandidateValid=false;s_analysisActiveCueValid=false;
    s_analysisCandidateTime=0;s_analysisCandidateLevel=0;s_analysisCandidateBackground=1;
    s_analysisCandidatePeriod=11025;s_analysisCandidateSelectPeriod=11025;
    s_analysisActiveTime=0;s_analysisActiveLevel=0;s_analysisActiveBackground=1;
    s_analysisActivePeriod=11025;s_analysisActiveSelectPeriod=11025;
    s_analysisLastEventSample=-1000000;
}
static void vib_flush_analysis_samples()
{
    if(s_analysisPendingCount){
        unsigned i;
        for(i=s_analysisPendingCount;i<128;i++)s_analysisPending[i]=0;
        vib_process_analysis_block(s_analysisPending);
        s_analysisPendingCount=0;
    }
    vib_finish_analysis();
    if(s_analysisCandidateValid){
        if(s_analysisCurrentValid)vib_place_analysis_candidate();
        s_analysisCurrentValid=1;
        s_analysisCurrentTime=s_analysisCandidateTime;
        s_analysisCurrentLevel=s_analysisCandidateLevel;
        s_analysisCurrentBackground=s_analysisCandidateBackground;
        s_analysisCurrentLow=s_analysisCandidateLow;
        s_analysisCurrentHigh=s_analysisCandidateHigh;
        s_analysisCandidateValid=0;
    }
    vib_place_analysis_candidate();
}

static void vib_reset_analysis_state()
{
    memset(s_analysisPending,0,sizeof(s_analysisPending));
    memset(s_analysisHistory,0,sizeof(s_analysisHistory));
    s_analysisPendingCount=0;s_analysisHistoryIndex=0;
    s_analysisShortLevel=0;s_analysisLongLevel=0;
    s_analysisSamplePosition=0;s_analysisWindowStart=0;
    s_analysisBestValid=0;s_analysisBestTime=0;s_analysisBestLevel=0;s_analysisBestBackground=1;
    s_analysisCandidateValid=0;s_analysisCandidateTime=0;s_analysisCandidateLevel=0;s_analysisCandidateBackground=1;
    s_analysisCurrentValid=0;s_analysisCurrentTime=0;s_analysisCurrentLevel=0;s_analysisCurrentBackground=1;
    s_analysisLastEventSample=-1000000;s_analysisLowFilter=0.0f;
}

void VibAudio_CancelAnalysis()
{
    if(s_analysisWorker){
        InterlockedExchange(&s_analysisStop,1);
        WaitForSingleObject(s_analysisWorker,INFINITE);
        CloseHandle(s_analysisWorker);
        s_analysisWorker=NULL;
    }
    if(s_analysisBuffer){MmFreePhysicalMemory(0,s_analysisBuffer);s_analysisBuffer=NULL;}
    s_analysisActive=false;s_analysisComplete=false;s_analysisSuccess=false;
    VibCourse_Reset(0,0);
    InterlockedExchange(&s_analysisStop,0);
    s_chartCount=0;s_chartTrack=0xFFFFFFFF;
    vib_reset_analysis_state();
}
bool VibAudio_BeginAnalysis(unsigned index)
{
    const VibCdTrack *track=VibAudio_GetTrack(index);
    VibAudio_CancelAnalysis();
    if(!s_initialized||!s_discPresent||!track)return false;
    if(!s_drive&&!vib_open_drive())return false;
    s_analysisBuffer=(BYTE *)MmAllocatePhysicalMemoryEx(0,VIB_AUDIO_BUFFER_BYTES,PAGE_READWRITE,0,0xFFFFFFFF,VIB_DMA_ALIGNMENT);
    if(!s_analysisBuffer)return false;
    s_analysisStart=track->start_lba;s_analysisLba=track->start_lba;s_analysisEnd=track->end_lba;
    s_analysisCourseSeed=(unsigned)(track->start_lba*1664525u+track->end_lba*1013904223u+index*747796405u);
    VibCourse_Reset(s_analysisCourseSeed,(int)((track->end_lba-track->start_lba)*588));
    vib_reset_analysis_state();
    s_chartCount=0;s_chartTrack=index;
    s_analysisActive=true;s_analysisComplete=false;s_analysisSuccess=false;
    InterlockedExchange(&s_analysisStop,0);
    s_analysisWorker=CreateThread(NULL,0,(LPTHREAD_START_ROUTINE)vib_analysis_worker,NULL,0,NULL);
    if(!s_analysisWorker){
        s_analysisActive=false;
        MmFreePhysicalMemory(0,s_analysisBuffer);s_analysisBuffer=NULL;
        return false;
    }
    return true;
}
static bool vib_analyze_step_internal(unsigned maxSectors)
{
    ULONG sectors,sector;
    if(!s_analysisActive||InterlockedCompareExchange(&s_analysisStop,0,0))return false;
    if(maxSectors==0)return false;
    if(maxSectors>VIB_SECTORS_PER_BUFFER)maxSectors=VIB_SECTORS_PER_BUFFER;
    sectors=s_analysisEnd-s_analysisLba;
    if(sectors>maxSectors)sectors=maxSectors;
    if(sectors&&!vib_read_sectors(s_analysisLba,sectors,s_analysisBuffer)){
        s_analysisActive=false;s_analysisComplete=true;s_analysisSuccess=false;
        if(s_analysisBuffer){MmFreePhysicalMemory(0,s_analysisBuffer);s_analysisBuffer=NULL;}
        return true;
    }
    for(sector=0;sector<sectors;sector++){
        const BYTE *pcm=s_analysisBuffer+sector*VIB_CD_SECTOR_BYTES;
        ULONG frame;
        for(frame=0;frame<588;frame+=2){
            /* CD-DA sectors store signed PCM samples little-endian. Decode
               the bytes explicitly instead of relying on the Xenon CPU's
               native byte order when feeding the analysis filter. */
            ULONG offset=frame*4;
            SHORT left=(SHORT)((USHORT)pcm[offset]|((USHORT)pcm[offset+1]<<8));
            SHORT right=(SHORT)((USHORT)pcm[offset+2]|((USHORT)pcm[offset+3]<<8));
            SHORT mono=(SHORT)(((int)left+(int)right)/2);
            s_analysisPending[s_analysisPendingCount++]=mono;
            if(s_analysisPendingCount==128){
                vib_process_analysis_block(s_analysisPending);
                s_analysisPendingCount=0;
            }
        }
    }
    s_analysisLba+=sectors;
    if(s_analysisLba>=s_analysisEnd){
        vib_flush_analysis_samples();
        MmFreePhysicalMemory(0,s_analysisBuffer);s_analysisBuffer=NULL;
        s_analysisActive=false;s_analysisComplete=true;s_analysisSuccess=true;
        return true;
    }
    return false;
}
static DWORD WINAPI vib_analysis_worker(LPVOID context)
{
    (void)context;
    while(s_analysisActive&&!InterlockedCompareExchange(&s_analysisStop,0,0)){
        if(vib_analyze_step_internal(VIB_SECTORS_PER_BUFFER))break;
        Sleep(0);
    }
    return 0;
}
bool VibAudio_AnalyzeStep(unsigned maxSectors)
{
    (void)maxSectors;
    if(s_analysisWorker&&WaitForSingleObject(s_analysisWorker,0)==WAIT_OBJECT_0){
        CloseHandle(s_analysisWorker);
        s_analysisWorker=NULL;
    }
    return s_analysisComplete;
}
bool VibAudio_AnalysisComplete(){return VibAudio_AnalyzeStep(0);}
bool VibAudio_AnalysisSucceeded(){return s_analysisComplete&&s_analysisSuccess;}
float VibAudio_AnalysisProgress()
{
    ULONG total=s_analysisEnd-s_analysisStart;
    if(!total)return 0.0f;
    return (float)(s_analysisLba-s_analysisStart)/(float)total;
}
bool VibAudio_AnalyzeTrack(unsigned index)
{
    if(!VibAudio_BeginAnalysis(index))return false;
    while(!VibAudio_AnalyzeStep(0))Sleep(1);
    return VibAudio_AnalysisSucceeded();
}
unsigned VibAudio_GetEventCount(){return s_chartCount;}
const VibAudioEvent *VibAudio_GetEvent(unsigned index){return index<s_chartCount?&s_chart[index]:NULL;}

bool VibAudio_PlayTrack(unsigned index)
{
    const VibCdTrack *track;
    WAVEFORMATEX format;
    unsigned i;
    if(!s_initialized||!s_discPresent)return false;
    if(!s_drive&&!vib_open_drive())return false;
    if(s_chartTrack!=index)if(!VibAudio_AnalyzeTrack(index))return false;
    track=VibAudio_GetTrack(index);
    if(!track||track->end_lba<=track->start_lba)return false;
    vib_flush_voice();
    ZeroMemory(&format,sizeof(format));
    format.wFormatTag=WAVE_FORMAT_PCM;
    format.nChannels=2;
    format.nSamplesPerSec=44100;
    format.wBitsPerSample=16;
    format.nBlockAlign=4;
    format.nAvgBytesPerSec=176400;
    if(FAILED(s_engine->CreateSourceVoice(&s_voice,&format,0,XAUDIO2_DEFAULT_FREQ_RATIO,&s_callback,NULL,NULL)))
        return false;
    s_trackIndex=index;
    s_nextLba=track->start_lba;
    s_trackStartLba=track->start_lba;
    s_endLba=track->end_lba;
    s_paused=0;
    for(i=0;i<VIB_AUDIO_BUFFER_COUNT;i++)InterlockedExchange(&s_buffers[i].free,1);
    InterlockedExchange(&s_audioError,0);
    InterlockedExchange(&s_callbackError,0);
    InterlockedExchange(&s_playing,1);
    InterlockedExchange(&s_workerStop,0);
    s_worker=CreateThread(NULL,0,(LPTHREAD_START_ROUTINE)vib_audio_worker,NULL,0,NULL);
    if(!s_worker){InterlockedExchange(&s_playing,0);return false;}
    {
        DWORD waited=0;XAUDIO2_VOICE_STATE state;
        do {
            s_voice->GetState(&state,0);
            if(state.BuffersQueued>=3||s_nextLba>=s_endLba)break;
            Sleep(1);++waited;
        } while(waited<2000&&InterlockedCompareExchange(&s_playing,0,0));
    }
    /* Do not report a successful start if the first sector reads failed or
       the streaming worker exited before it could queue audio. */
    if(!InterlockedCompareExchange(&s_playing,0,0)||
       InterlockedCompareExchange(&s_audioError,0,0)||
       InterlockedCompareExchange(&s_callbackError,0,0)){
        VibAudio_Stop();
        return false;
    }
    if(FAILED(s_voice->Start(0,0))){VibAudio_Stop();return false;}
    return true;
}

static void vib_audio_pump()
{
    unsigned i;
    if(InterlockedCompareExchange(&s_callbackError,0,0)){
        InterlockedExchange(&s_audioError,1);
        InterlockedExchange(&s_playing,0);
        return;
    }
    if(!InterlockedCompareExchange(&s_playing,0,0)||InterlockedCompareExchange(&s_paused,0,0)||!s_voice||!s_drive)return;
    for(i=0;i<VIB_AUDIO_BUFFER_COUNT&&s_nextLba<s_endLba;i++){
        VibAudioBuffer *b=&s_buffers[i];
        XAUDIO2_BUFFER audio;
        ULONG sectors;
        if(!InterlockedCompareExchange(&b->free,0,1))continue;
        sectors=s_endLba-s_nextLba;
        if(sectors>VIB_SECTORS_PER_BUFFER)sectors=VIB_SECTORS_PER_BUFFER;
        if(!vib_read_sectors(s_nextLba,sectors,b->data)){
            InterlockedExchange(&b->free,1);
            InterlockedExchange(&s_audioError,1);
            InterlockedExchange(&s_playing,0);
            return;
        }
        /* READ CD returns standard little-endian CD-DA PCM. XAudio2's
           Xbox 360 PCM buffers use the console's big-endian sample order. */
        {
            ULONG sample;
            ULONG bytes=sectors*VIB_CD_SECTOR_BYTES;
            for(sample=0;sample<bytes;sample+=2){
                BYTE low=b->data[sample];
                b->data[sample]=b->data[sample+1];
                b->data[sample+1]=low;
            }
        }
        b->firstLba=s_nextLba;
        b->bytes=sectors*VIB_CD_SECTOR_BYTES;
        ZeroMemory(&audio,sizeof(audio));
        audio.AudioBytes=b->bytes;
        audio.pAudioData=b->data;
        audio.pContext=b;
        if(FAILED(s_voice->SubmitSourceBuffer(&audio))){
            InterlockedExchange(&b->free,1);
            InterlockedExchange(&s_audioError,1);
            InterlockedExchange(&s_playing,0);
            return;
        }
        s_nextLba+=sectors;
    }
    if(s_nextLba>=s_endLba){
        XAUDIO2_VOICE_STATE state;
        s_voice->GetState(&state,0);
        if(state.BuffersQueued==0)InterlockedExchange(&s_playing,0);
    }
}

static DWORD WINAPI vib_audio_worker(LPVOID context)
{
    (void)context;
    while(!InterlockedCompareExchange(&s_workerStop,0,0)&&InterlockedCompareExchange(&s_playing,0,0)){
        vib_audio_pump();
        Sleep(2);
    }
    return 0;
}
void VibAudio_Update(){if(!s_worker&&InterlockedCompareExchange(&s_playing,0,0))vib_audio_pump();}
void VibAudio_PlayEffect(bool success,unsigned combo)
{
    XAUDIO2_BUFFER buffer;unsigned i;float frequency=success?(520.0f+(float)(combo%20)*18.0f):155.0f;
    if(!s_effectVoice||!s_effectPcm||!InterlockedCompareExchange(&s_effectSlot.free,0,1))return;
    for(i=0;i<4410;i++){
        float envelope=1.0f-(float)i/4410.0f;
        SHORT sample=(SHORT)(sinf(6.2831853f*frequency*(float)i/44100.0f)*5200.0f*envelope);
        s_effectPcm[i*2]=sample;s_effectPcm[i*2+1]=sample;
    }
    ZeroMemory(&buffer,sizeof(buffer));
    buffer.AudioBytes=4410*2*sizeof(SHORT);buffer.pAudioData=(const BYTE *)s_effectPcm;buffer.pContext=&s_effectSlot;
    if(FAILED(s_effectVoice->SubmitSourceBuffer(&buffer))){InterlockedExchange(&s_effectSlot.free,1);return;}
    if(!s_effectStarted){
        if(FAILED(s_effectVoice->Start(0,0))){s_effectVoice->FlushSourceBuffers();InterlockedExchange(&s_effectSlot.free,1);return;}
        s_effectStarted=true;
    }
}

void VibAudio_Stop()
{
    InterlockedExchange(&s_playing,0);InterlockedExchange(&s_paused,0);
    vib_flush_voice();
}
void VibAudio_Pause(){
    if(s_voice&&InterlockedCompareExchange(&s_playing,0,0)&&!InterlockedCompareExchange(&s_paused,0,0)){s_voice->Stop(0,0);InterlockedExchange(&s_paused,1);}
    if(s_demoVoice&&InterlockedCompareExchange(&s_demoPlaying,0,0)&&!InterlockedCompareExchange(&s_demoPaused,0,0)){s_demoVoice->Stop(0,0);InterlockedExchange(&s_demoPaused,1);}
}
void VibAudio_Resume(){
    if(s_voice&&InterlockedCompareExchange(&s_playing,0,0)&&InterlockedCompareExchange(&s_paused,0,0)){s_voice->Start(0,0);InterlockedExchange(&s_paused,0);}
    if(s_demoVoice&&InterlockedCompareExchange(&s_demoPlaying,0,0)&&InterlockedCompareExchange(&s_demoPaused,0,0)){s_demoVoice->Start(0,0);InterlockedExchange(&s_demoPaused,0);}
}

bool VibAudio_IsPlaying(){return InterlockedCompareExchange(&s_playing,0,0)!=0;}
bool VibAudio_HasError(){return InterlockedCompareExchange(&s_audioError,0,0)!=0||InterlockedCompareExchange(&s_callbackError,0,0)!=0;}
bool VibAudio_IsDemoPlaying(){return InterlockedCompareExchange(&s_demoPlaying,0,0)!=0;}
float VibAudio_GetDemoPositionSeconds(){XAUDIO2_VOICE_STATE state;if(!s_demoVoice)return 0.0f;s_demoVoice->GetState(&state,0);return (float)state.SamplesPlayed/44100.0f;}
void VibAudio_StopDemoMusic()
{
    InterlockedExchange(&s_demoPlaying,0);InterlockedExchange(&s_demoPaused,0);
    if(s_demoVoice){s_demoVoice->Stop(0,0);s_demoVoice->FlushSourceBuffers();s_demoVoice->DestroyVoice();s_demoVoice=NULL;}
    if(s_demoData){MmFreePhysicalMemory(0,s_demoData);s_demoData=NULL;}
}
bool VibAudio_PlayDemoMusic()
{
    enum { DEMO_SECONDS=8, DEMO_FRAMES=44100*DEMO_SECONDS, DEMO_BYTES=DEMO_FRAMES*4 };
    WAVEFORMATEX format;XAUDIO2_BUFFER buffer;ULONG frame;unsigned noise=0x13579BDF;
    static const float notes[16]={440.0f,523.25f,587.33f,659.25f,523.25f,440.0f,392.0f,349.23f,440.0f,523.25f,659.25f,587.33f,523.25f,392.0f,349.23f,392.0f};
    if(!s_initialized)return false;
    VibAudio_StopDemoMusic();
    s_demoData=(BYTE *)MmAllocatePhysicalMemoryEx(0,DEMO_BYTES,PAGE_READWRITE,0,0xFFFFFFFF,4096);
    if(!s_demoData)return false;
    {
        SHORT *pcm=(SHORT *)s_demoData;
        for(frame=0;frame<DEMO_FRAMES;frame++){
            ULONG beat=frame/22050,within=frame%22050;
            float t=(float)frame/44100.0f,env=(float)(22050-within)/22050.0f;
            float sample=0.0f,melody=0.0f;
            float bass=55.0f+(float)(beat%4)*7.0f;
            if(within<5000&&beat%4==0)sample+=sinf(6.2831853f*bass*t)*env*0.52f;
            if(within<3600&&beat%4==2){noise^=noise<<13;noise^=noise>>17;noise^=noise<<5;sample+=((float)(noise&65535)/32768.0f-1.0f)*env*0.22f;}
            if(within<900&&((frame/5512)%2)==0){noise^=noise<<13;noise^=noise>>17;noise^=noise<<5;sample+=((float)(noise&65535)/32768.0f-1.0f)*0.08f;}
            melody=sinf(6.2831853f*notes[beat&15]*t)*env*0.20f;
            sample+=melody;
            if(sample>0.90f)sample=0.90f;if(sample< -0.90f)sample=-0.90f;
            pcm[frame*2]=(SHORT)(sample*32767.0f);pcm[frame*2+1]=pcm[frame*2];
        }
    }
    ZeroMemory(&format,sizeof(format));format.wFormatTag=WAVE_FORMAT_PCM;format.nChannels=2;
    format.nSamplesPerSec=44100;format.nAvgBytesPerSec=176400;format.nBlockAlign=4;format.wBitsPerSample=16;
    if(FAILED(s_engine->CreateSourceVoice(&s_demoVoice,&format,0,XAUDIO2_DEFAULT_FREQ_RATIO,&s_callback,NULL,NULL))){VibAudio_StopDemoMusic();return false;}
    ZeroMemory(&buffer,sizeof(buffer));buffer.AudioBytes=DEMO_BYTES;buffer.pAudioData=s_demoData;
    buffer.LoopBegin=0;buffer.LoopLength=DEMO_FRAMES;buffer.LoopCount=XAUDIO2_LOOP_INFINITE;
    if(FAILED(s_demoVoice->SubmitSourceBuffer(&buffer))){VibAudio_StopDemoMusic();return false;}
    if(FAILED(s_demoVoice->Start(0,0))){VibAudio_StopDemoMusic();return false;}
    InterlockedExchange(&s_demoPlaying,1);InterlockedExchange(&s_demoPaused,0);return true;
}
float VibAudio_GetPositionSeconds()
{
    XAUDIO2_VOICE_STATE state;
    if(!s_voice)return 0.0f;
    s_voice->GetState(&state,0);
    return (float)state.SamplesPlayed/44100.0f;
}
float VibAudio_GetDurationSeconds()
{
    const VibCdTrack *track=VibAudio_GetTrack(s_trackIndex);
    if(!track)return 0.0f;
    return (float)(track->end_lba-track->start_lba)/75.0f;
}
void VibAudio_Shutdown()
{
    unsigned i;
    VibAudio_CancelAnalysis();
    VibAudio_Stop();
    VibAudio_StopDemoMusic();
    if(s_drive){NtClose(s_drive);s_drive=NULL;}
    if(s_effectVoice){s_effectVoice->Stop(0,0);s_effectVoice->FlushSourceBuffers();s_effectVoice->DestroyVoice();s_effectVoice=NULL;s_effectStarted=false;}
    if(s_master){s_master->DestroyVoice();s_master=NULL;}
    if(s_engine){s_engine->Release();s_engine=NULL;}
    for(i=0;i<VIB_AUDIO_BUFFER_COUNT;i++)if(s_buffers[i].data){
        MmFreePhysicalMemory(0,s_buffers[i].data);s_buffers[i].data=NULL;
    }
    if(s_effectPcm){MmFreePhysicalMemory(0,s_effectPcm);s_effectPcm=NULL;s_effectSlot.data=NULL;}
    s_initialized=false;
}
