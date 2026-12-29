/*
 * The panel of settings over the game, as the PC version's window (port/src/gs/ui.cpp): the chosen shortcut opens
 * and closes it, L1 and R1 go to the other tab, up and down choose, X or left and right change. It takes the pads while it is open; the game goes on (a fight can be paused before). What is changed is seen at
 * once (except a new HDMI mode), is saved when it closes, and starts a stretch of its own in the console's log.
 * Compiled with hard floats, as gs_rsx3d.c, which draws it.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/pad.h>
#include <sys/systime.h>
#include <sysutil/sysutil.h>
#include "ps3diag.h"
#include "ps3measure.h"
#include "ps3pad.h"
#include "ps3panel.h"
#include "ps3panel_en.h"
#include "ps3panel_font.h"
#include "ps3parts.h"
#include "ps3update.h"
#include "ps3version.h"

extern int Port_Setting(const char *name, int def);
extern void Port_SettingSave(const char *name, int value);
extern void Port_SettingsWrite(void);
extern void Port_Ps3VideoTimes(uint64_t *waitNs, uint64_t *rsxNs, uint32_t *pictures);
extern int gRsx3dHeight, gRsx3dWidth; /* gs_rsx3d.c */
extern uint32_t gRsx3dSize[2];

enum { TAB_VIDEO, TAB_FX, TAB_VIEW, TAB_SOUND, TAB_GAME, TAB_PADS, TABS };
enum { ROW_FPS60, ROW_TALL, ROW_SMOOTH, ROW_METER, ROW_MEASURE, ROWS_VIDEO, ROWS_FX = 8 };
enum { ROW_HUD, ROW_MENUS, ROW_LANGUAGE = 5, ROWS_VIEW };
enum { ROWS_SOUND = 5, ROW_UNLOCK = 7, ROW_UPDATE, ROWS_GAME, ROW_PANEL_BUTTONS = 8, ROW_FIGHT_BUTTONS, ROWS_PADS, ROWS_MOST = ROWS_PADS };
static const char *const kTab[TABS] = {"Vídeo", "Efectos", "Imagen", "Sonido", "Juego", "Controles"};
static const int kRows[TABS] = {ROWS_VIDEO, ROWS_FX, ROWS_VIEW, ROWS_SOUND, ROWS_GAME, ROWS_PADS};
/* setting: the row is only that number of bt3_settings.txt, `def` when it is not there: on or off, or from `least` to `most` in
   steps of `step`, in percent (less than nothing: the console's own; `quarters`: in quarters of a point) */
static const struct { const char *name, *tip, *setting; int def, least, most, step, quarters; } kRow[TABS][ROWS_MOST] = {
    {{"60 imágenes por segundo", "Movimiento más suave. Apagado van 30, como en la consola."},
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
     {"Textos en español", "Los del disco europeo. Cambia al abrir el juego de nuevo.", "spanish", 1},
     {"Idioma / Language", "El idioma de estos ajustes, no el del juego."}},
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
     {"Zona muerta derecha, J2", "Súbela si la palanca derecha se mueve sola.", "deadzone_p2_rs", -5, -5, 90, 5},
     {"Atajo del panel", "✕ cambia la combinación."},
     {"Botones de pelea", "Elige los botones de cada jugador."}}};
static const char *const kHudName[] = {"En los bordes", "Bordes, barras largas", "Al centro, como en 4:3"};
static const char *const kMenuName[] = {"Estirados", "4:3", "Anchos"};
enum { HUD_LAYOUTS = sizeof(kHudName) / sizeof(kHudName[0]) };
enum { MENU_LAYOUTS = sizeof(kMenuName) / sizeof(kMenuName[0]) };
enum { TALL_448, TALL_576, TALL_960, TALL_WIDE, TALL_1280, TALL_1920, TALL_AUTO, TALL_COUNT };
static const int kTall[TALL_COUNT] = {448, 576, 720, 720, 720, 1080, 0};
static const char *const kTallName[TALL_COUNT] = {"448 líneas (la consola)", "576 líneas", "960 x 720", "720, ancho automático", "1280 x 720", "1920 x 1080", "Automática (448 a 720)"};

int gPanelFps60, gPanelFxOff, gPanelPhoto;
static int sMeter, sOpen, sTab, sRow;
static int sMeasureRow; /* measuring only serves whoever reads the console's log */
static int sHudLayout, sMenuLayout = 2;
static int sEnglish; /* the panel's language; without panel_english, by the console's */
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
enum { PANEL_DEFAULT = PAD_L3 | PAD_R3, PANEL_DPAD = PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT, PANEL_RESCUE_US = 3000000 };
enum { COMBO_IDLE, COMBO_LISTEN, COMBO_TIMEOUT, COMBO_SINGLE, COMBO_DPAD };
static unsigned sPanelButtons = PANEL_DEFAULT, sPanelPending[2], sCapturePeak;
static unsigned sPanelBefore[2];
static uint64_t sRescueAt[2];
static int sCapturePad = -1, sCaptureWait, sComboStatus = COMBO_IDLE;
static uint64_t sComboUntil;
static const char *const kComboTip[] = {
    [COMBO_LISTEN] = "Mantén juntos 2 o más botones y suéltalos.",
    [COMBO_TIMEOUT] = "Se acabó el tiempo.",
    [COMBO_SINGLE] = "Usa al menos 2 botones.",
    [COMBO_DPAD] = "Agrega un botón fuera de la cruceta."};
static const char kComboPrompt[] = "Mantén y suelta";
static unsigned sFps, sRsxTenths;
static int sUpdateScroll;
static void update_scroll(int step);
enum { FIGHT_MENU_ROWS = FIGHT_COUNT + 1 };
enum { FIGHT_IDLE, FIGHT_LISTEN, FIGHT_TIMEOUT };
static int sFightMenu, sFightPlayer, sFightRow, sFightShown = -1;
static int sFightPad = -1, sFightWait, sFightPicked, sFightStatus = FIGHT_IDLE;
static uint64_t sFightUntil;

/* gfxm_a.c, eft_c.c and gs_rsx3d.c ask */
int Port_FxOff(int bit) { return (gPanelFxOff & bit) != 0; }
int Port_HudLayout(void) { return __atomic_load_n(&sHudLayout, __ATOMIC_RELAXED); }
int Panel_MenuLayout(void) { return __atomic_load_n(&sMenuLayout, __ATOMIC_RELAXED); }
int Panel_English(void) { return __atomic_load_n(&sEnglish, __ATOMIC_RELAXED); }

/* A text of the panel in its language: `es`, as it is written here, or the English of ps3panel_en.h. */
const char *Panel_Say(const char *es) {
    unsigned i;

    if (Panel_English()) {
        for (i = 0; i < sizeof(kEnglish) / sizeof(kEnglish[0]); i++) {
            if (strcmp(es, kEnglish[i][0]) == 0) {
                return kEnglish[i][1];
            }
        }
    }
    return es;
}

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

static int combo_valid(unsigned buttons) {
    return buttons <= 0xFFFF && (buttons & (buttons - 1)) && (buttons & ~PANEL_DPAD);
}

void Panel_Init(void) {
    int hud = Port_Setting("hud_layout", 0);
    unsigned buttons = Port_Setting("panel_buttons", PANEL_DEFAULT);
    s32 language = SYSUTIL_LANG_SPANISH;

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
    sMeasureRow = Port_Setting("test_console_log", 0) != 0;
    __atomic_store_n(&sPanelButtons, combo_valid(buttons) ? buttons : PANEL_DEFAULT, __ATOMIC_RELAXED);
    sRescueAt[0] = sRescueAt[1] = 0;
    sysUtilGetSystemParamInt(SYSUTIL_SYSTEMPARAM_ID_LANG, &language);
    __atomic_store_n(&sEnglish, Port_Setting("panel_english", language != SYSUTIL_LANG_SPANISH) != 0, __ATOMIC_RELAXED);
    Pad_FightInit();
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

static void combo_save(unsigned buttons) {
    __atomic_store_n(&sPanelButtons, buttons, __ATOMIC_RELAXED);
    set("panel_buttons", buttons);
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
        } else if (row == ROW_LANGUAGE) {
            __atomic_store_n(&sEnglish, !sEnglish, __ATOMIC_RELAXED);
            set("panel_english", sEnglish);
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

static void capture_pad(int socket, unsigned now) {
    uint64_t time = sysGetSystemTime();
    int status = COMBO_LISTEN;

    if (socket == sCapturePad && sCaptureWait && now == 0) {
        sCaptureWait = 0;
        sComboUntil = time + 5000000;
    }
    if (time >= sComboUntil) {
        status = COMBO_TIMEOUT;
    } else if (socket == sCapturePad && !sCaptureWait) {
        int count = __builtin_popcount(sCapturePeak);
        if (__builtin_popcount(now) > count) {
            sCapturePeak = now;
            sComboUntil = time + 5000000;
        } else if (now == 0 && count != 0) {
            if (combo_valid(sCapturePeak)) {
                combo_save(sCapturePeak);
                status = COMBO_IDLE;
            } else if (sCapturePeak == PAD_CIRCLE) {
                status = COMBO_IDLE;
            } else {
                status = count == 1 ? COMBO_SINGLE : COMBO_DPAD;
            }
        }
    }
    if (status != COMBO_LISTEN) {
        sCapturePad = -1;
        sPanelPending[0] = sPanelPending[1] = 0;
        sComboUntil = time + 2500000;
        __atomic_store_n(&sComboStatus, status, __ATOMIC_RELAXED);
    }
}

static int rows(int tab) { return kRows[tab] - (tab == TAB_VIDEO && !sMeasureRow); }

static void fight_capture(int socket, const unsigned char *data) {
    uint64_t now = sysGetSystemTime();
    int pick = Pad_FightCapture(data);

    if (socket == sFightPad) {
        if (sFightWait) {
            if (pick == 0) {
                sFightWait = 0;
                sFightUntil = now + 5000000;
            }
        } else if (pick == 0 && sFightPicked > 0) {
            Pad_FightSwap(sFightPlayer, sFightRow, sFightPicked - 1);
            sFightPad = -1;
            sFightStatus = FIGHT_IDLE;
            return;
        } else if (pick != 0) {
            if (sFightPicked == 0) {
                sFightPicked = pick;
            } else if (pick != sFightPicked) {
                sFightPicked = -1;
            }
        } else {
            sFightPicked = 0;
        }
    }
    if (now >= sFightUntil) {
        sFightPad = -1;
        sFightStatus = FIGHT_TIMEOUT;
        sFightUntil = now + 2500000;
    }
}

void Panel_PadReset(int socket) {
    sPanelBefore[socket] = sPanelPending[socket] = 0;
    sRescueAt[socket] = 0;
}

/* What a pad says (ps3pad.c's frame), before the game has it. */
void Panel_Pad(int socket, unsigned char *data) {
    unsigned now = (data[PAD_DATA_BTN_LO] ^ 0xFF) | (data[PAD_DATA_BTN_HI] ^ 0xFF) << 8;
    unsigned hit = now & ~sPanelBefore[socket], buttons = __atomic_load_n(&sPanelButtons, __ATOMIC_RELAXED);
    int toggle = (now & buttons) == buttons && (hit & buttons);
    int rescue = !sOpen && buttons != PANEL_DEFAULT && (now & PANEL_DEFAULT) == PANEL_DEFAULT;
    int capturing = sCapturePad >= 0;

    sPanelBefore[socket] = now;
    if (rescue) {
        uint64_t time = sysGetSystemTime();

        if (sRescueAt[socket] == 0) {
            sRescueAt[socket] = time + PANEL_RESCUE_US;
        }
        toggle |= time >= sRescueAt[socket];
    } else {
        sRescueAt[socket] = 0;
    }
    if (!capturing && sComboStatus != COMBO_IDLE && (uint64_t)sysGetSystemTime() >= sComboUntil) {
        __atomic_store_n(&sComboStatus, COMBO_IDLE, __ATOMIC_RELAXED);
    }
    if (sOpen && !capturing && !toggle && sFightPad < 0) {
        /* Give a partial combination time to finish before acting on its buttons. */
        sPanelPending[socket] |= hit & buttons;
        hit &= ~buttons;
        if (!(now & buttons)) {
            hit |= sPanelPending[socket];
            sPanelPending[socket] = 0;
        }
    }
    if (capturing) {
        capture_pad(socket, now);
    } else if (gPs3Measure) {
        if (hit & PAD_CIRCLE) {
            Measure_Cancel();
        }
    } else if (sOpen && sFightPad >= 0) {
        fight_capture(socket, data);
    } else if (sOpen && sFightMenu && !toggle) {
        if (sFightStatus == FIGHT_TIMEOUT && (uint64_t)sysGetSystemTime() >= sFightUntil) {
            sFightStatus = FIGHT_IDLE;
        }
        if (hit & PAD_CIRCLE) {
            sFightMenu = 0;
        } else {
            if (hit & (PAD_L1 | PAD_R1)) {
                sFightPlayer ^= 1;
            }
            sFightRow = (sFightRow + ((hit & PAD_DOWN) != 0) + ((hit & PAD_UP) != 0) * (FIGHT_MENU_ROWS - 1)) % FIGHT_MENU_ROWS;
            if (hit & PAD_CROSS) {
                if (sFightRow == FIGHT_COUNT) {
                    Pad_FightReset(sFightPlayer);
                    combo_save(PANEL_DEFAULT);
                    sFightStatus = FIGHT_IDLE;
                } else {
                    sFightPad = socket;
                    sFightWait = Pad_FightCapture(data) != 0;
                    sFightPicked = 0;
                    sFightUntil = (uint64_t)sysGetSystemTime() + 5000000;
                    sFightStatus = FIGHT_LISTEN;
                }
                sPanelPending[0] = sPanelPending[1] = 0;
            }
        }
    } else if (sOpen && Update_Window() == UPDATE_LOADING) {
        /* The status stays on screen through the download and installation. */
    } else if (sOpen && !toggle && Update_Window() != UPDATE_CLOSED) {
        if (hit & PAD_CIRCLE) {
            Update_Back();
            __atomic_store_n(&sUpdateScroll, 0, __ATOMIC_RELAXED);
        } else if (hit & PAD_CROSS) {
            Update_Download();
        } else if (hit & (PAD_UP | PAD_DOWN)) {
            update_scroll(hit & PAD_UP ? -1 : 1);
        }
    } else if (toggle || (sOpen && (hit & PAD_CIRCLE))) {
        sOpen = !sOpen;
        sFightMenu = 0;
        sFightStatus = FIGHT_IDLE;
        Update_Back();
        __atomic_store_n(&sUpdateScroll, 0, __ATOMIC_RELAXED);
        sCapturePad = -1;
        sPanelPending[0] = sPanelPending[1] = 0;
        sRescueAt[0] = sRescueAt[1] = 0;
        __atomic_store_n(&sComboStatus, COMBO_IDLE, __ATOMIC_RELAXED);
        __atomic_store_n(&sMeasureWarning, NULL, __ATOMIC_RELAXED);
        sHeld[0] = sHeld[1] = 1;
        if (!sOpen) {
            Port_SettingsWrite();
        }
    } else if (sOpen) {
        gPanelPhoto |= (hit & PAD_TRIANGLE) != 0;
        if (hit & (PAD_L1 | PAD_R1 | PAD_UP | PAD_DOWN)) {
            __atomic_store_n(&sUnlock, 0, __ATOMIC_RELAXED);
        }
        if (hit & (PAD_L1 | PAD_R1)) {
            sTab = (sTab + (hit & PAD_L1 ? TABS - 1 : 1)) % TABS;
            sRow = 0;
        }
        sRow = (sRow + ((hit & PAD_DOWN) != 0) + ((hit & PAD_UP) != 0) * (rows(sTab) - 1)) % rows(sTab);
        if (sTab == TAB_VIDEO && sRow == ROW_MEASURE) {
            if (hit & PAD_CROSS) {
                if (Measure_Begin(0)) {
                    sOpen = 0;
                    sHeld[0] = sHeld[1] = 1;
                    Port_SettingsWrite();
                } else {
                    __atomic_store_n(&sMeasureWarning, gPs3MeasureReady ? "Medidor no disponible. Revisa el registro." :
                                     "Pon la pelea en pausa para medir.", __ATOMIC_RELAXED);
                }
            }
        } else if (sTab == TAB_PADS && sRow == ROW_FIGHT_BUTTONS) {
            if (hit & PAD_CROSS) {
                sFightMenu = 1;
                sFightPlayer = sFightRow = 0;
                sFightStatus = FIGHT_IDLE;
            }
        } else if (sTab == TAB_PADS && sRow == ROW_PANEL_BUTTONS) {
            if (hit & PAD_CROSS) {
                sCapturePad = socket;
                sCaptureWait = now != 0;
                sCapturePeak = 0;
                sPanelPending[0] = sPanelPending[1] = 0;
                sComboUntil = (uint64_t)sysGetSystemTime() + 5000000;
                __atomic_store_n(&sComboStatus, COMBO_LISTEN, __ATOMIC_RELAXED);
            }
        } else if ((hit & PAD_CROSS) || ((sTab != TAB_GAME || sRow != ROW_UPDATE) && (hit & (PAD_LEFT | PAD_RIGHT)))) {
            __atomic_store_n(&sMeasureWarning, NULL, __ATOMIC_RELAXED);
            row_turn(sRow, hit & PAD_LEFT ? -1 : 1);
        }
    }
    __atomic_store_n(&sFightShown, sOpen && sFightMenu ? (2 * sFightStatus + sFightPlayer) * FIGHT_MENU_ROWS + sFightRow : -1,
                     __ATOMIC_RELAXED);
    __atomic_store_n(&sShownRow, sOpen ? sTab * ROWS_MOST + sRow : -1, __ATOMIC_RELEASE);
    Update_Run();
    if (gPs3Measure || sOpen || (sHeld[socket] && now != 0)) {
        memset(data, 0, 18);
        data[0] = data[1] = 0xFF;
        data[2] = data[3] = data[4] = data[5] = 0x80;
    } else {
        sHeld[socket] = 0;
        if (rescue) {
            /* Keep the held stick clicks out of the game, even before the rescue delay is up. */
            data[PAD_DATA_BTN_LO] |= PANEL_DEFAULT;
        }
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

/* The colours of Goku's clothes and of the dragon balls, as the window that makes the package (port/setup/ps3make_ui.cpp). */
#define COL_BLUE 0x14285FF2u
#define COL_DEEP 0x0E1D49F2u
#define COL_FIELD 0x2F4DA3FFu
#define COL_ORANGE 0xF2701DFFu
#define COL_BALL 0xFFC42EFFu
#define COL_RIM 0xF59A12FFu
#define COL_STAR 0xC8231CFFu
#define COL_INK 0x14285FFFu /* over orange or yellow */
#define COL_TEXT 0xF3F6FFFFu
#define COL_DIM 0xB4C3EEFFu
enum { WIDTH = 660, LEFT_X = 72, TOP_Y = 84, HEAD = 60, TABS_H = 44, STEP = 38, BAND = 36, EDGE = 24, CELLS = 10 };

static PanelQuad *sQuad;

static void fill(int x, int y, int w, int h, unsigned rgba) {
    sQuad(x, y, w, h, (WHITE >> 16) + 2, (WHITE & 0xFFFF) + 2, 0, 0, rgba);
}

static void image(int x, int y, int w, int h, int shape, unsigned rgba) {
    sQuad(x, y, w, h, shape >> 16, shape & 0xFFFF, w, h, rgba);
}

/* A band whose right end leans, and its left one too if `both`. */
static void band(int x, int y, int w, int h, int both, unsigned rgba) {
    int lean = h / 3;

    if (both) {
        sQuad(x, y, lean, h, SLANT >> 16, SLANT & 0xFFFF, 12, 36, rgba);
    }
    fill(both ? x + lean : x, y, w - lean * (1 + both), h, rgba);
    sQuad(x + w - lean, y, lean, h, SLANT_END >> 16, SLANT_END & 0xFFFF, 12, 36, rgba);
}

/* The title's and the tabs' letters; the width, as text(). */
static int big(int font, int x, int y, const char *s, unsigned rgba) {
    int x0 = x;
    unsigned i;

    s = Panel_Say(s);
    while (*s != '\0') {
        unsigned c = (unsigned char)*s++;
        if (c >= 0x80) {
            c = (c & 0x1F) << 6 | (*s++ & 0x3F);
        }
        for (i = 0; i < sizeof(kBig) / sizeof(kBig[0]); i++) {
            if (kBig[i].font == font && kBig[i].c == c) {
                int high = font == TITLE ? TITLE_LINE : TAB_LINE;
                if (rgba != 0) {
                    sQuad(x - 1, y, kBig[i].w + 3, high, kBig[i].x, kBig[i].y, kBig[i].w + 3, high, rgba);
                }
                x += kBig[i].w;
                break;
            }
        }
    }
    return x - x0;
}

/* The dragon ball of four stars. */
static void ball(int x, int y) {
    static const uint8_t star[4][2] = {{16, 9}, {9, 18}, {23, 18}, {16, 26}};
    int i;

    image(x, y, 44, 44, DISC44, COL_RIM);
    image(x + 3, y + 2, 34, 34, DISC34, COL_BALL);
    image(x + 7, y + 5, 18, 18, DISC9, 0xFFF3C480u);
    for (i = 0; i < 4; i++) {
        image(x + star[i][0], y + star[i][1], 12, 12, STAR, COL_STAR);
    }
}

/* UTF-8, those that make_panel_font.py has, with a fallback for release notes. */
static unsigned glyph(const char **s) {
    unsigned c = (unsigned char)*(*s)++, i;

    if (c >= 0x80) {
        unsigned lead = c;
        c &= lead < 0xE0 ? 0x1F : lead < 0xF0 ? 0x0F : 0x07;
        while ((**s & 0xC0) == 0x80) {
            c = c << 6 | (*(*s)++ & 0x3F);
        }
        for (i = 0; i < sizeof(kMore) / sizeof(kMore[0]); i++) {
            if (kMore[i] == c) {
                return 95 + i;
            }
        }
        c = '?';
    }
    return (c < 32 || c >= 127 ? '?' : c) - 32;
}

/* Same letters as the panel, read from the original coverage in main memory.
   The caller leaves one pixel to the left of the pen and two at the end. */
int Panel_FontLine(const char *text, uint8_t *coverage, unsigned pitch) {
    int advance = 0;

    while (*text) {
        unsigned c = glyph(&text), w = kGlyph[c].w, x, y;

        if (coverage != NULL && c != 0) {
            for (y = 0; y < FONT_LINE; y++) {
                const char *row = kFont + (kGlyph[c].y + y) * PANEL_W + kGlyph[c].x;
                uint8_t *out = coverage + y * pitch + advance;

                for (x = 0; x < w + 3; x++) {
                    unsigned a = (row[x] <= '9' ? row[x] - '0' : row[x] - 'A' + 10) * 17;
                    if (a > out[x]) {
                        out[x] = a;
                    }
                }
            }
        }
        advance += w;
    }
    return advance;
}

/* Width or drawing of a span, at scale / 2. */
static int span(int x, int y, const char *s, const char *end, int scale, unsigned rgba) {
    int x0 = x;

    while (s != end && *s) {
        unsigned c = glyph(&s);
        if (rgba != 0 && c != 0) {
            sQuad(x - 1, y, (kGlyph[c].w + 3) * scale / 2, FONT_LINE * scale / 2,
                  kGlyph[c].x, kGlyph[c].y, kGlyph[c].w + 3, FONT_LINE, rgba);
        }
        x += kGlyph[c].w * scale / 2;
    }
    return x - x0;
}

static int text(int x, int y, const char *s, unsigned rgba) {
    return span(x, y, Panel_Say(s), NULL, 2, rgba);
}

enum { WINDOW_X = 140, WINDOW_Y = 82, WINDOW_W = 1000, WINDOW_H = 556, WINDOW_TEXT = 3 };
enum { WINDOW_FIRST_Y = WINDOW_Y + 76, WINDOW_STEP = 44, WINDOW_ROWS = 8, NEWS_X = WINDOW_X + EDGE + 26 };

/* Walk the wrapped lines to count them or to draw the visible ones. A long word can wrap too. */
static int news_lines(const char *line, int first, int draw) {
    int rows = 0, bullet = 1;

    while (*line) {
        const char *p = line, *space = NULL;
        int width = 0;

        while (*p && *p != '\n') {
            const char *next = p;
            width += kGlyph[glyph(&next)].w * WINDOW_TEXT / 2;
            if (width > WINDOW_X + WINDOW_W - EDGE - NEWS_X - 4) {
                if (space != NULL) {
                    p = space;
                }
                break;
            }
            if (*p == ' ') {
                space = p;
            }
            p = next;
        }
        if (p != line) {
            if (draw && rows >= first && rows < first + WINDOW_ROWS) {
                int y = WINDOW_FIRST_Y + (rows - first) * WINDOW_STEP;
                if (bullet) {
                    fill(NEWS_X - 22, y + 15, 8, 8, COL_BALL);
                }
                span(NEWS_X, y, line, p, WINDOW_TEXT, COL_TEXT);
            }
            rows++;
            bullet = 0;
        }
        while (*p == ' ') {
            p++;
        }
        if (*p == '\n') {
            bullet = 1;
            p++;
        }
        line = p;
    }
    return rows;
}

/* What the online game has to say over whatever is on the screen (ps3net.c): `ms` long, 0 until it is taken back. */
static char sSaid[2][320];
static unsigned sSaidAt;
static int sSaidWaits;
static uint64_t sSaidUntil;

void Panel_Notice(const char *line, int ms) {
    unsigned next = !sSaidAt;

    if (line != NULL) {
        snprintf(sSaid[next], sizeof(sSaid[next]), "%s", line);
        __atomic_store_n(&sSaidAt, next, __ATOMIC_RELEASE);
    } else if (!sSaidWaits) {
        return; /* (a line with a time of its own goes by itself) */
    }
    sSaidWaits = ms == 0 && line != NULL;
    __atomic_store_n(&sSaidUntil, sSaidWaits ? ~0ull : sysGetSystemTime() + (uint64_t)ms * 1000u, __ATOMIC_RELEASE);
}

static void notice_draw(void) {
    enum { WIDE = 860, ROWS = 4 };
    const char *p = sSaid[__atomic_load_n(&sSaidAt, __ATOMIC_ACQUIRE)], *from[ROWS], *to[ROWS];
    int n = 0, i, most = 0, w[ROWS], y;

    if (__atomic_load_n(&sSaidUntil, __ATOMIC_ACQUIRE) <= sysGetSystemTime()) {
        return;
    }
    while (*p != '\0' && n < ROWS) { /* as many words as fit in each row */
        const char *end = NULL, *q = p;
        do {
            while (*q != '\0' && *q != ' ' && *q != '\n') {
                q++;
            }
            if (end != NULL && span(0, 0, p, q, WINDOW_TEXT, 0) > WIDE) {
                break;
            }
            end = q;
        } while (*q == ' ' && *++q != '\0');
        from[n] = p;
        to[n] = end;
        w[n] = span(0, 0, p, end, WINDOW_TEXT, 0);
        most = w[n] > most ? w[n] : most;
        n++;
        p = *end != '\0' ? end + 1 : end;
    }
    if (n == 0) {
        return;
    }
    y = 600 - n * WINDOW_STEP;
    fill(640 - most / 2 - EDGE, y - 12, most + 2 * EDGE, n * WINDOW_STEP + 20, COL_BLUE);
    fill(640 - most / 2 - EDGE, y - 12, most + 2 * EDGE, 4, COL_ORANGE);
    for (i = 0; i < n; i++) {
        span(640 - w[i] / 2, y + i * WINDOW_STEP, from[i], to[i], WINDOW_TEXT, COL_TEXT);
    }
}

static void update_scroll(int step) {
    int last = news_lines(Update_News(sEnglish), 0, 0) - WINDOW_ROWS;
    int next = __atomic_load_n(&sUpdateScroll, __ATOMIC_RELAXED) + step;
    __atomic_store_n(&sUpdateScroll, next <= 0 || last <= 0 ? 0 : next > last ? last : next, __ATOMIC_RELAXED);
}

static void update_draw(int window) {
    char title[96];
    const int x = WINDOW_X + EDGE, foot = WINDOW_Y + WINDOW_H - 102;
    int first = __atomic_load_n(&sUpdateScroll, __ATOMIC_RELAXED), total;
    const char *status = window == UPDATE_LOADING ? "Bajando, no apagues..." :
                         window == UPDATE_DONE ? "Listo: abre el juego de nuevo" :
                         window == UPDATE_FAILED ? Update_Tip() : "";
    const char *help = window == UPDATE_FOUND ? "✕ bajar     ○ volver" :
                       window == UPDATE_FAILED ? "✕ reintentar     ○ volver" :
                       window == UPDATE_DONE ? "○ volver" : "";
    const char *more;

    fill(WINDOW_X, WINDOW_Y, WINDOW_W, WINDOW_H, COL_DEEP | 0xFFu);
    fill(WINDOW_X, WINDOW_Y, WINDOW_W, 62, COL_ORANGE);
    snprintf(title, sizeof(title), Panel_Say("Actualización %s a %s"), PS3_VERSION, Update_Version());
    span(x, WINDOW_Y + 6, title, NULL, 4, COL_INK);
    total = news_lines(Update_News(__atomic_load_n(&sEnglish, __ATOMIC_RELAXED)), first, 1);
    fill(x, foot - 7, WINDOW_W - 2 * EDGE, 2, COL_FIELD);
    span(x, foot, Panel_Say(status), NULL, WINDOW_TEXT, COL_TEXT);
    span(x, foot + 48, Panel_Say(help), NULL, WINDOW_TEXT, COL_DIM);
    more = first > 0 && first + WINDOW_ROWS < total ? "Más arriba y abajo" :
           first > 0 ? "Más arriba" : first + WINDOW_ROWS < total ? "Más abajo" : "";
    more = Panel_Say(more);
    span(WINDOW_X + WINDOW_W - EDGE - span(0, 0, more, NULL, WINDOW_TEXT, 0), foot + 48, more, NULL, WINDOW_TEXT, COL_BALL);
}

static const char *const kFightAction[FIGHT_COUNT] = {
    "Guardia", "Impulso", "Golpe", "Ráfaga", "Onda de emergencia", "Cargar ki", "Subir / saltar", "Bajar",
    "Cambio de compañero", "Transformar / fusionar", "Distancia de cámara", "Compañero anterior", "Compañero siguiente",
    "Cámara a la izquierda", "Cámara a la derecha"
};
static const char *const kFightButton[FIGHT_COUNT] = {
    "Círculo", "✕", "Cuadrado", "Triángulo", "L1", "L2", "R1", "R2", "L3", "R3", "Select",
    "Palanca der. arriba", "Palanca der. abajo", "Palanca der. izquierda", "Palanca der. derecha"
};

static void fight_draw(int shown) {
    const int x = WINDOW_X + EDGE, right = WINDOW_X + WINDOW_W - EDGE, foot = WINDOW_Y + WINDOW_H - 93;
    int row = shown % FIGHT_MENU_ROWS, player = shown / FIGHT_MENU_ROWS % 2, status = shown / FIGHT_MENU_ROWS / 2;
    int first = row < 4 ? 0 : row - 4, i;
    const char *title = Panel_Say(player ? "Botones de pelea - Jugador 2" : "Botones de pelea - Jugador 1");
    const char *tip = status == FIGHT_LISTEN ? "Pulsa el botón o mueve la palanca derecha." :
                      status == FIGHT_TIMEOUT ? kComboTip[COMBO_TIMEOUT] :
                      row == FIGHT_SWITCH ? "Combínalo con Transformar / fusionar." :
                      row == FIGHT_COUNT ? "Restaura los botones de este jugador y el atajo del panel." : "";
    const char *help = Panel_Say(status == FIGHT_LISTEN ? "Suéltalo para confirmar." :
                                                          "L1 / R1 jugador     ✕ elegir     ○ volver");
    const char *more;

    if (first > FIGHT_MENU_ROWS - WINDOW_ROWS) {
        first = FIGHT_MENU_ROWS - WINDOW_ROWS;
    }
    fill(WINDOW_X, WINDOW_Y, WINDOW_W, WINDOW_H, COL_DEEP | 0xFFu);
    fill(WINDOW_X, WINDOW_Y, WINDOW_W, 62, COL_ORANGE);
    span(x, WINDOW_Y + 6, title, NULL, 4, COL_INK);
    for (i = first; i < first + WINDOW_ROWS; i++) {
        int y = WINDOW_FIRST_Y + (i - first) * WINDOW_STEP;
        unsigned ink = i == row ? COL_INK : COL_TEXT;
        const char *name = Panel_Say(i == FIGHT_COUNT ? "Restablecer controles" : kFightAction[i]);
        const char *button = Panel_Say(i == FIGHT_COUNT ? "✕" : kFightButton[Pad_FightButton(player, i)]);

        if (i == row) {
            band(WINDOW_X + 8, y - 2, WINDOW_W - 16, WINDOW_STEP, 0, COL_BALL);
        }
        span(x, y, name, NULL, WINDOW_TEXT, ink);
        span(right - span(0, 0, button, NULL, WINDOW_TEXT, 0), y, button, NULL, WINDOW_TEXT, ink);
    }
    span(x, foot, Panel_Say(tip), NULL, WINDOW_TEXT, COL_TEXT);
    span(x, foot + 40, help, NULL, WINDOW_TEXT, COL_DIM);
    more = Panel_Say(first > 0 && first + WINDOW_ROWS < FIGHT_MENU_ROWS ? "Más arriba y abajo" :
                     first > 0 ? "Más arriba" : "Más abajo");
    span(right - span(0, 0, more, NULL, WINDOW_TEXT, 0), foot + 40, more, NULL, WINDOW_TEXT, COL_BALL);
}

static const struct { unsigned bit; const char *name, *shortName; } kPanelButton[] = {
    {PAD_L1, "L1"}, {PAD_L2, "L2"}, {PAD_L3, "L3"}, {PAD_R1, "R1"}, {PAD_R2, "R2"}, {PAD_R3, "R3"},
    {PAD_UP, "Arriba", "^"}, {PAD_DOWN, "Abajo", "v"}, {PAD_LEFT, "Izquierda", "<"}, {PAD_RIGHT, "Derecha", ">"},
    {PAD_SQUARE, "Cuadrado", "Cua."}, {PAD_TRIANGLE, "Triángulo", "△"}, {PAD_CIRCLE, "Círculo", "○"}, {PAD_CROSS, "✕"},
    {PAD_START, "Start"}, {PAD_SELECT, "Select"}};

/* Space for all 16 physical buttons, each with a name and separator. */
enum { COMBO_TEXT_SIZE = 16 * 16 + 1 };

static void combo_text(char *out, unsigned buttons, int compact) {
    unsigned i;
    char *end = out;

    *end = '\0';
    for (i = 0; i < sizeof(kPanelButton) / sizeof(kPanelButton[0]); i++) {
        if (buttons & kPanelButton[i].bit) {
            const char *name = compact && kPanelButton[i].shortName ? kPanelButton[i].shortName : kPanelButton[i].name;
            if (end != out) {
                if (!compact) {
                    *end++ = ' ';
                    *end++ = '+';
                }
                *end++ = ' ';
            }
            strcpy(end, Panel_Say(name));
            end += strlen(end);
        }
    }
}

/* A row: its name at the left, what it is set to at the right. */
static void row_draw(int tab, int row, int selected, int x, int y) {
    int at = row == selected, right = x + WIDTH - 2 * EDGE, i;
    unsigned ink = at ? COL_INK : COL_TEXT, mark = at ? COL_INK : COL_BALL, field = at ? 0x14285F40u : COL_FIELD;
    const char *choice = NULL, *name = kRow[tab][row].name;
    char number[24];

    if (at) {
        band(LEFT_X, y, WIDTH - 8, BAND, 0, COL_BALL);
    }
    if (tab == TAB_GAME && row == ROW_UNLOCK) {
        int asked = __atomic_load_n(&sUnlock, __ATOMIC_RELAXED);
        name = asked == 1 ? "¿Seguro? ✕ otra vez" : asked == 2 ? "Listo, todo desbloqueado" : name;
    } else if (tab == TAB_GAME && row == ROW_UPDATE) {
        name = Update_Text();
    }
    i = text(x, y + 5, name, ink);
    if ((tab == TAB_VIDEO && row == ROW_MEASURE) || (tab == TAB_GAME && row >= ROW_UNLOCK) ||
        (tab == TAB_PADS && row == ROW_FIGHT_BUTTONS)) {
        text(right - text(0, 0, "✕", 0), y + 5, "✕", at ? COL_INK : COL_DIM);
    } else if (tab == TAB_PADS && row == ROW_PANEL_BUTTONS) {
        char combo[COMBO_TEXT_SIZE];

        if (__atomic_load_n(&sComboStatus, __ATOMIC_RELAXED) == COMBO_LISTEN) {
            choice = kComboPrompt;
        } else {
            unsigned buttons = __atomic_load_n(&sPanelButtons, __ATOMIC_RELAXED);

            combo_text(combo, buttons, 0);
            if (i + 12 + text(0, 0, combo, 0) > right - x) {
                combo_text(combo, buttons, 1);
            }
            choice = combo;
        }
        text(right - text(0, 0, choice, 0), y + 5, choice, ink);
    } else if (kRow[tab][row].most) {
        int v = value(tab, row), least = kRow[tab][row].least, full = kRow[tab][row].most - least;
        if (kRow[tab][row].quarters) {
            snprintf(number, sizeof(number), Panel_Say("%d,%02d"), v / 4, v % 4 * 25);
        } else if (v < 0) {
            snprintf(number, sizeof(number), "Original");
        } else {
            snprintf(number, sizeof(number), "%d %%", v);
        }
        text(right - text(0, 0, number, 0), y + 5, number, ink);
        for (i = 0; i < CELLS; i++) {
            band(right - 84 - (CELLS - i) * 16, y + 10, 18, 16, 1, (v - least) * CELLS > i * full ? mark : field);
        }
    } else {
        if (tab == TAB_VIEW && row == ROW_HUD) {
            choice = kHudName[Port_HudLayout()];
        } else if (tab == TAB_VIEW && row == ROW_MENUS) {
            choice = kMenuName[Panel_MenuLayout()];
        } else if (tab == TAB_VIEW && row == ROW_LANGUAGE) {
            choice = __atomic_load_n(&sEnglish, __ATOMIC_RELAXED) ? "English" : "Español";
        } else if (tab == TAB_VIDEO && row == ROW_TALL) {
            choice = kTallName[tall()];
        }
        if (choice != NULL) {
            i = text(0, 0, choice, 0);
            text(right - 18 - i, y + 5, choice, ink);
            image(right - 8, y + 11, 8, 14, MORE, mark);
            image(right - 36 - i, y + 11, 8, 14, LESS, mark);
        } else {
            int on = row_on(tab, row);
            image(right - 48, y + 6, 12, 24, DISC12, on ? mark : field);
            fill(right - 36, y + 6, 24, 24, on ? mark : field);
            sQuad(right - 12, y + 6, 12, 24, (DISC12 >> 16) + 12, DISC12 & 0xFFFF, 12, 24, on ? mark : field);
            image(on ? right - 21 : right - 45, y + 9, 18, 18, DISC9, at ? COL_BALL : on ? COL_INK : COL_DIM);
            text(right - 58 - text(0, 0, on ? "Sí" : "No", 0), y + 5, on ? "Sí" : "No", on ? ink : at ? COL_INK : COL_DIM);
        }
    }
}

void Panel_Draw(PanelQuad *quad) {
    const int x = LEFT_X + EDGE;
    char meter[64];
    const char *tip;
    int i, w, tx, y = TOP_Y, shown = __atomic_load_n(&sShownRow, __ATOMIC_ACQUIRE), tab, row, comboStatus = COMBO_IDLE, window;
    int fight = __atomic_load_n(&sFightShown, __ATOMIC_RELAXED), body_rows;

    sQuad = quad;
    if (gRsx3dSize[1] == 720) {
        snprintf(meter, sizeof(meter), "%u fps   chip %u.%u ms   %u x 720", sFps, sRsxTenths / 10, sRsxTenths % 10, (unsigned)gRsx3dSize[0]);
    } else {
        snprintf(meter, sizeof(meter), Panel_Say("%u fps   chip %u.%u ms   %u líneas"), sFps, sRsxTenths / 10, sRsxTenths % 10, (unsigned)gRsx3dSize[1]);
    }
    if (shown < 0) {
        notice_draw();
        if (Measure_Text(0, meter, sizeof(meter))) {
            int line = 0;

            do {
                int row = 94 + line * 34;
                fill(LEFT_X, row, 430, 34, COL_BLUE);
                text(LEFT_X + 12, row + 4, meter, COL_TEXT);
            } while (Measure_Text(++line, meter, sizeof(meter)));
        } else if (sMeter && !gPs3Measure) {
            band(LEFT_X, 630, text(0, 0, meter, 0) + 36, BAND, 0, 0x14285FB0u);
            text(LEFT_X + 12, 635, meter, COL_TEXT);
        }
        return;
    }
    tab = shown / ROWS_MOST;
    row = shown % ROWS_MOST;
    body_rows = tab == TAB_PADS ? ROWS_PADS : ROWS_GAME;
    tip = kRow[tab][row].tip;
    fill(LEFT_X, y, WIDTH, HEAD, COL_ORANGE);
    ball(LEFT_X + 14, y + 8);
    big(TITLE, LEFT_X + 72, y + 5, "Ajustes", COL_TEXT);
    text(LEFT_X + WIDTH - EDGE - text(0, 0, meter, 0), y + 18, meter, COL_INK);
    y += HEAD;
    fill(LEFT_X, y, WIDTH, TABS_H, COL_DEEP);
    text(x, y + 9, "L1", COL_DIM);
    text(LEFT_X + WIDTH - EDGE - text(0, 0, "R1", 0), y + 9, "R1", COL_DIM);
    for (w = 0, i = 0; i < TABS; i++) {
        w += big(TAB, 0, 0, kTab[i], 0) + 28;
    }
    tx = LEFT_X + (WIDTH - w) / 2;
    for (i = 0; i < TABS; i++) {
        w = big(TAB, 0, 0, kTab[i], 0) + 28;
        if (i == tab) {
            band(tx, y + 4, w, BAND, 1, COL_ORANGE);
        }
        big(TAB, tx + 14, y + 6, kTab[i], i == tab ? COL_TEXT : COL_DIM);
        tx += w;
    }
    y += TABS_H;
    fill(LEFT_X, y, WIDTH, 10 + body_rows * STEP + 8, COL_BLUE);
    y += 10;
    for (i = 0; i < rows(tab); i++) {
        row_draw(tab, i, row, x, y + i * STEP);
    }
    if (tab == TAB_VIDEO) {
        const char *warning = __atomic_load_n(&sMeasureWarning, __ATOMIC_RELAXED);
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
    if (tab == TAB_PADS && row == ROW_PANEL_BUTTONS) {
        comboStatus = __atomic_load_n(&sComboStatus, __ATOMIC_RELAXED);
        if (comboStatus != COMBO_IDLE) {
            tip = kComboTip[comboStatus];
        }
    }
    y += body_rows * STEP + 8;
    fill(LEFT_X, y, WIDTH, 2 * FONT_LINE + 22, COL_DEEP);
    text(x, y + 8, tip, COL_TEXT);
    if (comboStatus == COMBO_LISTEN) {
        text(x, y + FONT_LINE + 13, "○ solo para cancelar", COL_DIM);
    } else if (tab == TAB_PADS && row == ROW_PANEL_BUTTONS && comboStatus == COMBO_IDLE) {
        text(x, y + FONT_LINE + 13, "Si lo olvidas, mantén ambas palancas pulsadas 3 s.", COL_DIM);
    } else {
        text(x, y + FONT_LINE + 13, "✕ cambiar     ○ cerrar     △ foto", COL_DIM);
    }
    window = Update_Window();
    if (fight >= 0) {
        fight_draw(fight);
    } else if (window != UPDATE_CLOSED) {
        update_draw(window);
    }
}
