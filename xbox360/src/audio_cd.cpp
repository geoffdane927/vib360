#include "audio_cd.h"
#include <xaudio2.h>
#include <string.h>
#include <math.h>

enum {
    VIB_IOCTL_SCSI_PASS_THROUGH_DIRECT = 0x0004D014,
    VIB_NT_DEVICE_IO_CONTROL_FILE = 0x0D9,
    VIB_MMC_READ_TOC = 0x43,
    VIB_MMC_READ_CD = 0xBE,
    VIB_SCSI_DATA_IN = 1,
    VIB_CD_SECTOR_BYTES = 2352,
    VIB_SECTORS_PER_BUFFER = 32,
    VIB_AUDIO_BUFFER_COUNT = 4,
    VIB_DMA_ALIGNMENT = 4096,
    VIB_AUDIO_BUFFER_BYTES = VIB_CD_SECTOR_BYTES * VIB_SECTORS_PER_BUFFER
};

typedef struct {
    USHORT length;
    UCHAR scsiStatus, path, target, lun, cdbLength, dataIn;
    ULONG transferBytes, timeoutSeconds;
    void *data;
    UCHAR cdb[16];
} VibScsiRequest;

typedef NTSTATUS (NTAPI *VibDeviceIoControl)(HANDLE,HANDLE,PVOID,PVOID,PIO_STATUS_BLOCK,
    ULONG,PVOID,ULONG,PVOID,ULONG);

struct VibAudioBuffer {
    BYTE *data;
    volatile LONG free;
    ULONG bytes;
    ULONG firstLba;
    float energy[VIB_SECTORS_PER_BUFFER];
    float flux[VIB_SECTORS_PER_BUFFER];
    float brightness[VIB_SECTORS_PER_BUFFER];
};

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
    void STDMETHODCALLTYPE OnVoiceError(void *,HRESULT) {}
};

static IXAudio2 *s_engine=NULL;
static IXAudio2MasteringVoice *s_master=NULL;
static IXAudio2SourceVoice *s_voice=NULL;
static VibAudioCallback s_callback;
static VibAudioBuffer s_buffers[VIB_AUDIO_BUFFER_COUNT];
static HANDLE s_drive=NULL;
static HANDLE s_kernel=NULL;
static VibDeviceIoControl s_deviceIo=NULL;
static VibCdToc s_toc;
static unsigned s_trackCount=0;
static unsigned s_trackIndex=0;
static ULONG s_nextLba=0;
static ULONG s_endLba=0;
static ULONG s_trackStartLba=0;
static float s_previousEnergy=0.0f;
static volatile LONG s_paused=0;
static ULONG s_totalSamples=0;
static bool s_initialized=false;
static volatile LONG s_playing=0;
static HANDLE s_worker=NULL;
static volatile LONG s_workerStop=0;
static bool s_discPresent=false;
static VibAudioEvent s_chart[4096];
static unsigned s_chartCount=0;
static unsigned s_chartTrack=0xFFFFFFFF;

static DWORD WINAPI vib_audio_worker(LPVOID context);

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
    return NT_SUCCESS(NtCreateFile(&s_drive,GENERIC_READ|GENERIC_WRITE|SYNCHRONIZE,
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
    request.length=sizeof(request);
    request.cdbLength=(UCHAR)cdbLength;
    request.dataIn=VIB_SCSI_DATA_IN;
    request.transferBytes=bytes;
    request.timeoutSeconds=8;
    request.data=data;
    memcpy(request.cdb,cdb,cdbLength);
    io.Status=STATUS_PENDING;
    io.Information=0;
    status=s_deviceIo(s_drive,NULL,NULL,NULL,&io,VIB_IOCTL_SCSI_PASS_THROUGH_DIRECT,
        &request,sizeof(request),&request,sizeof(request));
    if(status==STATUS_PENDING){
        NtWaitForSingleObjectEx(s_drive,FALSE,FALSE,NULL);
        while((status=InterlockedCompareExchange((volatile LONG *)&io.Status,0,0))==STATUS_PENDING)
            Sleep(1);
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
    UCHAR cdb[12]={VIB_MMC_READ_CD,4,(UCHAR)(lba>>24),(UCHAR)(lba>>16),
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
    WAVEFORMATEX format;
    unsigned i;
    if(s_initialized)return true;
    if(FAILED(XAudio2Create(&s_engine,0,XAUDIO2_DEFAULT_PROCESSOR)))return false;
    if(FAILED(s_engine->CreateMasteringVoice(&s_master,2,44100,0,0,NULL)))return false;
    for(i=0;i<VIB_AUDIO_BUFFER_COUNT;i++){
        s_buffers[i].data=(BYTE *)MmAllocatePhysicalMemoryEx(0,VIB_AUDIO_BUFFER_BYTES,
            PAGE_READWRITE,0,0xFFFFFFFF,VIB_DMA_ALIGNMENT);
        s_buffers[i].free=1;
        if(!s_buffers[i].data)return false;
    }
    if(XexGetModuleHandle("xboxkrnl.exe",&module)!=0||!module||
       XexGetProcedureAddress(module,VIB_NT_DEVICE_IO_CONTROL_FILE,&address)!=0||!address)
        return false;
    s_kernel=module;
    s_deviceIo=(VibDeviceIoControl)address;
    s_initialized=true;
    return true;
}

bool VibAudio_DiscPresent()
{
    if(s_drive){NtClose(s_drive);s_drive=NULL;}
    if(!vib_open_drive()){s_discPresent=false;return false;}
    s_discPresent=vib_read_toc();
    if(!s_discPresent){NtClose(s_drive);s_drive=NULL;}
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

bool VibAudio_AnalyzeTrack(unsigned index)
{
    const VibCdTrack *track=VibAudio_GetTrack(index);
    BYTE *buffer;
    ULONG lba;
    float previous=0.0f,lastEvent=-10.0f;
    if(!s_initialized||!s_discPresent||!track)return false;
    if(!s_drive&&!vib_open_drive())return false;
    buffer=(BYTE *)MmAllocatePhysicalMemoryEx(0,VIB_AUDIO_BUFFER_BYTES,PAGE_READWRITE,0,0xFFFFFFFF,VIB_DMA_ALIGNMENT);
    if(!buffer)return false;
    s_chartCount=0;s_chartTrack=index;
    for(lba=track->start_lba;lba<track->end_lba;){
        ULONG sectors=track->end_lba-lba;
        ULONG sector;
        if(sectors>VIB_SECTORS_PER_BUFFER)sectors=VIB_SECTORS_PER_BUFFER;
        if(!vib_read_sectors(lba,sectors,buffer)){MmFreePhysicalMemory(0,buffer);s_chartCount=0;return false;}
        for(sector=0;sector<sectors;sector++){
            const SHORT *pcm=(const SHORT *)(buffer+sector*VIB_CD_SECTOR_BYTES);
            double sum=0.0,edge=0.0;SHORT pl=0,pr=0;ULONG frame;
            float energy,flux,brightness,time;
            for(frame=0;frame<588;frame++){
                SHORT left=pcm[frame*2],right=pcm[frame*2+1];
                sum+=(double)left*left+(double)right*right;
                if(frame)edge+=(double)abs((int)left-(int)pl)+(double)abs((int)right-(int)pr);
                pl=left;pr=right;
            }
            energy=(float)sqrt(sum/(1176.0*1073741824.0));
            flux=energy>previous?energy-previous:0.0f;
            brightness=(float)(edge/(1174.0*65536.0));
            time=(float)(lba+sector-track->start_lba)/75.0f;
            if(flux>0.012f&&energy>0.018f&&time-lastEvent>0.30f&&s_chartCount<4096){
                int type;
                if(energy>0.55f)type=1;
                else if(brightness>0.22f)type=4;
                else if(energy<0.10f)type=8;
                else type=2;
                if(energy>0.72f&&brightness>0.18f)type|=4;
                if(flux>0.10f&&energy>0.42f)type|=8;
                s_chart[s_chartCount].timeSeconds=time;
                s_chart[s_chartCount].obstacleType=type;
                ++s_chartCount;lastEvent=time;
            }
            previous=energy;
        }
        lba+=sectors;
    }
    MmFreePhysicalMemory(0,buffer);
    return s_chartCount>0;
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
    if(s_chartTrack!=index||s_chartCount==0)if(!VibAudio_AnalyzeTrack(index))return false;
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
    s_previousEnergy=0.0f;
    s_paused=0;
    s_totalSamples=0;
    for(i=0;i<VIB_AUDIO_BUFFER_COUNT;i++)InterlockedExchange(&s_buffers[i].free,1);
    s_playing=1;
    InterlockedExchange(&s_workerStop,0);
    s_worker=CreateThread(NULL,0,(LPTHREAD_START_ROUTINE)vib_audio_worker,NULL,0,NULL);
    if(!s_worker){s_playing=0;return false;}
    if(FAILED(s_voice->Start(0,0))){VibAudio_Stop();return false;}
    return true;
}

static void vib_audio_pump()
{
    unsigned i;
    if(!s_playing||s_paused||!s_voice||!s_drive)return;
    for(i=0;i<VIB_AUDIO_BUFFER_COUNT&&s_nextLba<s_endLba;i++){
        VibAudioBuffer *b=&s_buffers[i];
        XAUDIO2_BUFFER audio;
        ULONG sectors;
        if(!InterlockedCompareExchange(&b->free,0,1))continue;
        sectors=s_endLba-s_nextLba;
        if(sectors>VIB_SECTORS_PER_BUFFER)sectors=VIB_SECTORS_PER_BUFFER;
        if(!vib_read_sectors(s_nextLba,sectors,b->data)){
            InterlockedExchange(&b->free,1);
            s_playing=false;
            return;
        }
        b->firstLba=s_nextLba;
        b->bytes=sectors*VIB_CD_SECTOR_BYTES;
        {
            ULONG sector;
            for(sector=0;sector<sectors;sector++){
                const SHORT *pcm=(const SHORT *)(b->data+sector*VIB_CD_SECTOR_BYTES);
                double sum=0.0,edge=0.0;SHORT pl=0,pr=0;ULONG frame;
                for(frame=0;frame<588;frame++){
                    SHORT l=pcm[frame*2],r=pcm[frame*2+1];
                    sum+=(double)l*l+(double)r*r;
                    if(frame){edge+=(double)abs((int)l-(int)pl)+(double)abs((int)r-(int)pr);}
                    pl=l;pr=r;
                }
                b->energy[sector]=(float)sqrt(sum/(1176.0*1073741824.0));
                b->flux[sector]=b->energy[sector]>s_previousEnergy?b->energy[sector]-s_previousEnergy:0.0f;
                b->brightness[sector]=(float)(edge/(1174.0*65536.0));
                s_previousEnergy=b->energy[sector];
            }
        }
        ZeroMemory(&audio,sizeof(audio));
        audio.AudioBytes=b->bytes;
        audio.pAudioData=b->data;
        audio.pContext=b;
        if(FAILED(s_voice->SubmitSourceBuffer(&audio))){
            InterlockedExchange(&b->free,1);
            s_playing=false;
            return;
        }
        s_nextLba+=sectors;
    }
    if(s_nextLba>=s_endLba){
        XAUDIO2_VOICE_STATE state;
        s_voice->GetState(&state,0);
        if(state.BuffersQueued==0)s_playing=false;
    }
}

static DWORD WINAPI vib_audio_worker(LPVOID context)
{
    (void)context;
    while(!InterlockedCompareExchange(&s_workerStop,0,0)){
        vib_audio_pump();
        Sleep(2);
    }
    return 0;
}
void VibAudio_Update(){if(!s_worker&&s_playing)vib_audio_pump();}

void VibAudio_Stop()
{
    InterlockedExchange(&s_playing,0);InterlockedExchange(&s_paused,0);
    vib_flush_voice();
}
void VibAudio_Pause(){if(s_voice&&s_playing&&!s_paused){s_voice->Stop(0,0);InterlockedExchange(&s_paused,1);}}
void VibAudio_Resume(){if(s_voice&&s_playing&&s_paused){s_voice->Start(0,0);InterlockedExchange(&s_paused,0);}}

bool VibAudio_IsPlaying(){return s_playing;}
bool VibAudio_GetFeatures(float *energy,float *flux,float *brightness)
{
    XAUDIO2_VOICE_STATE state;ULONG sectorLba;unsigned i;
    if(!s_voice||!energy||!flux||!brightness)return false;
    s_voice->GetState(&state,0);
    sectorLba=s_trackStartLba+(ULONG)(state.SamplesPlayed/588);
    for(i=0;i<VIB_AUDIO_BUFFER_COUNT;i++){
        VibAudioBuffer *b=&s_buffers[i];ULONG count=b->bytes/VIB_CD_SECTOR_BYTES;
        if(count&&sectorLba>=b->firstLba&&sectorLba<b->firstLba+count){
            unsigned n=sectorLba-b->firstLba;*energy=b->energy[n];*flux=b->flux[n];*brightness=b->brightness[n];return true;
        }
    }
    return false;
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
    VibAudio_Stop();
    if(s_drive){NtClose(s_drive);s_drive=NULL;}
    if(s_master){s_master->DestroyVoice();s_master=NULL;}
    if(s_engine){s_engine->Release();s_engine=NULL;}
    for(i=0;i<VIB_AUDIO_BUFFER_COUNT;i++)if(s_buffers[i].data){
        MmFreePhysicalMemory(0,s_buffers[i].data);s_buffers[i].data=NULL;
    }
    s_initialized=false;
}
