#ifndef VIB360_CUSTOM_COURSE_H
#define VIB360_CUSTOM_COURSE_H

/* Estimated SYSTEM3.FSL custom-CD script. Values are deliberately labelled
   estimates: the retail FSL table payload is not part of the public source. */
struct VibCourseProfile {
    int periodSamples;
    int selectPeriodSamples;
    int patternType;       /* 0 = break, 1 = fixed sequence, 2 = distribution */
    unsigned patternIndex;
    unsigned difficulty;
    int speedPercent;
};

void VibCourse_Reset(unsigned seed, int totalSamples);
void VibCourse_GetProfile(int sampleTime, VibCourseProfile *profile);
int VibCourse_NextObstacle(int sampleTime);

#endif
