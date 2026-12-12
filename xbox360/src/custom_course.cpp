#include "custom_course.h"
#include <string.h>

/* Road enum values are the actual SYSTEM3.FSL values documented by
   Open-Ribbon: Block, Pit, Loop, Wave, then the six two-obstacle pairs. */
enum {
    COURSE_BLOCK=1, COURSE_PIT=8, COURSE_LOOP=2, COURSE_WAVE=4
};

struct VibEstimatedSegment {
    int periodMs;
    int selectMs;
    unsigned patternType;
    unsigned patternIndex;
};

/* Estimated difficulty-ordered custom-CD script. The original FSL contains
   a long sequence of these control/pattern segments; these twelve tiers
   approximate its gradual density increase and alternating pattern styles. */
static const VibEstimatedSegment s_segments[12]={
    {1050,900,1,0}, {1000,850,2,0}, {950,800,1,1}, {900,760,2,1},
    {850,720,1,2}, {800,680,2,2}, {760,640,2,3}, {720,600,1,3},
    {680,560,2,4}, {640,520,1,4}, {600,480,2,5}, {560,450,1,5}
};

/* Fixed patterns use the exact FSL obstacle-enum ordering. */
static const unsigned char s_fixed[6][12]={
    {0,1,2,3,0,4,1,5,2,3,0,1},
    {0,1,2,3,4,5,6,7,8,9,0,3},
    {4,0,5,1,6,2,7,3,8,9,4,1},
    {0,4,1,5,2,6,3,7,8,9,4,5},
    {4,5,6,7,8,9,0,1,2,3,5,8},
    {0,4,5,1,6,7,2,8,3,9,4,5}
};
static const unsigned char s_fixedCount[6]={12,12,12,12,12,12};

/* Cumulative distributions follow the FSL representation:
   P(0)=below[0]/total; P(i)=(below[i]-below[i-1])/total. */
static const int s_distribution[6][10]={
    {22,42,60,76,82,88,92,95,98,100},
    {18,35,52,68,76,84,90,94,97,100},
    {14,28,42,56,66,76,84,90,95,100},
    {10,22,34,46,58,70,80,88,94,100},
    {8,18,28,38,50,62,74,84,93,100},
    {5,12,20,28,42,56,70,82,92,100}
};

static unsigned s_seed=1;
static unsigned s_totalSamples=0;
static unsigned s_startTier=0;
static unsigned s_patternPosition[6];
static unsigned s_distributionSeed[6];
static int s_lastObstacleSample=-1000000;

static unsigned vib_next_random(unsigned seed)
{
    return seed*1664525u+1013904223u;
}

static unsigned vib_random_below(unsigned seed,unsigned n)
{
    return (unsigned)(((unsigned long long)seed*(unsigned long long)n)>>32);
}

static unsigned vib_enum_to_mask(unsigned value)
{
    static const unsigned masks[10]={
        COURSE_BLOCK,COURSE_PIT,COURSE_LOOP,COURSE_WAVE,
        COURSE_BLOCK|COURSE_PIT,COURSE_BLOCK|COURSE_LOOP,
        COURSE_BLOCK|COURSE_WAVE,COURSE_PIT|COURSE_LOOP,
        COURSE_PIT|COURSE_WAVE,COURSE_LOOP|COURSE_WAVE
    };
    return value<10?masks[value]:COURSE_BLOCK;
}

void VibCourse_Reset(unsigned seed,int totalSamples)
{
    unsigned i;
    s_seed=seed?seed:0x6D2B79F5u;
    s_totalSamples=totalSamples>0?(unsigned)totalSamples:1u;
    /* The real custom-CD script chooses a random starting difficulty index.
       We keep that choice stable for a given disc track and seed. */
    s_startTier=s_seed%6u;
    s_lastObstacleSample=-1000000;
    for(i=0;i<6;i++){
        s_patternPosition[i]=0;
        s_distributionSeed[i]=0;
    }
}

void VibCourse_GetProfile(int sampleTime,VibCourseProfile *profile)
{
    unsigned progress,tier;
    unsigned long long scaled;
    if(!profile)return;
    if(sampleTime<0)sampleTime=0;
    scaled=(unsigned long long)(unsigned)sampleTime*1000ull;
    progress=(unsigned)(scaled/s_totalSamples);
    if(progress>999u)progress=999u;
    tier=s_startTier+(progress*(11u-s_startTier))/1000u;
    if(tier>11u)tier=11u;
    profile->periodSamples=(s_segments[tier].periodMs*22050)/1000;
    profile->selectPeriodSamples=(s_segments[tier].selectMs*22050)/1000;
    profile->patternType=s_segments[tier].patternType;
    profile->patternIndex=s_segments[tier].patternIndex;
    profile->difficulty=tier;
}

int VibCourse_NextObstacle(int sampleTime)
{
    VibCourseProfile profile;
    unsigned index,value,randomValue,seed;
    VibCourse_GetProfile(sampleTime,&profile);
    if(profile.patternType==0)return 0;
    index=profile.patternIndex;
    if(profile.patternType==1){
        if(index>=6)index=5;
        value=s_fixed[index][s_patternPosition[index]++%s_fixedCount[index]];
    }else{
        if(index>=6)index=5;
        if(s_distributionSeed[index]==0){
            unsigned oddsSeed=(unsigned)(0x31415927u+(index*0x1020304u));
            s_distributionSeed[index]=oddsSeed*(100u+(s_seed&0x7FFFFFFFu));
        }
        seed=vib_next_random(s_distributionSeed[index]);
        s_distributionSeed[index]=seed;
        randomValue=(unsigned)(((unsigned long long)100u*(unsigned long long)seed)>>32)+1u;
        for(value=0;value<10;value++)if((unsigned)s_distribution[index][value]>=randomValue)break;
        if(value>=10)value=9;
    }
    /* The course's shadow period prevents a new road from being placed too
       close behind the previous one. This approximates the FSL control
       segment's minimum-gap curve using the current tier's road period. */
    if(s_lastObstacleSample>-999999 &&
       sampleTime-s_lastObstacleSample<profile.periodSamples/2)
        return 0;
    s_lastObstacleSample=sampleTime;
    return (int)vib_enum_to_mask(value);
}
