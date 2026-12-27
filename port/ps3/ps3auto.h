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

/* 720 lines and the width by itself (scene_width=0): what a step's pictures take goes nearly with it (test 12: a pair in 28 ms
   at 960 and in 37 at 1280), so the width that fits comes out of the time, and at once. */
typedef struct {
    uint32_t width, skip, slow; /* 0: not begun; reports to settle; the last three, a bit for each that did not fit */
    uint32_t most, calm, wait;  /* the dearest of the `calm` steps that fitted, and how many it takes to grow */
    uint32_t grown, us;         /* steps since it last did; the last report */
} WideSize;

enum { WIDE_LEAST = 960, WIDE_MOST = 1280, WIDE_PART = 80 };           /* (all of them a pitch the RSX takes) */
enum { WIDE_LIMIT = 32000, WIDE_GOAL = 30500 };                        /* us of the 33 367 */
enum { WIDE_SETTLE = 4, WIDE_WAIT = 30, WIDE_WAIT_MOST = 240 };        /* steps */

static uint32_t Wide_Fit(uint32_t width, uint32_t us) {
    uint32_t w = (uint32_t)((uint64_t)width * WIDE_GOAL / us) / WIDE_PART * WIDE_PART;
    return w < WIDE_LEAST ? WIDE_LEAST : w > WIDE_MOST ? WIDE_MOST : w;
}

/* One step more, which took the RSX `us` with all its pictures. The width of the next. */
static uint32_t Wide_Step(WideSize *a, uint32_t us) {
    uint32_t fit;

    if (a->width == 0) {
        a->width = WIDE_MOST;
        a->skip = WIDE_SETTLE;
        a->wait = WIDE_WAIT;
        a->grown = WIDE_WAIT_MOST;
    }
    a->grown++;
    a->us = us;
    if (us == 0 || (a->skip != 0 && a->skip-- != 0)) {
        return a->width;
    }
    a->slow = (a->slow << 1 | (us > WIDE_LIMIT)) & 7u;
    if (us > WIDE_LIMIT) {
        a->most = a->calm = 0;
        if ((a->slow & 6u) != 0 && a->width > WIDE_LEAST) { /* the second of three: one alone is a hitch */
            a->wait = a->grown < 2 * WIDE_WAIT ? (a->wait < WIDE_WAIT_MOST ? a->wait * 2 : a->wait) : WIDE_WAIT;
            a->width = Wide_Fit(a->width, us);
            a->skip = WIDE_SETTLE;
            a->slow = 0;
        }
        return a->width;
    }
    a->most = us > a->most ? us : a->most;
    if (a->width < WIDE_MOST && ++a->calm >= a->wait) {
        fit = Wide_Fit(a->width, a->most);
        if (fit > a->width) {
            a->width = fit;
            a->skip = WIDE_SETTLE;
            a->grown = 0;
        }
        a->most = a->calm = 0;
    }
    return a->width;
}
#endif
