/*
 * The console test's log (test_console_log=1, which the folder and the package for a console come with). Nobody can
 * look into a console after a run, so a small file of its own for every run, BT3_REGISTRO/registro_001.txt, 002...
 * on the USB drive (Port_LogPath), says how far the program got and how it ran:
 *   - a line for each stage and scene, closed on the drive before the game goes on, so that it outlives a hang;
 *   - a line for each stretch of one scene, every STRETCH_S at the most: the picture's time and its parts, what the
 *     sound and the reading took, the memory; and a second one with the drawing's own parts, for a step whose picture
 *     is drawn and for one whose picture is skipped;
 *   - a line for each menu picture of more than LATE_NS, SLOW_LINES at the most, and for SLOW_FIGHT of a fight's in each
 *     stretch: what the game's thread did in it;
 *   - who fights and where, and each change of the scene's size that nobody asked for (scene_height=0);
 *   - after each fight and at the end, a line for each way of drawing that was used: the pictures on the screen a second
 *     and how the RSX's times are spread;
 *   - if the game stands still for STALL_S, and again after twice that: the last file it read, the last it printed, and
 *     where the drawing and the RSX are.
 * It is written with LV2's own calls: the C library's locks are the game thread's.
 */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/reent.h>
#include <sys/file.h>
#include <sys/systime.h>
#include <sys/thread.h>
#include <ppu-lv2.h>
#include <rsx/rsx.h>
#include "ps3_config.h"
#include "ps3auto.h"
#include "ps3diag.h"
#include "ps3draw.h"
#include "ps3measure.h"
#include "ps3panel.h"
#include "ps3parts.h"
#include "ps3video.h"

#define STALL_S 8
#define STRETCH_S 20
#define LATE_NS 36000000u
#define SLOW_LINES 60
#define SLOW_FIGHT 4
#define SLOW_RING 64
#define FIGHT 3 /* BtlSeq_GetState: they fight */
#define SPREAD 100

extern int Port_Setting(const char *name, int def); /* plat_settings.c */
extern int gRsx3dHeight, gRsx3dWidth;
extern uint32_t gRsx3dSize[2], gRsx3dSteps[4]; /* gs_rsx3d.c */
extern unsigned GsGpu_Broken(void);
extern unsigned Port_HeapUsedKb(void);              /* ps3memory.c */
extern void Port_AudioStats(unsigned *late, unsigned *worstUs); /* ps3audio.c */
extern unsigned gPortVBlanks;     /* plat_stub.c */
extern unsigned gPortSkipped;     /* ps3compat.c */
extern unsigned gPortOversleepUs; /* ps3time.c */
extern int gPortMenuMode;
extern uint32_t gBtlSeq; /* the game's */
extern int BtlSeq_GetState(void);
extern int Battle_IsSplitScreen(void);
extern int BtlStage_GetId(void);
extern struct { int chara, costume, variant; } *BattleSide_GetMember(int side, int index);
extern void *BtlChar_Get(int side);
extern int BtlAct_GetCurrent(void *chara);
extern uint32_t gVideoAlone[4];
extern void Port_Ps3VideoTimes(uint64_t *waitNs, uint64_t *rsxNs, uint32_t *pictures); /* ps3video.c */

const char *volatile gPortLastFile = "-"; /* plat_fcache.c */

static int sOn, sMeasureLog, sLock;
static char sHeld[8192]; /* what the game's thread has to say, for the log's own to write: a line is 20 ms or more of a USB drive */
static unsigned sHeldSize;
static int sHold, sHeldLock;
static char sPath[256];
static uint64_t sStart;
static char sTail[65536]; /* the last the game printed, a ring: the character select alone prints 17 KB within a second */
static unsigned sTailAt;

/* Totals since the start, each written by one thread and only read by the log's. */
static volatile uint64_t sFrames, sListNs, sHeldNs, sSleptNs, sRestNs, sReads, sReadBytes, sReadUs;
static unsigned sWorstFrameNs, sWorstReadUs; /* of the stretch */
static volatile unsigned sLate; /* pictures that took more than the two blanks of a fight's */
static volatile unsigned sScenes; /* scenes so far; what the present one is: */
static int sMenu, sBattle = -1, sSplit;

/* The lists' parts (ps3parts.h), of the drawn ones and of the skipped ones, and how many there were. */
uint64_t gListPart[PARTS], gListPartAt;
uint32_t gListCount[COUNTS], gRsxSecDraws[SECS];
int gListPartNow = PART_NONE;
static volatile uint64_t sPart[2][PARTS], sLists[2];
static unsigned sTextureWorst; /* timebase ticks in the stretch's most expensive texture step */

static const char *const kPart[PARTS] = {"VIF", "programas VU", "GIF", "subidas", "resumen", "texturas", "estado", "constantes", "vertices", "RSX", "intermedia", "pantalla", "nada"};

/* The slow pictures, written down by the game's thread and put in the log by the log's. */
static struct { uint64_t at; unsigned menu, chip, lines, skipped, rest, list, held, slept, reads, kb, readUs, part[PARTS]; struct VideoWaits waits; char file[32]; } sSlow[SLOW_RING];
static volatile unsigned sSlowCount, sSlowFight; /* (of a fight: in this stretch) */

/* The steps by their time and by the RSX's, in ms; and the fights', by what they were drawn with (kind_of). */
static volatile uint32_t sSpread[2][SPREAD];
static struct Second {
    uint64_t ns, slowest, sec[SECS];
    uint32_t shown, samples;
    int act[2];
} sSecond;
static struct Kind {
    uint64_t ns, chipNs, pairNs, sec[SECS];
    uint32_t steps, drawn, shown, late, chip[SPREAD], samples, pairs, between, alone[4];
    struct Second worst;
    uint64_t across; /* the widths, one for each step */
} sKind[6 * 8];
static int sStageId, sCharacters[2];
static struct { uint64_t at; unsigned from, to, us, times[2]; } sSizes[32]; /* a ring: Port_DiagSize */
static volatile unsigned sSizeCount;
static unsigned sGameReads, sGameReadBytes, sGameReadUs; /* the game's thread's, of the present picture */
static char sGameReadFile[32], sOpened[32]; /* (ends of paths) */
static const char *sGameIo; /* a direct C library open or read that is still running */
static unsigned sLoadNaps; /* completed waits while the game polls the file loader */
static uint32_t sPhotos[4], sPhotoErrors[3];
static uint64_t sListWas[PARTS]; /* the parts of the last list that was drawn */
static int sSkippedWas;
static struct VideoWaits sWaitedWas; /* its waits */

static unsigned free_kb(void) {
    struct { u32 total, available; } memory = {0, 0};
    lv2syscall1(352, (u64)&memory); /* sys_memory_get_user_memory_size */
    return memory.available / 1024;
}

/* The addresses of the players in the text, as "(ip)": a log is given to others. Returns its length. */
static int hide_addresses(char *text, int n) {
    int i, at = 0;

    for (i = 0; i < n;) {
        int k = i, part = 0;

        while ((i == 0 || text[i - 1] < '0' || text[i - 1] > '9') && part < 4) {
            int from = k;
            while (k < n && k - from < 3 && text[k] >= '0' && text[k] <= '9') {
                k++;
            }
            if (k == from || (part < 3 && (k >= n || text[k++] != '.'))) {
                break;
            }
            part++;
        }
        if (part == 4) { /* (never longer than what was there: 7 characters at least) */
            memcpy(text + at, "(ip)", 4);
            at += 4;
            i = k;
        } else {
            text[at++] = text[i++];
        }
    }
    return at;
}

static void write_out(const char *text, unsigned n) {
    s32 fd;
    u64 done;

    while (__sync_lock_test_and_set(&sLock, 1)) {
        sysUsleep(500);
    }
    if (sysLv2FsOpen(sPath, SYS_O_WRONLY | SYS_O_CREAT | SYS_O_APPEND, &fd, 0666, NULL, 0) == 0) {
        sysLv2FsWrite(fd, text, (u64)n, &done);
        sysLv2FsFsync(fd);
        sysLv2FsClose(fd);
    }
    __sync_lock_release(&sLock);
}

static void put(const char *format, ...) {
    char text[1400];
    unsigned ms = (unsigned)((sysGetSystemTime() - sStart) / 1000);
    int n;
    va_list ap;

    if (!sOn && !sMeasureLog) {
        return;
    }
    n = snprintf(text, sizeof(text), "%5u.%03u  ", ms / 1000, ms % 1000);
    va_start(ap, format);
    n += vsnprintf(text + n, sizeof(text) - 2 - (size_t)n, format, ap);
    va_end(ap);
    if (n > (int)sizeof(text) - 3) {
        n = (int)sizeof(text) - 3;
    }
    n = hide_addresses(text, n);
    text[n++] = '\r';
    text[n++] = '\n';
    while (__sync_lock_test_and_set(&sHeldLock, 1)) {
        sysUsleep(50);
    }
    if (sHold && sHeldSize + (unsigned)n <= sizeof(sHeld)) {
        memcpy(sHeld + sHeldSize, text, (size_t)n);
        sHeldSize += (unsigned)n;
        n = 0;
    }
    __sync_lock_release(&sHeldLock);
    if (n > 0) {
        write_out(text, (unsigned)n);
    }
}

static void put_held(void) {
    static char text[sizeof(sHeld)];
    static int busy; /* the log's thread and the end of the game may both be here */
    unsigned n;

    while (__sync_lock_test_and_set(&busy, 1)) {
        sysUsleep(500);
    }
    while (__sync_lock_test_and_set(&sHeldLock, 1)) {
        sysUsleep(50);
    }
    n = sHeldSize;
    memcpy(text, sHeld, n);
    sHeldSize = 0;
    __sync_lock_release(&sHeldLock);
    if (n > 0) {
        write_out(text, n);
    }
    __sync_lock_release(&busy);
}

static _READ_WRITE_RETURN_TYPE tail_write(struct _reent *reent, void *cookie, const char *text, int size) {
    int i;
    (void)reent;
    (void)cookie;
    for (i = 0; i < size; i++) {
        sTail[sTailAt++ % sizeof(sTail)] = text[i];
    }
    return size;
}

static void put_tail(void) {
    char text[1024 + 1];
    unsigned at = sTailAt, n = at < 1024 ? at : 1024, i;

    for (i = 0; i < n; i++) {
        char c = sTail[(at - n + i) % sizeof(sTail)];
        text[i] = c == '\n' ? '|' : c >= ' ' && c <= '~' ? c : '?';
    }
    text[n] = '\0';
    put("ultimos mensajes: %s", text);
}

/* What online play has printed since the last time, a line each: the log's thread writes it, so that a drive's wait is
   not the match's. Not the chat: it is the players'. */
static void put_net(void) {
    static const char *const kOurs[] = {"bt3: net: ", "bt3: lobby: ", "bt3: state: ", "bt3: gameplay data: ", "bt3: match service: ", "bt3: said: ", "relay: "};
    static unsigned at, n;
    static char line[400];
    unsigned end = __atomic_load_n(&sTailAt, __ATOMIC_ACQUIRE), i;

    if (end - at > sizeof(sTail)) {
        at = end - (unsigned)sizeof(sTail);
        n = 0;
    }
    for (; at != end; at++) {
        char c = sTail[at % sizeof(sTail)];
        if (c != '\n') {
            if (n < sizeof(line) - 1) {
                line[n++] = c;
            }
            continue;
        }
        line[n] = '\0';
        n = 0;
        for (i = 0; i < sizeof(kOurs) / sizeof(kOurs[0]); i++) {
            if (strncmp(line, kOurs[i], strlen(kOurs[i])) == 0 && strncmp(line, "bt3: lobby: chat", 16) != 0) {
                put("%s", line);
            }
        }
    }
}

/* The ms that `percent` of the steps do not go over. */
static unsigned spread(const uint32_t *n, unsigned percent) {
    uint64_t all = 0, at = 0;
    unsigned i;

    for (i = 0; i < SPREAD; i++) {
        all += n[i];
    }
    for (i = 0; i < SPREAD - 1 && (at += n[i]) * 100 < all * percent; i++) {
    }
    return i + 1;
}

static void put_spread(int emit) {
    static uint32_t before[2][SPREAD];
    uint32_t n[2][SPREAD];
    unsigned i, k;

    for (k = 0; k < 2; k++) {
        for (i = 0; i < SPREAD; i++) {
            uint32_t now = sSpread[k][i];
            n[k][i] = now - before[k][i];
            before[k][i] = now;
        }
    }
    if (emit) {
        put("  reparto, en ms que no pasan la mitad, 90 y 99 de cada 100 pasos: paso entero %u, %u y %u; chip %u, %u y %u", spread(n[0], 50), spread(n[0], 90),
            spread(n[0], 99), spread(n[1], 50), spread(n[1], 90), spread(n[1], 99));
    }
}

static unsigned kind_of(void) {
    unsigned lines = gRsx3dSize[1];
    unsigned size = gRsx3dHeight == 720 && gRsx3dWidth == 0 ? 5u : lines == 1080 ? 4u : lines == 720 && gRsx3dSize[0] == 960 ? 3u : lines > 576 ? 2u : lines > 448 ? 1u : 0u;
    return size * 8 + (gPanelFps60 != 0) * 4u + ((gRsxOptions & RSX_SMOOTH) != 0) * 2u + (sSplit != 0);
}

static unsigned fps10(const struct Second *s) {
    return s->ns ? (unsigned)(s->shown * 10000000000ull / s->ns) : 0;
}

/* Per setting in the current fight. Report which section grew the most over its mean, in the worst full second. */
static void put_kinds(void) {
    static const char *const kSize[6] = {"448 lineas", "576 lineas", "720 lineas", "960x720", "1920x1080", "720 con ancho automatico"};
    unsigned i;

    for (i = 0; i < sizeof(sKind) / sizeof(sKind[0]); i++) {
        const struct Kind *k = &sKind[i];
        uint32_t n = k->steps;
        unsigned ms = (unsigned)(k->ns / 1000000u), rate = ms != 0 ? (unsigned)(k->shown * 10000ull / ms) : 0;
        unsigned chip = k->drawn ? (unsigned)(k->chipNs / 100000u / k->drawn) : 0;

        if (n >= 30) {
            uint32_t possible = k->between;
            uint64_t mainNs = 0;
            unsigned j, worstRate = fps10(&k->worst);
            int section = -1, up = 0;
            char main[16], pair[16], worst[112];

            for (j = 0; j < SECS; j++) {
                if (j != SEC_BETWEEN) {
                    mainNs += k->sec[j];
                }
                if (k->worst.samples && k->samples) {
                    int change = (int)(k->worst.sec[j] / k->worst.samples / 1000u) - (int)(k->sec[j] / k->samples / 1000u);
                    if (change > up) {
                        section = (int)j;
                        up = change;
                    }
                }
            }
            for (j = 0; j < 4; j++) {
                possible += k->alone[j];
            }
            strcpy(main, "-");
            strcpy(pair, "-");
            strcpy(worst, "-");
            if (k->samples) {
                unsigned hundredths = (unsigned)(mainNs / k->samples / 10000u);
                snprintf(main, sizeof(main), "%u.%02u", hundredths / 100, hundredths % 100);
            }
            if (k->pairs) {
                unsigned hundredths = (unsigned)(k->pairNs / k->pairs / 10000u);
                snprintf(pair, sizeof(pair), "%u.%02u", hundredths / 100, hundredths % 100);
            }
            if (k->worst.ns) {
                snprintf(worst, sizeof(worst), "%u.%u fps, %s +%d us, acciones %d%s/%d%s", worstRate / 10, worstRate % 10,
                    section >= 0 ? gRsxSectionName[section] : "-", up,
                    k->worst.act[0], k->worst.act[0] == 55 ? "(cargar ki)" : "",
                    k->worst.act[1], k->worst.act[1] == 55 ? "(cargar ki)" : "");
            }
            put("RESUMEN del combate%s a %s, 60 fps %s, bordes suaves %s: %u s, %u.%u imagenes por segundo en pantalla, %u de cada 100 pasos tarde; "
                "chip por paso %u.%u ms de media, 90 de cada 100 en menos de %u y 99 en menos de %u; "
                "personajes %d/%d, escenario %d; intermedias %u/%u (ritmo %u, descanso %u, atraso %u, lista/corte %u); chip imagen/par %s/%s ms; ancho medio %u; peor segundo %s",
                i & 1 ? " a pantalla dividida" : "", kSize[i / 8], i & 4 ? "si" : "no", i & 2 ? "si" : "no",
                ms / 1000, rate / 10, rate % 10, k->late * 100 / n, chip / 10, chip % 10, spread(k->chip, 90), spread(k->chip, 99),
                sCharacters[0], sCharacters[1], sStageId, k->between, possible, k->alone[0], k->alone[1], k->alone[2], k->alone[3], main, pair, (unsigned)(k->across / n), worst);
        }
    }
}

static void put_sizes(void) {
    static unsigned done;

    for (; done < __atomic_load_n(&sSizeCount, __ATOMIC_ACQUIRE); done++) {
        unsigned i = done % 32, ms = (unsigned)((sSizes[i].at - sStart) / 1000);
        if (sSizes[i].times[0] == 0) {
            put("ancho automatico, %u.%03u: de %u a %u; el chip pedia %u us", ms / 1000, ms % 1000, sSizes[i].from, sSizes[i].to, sSizes[i].us);
            continue;
        }
        put("tamano automatico, %u.%03u: de %u a %u lineas; el chip pedia %u us con su margen (caben %u); calcula que 576 cuesta %u y 720 %u de cada 100 del anterior",
            ms / 1000, ms % 1000, sSizes[i].from, sSizes[i].to, sSizes[i].us, AUTO_LIMIT, sSizes[i].times[0], sSizes[i].times[1]);
    }
}

static int heat(int of, u32 *value) {
    lv2syscall2(383, (u64)of, (u64)value); /* sys_sm_get_temperature */
    return_to_user_prog(int);
}

/* The processor's and the RSX's temperature, where the system tells it. */
static void put_heat(void) {
    u32 cpu = 0, rsx = 0;

    if (heat(0, &cpu) == 0 && heat(1, &rsx) == 0 && cpu != 0) {
        put("  temperatura: procesador %u, chip grafico %u grados", cpu >> 24, rsx >> 24);
    }
}

/* A step's drawing in microseconds and its parts, since the last call. */
static void put_parts(int skipped, char *text, size_t size) {
    static uint64_t before[2][PARTS], lists[2];
    uint64_t n = sLists[skipped] - lists[skipped], d = (n != 0 ? n : 1) * sysGetTimebaseFrequency();
    unsigned us[PART_WAIT], all = 0, i, at;

    lists[skipped] += n;
    for (i = 0; i < PART_WAIT; i++) {
        uint64_t now = sPart[skipped][i];
        us[i] = (unsigned)((now - before[skipped][i]) * 1000000u / d);
        before[skipped][i] = now;
        all += us[i];
    }
    at = (unsigned)snprintf(text, size, "%u a %u us:", (unsigned)n, all);
    for (i = 0; i < PART_WAIT && at < size; i++) {
        at += (unsigned)snprintf(text + at, size - at, "%s %s %u", i == 0 ? "" : " +", kPart[i], us[i]);
    }
}

/* What a step that was drawn had, since the last call. */
static void put_counts(int emit) {
    extern uint32_t gVideoAlone[4]; /* ps3video.c */
    static uint32_t before[COUNTS], alone[4];
    static uint64_t lists;
    uint32_t n[COUNTS], d = (uint32_t)(sLists[0] - lists), i, worst;

    lists += d;
    for (i = 0; i < COUNTS; i++) {
        uint32_t count = gListCount[i];

        n[i] = (count - before[i]) / (d != 0 && i < COUNT_TEX_BUILT && i != COUNT_MADE && i != COUNT_MOVED && i != COUNT_BETWEEN && i != COUNT_ROOM ? d : 1);
        before[i] = count;
    }
    worst = __atomic_exchange_n(&sTextureWorst, 0, __ATOMIC_RELAXED);
    if (!emit) {
        memcpy(alone, gVideoAlone, sizeof(alone));
        return;
    }
    put("  por paso dibujado: %u dibujos, %u vertices nuevos, %u KB de ordenes, %u estados calculados; modelos: %u ya en video, "
        "%u KB comprobados, %u tiras sueltas; %u puestos en video y %u cambiados sin carga en todo el tramo; %u dibujos sin sitio; "
        "%u imagenes intermedias en %u pasos; sin ella: %u al empezar, %u en descanso, %u por atraso, %u por corte; contorno y mascara juntos en %u pasos",
        n[COUNT_DRAWS], n[COUNT_VERTS], n[COUNT_WORDS] / 256, n[COUNT_STATES], n[COUNT_MESHES], n[COUNT_SUMMED] / 1024, n[COUNT_STRIPS], n[COUNT_MADE], n[COUNT_MOVED], n[COUNT_ROOM], n[COUNT_BETWEEN], d,
        gVideoAlone[0] - alone[0], gVideoAlone[1] - alone[1], gVideoAlone[2] - alone[2], gVideoAlone[3] - alone[3], n[COUNT_EDGE_GLOW]);
    memcpy(alone, gVideoAlone, sizeof(alone));
    put("  pasadas compartidas con la intermedia: %u de brillo, %u de desenfoque, %u de humo", n[COUNT_GLOW_PAGES], n[COUNT_BLUR_PAGES], n[COUNT_LOW_SHARED]);
    if (n[COUNT_LOW_LEFT] || n[COUNT_LOW_RIGHT] || n[COUNT_LOW_EXTRA]) {
        put("  efectos reducidos: %u mezclas a la izquierda, %u a la derecha; %u pasadas extra, Kpx estimados en ellas: %u directos, %u reducidos + %u mezcla + %u profundidad y borrado",
            n[COUNT_LOW_LEFT], n[COUNT_LOW_RIGHT], n[COUNT_LOW_EXTRA], n[COUNT_LOW_DIRECT_KPX], n[COUNT_LOW_SMALL_KPX], n[COUNT_LOW_MIX_KPX],
            n[COUNT_LOW_EXTRA] * (2 * 512 * 448) / 1000);
    }
    put("  texturas RSX: %u hechas (%u ya se habian hecho, %u con otros colores, %u con otro dibujo; %u Ktexels), %u repetidas en menos de 30 pasos; peor paso %u us; %u expulsadas, %u sin sitio",
        n[COUNT_TEX_BUILT], n[COUNT_TEX_BACK], n[COUNT_TEX_COLOURS], n[COUNT_TEX_PIXELS], n[COUNT_TEX_TEXELS] / 1024, n[COUNT_TEX_REPEAT], (unsigned)((uint64_t)worst * 1000000u / sysGetTimebaseFrequency()), n[COUNT_TEX_EVICTED], n[COUNT_TEX_FAILED]);
}

/* Where the RSX's time for a picture went, and the pixels that passed the depth test, since the last call. */
static void put_sections(int emit) {
    static uint64_t ns[SECS], pixels[SECS], steps;
    static uint32_t before, draws[SECS];
    uint32_t drawn = (uint32_t)(sLists[0] - steps), d;
    uint32_t now = gRsxSecPictures, n = now - before, i, at = 0;
    char text[960];

    if (n == 0 && emit) {
        return;
    }
    for (i = 0; i < SECS; i++) {
        uint64_t t = gRsxSecNs[i], p = gRsxSecPixels[i];

        if (emit && at < sizeof(text)) {
            unsigned us = (unsigned)((t - ns[i]) / 1000u / n), kp = (unsigned)((p - pixels[i]) / 1000u / n);
            d = (gRsxSecDraws[i] - draws[i]) / (drawn != 0 ? drawn : 1);
            at += (uint32_t)snprintf(text + at, sizeof(text) - at, "%s %s %u us %u Kpx %u dib", i == 0 ? "" : " +", gRsxSectionName[i], us, kp, d);
        }
        ns[i] = t;
        pixels[i] = p;
        draws[i] = gRsxSecDraws[i];
    }
    before = now;
    steps = sLists[0];
    if (emit) {
        put("  chip por imagen (%u medidas):%s", n, text);
    }
}

/* The same of fps60's picture between, by sections; and what everyone waited for, a step of those drawn. */
static void put_between(int emit) {
    static uint64_t ns[SECS], steps;
    static uint32_t before, shown[SHOWN], uneven;
    static struct VideoWaits waited;
    struct VideoWaits now = gVideoWaits;
    uint32_t n = gRsxBetweenPictures - before, d = (uint32_t)(sLists[0] - steps), at = 0, s[SHOWN], changes = gVideoUneven - uneven, i;
    char text[640] = "";

    before += n;
    steps += d;
    uneven += changes;
    d = d != 0 ? d : 1;
    for (i = 0; i < SHOWN; i++) {
        s[i] = gVideoShown[i] - shown[i];
        shown[i] += s[i];
    }
    for (i = 0; i < SECS; i++) {
        uint64_t t = gRsxBetweenNs[i];
        if (n != 0 && t != ns[i] && at < sizeof(text)) {
            at += (uint32_t)snprintf(text + at, sizeof(text) - at, "%s %s %u", at == 0 ? "" : " +", gRsxSectionName[i], (unsigned)((t - ns[i]) / 1000u / n));
        }
        ns[i] = t;
    }
    if (emit && n != 0) {
        put("  intermedia por partes, us (%u medidas):%s", (unsigned)n, text);
    }
    if (emit) {
        put("  esperas por paso, us: el dibujo al chip %u y a la pantalla %u; el chip a la pantalla %u y sin ordenes %u; refrescos que duro cada imagen: 1 %u, 2 %u, 3 %u, 4 %u, 5 o mas %u; cambios de duracion %u",
            (unsigned)((now.draw - waited.draw) / d), (unsigned)((now.show - waited.show) / d), (unsigned)((now.chip - waited.chip) / d), (unsigned)((now.idle - waited.idle) / d), (unsigned)s[0], (unsigned)s[1],
            (unsigned)s[2], (unsigned)s[3], (unsigned)s[4], (unsigned)changes);
    }
    waited = now;
}

const char *const gRsxSectionName[SECS] = {
    "escenario", "luchadores", "sombras y paginas", "copias", "niebla", "contorno", "efectos y 2D",
    "ampliacion", "HUD", "sin ordenes", "humo reducido", "brillo y desenfoque", "intermedia"
};

/* The names of RSX_* in `on`. */
static const char *options(int on, char *text, size_t size) {
    static const char *const kName[] = {"tile", "swizzle", "clear", "short", "smooth", "SIN TEXTURAS", "SIN MEZCLA", "UN PIXEL", "halves", "low", "edge_glow", "share_fx", "fast_smooth", "fast_edge", "share_low", "one_scale", "skip_z", "low_more"};
    size_t at = 0;
    int i;

    snprintf(text, size, "nada");
    for (i = 0; i < (int)(sizeof(kName) / sizeof(kName[0])); i++) {
        if ((on & (1 << i)) && at < size) {
            at += (size_t)snprintf(text + at, size - at, "%s%s", at != 0 ? "+" : "", kName[i]);
        }
    }
    return text;
}

/* What a stretch is drawn with, noted as it begins: by its end the panel has changed it. */
static void note(char *text, size_t size) {
    char on[160];

    snprintf(text, size, "%s; escena a %d lineas; 60 fps %s; efectos quitados %d", options(gRsxOptions, on, sizeof(on)), gRsx3dHeight,
             gPanelFps60 ? "si" : "no", gPanelFxOff);
}

static void stretch(const char *scene, const char *with, unsigned seconds, unsigned bestSecond, int emit) {
    static uint64_t frames, list, held, slept, rest, reads, bytes, us, waited, rsx;
    static uint32_t sizes[4];
    static unsigned skipped, lateBefore, slowBefore, picturesBefore;
    uint64_t n = sFrames - frames, d = n != 0 ? n * 100000u : ~0ull;
    uint64_t waitNs, rsxNs;
    uint32_t pictures;
    unsigned l = (unsigned)((sListNs - list) / d), h = (unsigned)((sHeldNs - held) / d), s = (unsigned)((sSleptNs - slept) / d), r = (unsigned)((sRestNs - rest) / d);
    unsigned worst = __atomic_exchange_n(&sWorstFrameNs, 0, __ATOMIC_RELAXED) / 100000u;
    unsigned worstRead = __atomic_exchange_n(&sWorstReadUs, 0, __ATOMIC_RELAXED);
    unsigned kb = (unsigned)((sReadBytes - bytes) / 1024), ms = (unsigned)((sReadUs - us) / 1000);
    unsigned late = 0, mixUs = 0, slow = sLate, w, g;
    char drawn[260], skippedOnes[260], no[160];

    Port_AudioStats(&late, &mixUs);
    Port_Ps3VideoTimes(&waitNs, &rsxNs, &pictures);
    w = (unsigned)((waitNs - waited) / d); /* (part of the list's time: the flip is waited for at its end) */
    g = (unsigned)((rsxNs - rsx) / 100000u / (pictures != picturesBefore ? pictures - picturesBefore : 1)); /* (the skipped have none) */
    w = w < l ? w : l;
    if (emit) {
        put("tramo de %s a %ux%u, %u s: %u imagenes, %u saltadas, %u de mas de 36 ms; ms por imagen %u.%u = logica %u.%u + espera al dibujo %u.%u + "
        "espera %u.%u, peor %u.%u; dibujo %u.%u + pantalla %u.%u; chip grafico %u.%u por imagen dibujada; "
        "sonido: %u atrasos, mezcla peor %u us; lectura: %u KB en %u ms y %u veces, mejor segundo %u KB, vez peor %u us; "
        "espera pasada de largo %u us; memoria libre %u KB, monton C %u KB; ultimo archivo %s",
        scene, gRsx3dSize[0], gRsx3dSize[1], seconds, (unsigned)n, gPortSkipped - skipped, slow - slowBefore, (h + s + r) / 10, (h + s + r) % 10, r / 10, r % 10,
        h / 10, h % 10, s / 10, s % 10, worst / 10, worst % 10, (l - w) / 10, (l - w) % 10, w / 10, w % 10, g / 10, g % 10, late - lateBefore, mixUs, kb, ms, (unsigned)(sReads - reads), bestSecond / 1024, worstRead,
            gPortOversleepUs, free_kb(), Port_HeapUsedKb(), gPortLastFile);
    }
    put_spread(emit);
    if (emit) {
        put_heat();
        put("  lo fijo en memoria de video: %x (0: bien)", GsGpu_Broken());
    }
    put_parts(0, drawn, sizeof(drawn));
    put_parts(1, skippedOnes, sizeof(skippedOnes));
    if (emit) {
        put("  dibujo por paso: dibujados %s; saltados %s", drawn, skippedOnes);
    }
    put_counts(emit);
    put_sections(emit);
    put_between(emit);
    if (emit) {
        put("  opciones del chip: %s; rechazadas por el sistema: %s; imagenes a 448, 576, 720 y 1080 lineas: %u, %u, %u y %u", with, options(gRsxRefused, no, sizeof(no)),
            gRsx3dSteps[0] - sizes[0], gRsx3dSteps[1] - sizes[1], gRsx3dSteps[2] - sizes[2], gRsx3dSteps[3] - sizes[3]);
    }
    memcpy(sizes, gRsx3dSteps, sizeof(sizes));
    frames += n;
    list = sListNs;
    held = sHeldNs;
    slept = sSleptNs;
    rest = sRestNs;
    reads = sReads;
    bytes = sReadBytes;
    us = sReadUs;
    skipped = gPortSkipped;
    lateBefore = late;
    slowBefore = slow;
    waited = waitNs;
    rsx = rsxNs;
    picturesBefore = pictures;
    sSlowFight = 0;
}

static void put_slow(void) {
    static unsigned done;

    for (; done < __atomic_load_n(&sSlowCount, __ATOMIC_ACQUIRE); done++) {
        unsigned at = done % SLOW_RING, *p = sSlow[at].part, i, all = sSlow[at].rest + sSlow[at].held + sSlow[at].slept;
        uint64_t hz = sysGetTimebaseFrequency();
        unsigned us[PARTS], ms = (unsigned)((sSlow[at].at - sStart) / 1000);

        for (i = 0; i < PARTS; i++) {
            us[i] = (unsigned)((uint64_t)p[i] * 1000000u / hz);
        }
        put("  imagen lenta de %s, %u.%03u%s: %u us = logica %u (de ella lectura %u: %u veces, %u KB, %s) + espera al dibujo %u + "
            "espera %u; dibujo %u (VIF %u, GIF %u, subidas %u, resumen %u, texturas %u, RSX %u, espera al chip %u y a la pantalla %u); chip en la ultima acabada %u us, parado por la pantalla %u y sin ordenes %u, a %u lineas",
            sSlow[at].menu ? "menu" : "combate", ms / 1000, ms % 1000, sSlow[at].skipped ? " (saltada)" : "", all, sSlow[at].rest, sSlow[at].readUs, sSlow[at].reads,
            sSlow[at].kb, sSlow[at].file, sSlow[at].held, sSlow[at].slept, sSlow[at].list, us[PART_VIF] + us[PART_VU], us[PART_GIF],
            us[PART_UPLOAD], us[PART_HASH], us[PART_TEXTURE], us[PART_RSX], sSlow[at].waits.draw, sSlow[at].waits.show, sSlow[at].chip, sSlow[at].waits.chip, sSlow[at].waits.idle, sSlow[at].lines);
    }
}

static void put_photos(void) {
    static const char *const errors[] = {"error al guardar", "ya habia una foto en curso", "sin memoria libre"};
    unsigned i;

    for (i = 0; i < 4; i++) {
        uint32_t saved = __atomic_exchange_n(&sPhotos[i], 0, __ATOMIC_RELAXED);
        while (saved != 0) {
            unsigned bit = __builtin_ctz(saved);
            put("foto %u", i * 32 + bit);
            saved &= saved - 1;
        }
    }
    for (i = 0; i < 3; i++) {
        uint32_t count = __atomic_exchange_n(&sPhotoErrors[i], 0, __ATOMIC_RELAXED);
        if (count != 0) {
            put("fotos omitidas: %u (%s)", count, errors[i]);
        }
    }
}

static void watch(void *arg) {
    unsigned blank = 0, napsAtBlank = 0, still = 0, second = 0, best = 0, scenes = 0;
    /* test_rsx_ab, what is turned over for a stretch: 1, smooth_edges; 2, what the time goes with (the picture is wrong).
       Not the tiles: the display would show a picture that was laid out the other way. */
    static const int kTurns[2][5] = {{0, RSX_SMOOTH, -1}, {0, RSX_NO_TEXTURE, RSX_NO_BLEND, RSX_ONE_PIXEL, -1}};
    int turns = Port_Setting("test_rsx_ab", 0), turn = 0;
    int ab = Port_Setting("test_scene_ab", 0); /* the scene at 448 and at 720 lines, a stretch each (gs_rsx3d.c scene_size) */
    unsigned longest = !ab && Port_Setting("test_bench", 0) > 0 ? 3600 : turns ? 10 : STRETCH_S; /* (its fights are compared whole) */
    uint64_t bytes = 0;
    char scene[48] = "arranque", with[240];

    (void)arg;
    sysUsleep(1000000);
    note(with, sizeof(with));
    for (;;) {
        int measured;

        sysUsleep(1000000);
        if (!sOn) {
            Measure_Log();
            continue;
        }
        put_held();
        put_photos();
        put_net();
        put_slow();
        put_sizes();
        if (sReadBytes - bytes > best) {
            best = (unsigned)(sReadBytes - bytes);
        }
        bytes = sReadBytes;
        if (gPortVBlanks != blank) {
            if (still >= STALL_S) {
                put("sigue, tras %u s parado", still);
            }
            blank = gPortVBlanks;
            napsAtBlank = __atomic_load_n(&sLoadNaps, __ATOMIC_RELAXED);
            still = 0;
        } else if (++still == STALL_S || still == 2 * STALL_S) {
            char video[240];
            const char *io = __atomic_load_n(&sGameIo, __ATOMIC_RELAXED);
            unsigned naps = __atomic_load_n(&sLoadNaps, __ATOMIC_RELAXED) - napsAtBlank;
            unsigned waiting = Port_DrawWaiting(), busy = Port_DrawBusy(), height = gRsx3dSize[1];
            const char *part = kPart[gListPartNow];
            const char *file = gPortLastFile;
            gcmControlRegister *chip = gcmGetControlRegister();
            unsigned written = chip != NULL ? chip->put : 0, read = chip != NULL ? chip->get : 0, ref = chip != NULL ? chip->ref : 0;

            Port_Ps3VideoStall(video, sizeof(video));
            put("PARADO desde hace %u s (refresco %u); ultimo archivo %s, memoria libre %u KB", still, blank, file, free_kb());
            put("  el juego espera al dibujo %u; lista de dibujo pendiente %u; archivo directo %s; esperas al cargador desde el ultimo avance %u",
                waiting, busy, io != NULL ? io : "-", naps);
            put("  el dibujo esta en: %s, a %u lineas; ordenes del chip: escritas %08x, leidas %08x, referencia %08x", part, height, written, read, ref);
            put("  %s", video);
            put_tail();
        }
        if (gPs3Measure) {
            continue;
        }
        measured = Measure_Log();
        second++;
        if (measured || sScenes != scenes || second >= longest) {
            /* Start a clean normal stretch after the temporary settings and counters. */
            stretch(scene, with, second, best, !measured);
            if (ab) {
                gRsx3dHeight = gRsx3dHeight > 448 ? 448 : 720;
            }
            if (turns) {
                int was = kTurns[turns > 1][turn];
                turn = kTurns[turns > 1][turn + 1] < 0 ? 0 : turn + 1;
                gRsxOptions ^= was ^ kTurns[turns > 1][turn];
            }
            note(with, sizeof(with));
            best = second = 0;
            scenes = sScenes;
            snprintf(scene, sizeof(scene), sMenu ? "menus" : sSplit ? "combate a pantalla dividida en fase %d" : "combate en fase %d", sBattle);
        }
    }
}

/* What the disc has, by size: a copy of 2.8 GB that stopped half way is the likeliest thing to go wrong. */
static void check_data(void) {
    static const struct { const char *name; u32 size, dubbed, shared; } files[] = { /* dubbed: the Latin American one of 2016; shared: its repeated voices once (ps3make.cpp) */
        {"bt3-usa/SLUS_216.78", 2115684}, {"bt3-usa/BIN/DBZP.BIN", 563996}, {"bt3-usa/DATA/PZS3US0.AFS", 14336},
        {"bt3-usa/DATA/PZS3US1.AFS", 1462016000, 1590476800}, {"bt3-usa/DATA/PZS3US2.AFS", 1220337664, 2106179584, 1541265408},
        {"bt3-usa/DATA/ZS3USOP.PSS", 120569860, 284803076}, {"bt3-usa/DATA/ZS3USOP.ADX", 5058058, 10932318},
        {"bt3-usa/DATA/ZS3USED.PSS", 180191236, 315506692}, {"bt3-usa/DATA/ZS3USED.ADX", 7560058, 11295558}};
    unsigned i, bad = 0;
    sysFSStat st;

    for (i = 0; i < sizeof(files) / sizeof(files[0]); i++) {
        if (sysLv2FsStat(Port_DataPath(files[i].name), &st) != 0) {
            put("DATOS: falta %s", files[i].name);
            bad++;
        } else if (st.st_size != files[i].size && st.st_size != files[i].dubbed && st.st_size != files[i].shared) {
            put("DATOS: %s mide %llu, deberia medir %u", files[i].name, (unsigned long long)st.st_size, files[i].size);
            bad++;
        }
    }
    i = sysLv2FsStat(Port_DataPath(files[3].name), &st) != 0 ? 0 : st.st_size == files[3].size ? 1 : st.st_size == files[3].dubbed ? 2 : 3;
    put("version de los datos, por su tamano: %s", i == 1 ? "OFICIAL de USA" : i == 2 ? "LATINA (VL Final)" : i == 3 ? "OTRA" : "sin datos");
    i = sizeof(files) / sizeof(files[0]);
    put("datos del disco: %u de %u archivos bien", i - bad, i);
}

/* bt3_settings.txt as it is, on one line. */
static void put_settings(void) {
    char text[1000];
    u64 n = 0, i, at = 0;
    s32 fd;

    if (sysLv2FsOpen(Port_WritePath("bt3_settings.txt"), SYS_O_RDONLY, &fd, 0, NULL, 0) != 0) {
        put("sin bt3_settings.txt propio");
        return;
    }
    if (sysLv2FsRead(fd, text, sizeof(text) - 1, &n) != 0) {
        n = 0;
    }
    sysLv2FsClose(fd);
    for (i = 0; i < n; i++) { /* what is not a letter is a space, and there is one at a time */
        char c = text[i] > ' ' && text[i] <= '~' ? text[i] : ' ';
        if (c != ' ' || (at != 0 && text[at - 1] != ' ')) {
            text[at++] = c;
        }
    }
    text[at] = '\0';
    put("ajustes: %s", text);
}

static void closing(void) {
    static int times;
    Measure_Log();
    if (!sOn) {
        return;
    }
    put_photos();
    if (times++ == 0) {
        put_held();
        put("el juego termina");
        put_kinds();
        put_net();
        put_tail();
    } else {
        put("todo cerrado");
    }
}

static int start_log(const char *program, int full) {
    sys_ppu_thread_t tid;
    sysFSStat st;
    char name[32];
    int i;

    if (sOn || sMeasureLog) {
        return 1;
    }
    for (i = 1; i < 1000; i++) {
        snprintf(name, sizeof(name), "registro_%03d.txt", i);
        snprintf(sPath, sizeof(sPath), "%s", Port_LogPath(name));
        if (sPath[0] == '\0') {
            return 0; /* nowhere to write */
        }
        if (sysLv2FsStat(sPath, &st) != 0) {
            break;
        }
    }
    sStart = sysGetSystemTime();
    if (!full) {
        s32 fd;

        if (i == 1000 || sysLv2FsOpen(sPath, SYS_O_WRONLY | SYS_O_CREAT | SYS_O_APPEND, &fd, 0666, NULL, 0) != 0) {
            return 0;
        }
        sysLv2FsClose(fd);
        sMeasureLog = 1;
    }
    sOn = full;
    put("BT3 para PS3, compilado " __DATE__ " " __TIME__);
    if (full) {
        put("programa %s; se escribe en %s", program != NULL ? program : "?", Port_WritePath(""));
        check_data();
        put_settings();
        if (Port_Setting("test_stderr_log", 0) == 0) {
            stderr->_write = tail_write;
        }
    }
    atexit(closing); /* the last one to run; Port_DiagGame's is the first */
    if (sysThreadCreate(&tid, watch, NULL, 900, 0x4000, 0, "bt3_registro") != 0) {
        put("sin hilo de vigilancia");
        if (!full) {
            sMeasureLog = 0;
            return 0;
        }
    }
    return 1;
}

void Port_DiagStart(const char *program) {
    if (Port_Setting("test_console_log", 0)) {
        start_log(program, 1);
    }
}

int Port_DiagMeasureStart(void) {
    return start_log(NULL, 0);
}

void Port_DiagMeasureLine(const char *line) {
    put("%s", line);
}

/* Every other exit handler is in place: this one runs first, before the screen and the sound are closed. */
void Port_DiagGame(void) {
    if (sOn) {
        atexit(closing);
    }
}

/* 1: written, and nothing else needs to be. */
int Port_DiagStage(const char *what) {
    put("%s; memoria libre %u KB, monton C %u KB", what, free_kb(), Port_HeapUsedKb());
    return sOn && !Port_Installed();
}

/* Once a blank, on the game's thread. */
void Port_DiagBlank(void) {
    static int menu = -1, battle = -2;
    int was, m = gPortMenuMode, b = gBtlSeq != 0 ? BtlSeq_GetState() : -1;

    if (sOn && (m != menu || b != battle)) {
        sHold = 1;
        menu = sMenu = m;
        was = battle;
        battle = sBattle = b;
        sSplit = b >= 0 && Battle_IsSplitScreen();
        sScenes++;
        if (was == FIGHT) {
            put_kinds();
        }
        put("escena: %s, combate en fase %d; memoria libre %u KB, monton C %u KB, ultimo archivo %s", m ? "menus" : "juego", b, free_kb(),
            Port_HeapUsedKb(), gPortLastFile);
        if (b == FIGHT) {
            sStageId = BtlStage_GetId();
            sCharacters[0] = BattleSide_GetMember(0, 0)->chara;
            sCharacters[1] = BattleSide_GetMember(1, 0)->chara;
            memset(sKind, 0, sizeof(sKind));
            memset(&sSecond, 0, sizeof(sSecond));
            put("pelea: escenario %d, personaje %d (traje %d) contra %d (traje %d)%s", sStageId, sCharacters[0], BattleSide_GetMember(0, 0)->costume,
                sCharacters[1], BattleSide_GetMember(1, 0)->costume, sSplit ? ", pantalla dividida" : "");
            {   /* the whole teams: what an online match's two logs must have alike */
                extern int BattleSide_GetMemberCount(int side);
                char team[2][160];
                int side, k, at;
                for (side = 0; side < 2; side++) {
                    team[side][0] = '\0';
                    for (k = at = 0; k < BattleSide_GetMemberCount(side) && at < 140; k++) {
                        at += snprintf(team[side] + at, sizeof(team[side]) - (size_t)at, "%s%d/%d/%d", k ? " " : "", BattleSide_GetMember(side, k)->chara,
                                       BattleSide_GetMember(side, k)->costume, BattleSide_GetMember(side, k)->variant);
                    }
                }
                put("equipos (personaje/traje/variante): %s contra %s", team[0], team[1]);
            }
            {   /* the save's own options (sys/save.h) */
                extern uint32_t gSaveData;
                extern void *Port_Ps3MapAddr(uint32_t addr);
                const uint8_t *save = Port_Ps3MapAddr(gSaveData);
                put("opciones de la partida: voces en %s, musica %d de 9, efectos %d de 9", *(const int32_t *)(save + 0x1608) & 1 ? "ingles" : "japones",
                    (int)*(const int32_t *)(save + 0x16A8), (int)*(const int32_t *)(save + 0x16AC));
            }
        }
        sHold = 0;
    }
}

/* The scene's size has changed by itself: `us`, what the RSX took by Auto_Step's count. On the drawing's thread: the log's writes it. */
void Port_DiagSize(unsigned from, unsigned to, unsigned us, const uint32_t times[2]) {
    unsigned n = sSizeCount, i = n % 32;

    sSizes[i].at = sysGetSystemTime();
    sSizes[i].from = from;
    sSizes[i].to = to;
    sSizes[i].us = us;
    sSizes[i].times[0] = times != NULL ? times[0] : 0;
    sSizes[i].times[1] = times != NULL ? times[1] : 0;
    __atomic_store_n(&sSizeCount, n + 1, __ATOMIC_RELEASE);
}

/* Counts a step, and gives what the RSX took for the last that it ended, in us. */
static unsigned count_step(uint64_t all) {
    static uint64_t rsxWas;
    static uint32_t stepsWas, betweenWas, lastUs;
    static uint64_t sectionWas[SECS], pairNsWas;
    static uint32_t aloneWas[4], samplesWas, pairsWas;
    static int kindWas = -1;
    uint64_t waitNs, rsxNs, pairNs = gRsxPairNs;
    uint32_t steps, between = gListCount[COUNT_BETWEEN], ms = (uint32_t)(all / 1000000u);
    uint32_t samples = gRsxSecPictures, pairs = gRsxPairs, newSamples = samples - samplesWas;
    int i, kind = sBattle == FIGHT && !sMenu && !gPs3Measure ? (int)kind_of() : -1;
    struct Kind *k = kind >= 0 ? &sKind[kind] : NULL;

    Port_Ps3VideoTimes(&waitNs, &rsxNs, &steps);
    if (steps != stepsWas) {
        lastUs = (uint32_t)((rsxNs - rsxWas) / 1000u / (steps - stepsWas));
        sSpread[1][lastUs / 1000 < SPREAD ? lastUs / 1000 : SPREAD - 1]++;
    }
    sSpread[0][ms < SPREAD ? ms : SPREAD - 1]++;
    if (kind != kindWas) {
        memset(&sSecond, 0, sizeof(sSecond));
    }
    if (k != NULL && kind == kindWas) {
        uint32_t shown = steps - stepsWas + (between - betweenWas);

        k->ns += all;
        k->chipNs += rsxNs - rsxWas;
        k->pairNs += pairNs - pairNsWas;
        k->drawn += steps - stepsWas;
        k->samples += newSamples;
        k->pairs += pairs - pairsWas;
        k->steps++;
        k->across += gRsx3dSize[0];
        k->shown += shown;
        k->late += all > LATE_NS;
        k->between += between - betweenWas;
        if (steps != stepsWas) {
            k->chip[lastUs / 1000 < SPREAD ? lastUs / 1000 : SPREAD - 1]++;
        }
        sSecond.ns += all;
        sSecond.shown += shown;
        sSecond.samples += newSamples;
        if (all > sSecond.slowest) {
            sSecond.slowest = all;
            for (i = 0; i < 2; i++) {
                void *chara = BtlChar_Get(i);
                sSecond.act[i] = chara != NULL ? BtlAct_GetCurrent(chara) : -1;
            }
        }
    }
    if (newSamples) {
        for (i = 0; i < SECS; i++) {
            uint64_t ns = gRsxSecNs[i];
            if (k != NULL && kind == kindWas) {
                k->sec[i] += ns - sectionWas[i];
                sSecond.sec[i] += ns - sectionWas[i];
            }
            sectionWas[i] = ns;
        }
    }
    for (i = 0; i < 4; i++) {
        uint32_t count = gVideoAlone[i];
        if (k != NULL && kind == kindWas) {
            k->alone[i] += count - aloneWas[i];
        }
        aloneWas[i] = count;
    }
    if (k != NULL && sSecond.ns >= 1000000000u) {
        if (!k->worst.ns || fps10(&sSecond) < fps10(&k->worst)) {
            k->worst = sSecond;
        }
        memset(&sSecond, 0, sizeof(sSecond));
    }
    kindWas = kind;
    samplesWas = samples;
    pairsWas = pairs;
    pairNsWas = pairNs;
    rsxWas = rsxNs;
    stepsWas = steps;
    betweenWas = between;
    return lastUs;
}

void Port_DiagPanel(const char *setting, int on) {
    put("panel: %s, %d", setting, on);
    sScenes++;
}

void Port_DiagPhoto(int number) {
    if (number > 0 && number < 100) {
        __atomic_fetch_or(&sPhotos[number / 32], 1u << (number % 32), __ATOMIC_RELAXED);
    } else if (number <= PHOTO_ERROR && number >= PHOTO_MEMORY) {
        __atomic_fetch_add(&sPhotoErrors[-number], 1u, __ATOMIC_RELAXED);
    }
}

/* Before a step's list is handed over: the times since the one before it was, which are all of that one's. */
void Port_DiagFrame(unsigned long long listNs, unsigned long long heldNs, unsigned long long sleptNs, unsigned long long restNs) {
    static unsigned sSlowMenu;
    unsigned long long all = heldNs + sleptNs + restNs;
    unsigned chip;

    if (!sOn) {
        return;
    }
    chip = count_step(all);
    if (gPs3Measure) {
        return;
    }

    sListNs += listNs;
    sHeldNs += heldNs;
    sSleptNs += sleptNs;
    sRestNs += restNs;
    sFrames++;
    if (all > LATE_NS) {
        sLate++;
        if (sMenu ? sSlowMenu++ < SLOW_LINES : sBattle == FIGHT && sSlowFight++ < SLOW_FIGHT) {
            unsigned c = sSlowCount, n = c % SLOW_RING, i;

            sSlow[n].menu = (unsigned)sMenu;
            sSlow[n].chip = chip;
            sSlow[n].lines = gRsx3dSize[1];

            sSlow[n].at = sysGetSystemTime();
            sSlow[n].skipped = (unsigned)sSkippedWas;
            sSlow[n].rest = (unsigned)(restNs / 1000u);
            sSlow[n].list = (unsigned)(listNs / 1000u);
            sSlow[n].held = (unsigned)(heldNs / 1000u);
            sSlow[n].slept = (unsigned)(sleptNs / 1000u);
            sSlow[n].reads = sGameReads;
            sSlow[n].kb = sGameReadBytes / 1024;
            sSlow[n].readUs = sGameReadUs;
            snprintf(sSlow[n].file, sizeof(sSlow[n].file), "%s", sGameReadUs != 0 ? sGameReadFile : "-");
            for (i = 0; i < PARTS; i++) {
                sSlow[n].part[i] = (unsigned)sListWas[i];
            }
            sSlow[n].waits = sWaitedWas;
            __atomic_store_n(&sSlowCount, c + 1, __ATOMIC_RELEASE);
        }
    }
    sGameReads = sGameReadBytes = sGameReadUs = 0;
    if (all > sWorstFrameNs) {
        sWorstFrameNs = all < 4000000000ull ? (unsigned)all : 4000000000u;
    }
}

void Port_DiagList(int skipped) {
    static struct VideoWaits before;
    int i;

    ListPart(PART_NONE);
    if (sOn && gListPart[PART_TEXTURE] != 0) {
        unsigned ticks = (unsigned)gListPart[PART_TEXTURE], worst = __atomic_load_n(&sTextureWorst, __ATOMIC_RELAXED);

        while (ticks > worst && !__atomic_compare_exchange_n(&sTextureWorst, &worst, ticks, 1, __ATOMIC_RELAXED, __ATOMIC_RELAXED)) {}
    }
    sSkippedWas = skipped;
    sWaitedWas.draw = gVideoWaits.draw - before.draw;
    sWaitedWas.show = gVideoWaits.show - before.show;
    sWaitedWas.chip = gVideoWaits.chip - before.chip;
    sWaitedWas.idle = gVideoWaits.idle - before.idle;
    before = gVideoWaits;
    for (i = 0; i < PARTS; i++) {
        sListWas[i] = gListPart[i];
        sPart[skipped != 0][i] += gListPart[i];
        gListPart[i] = 0;
    }
    sLists[skipped != 0]++;
}

/* test_usb_ms=N (testing): from the first menu on, a read or an opening takes N ms and what 15 MB/s take at least, one at
   a time, as on a slow USB drive. */
static void usb_wait(uint64_t since, uint64_t bytes) {
    static uint64_t until; /* the drive is busy until then */
    static int ms = -1;
    uint64_t was, end, now;

    if (ms < 0) {
        ms = Port_Setting("test_usb_ms", 0);
    }
    if (ms == 0 || sScenes == 0) {
        return;
    }
    was = __atomic_load_n(&until, __ATOMIC_RELAXED);
    do {
        end = (was > since ? was : since) + (uint64_t)ms * 1000u + bytes / 15u;
    } while (!__atomic_compare_exchange_n(&until, &was, end, 0, __ATOMIC_RELAXED, __ATOMIC_RELAXED));
    now = sysGetSystemTime();
    if (end > now) {
        sysUsleep(end - now);
    }
}

/* A read, or an opening (no bytes), that began at `since`; game: it kept the game's thread waiting. */
void Port_DiagRead(uint64_t bytes, uint64_t since, int game) {
    uint64_t us;

    usb_wait(since, bytes);
    us = sysGetSystemTime() - since;
    __sync_fetch_and_add(&sReads, 1); /* (the game's thread and the loader) */
    __sync_fetch_and_add(&sReadBytes, bytes);
    __sync_fetch_and_add(&sReadUs, us);
    if (us > sWorstReadUs) {
        sWorstReadUs = (unsigned)us;
    }
    if (game) {
        sGameReads++;
        sGameReadBytes += (unsigned)bytes;
        sGameReadUs += (unsigned)us;
        memcpy(sGameReadFile, sOpened, sizeof(sGameReadFile));
    }
}

/* The game's thread has waited since then for a file that the loader reads. */
void Port_DiagWait(uint64_t since) {
    __atomic_fetch_add(&sLoadNaps, 1, __ATOMIC_RELAXED);
    sGameReadUs += (unsigned)(sysGetSystemTime() - since);
    snprintf(sGameReadFile, sizeof(sGameReadFile), "%s", gPortLastFile);
}

/* Everything the C library opens and reads goes through here (ps3link.py wraps it); only the game's thread uses it. */
extern _ssize_t __real___librt_read_r(struct _reent *reent, int fd, void *buffer, size_t size);
_ssize_t __wrap___librt_read_r(struct _reent *reent, int fd, void *buffer, size_t size) {
    uint64_t t = sysGetSystemTime();
    int game = sOn && !Port_OnDrawThread();
    _ssize_t got;

    if (game) {
        __atomic_store_n(&sGameIo, "leer", __ATOMIC_RELAXED);
    }
    got = __real___librt_read_r(reent, fd, buffer, size);
    Port_DiagRead(got > 0 ? (uint64_t)got : 0, t, 1);
    if (game) {
        __atomic_store_n(&sGameIo, NULL, __ATOMIC_RELAXED);
    }
    return got;
}

extern int __real___librt_open_r(struct _reent *reent, const char *path, int flags, int mode);
int __wrap___librt_open_r(struct _reent *reent, const char *path, int flags, int mode) {
    uint64_t t = sysGetSystemTime();
    size_t n = strlen(path);
    int game = sOn && !Port_OnDrawThread();
    int fd;

    if (game) {
        __atomic_store_n(&sGameIo, "abrir", __ATOMIC_RELAXED);
    }
    fd = __real___librt_open_r(reent, path, flags, mode);
    snprintf(sOpened, sizeof(sOpened), "%s", n < sizeof(sOpened) ? path : path + n + 1 - sizeof(sOpened));
    Port_DiagRead(0, t, 1);
    if (game) {
        __atomic_store_n(&sGameIo, NULL, __ATOMIC_RELAXED);
    }
    return fd;
}
