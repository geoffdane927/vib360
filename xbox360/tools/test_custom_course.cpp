#include "../src/custom_course.h"
#include <assert.h>
#include <stdio.h>

int main()
{
    int first[128];
    int i,lastDifficulty=-1,lastPeriod=0,lastSelect=0,lastSpeed=0;
    VibCourseProfile profile;
    VibCourse_Reset(0x12345678u,22050*180);
    for(i=0;i<100;i++){
        int t=(22050*180*i)/99;
        VibCourse_GetProfile(t,&profile);
        assert(profile.difficulty<=11);
        assert(profile.periodSamples>0&&profile.selectPeriodSamples>0);
        assert(lastDifficulty<0||profile.difficulty>=(unsigned)lastDifficulty);
        if(lastPeriod){
            assert(profile.periodSamples<=lastPeriod);
            assert(profile.selectPeriodSamples<=lastSelect);
        }
        lastDifficulty=(int)profile.difficulty;
        lastPeriod=profile.periodSamples;
        lastSelect=profile.selectPeriodSamples;
    }
    VibCourse_Reset(0x12345678u,22050*180);
    for(i=0;i<128;i++)first[i]=VibCourse_NextObstacle(i*22050/2);
    VibCourse_Reset(0x12345678u,22050*180);
    for(i=0;i<128;i++){
        int value=VibCourse_NextObstacle(i*22050/2);
        assert(value==first[i]);
        assert(value==0||value==1||value==2||value==4||value==8||
               value==9||value==3||value==5||value==6||value==10||value==12);
    }
    printf("custom course selector: deterministic, valid masks, monotonic tiers\n");
    return 0;
}
