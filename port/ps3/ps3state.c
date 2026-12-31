/*
 * Into an online session and back without starting the program again: gs/state.c's last part, for the console.
 *
 * Two copies of the game stay in step only if they start from the same state. So the game's state is kept at the very
 * first vertical blank of every run (the same on every console with this program); a session keeps the player's present
 * state, puts that first blank back and goes on from there (gs/net.c); at its end the player's comes back.
 *
 * The PC keeps both in memory. Here there is none left (a state is some 50 MB, with the emulated GS's memory in the
 * player's), so they are files where the port writes, the stretches of zeros left out.
 *
 * What a state is: the game's variables (gPortStateRanges, which tools/ps3state.py writes into the linked program), its
 * heap, the scratchpad, the port's memory that belongs to it (Port_StateExtra), the stack in use and the registers.
 * This file's own variables are not in the list. Nothing here goes back in time during a match: a rollback would need
 * several states a second, so both sides wait for each other's input (Port_RollCan).
 */
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <lv2/systime.h>
#include "ps3_config.h"
#include "../src/port_addr.h"

extern void Port_FilesSettle(void); /* plat_file.c */
extern int Port_Setting(const char *name, int def); /* plat_settings.c */
extern void Port_SettingText(const char *name, const char *def, char *out, int size);
extern void Port_HeapRegion(uint8_t **base, uint32_t *size); /* plat_mem.c */
extern int Port_StateExtra(void **p, size_t *n, int max);
extern uint8_t *Port_GameStackTop(void);
extern void Port_CallOnStack(void (*fn)(void), void *top);
extern int Gs_StateParts(void **p, size_t *n); /* gs_core.c */
extern void Gs_StateBack(void), Gs_RenderIdle(void);
extern void Port_AdxResync(void);              /* snd_adx.c */
extern void Port_NetSessionBegin(int role, const char *address, int port); /* net.c */
extern void Port_NetSessionEnd(void);
extern void Port_NetLeave(void);

int gPortResim;
volatile int gPortNetWindowClose;
/* pairs of address and size, up to a zero (in .data: the link fills it in) */
uint32_t gPortStateRanges[1024] = {1};

typedef struct { const char *name; void *jb[5]; int kept; } Snapshot;
typedef struct { uint32_t at, size, zero; } Run; /* followed by `size` bytes unless they are all zero */
enum { PAGE = 4096, MOST = 1 << 20 };

static Snapshot sBoot = {"online_start.tmp", {0}, 0}, sOwn = {"online_back.tmp", {0}, 0};
static Snapshot *sLoading;
static int sFile = -1, sBad;
static unsigned sBytes;
static int sBootTaken, sReqRole, sReqPort, sOwnKept;
static volatile int sReq;
static char sReqAddr[128];
static uint8_t sLoaderStack[0x10000] __attribute__((aligned(16)));

static void put(const void *data, size_t n) {
    if (!sBad && write(sFile, data, n) != (ssize_t)n) {
        sBad = 1;
    }
    sBytes += (unsigned)n;
}

static int empty(const uint8_t *p, size_t n) {
    const uint8_t *end = p + n;
    for (; p < end && ((uintptr_t)p & 7) != 0; p++) {
        if (*p != 0) { return 0; }
    }
    for (; p + 8 <= end; p += 8) {
        if (*(const uint64_t *)p != 0) { return 0; }
    }
    for (; p < end; p++) {
        if (*p != 0) { return 0; }
    }
    return 1;
}

static void part_save(void *at, size_t size) {
    const uint8_t *p = at, *end = p + size;

    while (p < end) {
        const uint8_t *q = p;
        int zero = empty(p, end - p < PAGE ? (size_t)(end - p) : PAGE);
        Run r;
        do {
            q += end - q < PAGE ? end - q : PAGE;
        } while (q < end && q - p < MOST && empty(q, end - q < PAGE ? (size_t)(end - q) : PAGE) == zero);
        r.at = (uint32_t)(uintptr_t)p;
        r.size = (uint32_t)(q - p);
        r.zero = (uint32_t)zero;
        put(&r, sizeof(r));
        if (!zero) {
            put(p, r.size);
        }
        p = q;
    }
}

/* 0 after saving, 1 when it returns the second time (the state came back), -1 if it could not be written. */
static int __attribute__((noinline)) state_save(Snapshot *s) {
    uint8_t *sp = (uint8_t *)__builtin_frame_address(0) - 1024, *top = Port_GameStackTop();
    uint64_t began = sysGetSystemTime();
    const Run end = {0, 0, 0};
    void *xp[8];
    size_t xn[8];
    uint8_t *heap;
    uint32_t heapSize;
    int i, n;

    Port_FilesSettle();
    Gs_RenderIdle();
    s->kept = 0;
    sBad = 0;
    sBytes = 0;
    sFile = open(Port_WritePath(s->name), O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (sFile < 0) {
        return -1;
    }
    for (i = 0; gPortStateRanges[i] != 0; i += 2) {
        part_save((void *)(uintptr_t)gPortStateRanges[i], gPortStateRanges[i + 1]);
    }
    Port_HeapRegion(&heap, &heapSize);
    part_save(heap, heapSize);
    part_save(Port_Ptr(0x70000000u), 0x4000);
    n = Port_StateExtra(xp, xn, 8);
    for (i = 0; i < n; i++) {
        part_save(xp[i], xn[i]);
    }
    if (s == &sOwn) {
        n = Gs_StateParts(xp, xn);
        for (i = 0; i < n; i++) {
            part_save(xp[i], xn[i]);
        }
    }
    part_save(sp, (size_t)(top - sp)); /* the stack last: this frame's own contents as they are now */
    put(&end, sizeof(end));
    if (close(sFile) != 0) {
        sBad = 1;
    }
    fprintf(stderr, "bt3: state: %s: %u KB in %u ms%s\n", s->name, sBytes / 1024, (unsigned)((sysGetSystemTime() - began) / 1000),
            sBad ? ", FAILED" : "");
    if (sBad) {
        unlink(Port_WritePath(s->name));
        return -1;
    }
    s->kept = 1;
    if (__builtin_setjmp(s->jb) != 0) {
        return 1;
    }
    return 0;
}

static void get(void *data, size_t n) {
    if (read(sFile, data, n) != (ssize_t)n) { /* half of one state and half of another: nothing can go on from here */
        fprintf(stderr, "bt3: state: %s cannot be read back\n", sLoading->name);
        exit(3);
    }
}

static void loader(void) {
    uint64_t began = sysGetSystemTime();
    Run r;

    for (get(&r, sizeof(r)); r.size != 0; get(&r, sizeof(r))) {
        if (r.zero) {
            memset((void *)(uintptr_t)r.at, 0, r.size);
        } else {
            get((void *)(uintptr_t)r.at, r.size);
        }
    }
    close(sFile);
    fprintf(stderr, "bt3: state: %s: back in %u ms\n", sLoading->name, (unsigned)((sysGetSystemTime() - began) / 1000));
    __builtin_longjmp(sLoading->jb, 1);
}

/* Does not return: the game goes on where the state was kept. */
static void state_load(Snapshot *s) {
    Gs_RenderIdle();
    sLoading = s;
    sFile = open(Port_WritePath(s->name), O_RDONLY, 0);
    if (sFile < 0) {
        fprintf(stderr, "bt3: state: %s is gone\n", s->name);
        exit(3);
    }
    Port_CallOnStack(loader, sLoaderStack + sizeof(sLoaderStack) - 128);
}

int Port_SessionCan(void) { return sBootTaken > 0; }
int Port_SessionAsked(void) { return sOwnKept; }
int Port_RollCan(void) { return 0; }
int Port_RollSave(void) { return 0; }
void Port_RollBack(int k) { (void)k; }
void Port_SyncTest(unsigned vblank) { (void)vblank; }

void Port_SessionRequest(int role, const char *address, int port) {
    sReqRole = role;
    sReqPort = port;
    snprintf(sReqAddr, sizeof(sReqAddr), "%s", address != NULL ? address : "");
    sReq = 1;
}

/* test_session=<role>:<address>:<port>:<blank> asks for a session at that blank; test_session_leave=<n> leaves it n
   blanks later, and test_session_again=<n> asks for the next one n blanks after that. */
static void session_test(void) {
    static unsigned blank, began;
    static int role, port, at = -1, leave, again;
    static char addr[128];

    if (at < 0) {
        char t[192];
        at = 0;
        Port_SettingText("test_session", "", t, sizeof(t));
        if (t[0] != '\0' && sscanf(t, "%d:%127[^:]:%d:%d", &role, addr, &port, &at) != 4) {
            at = 0;
        }
        leave = Port_Setting("test_session_leave", 0);
        again = Port_Setting("test_session_again", 0);
    }
    blank++;
    if (at > 0 && blank == (unsigned)at) {
        fprintf(stderr, "bt3: session test: asked for at blank %u\n", blank);
        began = blank;
        Port_SessionRequest(role, addr, port);
    } else if (began != 0 && leave > 0 && blank == began + (unsigned)leave) {
        fprintf(stderr, "bt3: session test: leaving\n");
        began = 0;
        if (again > 0) {
            at = (int)blank + again;
        }
        Port_NetLeave();
    }
}

/* test_state_log=<blanks>: sums of the game's memory, by pieces, at each of the session's first ten blanks and then
   every so many, in state_log.txt: what two consoles have to agree on, so the first line that differs says where.
   test_state_from=<blank>: instead, that blank and the 55 after it, in pieces of 32 bytes. */
static void state_log(void) {
    static int every = -1, from;
    static FILE *f;
    unsigned blank = Port_NetTick();
    uint8_t *heap;
    uint32_t heapSize, i;

    if (every < 0) {
        every = Port_Setting("test_state_log", 0);
        from = Port_Setting("test_state_from", 0);
    }
    if (!Port_NetSession() || (from > 0 ? blank - (unsigned)from > 55 : every <= 0 || (blank > 10 && blank % (unsigned)every != 0)) || (f == NULL && (f = fopen(Port_WritePath("state_log.txt"), "w")) == NULL)) {
        return;
    }
    Port_HeapRegion(&heap, &heapSize);
    for (i = 0; i == 0 || gPortStateRanges[i - 2] != 0; i += 2) {
        int last = gPortStateRanges[i] == 0; /* (after the ranges, the heap) */
        const uint8_t *p = last ? heap : (const uint8_t *)(uintptr_t)gPortStateRanges[i];
        uint32_t size = last ? heapSize : gPortStateRanges[i + 1], at, k, step = from > 0 ? (last ? 0x400 : 0x20) : last ? 0x4000 : 0x400;

        for (at = 0; at < size; at += step) {
            uint64_t h = 0;
            for (k = 0; k < step && at + k + 4 <= size; k += 4) {
                h = (h ^ *(const uint32_t *)(p + at + k)) * 0x100000001B3ull;
            }
            if (h != 0) {
                fprintf(f, "%u %08x %016llx\n", blank, (unsigned)(uintptr_t)(p + at), (unsigned long long)h);
            }
        }
    }
    fflush(f);
}

/* At the top of every vertical blank, on the game's thread (Port_VBlank). */
void Port_SessionPoll(void) {
    if (sBootTaken < 0) {
        return;
    }
    if (!sBootTaken) {
        sBootTaken = 1;
        switch (gPortStateRanges[0] > 1 ? state_save(&sBoot) : -1) {
        case -1:
            sBootTaken = -1; /* no room to write: no online play, and all the rest as always */
            break;
        case 1:
            Port_AdxResync(); /* a session begins: this is the game's first blank again; whatever sounded stops */
            break;
        }
        return;
    }
    session_test();
    state_log();
    if (sReq) {
        sReq = 0;
        switch (state_save(&sOwn)) {
        case 0:
            sOwnKept = 1;
            Port_NetSessionBegin(sReqRole, sReqAddr, sReqPort); /* connects (waits for the other side) */
            state_load(&sBoot);
            break;
        case 1:
            gPortResim = 0; /* (a session left before its start-up was over was still running without picture) */
            Gs_StateBack();
            Port_AdxResync();
            gPortNetWindowClose = 1;
            break;
        default: {
            extern void Port_UiNotice(const char *text);
            Port_UiNotice("There is no room on the hard disk to play online (60 MB).");
        }
        }
    }
}

/* The session is over: the kept state comes back (does not return). */
void Port_SessionReturn(void) {
    Port_NetSessionEnd();
    state_load(&sOwn);
}
