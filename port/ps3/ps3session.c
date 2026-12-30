/*
 * An online session inside the game: what headless.c does for the PC's (the match's rules and seed go in, the
 * start-up's end is seen, the number both sides compare is made). This file's variables are part of the game's state
 * (tools/ps3state.py): a session starts with them as they were at the first blank.
 * The game's pointers are 32-bit words here, as in state_trace.c.
 */
#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "../src/port_addr.h"

#define gProgress Port_Progress /* (include/common.h) */
extern uint32_t gProgress, gSaveData, gBtlSeq; /* the game's pointers */
extern int BtlSeq_GetState(void);
extern uint32_t BtlSeq_GetClock(void);
extern int BtlCharApi_GetHp(int objId);
extern void BtlCharApi_GetPos(int objId, void *vec4);
extern uint32_t Battle_GetResult(void);
extern void Save_UnlockAll(uint32_t save);
extern void Port_Srand(unsigned seed);
extern int Port_Rand(void);
extern void Rand_SeedByArray(uint32_t key, int keyLen);
extern const char *Port_WritePath(const char *name); /* ps3compat.c */
extern int Port_NetSession(void), Port_NetWarp(void); /* gs/net.c */
extern void Port_NetArrived(void), Port_NetRules(int *type, int *dp, int *time);
extern unsigned Port_NetSeed(void);

/* include/menu/menu_a.h: five words, the flags (0x40: the first run's part), the menu's mode */
#define PROGRESS(at) (*(int32_t *)Port_Ptr(gProgress + (at)))
enum { P_FLAGS = 0x14, P_MODE = 0x18 };

/* ps3compat.c: whether the menus run. A match that is cut short goes back to the menu it was asked for from, and with a
   fight's value there the menus' sky was drawn 4:3, with black at its sides. */
int gPortMenuMode, gPortMenuScene3D;
static int sNetEntered;
static unsigned sNetArrivedAt; /* the blank at which the session's start-up was over, 0: not yet */

/* Before the menus run: a session goes straight to the character select, everything unlocked, with the
   host's rules and seed. headless.c says why each word is set. */
static void enter(void) {
    static uint32_t key[4];
    int type, dp, time, k;

    if (!Port_NetSession() || gProgress == 0 || gSaveData == 0) {
        return;
    }
    sNetEntered = 1;
    Port_NetRules(&type, &dp, &time);
    PROGRESS(P_MODE) = type != 0 ? 40 : 39;
    PROGRESS(0x620) = 1;
    PROGRESS(0x624) = type;
    PROGRESS(0x630) = dp;
    Save_UnlockAll(gSaveData);
    *(int32_t *)Port_Ptr(gSaveData + 0xC34) = time;
    if (Port_NetSeed() != 0) {
        Port_Srand(Port_NetSeed());
        for (k = 0; k < 4; k++) {
            key[k] = (uint32_t)Port_Rand();
        }
        Rand_SeedByArray(Port_Addr(key), 4);
    }
    fprintf(stderr, "bt3: net: rules: type %d, dp %d, time %d, seed %08x\n", type, dp, time, Port_NetSeed());
}

/* Every vertical blank (Port_Trace). A session's first is inside the first run's part, where the state was kept: the
   mode set there is the one that part goes on to. */
void Port_SessionBlank(unsigned vblanks) {
    if (!sNetEntered) {
        enter();
    }
    if (!sNetEntered || gProgress == 0 || (PROGRESS(P_FLAGS) & 0x40) != 0) {
        return;
    }
    if (sNetArrivedAt == 0) {
        sNetArrivedAt = vblanks;
    }
    if (Port_NetWarp()) {
        Port_NetArrived();
    }
}

int Port_BattleSeqState(void) { return gBtlSeq != 0 ? BtlSeq_GetState() : -1; }

int Port_BattleOutcome(int *winner) {
    int state = Port_BattleSeqState();
    *winner = state >= 4 && state <= 6 ? *(int32_t *)Port_Ptr(Battle_GetResult()) : 0;
    return state;
}

/* What the last numbers were made of, for the log of a match whose two games differ: the two consoles' logs tell what. */
static struct { unsigned long long value; uint32_t d[14]; } sDigests[16];
static unsigned sDigestAt;

void Port_NetDigestLog(unsigned long long value) {
    int i;

    for (i = 0; i < 16; i++) {
        const uint32_t *d = sDigests[i].d;
        if (sDigests[i].value == value) {
            fprintf(stderr, "bt3: net: here it was: arrived %u, mode %u, first run %u, fight %u, phase %u, clock %u, health %u and %u, places %08x %08x %08x and %08x %08x %08x\n",
                    d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7], d[8], d[9], d[10], d[11], d[12], d[13]);
            return;
        }
    }
}

/* The PC's number (headless.c), made of the same words in the same order. */
unsigned long long Port_NetDigest(void) {
    static uint32_t vec[4] __attribute__((aligned(16)));
    uint32_t d[14];
    unsigned long long h = 0xCBF29CE484222325ull;
    unsigned i, k;

    memset(d, 0, sizeof(d));
    d[0] = sNetArrivedAt;
    if (gProgress != 0) {
        d[1] = (uint32_t)PROGRESS(P_MODE);
        d[2] = (PROGRESS(P_FLAGS) & 0x40) != 0;
    }
    if (Port_BattleSeqState() >= 2) {
        d[3] = 1;
        d[4] = (uint32_t)Port_BattleSeqState();
        d[5] = *(uint32_t *)Port_Ptr(BtlSeq_GetClock());
        for (k = 0; k < 2; k++) {
            d[6 + k] = (uint32_t)BtlCharApi_GetHp((int)k);
            BtlCharApi_GetPos((int)k, vec);
            memcpy(&d[8 + 3 * k], vec, 12);
        }
    }
    for (i = 0; i < 14; i++) { /* FNV-1a, over the bytes as the PC has them */
        for (k = 0; k < 4; k++) {
            h = (h ^ (d[i] >> (8 * k) & 0xFF)) * 0x100000001B3ull;
        }
    }
    sDigests[sDigestAt % 16].value = h;
    memcpy(sDigests[sDigestAt++ % 16].d, d, sizeof(d));
    return h;
}

/* The session's own card (plat_mc.c: net_session) as it begins: no save folder at all. One left by an earlier session
   would make this console's start-up another than the rival's. */
void Port_SessionSavesEmpty(void) {
    char dir[300], path[600];
    struct dirent *e;
    DIR *d;

    snprintf(dir, sizeof(dir), "%s", Port_WritePath("net_session"));
    if ((d = opendir(dir)) == NULL) {
        return;
    }
    while ((e = readdir(d)) != NULL) {
        struct dirent *f;
        DIR *save;
        size_t n;

        if (strncmp(e->d_name, "BASLUS21678", 11) != 0) {
            continue;
        }
        n = (size_t)snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
        if (n >= sizeof(path) || (save = opendir(path)) == NULL) {
            continue;
        }
        while ((f = readdir(save)) != NULL) {
            snprintf(path + n, sizeof(path) - n, "/%s", f->d_name);
            if (f->d_name[0] != '.') {
                unlink(path);
            }
        }
        closedir(save);
        path[n] = '\0';
        rmdir(path);
    }
    closedir(d);
}
