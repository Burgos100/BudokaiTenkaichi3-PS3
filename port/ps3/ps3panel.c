/*
 * The panel of settings over the game, as the PC version's window (port/src/gs/ui.cpp): L3 and R3 together open it and
 * close it, L1 and R1 go to the other tab, up and down choose, X or left and right change. It takes the pads while it is open; the game goes on (a fight can be paused before). What is changed is seen at
 * once (except a new HDMI mode), is saved when it closes, and starts a stretch of its own in the console's log.
 * Compiled with hard floats, as gs_rsx3d.c, which draws it.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/systime.h>
#include "ps3diag.h"
#include "ps3measure.h"
#include "ps3panel.h"
#include "ps3panel_font.h"
#include "ps3parts.h"
#include "ps3update.h"

extern int Port_Setting(const char *name, int def);
extern void Port_SettingSave(const char *name, int value);
extern void Port_SettingsWrite(void);
extern void Port_Ps3VideoTimes(uint64_t *waitNs, uint64_t *rsxNs, uint32_t *pictures);
extern int gRsx3dHeight, gRsx3dWidth; /* gs_rsx3d.c */
extern uint32_t gRsx3dSize[2];

enum { TAB_VIDEO, TAB_FX, TAB_VIEW, TAB_SOUND, TAB_GAME, TAB_PADS, TABS };
enum { ROW_FPS60, ROW_TALL, ROW_SMOOTH, ROW_METER, ROW_MEASURE, ROWS_VIDEO, ROWS_FX = 8, ROWS_MOST };
enum { ROW_HUD, ROW_MENUS, ROWS_VIEW = 5 };
enum { ROWS_SOUND = 5, ROW_UNLOCK = 7, ROW_UPDATE, ROWS_GAME, ROWS_PADS = 8 };
static const char *const kTab[TABS] = {"Vídeo", "Efectos", "Imagen", "Sonido", "Juego", "Mandos"};
static const int kRows[TABS] = {ROWS_VIDEO, ROWS_FX, ROWS_VIEW, ROWS_SOUND, ROWS_GAME, ROWS_PADS};
/* setting: the row is only that number of bt3_settings.txt, `def` when it is not there: on or off, or from `least` to `most` in
   steps of `step`, in percent (less than nothing: the console's own; `quarters`: in quarters of a point) */
static const struct { const char *name, *tip, *setting; int def, least, most, step, quarters; } kRow[TABS][ROWS_MOST] = {
    {{"Movimiento suave", "Una imagen más entre cada dos. La pelea no cambia."},
     {"Resolución de la escena", "Ancho automático: baja de 1280 a 960 solo si hace falta."},
     {"Suavizar los bordes", "Quita los dientes de sierra de luchadores y escenario."},
     {"Mostrar las imágenes por segundo", "Abajo a la izquierda, también mientras juegas."},
     {"Medir esta escena (1 minuto)", "Compara los ajustes sobre la pelea en pausa."}},
    /* the bits of fx_off, from 1 on */
    {{"Contorno", "La línea negra alrededor de los luchadores."},
     {"Tinte a través de objetos", "El color de un luchador detrás del escenario."},
     {"Tinte de la distancia", "La bruma que tiñe lo que está lejos."},
     {"Resplandor", "El brillo alrededor de lo muy claro y el del cielo."},
     {"Desenfoque lejano", "El escenario del fondo, menos nítido."},
     {"Desenfoque al moverse", "El del escenario cuando la vista gira o avanza rápido."},
     {"Neblina", "El polvo o la niebla que flota en algunos escenarios."},
     {"Clima completo", "Apagado, la mitad de lo que cae o flota en el escenario."}},
    {{"Barras de pelea", "Ubicación y largo de las barras en pantalla ancha."},
     {"Menús", "Forma de los menús. La vista de pelea sigue igual."},
     {"Brillo de luchadores", "Fuerza del resplandor de luchadores y poderes.", "glow", 100, 0, 200, 10},
     {"Brillo del cielo", "Fuerza del destello del sol y del cielo.", "glare", 100, 0, 200, 10},
     {"Textos en español", "Los del disco europeo. Cambia al abrir el juego de nuevo.", "spanish", 1}},
    {{"Música", "Se suma al volumen de las opciones del juego.", "music", 100, 0, 200, 10},
     {"Efectos", "Golpes, poderes y sonidos de los menús.", "effects", 100, 0, 200, 10},
     {"Voces", "Gritos y frases de los luchadores, y el relato.", "voices", 100, 0, 200, 10},
     {"Escenario", "Viento, agua y otros sonidos del lugar.", "stage_sounds", 100, 0, 200, 10},
     {"La música sigue la velocidad", "Si cambias la velocidad del juego, la música también.", "music_follows_speed"}},
    {{"Arreglo de la contra Z", "Conserva una contra válida. Desde la próxima pelea.", "tech_zcounter2"},
     {"Arreglo del bombardeo", "Evita cortar el bombardeo. Desde la próxima pelea.", "tech_bombardment"},
     {"Velocidad del juego", "100 % es la original. En competencia se usa 114 %.", "game_speed", 100, 50, 200, 2},
     {"Guardado rápido", "Guarda sin las esperas de la consola original.", "save_quick", 1},
     {"Saltar los logos", "Desde el próximo inicio.", "skip_logos"},
     {"Saltar el vídeo de entrada", "Desde el próximo inicio.", "skip_intro"},
     {"Saltar el aviso de copyright", "Desde el próximo inicio.", "skip_copyright"},
     {"Desbloquear todo", "Luchadores, escenarios, música, objetos y dinero."},
     {"Buscar actualización", ""}},
    {{"Cuadrado en los choques", "Cada pulsación cuenta como una dirección.", "clash_square"},
     {"Valor de cada pulsación", "Cuánto suma Cuadrado en un choque.", "clash_square_x", 9, 4, 9, 1, 1},
     {"Vibración, jugador 1", "Fuerza de la vibración. En 0 % no vibra.", "vibration_p1_strength", 100, 0, 100, 10},
     {"Vibración, jugador 2", "Fuerza de la vibración. En 0 % no vibra.", "vibration_p2_strength", 100, 0, 100, 10},
     {"Zona muerta izquierda, J1", "Súbela si el personaje se mueve solo.", "deadzone_p1_ls", -5, -5, 90, 5},
     {"Zona muerta derecha, J1", "Súbela si la palanca derecha se mueve sola.", "deadzone_p1_rs", -5, -5, 90, 5},
     {"Zona muerta izquierda, J2", "Súbela si el personaje se mueve solo.", "deadzone_p2_ls", -5, -5, 90, 5},
     {"Zona muerta derecha, J2", "Súbela si la palanca derecha se mueve sola.", "deadzone_p2_rs", -5, -5, 90, 5}}};
static const char *const kHudName[] = {"En los bordes", "Bordes, barras largas", "Al centro, como en 4:3"};
static const char *const kMenuName[] = {"Estirados", "4:3", "Anchos"};
enum { HUD_LAYOUTS = sizeof(kHudName) / sizeof(kHudName[0]) };
enum { MENU_LAYOUTS = sizeof(kMenuName) / sizeof(kMenuName[0]) };
enum { TALL_448, TALL_576, TALL_960, TALL_WIDE, TALL_1280, TALL_1920, TALL_AUTO, TALL_COUNT };
static const int kTall[TALL_COUNT] = {448, 576, 720, 720, 720, 1080, 0};
static const char *const kTallName[TALL_COUNT] = {"448 líneas (la consola)", "576 líneas", "960 x 720", "720, ancho automático", "1280 x 720", "1920 x 1080", "Automática (448 a 720)"};

int gPanelFps60, gPanelFxOff, gPanelPhoto;
static int sMeter, sOpen, sTab, sRow;
static int sHudLayout, sMenuLayout = 2;
static int sUnlock; /* 1 the next press does it, 2 done */
extern int gPortMusicPercent, gPortSePercent, gPortVoicePercent, gPortStagePercent, gPortMusicFollows; /* snd_adx.c */
extern void Port_AudioRefresh(void);
extern void Port_GameSpeedSet(int percent); /* plat_stub.c */
extern int Port_UnlockAll(void);            /* ps3compat.c */
extern void Port_ClashSquareSet(int on), Port_ClashSquareXSet(int quarters); /* pad_rules.h */
int gPanelGlow[2] = {100, 100};             /* of the fighters and of the sky, in percent: gs_rsx3d.c */
static int sShownRow = -1; /* selection handed to the draw thread, or -1 when closed */
static const char *sMeasureWarning;
enum { SCENE_REST = 30 }; /* pictures of the game: a second in a fight */
static int sSceneRequest = -1;
static const char *sSceneWarning;
static int sHeld[2]; /* what closed it is not for the game until it is let go */
static unsigned sFps, sRsxTenths;

/* gfxm_a.c, eft_c.c and gs_rsx3d.c ask */
int Port_FxOff(int bit) { return (gPanelFxOff & bit) != 0; }
int Port_HudLayout(void) { return __atomic_load_n(&sHudLayout, __ATOMIC_RELAXED); }
int Panel_MenuLayout(void) { return __atomic_load_n(&sMenuLayout, __ATOMIC_RELAXED); }

static int value(int tab, int row) {
    int v;

    if (tab == TAB_SOUND && (row == 2 || row == 3)) { /* as on the PC: the effects' until they have their own */
        return Port_Setting(kRow[tab][row].setting, Port_Setting("effects", 100));
    }
    v = Port_Setting(kRow[tab][row].setting, kRow[tab][row].def);
    return v < 0 || v < kRow[tab][row].least ? kRow[tab][row].least : v;
}

/* What does not read its setting every time it is asked. */
static void apply(void) {
    gPortMusicPercent = value(TAB_SOUND, 0);
    gPortSePercent = value(TAB_SOUND, 1);
    gPortVoicePercent = value(TAB_SOUND, 2);
    gPortStagePercent = value(TAB_SOUND, 3);
    gPortMusicFollows = value(TAB_SOUND, 4) != 0;
    Port_AudioRefresh();
    gPanelGlow[0] = value(TAB_VIEW, 2);
    gPanelGlow[1] = value(TAB_VIEW, 3);
}

void Panel_Init(void) {
    int hud = Port_Setting("hud_layout", 0);

    sSceneRequest = -1;
    sSceneWarning = NULL;
    if (Port_Setting("scene_height", 448) == 1080) {
        sRow = ROW_TALL;
    }
    gPanelFps60 = Port_Setting("fps60", 0) != 0;
    gPanelFxOff = Port_Setting("fx_off", 0) & 255;
    __atomic_store_n(&sHudLayout, hud >= 0 && hud < HUD_LAYOUTS ? hud : 0, __ATOMIC_RELAXED);
    __atomic_store_n(&sMenuLayout, Port_Setting("menus_43", 0) ? 1 : Port_Setting("menus_wide", 1) ? 2 : 0, __ATOMIC_RELAXED);
    sMeter = Port_Setting("meter", 0) != 0;
    apply();
    Measure_Init();
}

static int tall(void) {
    int pending = __atomic_load_n(&sSceneRequest, __ATOMIC_ACQUIRE);
    int height = __atomic_load_n(&gRsx3dHeight, __ATOMIC_RELAXED);
    int width = __atomic_load_n(&gRsx3dWidth, __ATOMIC_RELAXED);

    if (pending >= 0) {
        return pending;
    }
    if (height == 1080) {
        return TALL_1920;
    }
    if (height == 0) {
        return TALL_AUTO;
    }
    if (height <= 576) {
        return height <= 448 ? TALL_448 : TALL_576;
    }
    return width == 960 ? TALL_960 : width == 0 ? TALL_WIDE : TALL_1280;
}

static int row_on(int tab, int row) {
    if (kRow[tab][row].setting) {
        return value(tab, row) != 0;
    }
    return tab == TAB_FX ? !(gPanelFxOff >> row & 1) : row == ROW_FPS60 ? gPanelFps60 : row == ROW_SMOOTH ? (gRsxOptions & RSX_SMOOTH) != 0 : sMeter;
}

static int tall_width(int size) {
    return size == TALL_960 ? 960 : size == TALL_WIDE ? 0 : size == TALL_1920 ? 1920 : 1280;
}

int Panel_ApplyScene(void) {
    static int seen = -1, rest;
    int next = __atomic_load_n(&sSceneRequest, __ATOMIC_ACQUIRE);

    if (next < 0) {
        return 0;
    }
    if ((next == TALL_1920) != (gRsx3dHeight == 1080)) { /* the television changes its mode: not while the row is passing by */
        if (next != seen) {
            seen = next;
            rest = SCENE_REST;
        }
        if (--rest > 0) {
            return 0;
        }
    }
    seen = -1;
    if (!__atomic_compare_exchange_n(&sSceneRequest, &next, -1, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) {
        return 0; /* turned again just now */
    }
    __atomic_store_n(&gRsx3dWidth, tall_width(next), __ATOMIC_RELAXED);
    __atomic_store_n(&gRsx3dHeight, kTall[next], __ATOMIC_RELAXED);
    __atomic_store_n(&sSceneWarning, NULL, __ATOMIC_RELAXED);
    return 1;
}

void Panel_SceneFailed(int full, int room) {
    const char *warning = !full ? "La salida 720p fue rechazada." :
                          room ? "No se pudo activar 1080p. Escena a 720 líneas." :
                                 "Falta memoria para la escena 1080p. Escena a 720 líneas.";

    __atomic_store_n(&sSceneWarning, warning, __ATOMIC_RELAXED);
}

static void set(const char *name, int value) {
    Port_SettingSave(name, value);
    Port_DiagPanel(name, value);
}

static void row_turn(int row, int step) {
    const char *setting = kRow[sTab][row].setting;

    if (setting) {
        int v = value(sTab, row), least = kRow[sTab][row].least, most = kRow[sTab][row].most;

        v = most == 0 ? !v : v + step * kRow[sTab][row].step;
        v = most != 0 && v > most ? most : v < least ? least : v;
        if (most != 0 && kRow[sTab][row].quarters && v == 5) { /* gs_input.c has none between 1 and 1.5 */
            v += step;
        }
        set(setting, v);
        if (sTab == TAB_GAME && kRow[sTab][row].most) {
            Port_GameSpeedSet(v);
        } else if (sTab == TAB_PADS && row < 2) {
            row ? Port_ClashSquareXSet(v) : Port_ClashSquareSet(v);
        }
        apply();
        return;
    }
    if (sTab == TAB_GAME && row == ROW_UPDATE) {
        Update_Press();
        return;
    }
    if (sTab == TAB_GAME) { /* ROW_UNLOCK */
        __atomic_store_n(&sUnlock, sUnlock != 1 ? 1 : Port_UnlockAll() ? 2 : 0, __ATOMIC_RELAXED);
        Port_DiagPanel("unlock_all", sUnlock);
        return;
    }
    if (sTab == TAB_FX) {
        set("fx_off", gPanelFxOff ^= 1 << row);
        return;
    }
    if (sTab == TAB_VIEW) {
        if (row == ROW_HUD) {
            int next = (Port_HudLayout() + step + HUD_LAYOUTS) % HUD_LAYOUTS;
            __atomic_store_n(&sHudLayout, next, __ATOMIC_RELAXED);
            set("hud_layout", next);
        } else {
            int next = (Panel_MenuLayout() + step + MENU_LAYOUTS) % MENU_LAYOUTS;
            __atomic_store_n(&sMenuLayout, next, __ATOMIC_RELAXED);
            set("menus_43", next == 1);
            set("menus_wide", next == 2);
        }
        return;
    }
    switch (row) {
    case ROW_FPS60: set("fps60", gPanelFps60 = !gPanelFps60); break;
    case ROW_TALL: {
        int old = tall(), next = (old + step + TALL_COUNT) % TALL_COUNT;
        int video = Port_Setting("video_mode", 1);
        int mode = next == TALL_1920 ? 2 : old == TALL_1920 || video == 2 ? 1 : video;
        int width = tall_width(next);

        if (mode != video) {
            set("video_mode", mode);
        }
        if (width != Port_Setting("scene_width", tall_width(old))) {
            set("scene_width", width);
        }
        if (kTall[next] != Port_Setting("scene_height", kTall[old])) {
            set("scene_height", kTall[next]);
        }
        __atomic_store_n(&sSceneRequest, next, __ATOMIC_RELEASE);
        break;
    }
    case ROW_SMOOTH: gRsxOptions ^= RSX_SMOOTH; set("smooth_edges", row_on(sTab, row)); break;
    default: set("meter", sMeter = !sMeter); break;
    }
}

/* What a pad says (ps3pad.c's frame), before the game has it. */
void Panel_Pad(int socket, unsigned char *data) {
    enum { LEFT = 0x8000, DOWN = 0x4000, RIGHT = 0x2000, UP = 0x1000, BOTH = 0x0600, L1 = 0x04, R1 = 0x08, CROSS = 0x40, CIRCLE = 0x20, TRIANGLE = 0x10 };
    static unsigned before[2];
    unsigned now = (unsigned)(data[0] << 8 | data[1]) ^ 0xFFFF, was = before[socket], hit = now & ~was;

    before[socket] = now;
    if (gPs3Measure) {
        if (hit & CIRCLE) {
            Measure_Cancel();
        }
    } else if (((now & BOTH) == BOTH && (was & BOTH) != BOTH) || (sOpen && (hit & CIRCLE))) {
        sOpen = !sOpen;
        __atomic_store_n(&sMeasureWarning, NULL, __ATOMIC_RELAXED);
        sHeld[0] = sHeld[1] = 1;
        if (!sOpen) {
            Port_SettingsWrite();
        }
    } else if (sOpen) {
        gPanelPhoto |= (hit & TRIANGLE) != 0;
        if (hit & (L1 | R1 | UP | DOWN)) {
            __atomic_store_n(&sUnlock, 0, __ATOMIC_RELAXED);
        }
        if (hit & (L1 | R1)) {
            sTab = (sTab + (hit & L1 ? TABS - 1 : 1)) % TABS;
            sRow = 0;
        }
        sRow = (sRow + ((hit & DOWN) != 0) + ((hit & UP) != 0) * (kRows[sTab] - 1)) % kRows[sTab];
        if (sTab == TAB_VIDEO && sRow == ROW_MEASURE) {
            if (hit & CROSS) {
                if (Measure_Begin(0)) {
                    sOpen = 0;
                    sHeld[0] = sHeld[1] = 1;
                    Port_SettingsWrite();
                } else {
                    __atomic_store_n(&sMeasureWarning, gPs3MeasureReady ? "Medidor no disponible. Revisa el registro." :
                                     "Pon la pelea en pausa para medir.", __ATOMIC_RELAXED);
                }
            }
        } else if (hit & (CROSS | LEFT | RIGHT)) {
            __atomic_store_n(&sMeasureWarning, NULL, __ATOMIC_RELAXED);
            row_turn(sRow, hit & LEFT ? -1 : 1);
        }
    }
    __atomic_store_n(&sShownRow, sOpen ? sTab * ROWS_MOST + sRow : -1, __ATOMIC_RELEASE);
    Update_Run();
    if (gPs3Measure || sOpen || (sHeld[socket] && now != 0)) {
        memset(data, 0, 18);
        data[0] = data[1] = 0xFF;
        data[2] = data[3] = data[4] = data[5] = 0x80;
    } else {
        sHeld[socket] = 0;
    }
}

void Panel_Picture(int pictures) {
    static uint64_t since, rsx;
    static uint32_t count;
    static unsigned shown;
    uint64_t now = sysGetSystemTime(), waitNs, rsxNs;
    uint32_t n;

    shown += (unsigned)pictures;
    if (now - since < 1000000u) {
        return;
    }
    Port_Ps3VideoTimes(&waitNs, &rsxNs, &n);
    sFps = (unsigned)((shown * 1000000ull + (now - since) / 2) / (now - since));
    sRsxTenths = n != count ? (unsigned)((rsxNs - rsx) / 100000u / (n - count)) : 0;
    since = now;
    rsx = rsxNs;
    count = n;
    shown = 0;
}

_Static_assert(sizeof(kFont) == PANEL_W * PANEL_H + 1, "make_panel_font.py");

void Panel_Texture(uint32_t *argb) {
    int i;

    for (i = 0; i < PANEL_W * PANEL_H; i++) {
        unsigned a = (unsigned)(kFont[i] <= '9' ? kFont[i] - '0' : kFont[i] - 'A' + 10);
        argb[i] = a * 17u << 24 | 0xFFFFFFu;
    }
}

/* ui.cpp style(), and the rest of Dear ImGui's dark colours. */
#define COL_WINDOW 0x12141CF5u
#define COL_TITLE 0x1A1F2BFFu
#define COL_FRAME 0x262B3BFFu
#define COL_FRAME_AT 0x363D52FFu
#define COL_BUTTON 0x2B3345FFu
#define COL_ACCENT 0xF58C21FFu
#define COL_TAB 0x212633FFu
#define COL_TAB_AT 0xF58C21CCu
#define COL_LINE 0x6E6E8080u
#define COL_AT 0x4296FAFFu
#define COL_TEXT 0xFFFFFFFFu
#define COL_DIM 0x909090FFu
enum { FRAME = 32, STEP = 40, COMBO = 300, WIDTH = 620, LEFT_X = 80, TOP_Y = 122 };

static PanelQuad *sQuad;

static void fill(int x, int y, int w, int h, unsigned rgba) {
    sQuad(x, y, w, h, (WHITE >> 16) + 2, (WHITE & 0xFFFF) + 2, 0, 0, rgba);
}

static void image(int x, int y, int w, int h, int shape, unsigned rgba) {
    sQuad(x, y, w, h, shape >> 16, shape & 0xFFFF, w, h, rgba);
}

/* The corners of a circle of the radius r; round: 1 those above, 2 those below. */
static void box(int x, int y, int w, int h, int shape, int r, int round, unsigned rgba) {
    int i;

    for (i = 0; i < 4; i++) {
        int right = i & 1, low = i >> 1, cx = right ? x + w - r : x, cy = low ? y + h - r : y;
        if (round >> low & 1) {
            image(cx, cy, r, r, shape + (right * r << 16) + low * r, rgba);
        } else {
            fill(cx, cy, r, r, rgba);
        }
    }
    fill(x + r, y, w - 2 * r, r, rgba);
    fill(x + r, y + h - r, w - 2 * r, r, rgba);
    fill(x, y + r, w, h - 2 * r, rgba);
}

static void ring(int x, int y, int w, int h, unsigned rgba) {
    int i;

    for (i = 0; i < 4; i++) {
        int right = i & 1, low = i >> 1;
        image(right ? x + w - 8 : x, low ? y + h - 8 : y, 8, 8, RING8 + (right * 8 << 16) + low * 8, rgba);
    }
    for (i = 0; i < 2; i++) {
        fill(x + 8, i ? y + h - 2 : y, w - 16, 2, rgba);
        fill(i ? x + w - 2 : x, y + 8, 2, h - 16, rgba);
    }
}

/* UTF-8, those that make_panel_font.py has; the width. Without a colour it is only measured. */
static int text(int x, int y, const char *s, unsigned rgba) {
    int x0 = x;

    while (*s != '\0') {
        unsigned c = (unsigned char)*s++, i;
        if (c >= 0x80) {
            for (c &= c >= 0xE0 ? 0x0F : 0x1F; (*s & 0xC0) == 0x80; s++) {
                c = c << 6 | (*s & 0x3F);
            }
            for (i = 0; i < sizeof(kMore) / sizeof(kMore[0]) - 1 && kMore[i] != c; i++) {
            }
            c = 127 + i;
        }
        c -= 32;
        if (rgba != 0 && c != 0) {
            sQuad(x - 1, y, kGlyph[c].w + 3, FONT_LINE, kGlyph[c].x, kGlyph[c].y, kGlyph[c].w + 3, FONT_LINE, rgba);
        }
        x += kGlyph[c].w;
    }
    return x - x0;
}

static void row_draw(int tab, int row, int selected, int x, int y) {
    int at = row == selected, action = tab == TAB_VIDEO && row == ROW_MEASURE;
    const char *choice = NULL, *name = kRow[tab][row].name;
    char percent[24];
    int w;

    if (kRow[tab][row].most) {
        int v = value(tab, row);
        if (kRow[tab][row].quarters) {
            snprintf(percent, sizeof(percent), "%d,%02d", v / 4, v % 4 * 25);
        } else if (v < 0) {
            snprintf(percent, sizeof(percent), "Original");
        } else {
            snprintf(percent, sizeof(percent), "%d %%", v);
        }
        choice = percent;
    } else if (tab == TAB_GAME && row == ROW_UNLOCK) {
        int asked = __atomic_load_n(&sUnlock, __ATOMIC_RELAXED);
        action = 1;
        name = asked == 1 ? "¿Seguro? ✕ otra vez" : asked == 2 ? "Listo, todo desbloqueado" : name;
    } else if (tab == TAB_GAME && row == ROW_UPDATE) {
        action = 1;
        name = Update_Text();
    } else if (kRow[tab][row].setting) {
        /* on or off */
    } else if (tab == TAB_VIEW) {
        choice = row == ROW_HUD ? kHudName[Port_HudLayout()] : kMenuName[Panel_MenuLayout()];
    } else if (tab == TAB_VIDEO && row == ROW_TALL) {
        choice = kTallName[tall()];
    } else if (tab == TAB_VIDEO && row == ROW_FPS60) {
        choice = gPanelFps60 ? "60 imágenes por segundo" : "No (30, como la consola)";
    }
    w = (choice || action) ? COMBO : FRAME;

    box(x, y, w, FRAME, DISC6, 6, 3, at ? COL_FRAME_AT : COL_FRAME);
    if (choice) {
        box(x + w - FRAME, y, FRAME, FRAME, DISC6, 6, 3, COL_BUTTON);
        image(x + w - 22, y + 13, 12, 8, ARROW, COL_TEXT);
        text(x + 10, y + 3, choice, COL_TEXT);
    } else if (action) {
        text(x + 10, y + 3, name, COL_TEXT);
    } else if (row_on(tab, row)) {
        image(x + 6, y + 6, 20, 20, CHECK, COL_ACCENT);
    }
    if (at) {
        ring(x - 4, y - 4, w + 8, FRAME + 8, COL_AT);
    }
    if (!action) {
        text(x + w + 12, y + 3, name, COL_TEXT);
    }
}

void Panel_Draw(PanelQuad *quad) {
    const int height = 36 + 14 + 40 + ROWS_MOST * STEP + 2 * FONT_LINE + 30, x = LEFT_X + 18;
    char meter[64];
    const char *tip;
    int i, w, tx = x, y = TOP_Y, shown = __atomic_load_n(&sShownRow, __ATOMIC_ACQUIRE), tab, row;

    sQuad = quad;
    if (gRsx3dSize[1] == 720) {
        snprintf(meter, sizeof(meter), "%u fps   chip %u.%u ms   %u x 720", sFps, sRsxTenths / 10, sRsxTenths % 10, (unsigned)gRsx3dSize[0]);
    } else {
        snprintf(meter, sizeof(meter), "%u fps   chip %u.%u ms   %u líneas", sFps, sRsxTenths / 10, sRsxTenths % 10, (unsigned)gRsx3dSize[1]);
    }
    if (shown < 0) {
        if (Measure_Text(0, meter, sizeof(meter))) {
            int line = 0;

            do {
                int row = 94 + line * 34;
                box(LEFT_X, row, 430, 34, DISC10, 10, 3, COL_WINDOW);
                text(LEFT_X + 12, row + 4, meter, COL_TEXT);
            } while (Measure_Text(++line, meter, sizeof(meter)));
        } else if (sMeter && !gPs3Measure) {
            box(LEFT_X, 630, text(0, 0, meter, 0) + 24, 36, DISC10, 10, 3, 0x12141C99u);
            text(LEFT_X + 12, 635, meter, COL_TEXT);
        }
        return;
    }
    tab = shown / ROWS_MOST;
    row = shown % ROWS_MOST;
    tip = kRow[tab][row].tip;
    box(LEFT_X, y, WIDTH, 36, DISC10, 10, 1, COL_TITLE);
    text(LEFT_X + (WIDTH - text(0, 0, "Ajustes", 0)) / 2, y + 5, "Ajustes", COL_TEXT);
    y += 36;
    box(LEFT_X, y, WIDTH, height - 36, DISC10, 10, 2, COL_WINDOW);
    y += 14;
    for (i = 0; i < TABS; i++) {
        w = text(0, 0, kTab[i], 0) + 24;
        box(tx, y, w, FRAME, DISC6, 6, 1, i == tab ? COL_TAB_AT : COL_TAB);
        text(tx + 12, y + 3, kTab[i], COL_TEXT);
        tx += w + 6;
    }
    fill(x, y + FRAME, WIDTH - 36, 2, COL_TAB_AT);
    y += FRAME + 14;
    for (i = 0; i < kRows[tab]; i++) {
        row_draw(tab, i, row, x, y + i * STEP);
    }
    if (tab == TAB_VIDEO) {
        const char *warning = __atomic_load_n(&sMeasureWarning, __ATOMIC_RELAXED);
        text(x, y + ROWS_VIDEO * STEP + 8, "Ahora:", COL_TEXT);
        text(x + 66, y + ROWS_VIDEO * STEP + 8, meter, COL_TEXT);
        if (row == ROW_TALL) {
            const char *sceneWarning = __atomic_load_n(&sSceneWarning, __ATOMIC_RELAXED);
            if (sceneWarning != NULL) {
                tip = sceneWarning;
            }
        } else if (row == ROW_MEASURE && warning != NULL) {
            tip = warning;
        }
    }
    if (tab == TAB_GAME && row == ROW_UNLOCK && __atomic_load_n(&sUnlock, __ATOMIC_RELAXED) == 1) {
        tip = "Vacía los récords. Queda para siempre al guardar.";
    }
    if (tab == TAB_GAME && row == ROW_UPDATE) {
        tip = Update_Tip();
    }
    y += ROWS_MOST * STEP;
    text(x, y, tip, COL_DIM);
    fill(x, y + FONT_LINE + 6, WIDTH - 36, 1, COL_LINE);
    text(x, y + FONT_LINE + 13, "✕: cambiar   ○: cerrar   △: foto   L1 / R1: pestaña", COL_DIM);
}
