#ifndef HARNESS_H
#define HARNESS_H
typedef struct Harness {
    unsigned long long osTime; /* value returned by osGetTime */
    int envHazard;             /* value returned by Player_GetEnvironmentalHazard */
    unsigned sfxCount, lastSfx;
} Harness;
extern Harness gH;
void Harness_FreeAll(void);
#endif
