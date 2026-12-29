/* Compare settings on the same paused battle. The game thread changes the requested settings only after the
   draw thread has retired its list. The draw thread reads the reports one list behind the game. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/systime.h>
#include "ps3diag.h"
#include "ps3draw.h"
#include "ps3measure.h"
#include "ps3panel.h"
#include "ps3parts.h"
#include "ps3video.h"

extern int Port_Setting(const char *name, int def);
extern int gRsx3dHeight, gRsx3dWidth;
extern uint32_t gRsx3dSize[2];

enum { REFERENCE, SIZE, OPTION, EFFECT, DIAGNOSTIC };
static const struct {
    const char *name;
    int kind, arg, width, height;
} kCase[] = {
    {"Referencia inicial", REFERENCE, 0, 0, 0},
    {"1280x720 30", SIZE, 0, 1280, 720},
    {"1280x720 60", SIZE, 1, 1280, 720},
    {"960x720 30", SIZE, 0, 960, 720},
    {"960x720 60", SIZE, 1, 960, 720},
    {"576 lineas 30", SIZE, 0, 1024, 576},
    {"576 lineas 60", SIZE, 1, 1024, 576},
    {"448 lineas 30", SIZE, 0, 512, 448},
    {"448 lineas 60", SIZE, 1, 512, 448},
    {"rsx_tile=0", OPTION, RSX_TILE, 0, 0},
    {"rsx_swizzle=0", OPTION, RSX_SWIZZLE, 0, 0},
    {"rsx_clear=0", OPTION, RSX_CLEAR, 0, 0},
    {"rsx_short=0", OPTION, RSX_SHORT, 0, 0},
    {"rsx_halves=0", OPTION, RSX_HALVES, 0, 0},
    {"Referencia a mitad", REFERENCE, 0, 0, 0},
    {"rsx_low=0", OPTION, RSX_LOW, 0, 0},
    {"rsx_edge_glow=0", OPTION, RSX_EDGE_GLOW, 0, 0},
    {"rsx_share_fx=0", OPTION, RSX_SHARE_FX, 0, 0},
    {"rsx_fast_smooth=0", OPTION, RSX_FAST_SMOOTH, 0, 0},
    {"rsx_fast_edge=0", OPTION, RSX_FAST_EDGE, 0, 0},
    {"rsx_share_low=0", OPTION, RSX_SHARE_LOW, 0, 0},
    {"rsx_low_more=0", OPTION, RSX_LOW_MORE, 0, 0},
    {"rsx_one_scale=0", OPTION, RSX_ONE_SCALE, 0, 0},
    {"rsx_skip_z=0", OPTION, RSX_SKIP_Z, 0, 0},
    {"smooth_edges=0", OPTION, RSX_SMOOTH, 0, 0},
    {"fx_off=1 Contorno", EFFECT, 1, 0, 0},
    {"fx_off=2 Tinte tras objetos", EFFECT, 2, 0, 0},
    {"fx_off=4 Tinte de distancia", EFFECT, 4, 0, 0},
    {"fx_off=8 Resplandor", EFFECT, 8, 0, 0},
    {"fx_off=16 Desenfoque lejano", EFFECT, 16, 0, 0},
    {"fx_off=32 Desenfoque al moverse", EFFECT, 32, 0, 0},
    {"fx_off=64 Sin neblina", EFFECT, 64, 0, 0},
    {"fx_off=128 Mitad de la neblina", EFFECT, 128, 0, 0},
    {"Sin textura", DIAGNOSTIC, RSX_NO_TEXTURE, 0, 0},
    {"Sin mezcla", DIAGNOSTIC, RSX_NO_BLEND, 0, 0},
    {"Un pixel", DIAGNOSTIC, RSX_ONE_PIXEL, 0, 0},
    {"Referencia final", REFERENCE, 0, 0, 0},
};
enum { CASES = sizeof(kCase) / sizeof(kCase[0]), WARM = 7, SAMPLES = 30 };
enum { NOT_RESERVED = -1, NOT_MEASURED = -2 }; /* in place of the width */
enum { IN_PROGRESS, COMPLETE, CANCELLED, FAILED };

int gPs3Measure, gPs3MeasureReady, gPs3MeasureTest;
static struct {
    int width, height, options, fps60, fx;
} sSaved;
static int sRealWidth, sRealHeight, sOptions, sCase, sFrame, sOutcome, sCancelled, sLog, sTest, sCaptured;
static const char *sFailure;
static uint64_t sSince, sResultUntil;
static struct MeasureChip sBefore;
static struct Result {
    uint64_t ns[SECS], pixels, pairNs;
    uint32_t frames, pairs, draws;
    int width, height;
} sResult[CASES];

void Measure_Init(void) {
    gPs3MeasureTest = Port_Setting("test_measure", 0);
}

int Measure_TestDue(unsigned tick, int split) {
    return tick == (unsigned)gPs3MeasureTest && !Port_Setting("test_human", 0) &&
           (Port_Setting("test_bench", 0) ? split : Port_Setting("test_roster", 0) || Port_Setting("test_ko", 0));
}

int Measure_Begin(int test) {
    int i;

    if (!gPs3MeasureReady || gPs3Measure || __atomic_load_n(&sLog, __ATOMIC_ACQUIRE) ||
        Port_Setting("fps_unlock", 0) || Port_Setting("test_scene_ab", 0) || Port_Setting("test_size_turn", 0) ||
        Port_Setting("test_rsx_ab", 0) || !Port_DiagMeasureStart()) {
        return 0;
    }
    Port_DrawWait();
    sSaved.width = gRsx3dWidth;
    sSaved.height = gRsx3dHeight;
    sSaved.options = gRsxOptions;
    sSaved.fps60 = gPanelFps60;
    sSaved.fx = gPanelFxOff;
    sRealWidth = (int)gRsx3dSize[0];
    sRealHeight = (int)gRsx3dSize[1];
    sOptions = 0;
    for (i = 0; i < CASES; i++) {
        if (kCase[i].kind == OPTION) {
            sOptions |= kCase[i].arg;
        }
    }
    sOptions &= ~gRsxUnavailable;
    memset(sResult, 0, sizeof(sResult));
    sFrame = sCase = sCancelled = sCaptured = 0;
    sTest = test;
    sOutcome = IN_PROGRESS;
    sFailure = NULL;
    sResultUntil = 0;
    sSince = sysGetSystemTime();
    gRsx3dWidth = sRealWidth;
    gRsx3dHeight = sRealHeight;
    gPs3Measure = MEASURE_BEFORE;
    return 1;
}

static void apply_case(void) {
    int kind, arg;

    while (kCase[sCase].kind == OPTION && (gRsxUnavailable & kCase[sCase].arg)) {
        sResult[sCase++].width = NOT_RESERVED;
    }
    kind = kCase[sCase].kind;
    arg = kCase[sCase].arg;
    gRsx3dWidth = kind == SIZE ? kCase[sCase].width : sRealWidth;
    gRsx3dHeight = kind == SIZE ? kCase[sCase].height : sRealHeight;
    gPanelFps60 = kind == SIZE ? arg : sSaved.fps60;
    gPanelFxOff = kind == SIZE ? sSaved.fx : kind == EFFECT ? arg : 0;
    gRsxOptions = kind == SIZE ? sSaved.options : sOptions;
    if (kind == OPTION) {
        gRsxOptions &= ~arg;
    } else if (kind == DIAGNOSTIC) {
        gRsxOptions |= arg;
    }
    sFrame = 0;
    sSince = sysGetSystemTime();
}

static void finish(void) {
    gRsx3dHeight = sSaved.height;
    gRsx3dWidth = sSaved.width;
    gRsxOptions = sSaved.options;
    gPanelFps60 = sSaved.fps60;
    gPanelFxOff = sSaved.fx;
    gPs3Measure = 0;
    sResultUntil = sysGetSystemTime() + 12000000u;
    __atomic_store_n(&sLog, 1, __ATOMIC_RELEASE);
}

static void restore(int outcome, const char *why) {
    gRsx3dWidth = sRealWidth;
    gRsx3dHeight = sRealHeight;
    gRsxOptions = sSaved.options;
    gPanelFps60 = sSaved.fps60;
    gPanelFxOff = sSaved.fx;
    sOutcome = outcome;
    sFailure = why;
    sFrame = sCaptured = 0;
    sSince = sysGetSystemTime();
    gPs3Measure = MEASURE_AFTER;
}

void Measure_Cancel(void) {
    sCancelled = 1;
}

void Measure_Leave(void) {
    gPs3MeasureReady = 0;
    if (gPs3Measure) {
        Port_DrawWait();
        restore(FAILED, "salio de la pelea");
        finish();
    }
}

static void next_case(void) {
    if (++sCase == CASES) {
        restore(COMPLETE, NULL);
    } else {
        apply_case();
    }
}

/* Only the first reference is needed for the rest to mean something. */
static void no_result(const char *why) {
    if (sCase == 0) {
        restore(FAILED, why);
    } else {
        sResult[sCase].width = NOT_MEASURED;
        next_case();
    }
}

void Measure_Step(int paused, int test) {
    const struct MeasureChip *now = &gMeasureChip;
    struct Result *out;
    int i, rate, width, height;

    Port_DrawWait();
    if (!paused && !test) {
        Measure_Leave();
        return;
    }
    if (sCancelled && gPs3Measure != MEASURE_AFTER) {
        restore(CANCELLED, "circulo");
    }
    sFrame++;
    if (gPs3Measure == MEASURE_BEFORE) {
        if (sFrame >= WARM && (!sTest || sCaptured > 0)) {
            gPs3Measure = MEASURE_CASES;
            apply_case();
        } else if (sTest && (sCaptured < 0 || sysGetSystemTime() - sSince > 15000000u)) {
            restore(FAILED, "no se pudo capturar la escena inicial");
        }
        return;
    }
    if (gPs3Measure == MEASURE_AFTER) {
        if (sFrame >= WARM && (!sTest || sCaptured > 0)) {
            finish();
        } else if (sTest && (sCaptured < 0 || sysGetSystemTime() - sSince > 15000000u)) {
            sOutcome = FAILED;
            sFailure = "no se pudo capturar la escena restaurada";
            finish();
        }
        return;
    }
    if (sysGetSystemTime() - sSince > (sCase == 0 ? 15000000u : 6000000u)) {
        no_result("faltaron informes completos del chip");
        return;
    }
    if (sFrame < WARM) {
        return;
    }

    rate = kCase[sCase].kind == SIZE ? kCase[sCase].arg : sSaved.fps60;
    width = kCase[sCase].kind == SIZE ? kCase[sCase].width : sRealWidth;
    height = kCase[sCase].kind == SIZE ? kCase[sCase].height : sRealHeight;
    if (gPanelFps60 != rate || (int)gRsx3dSize[0] != width || (int)gRsx3dSize[1] != height || (gRsxRefused & gRsxOptions) != 0) {
        no_result("el chip rechazo el ajuste o el tamano");
        return;
    }
    if (sFrame == WARM) {
        sBefore = *now;
        return;
    }
    if (now->drawn - sBefore.drawn < SAMPLES) {
        return;
    }
    if (rate && now->pairs - sBefore.pairs != now->drawn - sBefore.drawn) {
        /* The list may still be settling. Never mix a step drawn alone into a measured pair. */
        sBefore = *now;
        return;
    }
    out = &sResult[sCase];
    out->width = width;
    out->height = height;
    out->frames = now->drawn - sBefore.drawn;
    out->pairs = now->pairs - sBefore.pairs;
    out->draws = now->draws - sBefore.draws;
    out->pixels = now->pixels - sBefore.pixels;
    out->pairNs = now->pairNs - sBefore.pairNs;
    for (i = 0; i < SECS; i++) {
        out->ns[i] = now->ns[i] - sBefore.ns[i];
    }
    next_case();
}

void Measure_Capture(uint32_t offset, uint32_t pitch, uint32_t width, uint32_t height) {
    if (sTest && gPs3Measure != MEASURE_CASES && !sCaptured && sFrame >= WARM - 1) {
        const char *tag = gPs3Measure == MEASURE_BEFORE ? "_medidor_antes" : "_medidor_despues";

        sCaptured = Port_Ps3VideoTestDumpTag(tag, offset, pitch, width, height) ? 1 : -1;
    }
}

static unsigned image_us(const struct Result *r) {
    uint64_t ns = 0;
    int i;

    for (i = 0; i < SEC_BETWEEN; i++) {
        ns += r->ns[i];
    }
    return r->frames ? (unsigned)(ns / r->frames / 1000u) : 0;
}

static unsigned pair_us(const struct Result *r) {
    return r->pairs ? (unsigned)(r->pairNs / r->pairs / 1000u) : 0;
}

int Measure_Text(int line, char *text, unsigned size) {
    int i;

    if (sTest && gPs3Measure) {
        return 0;
    }
    if (gPs3Measure) {
        if (line != 0) {
            return 0;
        }
        snprintf(text, size, Panel_Say("Midiendo %d de %d   ○: cancelar"), gPs3Measure == MEASURE_AFTER ? CASES : sCase + 1, CASES);
        return 1;
    }
    if (!sResultUntil || sysGetSystemTime() >= sResultUntil || sTest) {
        return 0;
    }
    if (line == 0) {
        snprintf(text, size, "%s", sOutcome == COMPLETE ? "Medidor   Par en 33,3 ms" :
                 sOutcome == CANCELLED ? "Medición cancelada" : "Medición fallida. Revisa el registro.");
        return 1;
    }
    if (sOutcome != COMPLETE) {
        return 0;
    }
    for (i = 0; i < CASES; i++) {
        if (kCase[i].kind == SIZE && kCase[i].arg && --line == 0) {
            unsigned us = pair_us(&sResult[i]);
            if (us == 0) {
                snprintf(text, size, Panel_Say("%d x %d   sin medida"), kCase[i].width, kCase[i].height);
                return 1;
            }
            snprintf(text, size, "%d x %d   %u.%u ms   %s", sResult[i].width, sResult[i].height, us / 1000, us / 100 % 10,
                     Panel_Say(us <= 33333 ? "cabe" : "no cabe"));
            return 1;
        }
    }
    return 0;
}

static void log_line(const char *text) {
    Port_DiagMeasureLine(text);
    if (sTest) {
        fprintf(stderr, "%s\n", text);
    }
}

static void delta_text(char *text, unsigned size, int value, unsigned divisor, unsigned digits) {
    unsigned magnitude = (unsigned)(value < 0 ? -value : value);

    snprintf(text, size, "%c%u.%0*u", value < 0 ? '-' : '+', magnitude / divisor, (int)digits, magnitude % divisor);
}

int Measure_Log(void) {
    unsigned order[CASES], n = 0, ref, pairRef;
    int i, ready = 1;
    char text[1024];

    if (!__atomic_compare_exchange_n(&sLog, &ready, 2, 0, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED)) {
        return 0;
    }
    ref = image_us(&sResult[0]);
    pairRef = pair_us(&sResult[0]);
    snprintf(text, sizeof(text), "MEDIDOR: %d casos; escena inicial %dx%d; cada caso %d medidas; referencia con las opciones disponibles activas",
             CASES, sRealWidth, sRealHeight, SAMPLES);
    log_line(text);
    for (i = 0; i < CASES && sResult[i].width != 0; i++) {
        const struct Result *r = &sResult[i];
        unsigned one = image_us(r), pair = pair_us(r), j, at;
        char pairText[64], delta[16];

        if (r->width < 0) {
            snprintf(text, sizeof(text), "  caso %02d %s: omitido, %s", i + 1, kCase[i].name,
                     r->width == NOT_RESERVED ? "sin recursos reservados al arrancar" : "el chip no dio medidas o no tomo el ajuste");
            log_line(text);
            continue;
        }
        if (pairRef && pair) {
            delta_text(delta, sizeof(delta), (int)pair - (int)pairRef, 1000, 3);
            snprintf(pairText, sizeof(pairText), "%u.%03u ms par (%s ms)", pair / 1000, pair % 1000, delta);
        } else if (pair) {
            snprintf(pairText, sizeof(pairText), "%u.%03u ms par", pair / 1000, pair % 1000);
        } else {
            snprintf(pairText, sizeof(pairText), "- ms par");
        }
        delta_text(delta, sizeof(delta), (int)one - (int)ref, 1000, 3);
        at = (unsigned)snprintf(text, sizeof(text), "  caso %02d %s [%dx%d, n=%u]: %u.%03u ms imagen (%s ms), %s; %llu px/paso, %u dib/imagen;",
            i + 1, kCase[i].name, r->width, r->height, r->frames, one / 1000, one % 1000, delta, pairText,
            (unsigned long long)(r->pixels / r->frames), r->draws / r->frames);
        for (j = 0; j < SECS && at < sizeof(text); j++) {
            unsigned us = (unsigned)(r->ns[j] / r->frames / 1000u);
            at += (unsigned)snprintf(text + at, sizeof(text) - at, " %s %u.%03u", gRsxSectionName[j], us / 1000, us % 1000);
        }
        log_line(text);
        if (kCase[i].kind == REFERENCE && i != 0) {
            int change = ((int)one - (int)ref) * 100;
            int pairChange = ((int)pair - (int)pairRef) * 100;
            int drift = change > (int)ref * 3 || change < -(int)ref * 3 ||
                        pairChange > (int)pairRef * 3 || pairChange < -(int)pairRef * 3;
            char pairDelta[16] = "-";

            delta_text(delta, sizeof(delta), ref ? change * 10 / (int)ref : 0, 10, 1);
            if (pairRef) {
                delta_text(pairDelta, sizeof(pairDelta), pairChange * 10 / (int)pairRef, 10, 1);
            }
            snprintf(text, sizeof(text), "  deriva %s: imagen %s%%, par %s%%%s", kCase[i].name, delta, pairDelta,
                drift ? " (supera 3%)" : "");
            log_line(text);
        }
        if (kCase[i].kind != REFERENCE) {
            j = n++;
            while (j > 0 && one < image_us(&sResult[order[j - 1]])) {
                order[j] = order[j - 1];
                j--;
            }
            order[j] = (unsigned)i;
        }
    }
    log_line("RESUMEN DEL MEDIDOR (ahorro por imagen principal)");
    for (i = 0; i < (int)n; i++) {
        unsigned id = order[i], pair = pair_us(&sResult[id]);
        char delta[16];

        delta_text(delta, sizeof(delta), (int)ref - (int)image_us(&sResult[id]), 1000, 3);
        snprintf(text, sizeof(text), "  %s ms  %s%s", delta, kCase[id].name,
                 pair ? (pair <= 33333 ? " (par cabe en 33,3 ms)" : " (par supera 33,3 ms)") : "");
        log_line(text);
    }
    snprintf(text, sizeof(text), "MEDIDOR %s%s%s; restaurado width=%d height=%d fps60=%d rsx=%x fx_off=%d",
             sOutcome == COMPLETE ? "TERMINADO" : sOutcome == CANCELLED ? "CANCELADO" : "FALLIDO",
             sFailure ? ": " : "", sFailure ? sFailure : "", sSaved.width, sSaved.height, sSaved.fps60, sSaved.options, sSaved.fx);
    log_line(text);
    __atomic_store_n(&sLog, 0, __ATOMIC_RELEASE);
    return 1;
}
