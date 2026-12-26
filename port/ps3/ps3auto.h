/* The scene's size by itself (scene_height=0): the largest of three with which the RSX is done in a step's two blanks.
   No calls and no floats, so that pad_test.c can play it a fight. */
#ifndef PS3AUTO_H
#define PS3AUTO_H
#include <stdint.h>

typedef struct {
    int size, moved;       /* 0..2; where the last change went from: -1 it grew, 1 it shrank */
    uint32_t skip, slow;   /* reports to settle after a resize; last four budget results (legacy: a streak) */
    uint32_t sum, steps, was; /* of those since `since`, but for a slow one alone; what a step took before the change */
    uint64_t since, grown; /* us: where the present stretch began; the last time it grew */
    uint32_t wait;         /* ms of a stretch, after which it may grow; twice as long each time that it was in vain */
    uint32_t times[2];     /* what the next size takes of the RSX, in hundredths of this one: learnt at each change, and
                              thought a little less at each stretch without one, or a bad guess would never be put right */
} AutoSize;

enum { AUTO_LIMIT = 30000, AUTO_ROOM = 25000, AUTO_WAIT = 1500 }; /* us of the 33 367; ms */
/* The first report can still be from the old size. Allow the new size's first pictures to settle after that. */
enum { AUTO_GROW_REPORTS = 9, AUTO_SHRINK_REPORTS = 5, AUTO_SLOW_STEPS = 3 };

/* Start a new stretch on returning from a fixed size. Even at the same size, the next report was drawn in fixed mode. */
static void Auto_Resume(AutoSize *a, uint64_t now, int previous, int size) {
    a->size = size;
    a->moved = 0;
    a->slow = a->sum = a->steps = a->was = 0;
    a->since = now;
    a->grown = 0;
    if (a->wait != 0) {
        a->wait = AUTO_WAIT;
    }
    a->skip = size > previous ? AUTO_GROW_REPORTS : size < previous ? AUTO_SHRINK_REPORTS : 1;
}

/* One step more, which took the RSX `us` with all its pictures. The size of the next. */
static int Auto_Step(AutoSize *a, uint64_t now, uint32_t us, int stable) {
    int settling = a->skip != 0;

    if (stable && us == 0) {
        return a->size;
    }
    if (a->wait == 0) {
        a->wait = AUTO_WAIT;
        a->times[0] = 180;
        a->times[1] = 145;
        a->since = now;
    }
    if (settling && (--a->skip != 0 || stable)) {
        return a->size;
    }
    if (a->moved != 0 && us != 0 && a->was != 0 && (stable ? us <= AUTO_LIMIT : settling)) {
        uint32_t low = a->moved < 0 ? a->was : us, high = a->moved < 0 ? us : a->was, i = (uint32_t)(a->moved < 0 ? a->size - 1 : a->size);
        uint32_t r = high * 100u / low;
        r = r < 110 ? 110 : r > 300 ? 300 : r;
        a->times[i] = (a->times[i] + r) / 2;
        a->moved = 0;
    }
    if (settling) {
        return a->size;
    }
    if (stable) {
        a->slow = (a->slow << 1 | (us > AUTO_LIMIT)) & 0xfu;
    }
    if (us > AUTO_LIMIT) {
        uint32_t slow = stable ? 1 + ((a->slow >> 1) & 1u) + ((a->slow >> 2) & 1u) + (a->slow >> 3) : ++a->slow;
        if (slow >= (stable ? AUTO_SLOW_STEPS : 2) && a->size > 0) {
            a->wait = (!stable || a->grown != 0) && now - a->grown < 4000000u ? (a->wait < 24000 ? a->wait * 2 : a->wait) : AUTO_WAIT;
            a->size--;
            a->moved = 1;
            a->was = us;
            a->slow = a->sum = a->steps = 0;
            a->since = now;
            a->skip = stable ? AUTO_SHRINK_REPORTS : 4;
        }
        return a->size;
    }
    if (!stable) {
        a->slow = 0;
    }
    a->sum += us;
    a->steps++;
    if (a->size < 2 && now - a->since > a->wait * 1000ull) {
        uint32_t mean = a->sum / a->steps, *times = &a->times[a->size];
        if (mean * (uint64_t)*times / 100u < AUTO_ROOM) {
            a->size++;
            a->moved = -1;
            a->was = mean;
            a->slow = 0;
            a->skip = stable ? AUTO_GROW_REPORTS : 4;
            a->grown = now;
        } else if (*times > 130) {
            *times -= 2;
        }
        a->since = now;
        a->sum = a->steps = 0;
    }
    return a->size;
}
#endif
