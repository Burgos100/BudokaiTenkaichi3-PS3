#ifndef PS3MEASURE_H
#define PS3MEASURE_H
#include <stdint.h>
#include "ps3parts.h"

extern int gPs3Measure, gPs3MeasureReady, gPs3MeasureTest;
enum { MEASURE_BEFORE = 1, MEASURE_CASES, MEASURE_AFTER };
/* Only the drawing thread publishes samples, after the frame's flip has drained. */
struct MeasureChip {
    uint64_t ns[SECS], pixels, pairNs;
    uint32_t drawn, pairs, draws;
};
extern struct MeasureChip gMeasureChip;
int Measure_Begin(int test);
void Measure_Cancel(void);
/* Game thread, with the previous list retired before changing any draw settings. */
void Measure_Step(int paused, int test);
void Measure_Leave(void);
void Measure_Init(void);
int Measure_TestDue(unsigned tick, int split);
/* Draw thread. */
void Measure_Capture(uint32_t offset, uint32_t pitch, uint32_t width, uint32_t height);
int Measure_Text(int line, char *text, unsigned size);
int Measure_Log(void); /* 1 when a finished measurement was written */

#endif
