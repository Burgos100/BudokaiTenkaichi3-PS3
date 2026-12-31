/*
 * ps3pad.c with a made-up libpad in place of the console's: what each controller says reaches its own player and no
 * other, a controller pulled out, the console's menu, and the motors. Run with port/ps3/padtest.sh.
 */
#include "ps3pad.c"
#include "ps3panel.c"
#include "ps3auto.h"
#include "ps3fightpad.h"
#include <assert.h>

unsigned gPortVBlanks;
static padInfo2 sInfo;
static padData sPad[PD_PORTS];
static padActParam sAct[PD_PORTS];
static int sActs;

int gRsx3dHeight = 448, gRsx3dWidth = 1280, gRsxOptions;
int gPs3Measure, gPs3MeasureReady;
void Measure_Init(void) {}
int Measure_Begin(int test) { (void)test; return 0; }
void Measure_Cancel(void) {}
int Measure_Text(int line, char *text, unsigned size) { (void)line; (void)text; (void)size; return 0; }
uint32_t gRsx3dSize[2] = {512, 448};
static int sUpdateMock;
static s64 sNow;
void Update_Press(void) { sUpdateMock = UPDATE_FOUND; }
void Update_Run(void) {}
const char *Update_Text(void) { return "Buscar"; }
const char *Update_Tip(void) { return ""; }
int Update_Window(void) { return sUpdateMock; }
void Update_Download(void) { sUpdateMock = UPDATE_LOADING; }
void Update_Back(void) { sUpdateMock = UPDATE_CLOSED; }
const char *Update_Version(void) { return "0.2.0"; }
const char *Update_News(int english) {
    return english ? "More detail in English.\nOne\nTwo\nThree\nFour\nFive\nSix\nSeven\nEight\nNine\nTen" :
        "Párrafo en español con una descripción larga que debería seguir en la línea de abajo.\nUno\nDos\nTres\nCuatro\nCinco\nSeis\nSiete\nOcho\nNueve";
}
static int sSaved, sWritten, sSavedWidth = 1280, sSavedHeight = 448, sSavedVideo = 1;
static int sSavedHud, sSavedMenus43, sSavedMenusWide = 1;
static struct { const char *name; int value; } sOther[64]; /* the rest of the settings, by name */
int gPortMusicPercent, gPortSePercent, gPortVoicePercent, gPortStagePercent, gPortMusicFollows;
static int sSpeed, sUnlocks, sAction;
static int sNet, sNetSide, sPausePad, sReplay;
static BattleWork sBattle;
static BtlSeq sSequence;
BtlSeq *gBtlSeq;
BattleWork *Battle_GetWork(void) { return &sBattle; }
s32 BtlSeq_IsFighting(void) { return gBtlSeq->state == BTL_SEQ_FIGHT; }
s32 BtlPause_GetMenuPad(void) { return sPausePad; }
s32 BattleReplay_IsActive(void) { return sReplay; }
void Port_AudioRefresh(void) {}
void Port_GameSpeedSet(int percent) { sSpeed = percent; }
static int sSpanishThere;
int Port_SpanishThere(void) { return sSpanishThere; }
int Port_UnlockAll(void) { sUnlocks++; return 1; }
int Port_NetActive(void) { return sNet; }
int Port_NetMe(void) { return sNetSide; }
void *BtlChar_FindByObjId(int objId) { return objId == 0 ? &sAction : NULL; }
int BtlAct_GetCurrent(void *chr) { return *(int *)chr; }
const char *Port_GamePath(const char *name) { return name; }
s64 sysGetSystemTime(void) { return sNow; }
s32 sysUtilGetSystemParamInt(s32 param, s32 *value) { assert(param == SYSUTIL_SYSTEMPARAM_ID_LANG); *value = SYSUTIL_LANG_SPANISH; return 0; }
int Port_Setting(const char *name, int def) {
    if (strcmp(name, "scene_height") == 0) {
        return sSavedHeight;
    }
    if (strcmp(name, "scene_width") == 0) {
        return sSavedWidth;
    }
    if (strcmp(name, "video_mode") == 0) {
        return sSavedVideo;
    }
    if (strcmp(name, "hud_layout") == 0) {
        return sSavedHud;
    }
    if (strcmp(name, "menus_43") == 0) {
        return sSavedMenus43;
    }
    if (strcmp(name, "menus_wide") == 0) {
        return sSavedMenusWide;
    }
    for (int i = 0; i < 64 && sOther[i].name != NULL; i++) {
        if (strcmp(name, sOther[i].name) == 0) {
            return sOther[i].value;
        }
    }
    return def;
}
void Port_SettingSave(const char *name, int value) {
    if (strcmp(name, "scene_width") == 0) {
        sSavedWidth = value;
    } else if (strcmp(name, "scene_height") == 0) {
        sSavedHeight = value;
    } else if (strcmp(name, "video_mode") == 0) {
        sSavedVideo = value;
    } else if (strcmp(name, "hud_layout") == 0) {
        sSavedHud = value;
    } else if (strcmp(name, "menus_43") == 0) {
        sSavedMenus43 = value;
    } else if (strcmp(name, "menus_wide") == 0) {
        sSavedMenusWide = value;
    } else {
        int i = 0;
        while (sOther[i].name != NULL && strcmp(name, sOther[i].name) != 0) {
            i++;
        }
        assert(i < 63);
        sOther[i].name = name;
        sOther[i].value = value;
    }
    sSaved = value;
}
void Port_SettingsWrite(void) { sWritten++; }
void Port_DiagPanel(const char *setting, int on) { (void)setting; (void)on; }
void Port_Ps3VideoTimes(uint64_t *waitNs, uint64_t *rsxNs, uint32_t *pictures) { *waitNs = *rsxNs = *pictures = 0; }
s32 ioPadInit(u32 max) { assert(max == PD_PORTS); return 0; }
s32 ioPadGetInfo2(padInfo2 *info) { *info = sInfo; return 0; }
s32 ioPadClearBuf(u32 port) { (void)port; return 0; }
s32 ioPadSetPortSetting(u32 port, u32 setting) { (void)port; assert(setting == 2); return 0; }
s32 ioPadGetData(u32 port, padData *data) { *data = sPad[port]; sPad[port].len = 0; return 0; } /* (told once) */
u32 ioPadSetActDirect(u32 port, padActParam *act) { sAct[port] = *act; sActs++; return 0; }

/* The bits a pad says are down in a frame that is idle but for them, and what the game is told of it. */
static void no_quad(int x, int y, int w, int h, int u, int v, int tw, int th, unsigned rgba) {
    (void)x; (void)y; (void)w; (void)h; (void)u; (void)v; (void)tw; (void)th; (void)rgba;
}

static void window_quad(int x, int y, int w, int h, int u, int v, int tw, int th, unsigned rgba) {
    no_quad(x, y, w, h, u, v, tw, th, rgba);
    assert(x >= WINDOW_X && x + w <= WINDOW_X + WINDOW_W);
    assert(y >= WINDOW_Y && y + h <= WINDOW_Y + WINDOW_H && (y + h) * 480 / 720 <= 426);
}

/* What the draw thread does, with time enough for the television. */
static int apply_scene(void) {
    int i, r = 0;
    for (i = 0; i < SCENE_REST; i++) {
        r |= Panel_ApplyScene();
    }
    return r;
}

static unsigned told(int socket, unsigned bits) {
    unsigned char d[18] = {(unsigned char)~(bits >> 8), (unsigned char)~bits, 1, 2, 3, 4};
    Panel_Pad(socket, d);
    apply_scene();
    assert(d[2] == 1 || (d[2] == 0x80 && d[0] == 0xFF && d[1] == 0xFF));
    return ((unsigned)(d[0] << 8 | d[1]) ^ 0xFFFF) | (d[2] == 1 ? 0 : 0x10000); /* bit 16: the game does not have the pad */
}

static unsigned told_buttons(int socket, unsigned buttons) {
    unsigned result = told(socket, ((buttons & 0xFF) << 8) | (buttons >> 8));

    return (result & 0x10000) | ((result & 0xFF) << 8) | ((result >> 8) & 0xFF);
}

static void update_window(void) {
    char title[96];
    int i, lang;

    told_buttons(0, PANEL_DEFAULT); told_buttons(0, 0);
    sTab = TAB_GAME; sRow = ROW_UPDATE;
    told_buttons(0, PAD_LEFT); told_buttons(0, 0);
    assert(!Update_Window());
    told_buttons(0, PAD_CROSS); told_buttons(0, 0);
    assert(Update_Window() == UPDATE_FOUND && news_lines(Update_News(sEnglish), 0, 0) > WINDOW_ROWS);
    for (i = 0; i < 20; i++) {
        told_buttons(0, PAD_DOWN); told_buttons(0, 0);
    }
    assert(sUpdateScroll == news_lines(Update_News(sEnglish), 0, 0) - WINDOW_ROWS);
    told_buttons(0, PAD_UP); told_buttons(0, 0);
    assert(sUpdateScroll == news_lines(Update_News(sEnglish), 0, 0) - WINDOW_ROWS - 1);
    sQuad = window_quad;
    for (lang = 0; lang < 2; lang++) {
        sEnglish = lang;
        snprintf(title, sizeof(title), Panel_Say("Actualización %s a %s"), "12345.12345.123", "12345.12345.123");
        assert(span(0, 0, title, NULL, 4, 0) <= WINDOW_W - 2 * EDGE);
        for (i = UPDATE_FOUND; i <= UPDATE_FAILED; i++) {
            update_draw(i);
        }
        assert(news_lines("AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA", 0, 1) > 1);
    }
    sEnglish = 0;
    told_buttons(0, PAD_CIRCLE); told_buttons(0, 0);
    assert(sOpen && !Update_Window() && sUpdateScroll == 0);
    told_buttons(0, PAD_CROSS); told_buttons(0, 0); told_buttons(0, PAD_CROSS);
    assert(Update_Window() == UPDATE_LOADING);
    told_buttons(0, 0); told_buttons(0, PAD_CIRCLE); told_buttons(0, 0);
    assert(sOpen && Update_Window() == UPDATE_LOADING);
    sUpdateMock = UPDATE_DONE;
    told_buttons(0, PAD_CIRCLE); told_buttons(0, 0);
    assert(sOpen && !Update_Window());
    told_buttons(0, PAD_CIRCLE); told_buttons(0, 0);
    assert(!sOpen);
}

/* From the row `from` of the open tab to `to`, and then so many presses. */
static void press(int from, int to, unsigned bits, int times) {
    for (; from < to; from++) {
        told(0, 0); told(0, 0x4000);
    }
    assert(sRow == to);
    while (times-- > 0) {
        told(0, 0); told(0, bits);
    }
}

/* A text of the panel: in English it has to be another one. */
static int wide(const char *es) {
    assert(!sEnglish || Panel_Say(es) != es);
    return text(0, 0, es, 0);
}

/* What the panel says fits in it, in the language it is in. */
static void fits(void) {
    enum { ROOM = WIDTH - 2 * EDGE };
    int tab, row, i, w;

    for (tab = w = 0; tab < TABS; tab++) {
        w += big(TAB, 0, 0, kTab[tab], 0) + 28;
        assert(Panel_Say(kTab[tab]) != kTab[tab] || !sEnglish);
        for (row = 0; row < kRows[tab]; row++) {
            int control = kRow[tab][row].most ? 84 + CELLS * 16 : 58 + text(0, 0, "Sí", 0);
            if (tab == TAB_VIEW && row == ROW_LANGUAGE) {
                assert(wide(kRow[tab][row].tip) <= ROOM && wide(kNoSpanish) <= ROOM);
                continue;
            }
            if (tab == TAB_PADS && row == ROW_PANEL_BUTTONS) {
                int label = wide(kRow[tab][row].name) + 12;
                char combo[COMBO_TEXT_SIZE];

                combo_text(combo, 0xFFFF, 0);
                assert(label + text(0, 0, combo, 0) > ROOM);
                combo_text(combo, 0xFFFF, 1);
                assert(label + text(0, 0, combo, 0) <= ROOM);
                assert(label + wide(kComboPrompt) <= ROOM);
                for (i = COMBO_LISTEN; i <= COMBO_DPAD; i++) {
                    assert(wide(kComboTip[i]) <= ROOM);
                }
                for (i = 0; i < (int)(sizeof(kPanelButton) / sizeof(kPanelButton[0])); i++) {
                    if (kPanelButton[i].bit & (PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT | PAD_SQUARE | PAD_TRIANGLE | PAD_CIRCLE)) {
                        wide(kPanelButton[i].name);
                    }
                }
            }
            for (i = 0; tab == TAB_VIDEO && row == ROW_TALL && i < TALL_COUNT; i++) {
                control = text(0, 0, kTallName[i], 0) + 36 > control ? text(0, 0, kTallName[i], 0) + 36 : control;
            }
            for (i = 0; tab == TAB_VIEW && row == ROW_HUD && i < HUD_LAYOUTS; i++) {
                control = wide(kHudName[i]) + 36 > control ? wide(kHudName[i]) + 36 : control;
            }
            assert(wide(kRow[tab][row].name) + control + 12 <= ROOM);
            assert(kRow[tab][row].tip[0] == '\0' || wide(kRow[tab][row].tip) <= ROOM);
        }
    }
    assert(w <= WIDTH - 2 * (EDGE + text(0, 0, "R1", 0)));
    assert(72 + big(TITLE, 0, 0, "Ajustes", 0) + 12 + text(0, 0, "60 fps   chip 33.3 ms   1280 x 720", 0) + EDGE <= WIDTH);
    for (i = 0; i < (int)(sizeof(kEnglish) / sizeof(kEnglish[0])); i++) {
        assert(text(0, 0, kEnglish[i][sEnglish], 0) <= ROOM);
    }
    assert(TOP_Y + HEAD + TABS_H + 10 + ROWS_MOST * STEP + 8 + 2 * FONT_LINE + 22 <= 700);
}

static void fight_fits(void) {
    int lang, row, button;
    const int room = WINDOW_W - 2 * EDGE;

    sQuad = window_quad;
    for (lang = 0; lang < 2; lang++) {
        sEnglish = lang;
        for (row = 0; row < FIGHT_COUNT; row++) {
            for (button = 0; button < FIGHT_COUNT; button++) {
                assert(span(0, 0, Panel_Say(kFightAction[row]), NULL, WINDOW_TEXT, 0) + 20 +
                       span(0, 0, Panel_Say(kFightButton[button]), NULL, WINDOW_TEXT, 0) <= room);
            }
        }
        for (row = 0; row < FIGHT_MENU_ROWS * 2 * (FIGHT_TIMEOUT + 1); row++) {
            fight_draw(row);
        }
        assert(span(0, 0, Panel_Say("L1 / R1 jugador     ✕ elegir     ○ volver"), NULL, WINDOW_TEXT, 0) + 20 +
               span(0, 0, Panel_Say("Más arriba y abajo"), NULL, WINDOW_TEXT, 0) <= room);
    }
    sEnglish = 0;
}

/* The measuring row is only there with the console's log (test_console_log). */
static void measure_row(void) {
    int tab = sTab, row = sRow;

    sTab = TAB_VIDEO;
    sRow = 0;
    told(0, 0); told(0, 0x1000);
    assert(!sMeasureRow && sRow == ROW_METER);
    sMeasureRow = 1;
    told(0, 0); told(0, 0x4000); told(0, 0);
    assert(sRow == ROW_MEASURE);
    sMeasureRow = 0;
    sTab = tab;
    sRow = row;
}

/* The rows that are only a setting, from the tab TAB_VIEW on; then everything the panel says fits in it, in both languages. */
static void settings(void) {
    press(1, 2, 0x8000, 12); /* the glow, down to nothing and no further; the glare up */
    press(2, 3, 0x2000, 11);
    assert(gPanelGlow[0] == 0 && gPanelGlow[1] == 200);
    told(0, 0); told(0, 8);
    assert(sTab == TAB_SOUND && gPortMusicPercent == 100 && gPortVoicePercent == 100 && !gPortMusicFollows);
    press(0, 1, 0x8000, 3);
    assert(gPortSePercent == 70 && gPortVoicePercent == 70 && gPortStagePercent == 70 && gPortMusicPercent == 100);
    press(1, 2, 0x2000, 2);
    press(2, 4, 0x40, 1);
    assert(gPortSePercent == 70 && gPortVoicePercent == 90 && gPortStagePercent == 70 && gPortMusicFollows);
    told(0, 0); told(0, 8);
    assert(sTab == TAB_GAME && !row_on(TAB_GAME, 0) && !row_on(TAB_GAME, 1) && row_on(TAB_GAME, 3));
    press(0, 0, 0x2000, 1);
    press(0, 1, 0x8000, 1);
    assert(Port_Setting("tech_zcounter2", 0) == 1 && Port_Setting("tech_bombardment", 0) == 1);
    press(1, 2, 0x2000, 7);
    assert(sSpeed == 114 && Port_Setting("game_speed", 100) == 114);
    press(2, 3, 0x40, 1);
    assert(Port_Setting("save_quick", 1) == 0);
    press(3, ROW_UNLOCK, 0x40, 1); /* asked, and left */
    assert(sUnlock == 1 && sUnlocks == 0);
    told(0, 0); told(0, 0x1000);
    assert(sUnlock == 0);
    press(ROW_UNLOCK - 1, ROW_UNLOCK, 0x40, 2);
    assert(sUnlock == 2 && sUnlocks == 1);
    told(0, 0); told(0, 8);
    press(0, 0, 0x40, 1);
    press(0, 1, 0x8000, 9);
    assert(sTab == TAB_PADS && Port_ClashSquare() && Port_ClashSquareX() == 4);
    told(0, 0); told(0, 0x2000);
    assert(Port_ClashSquareX() == 6); /* never 5 */
    press(1, 2, 0x8000, 5);
    press(2, 4, 0x2000, 1);
    assert(Port_Setting("vibration_p1_strength", 100) == 50 && Port_Setting("deadzone_p1_ls", -1) == 0);
    sQuad = &no_quad;
    told(0, 0); told(0, 4); told(0, 0); told(0, 4); told(0, 0); told(0, 4); /* to the language, and back to the last tab */
    assert(sTab == TAB_VIEW);
    measure_row();
    fits();
    press(0, ROW_SPANISH, 0x40, 1); /* without the Spanish text the row stays at No and saves nothing */
    assert(!row_on(TAB_VIEW, ROW_SPANISH) && Port_Setting("spanish", 7) == 7);
    sSpanishThere = 1;
    assert(row_on(TAB_VIEW, ROW_SPANISH));
    press(ROW_SPANISH, ROW_SPANISH, 0x40, 1);
    assert(!row_on(TAB_VIEW, ROW_SPANISH) && Port_Setting("spanish", 7) == 0);
    press(ROW_SPANISH, ROW_LANGUAGE, 0x40, 1);
    assert(sEnglish && Port_Setting("panel_english", 0) == 1 && strcmp(Panel_Say("Ajustes"), "Settings") == 0);
    fits();
    told(0, 0); told(0, 0x8000);
    assert(!sEnglish && Port_Setting("panel_english", 1) == 0 && strcmp(Panel_Say("Ajustes"), "Ajustes") == 0);
    told(0, 0); told(0, 8); told(0, 0); told(0, 8); told(0, 0); told(0, 8);
}

static void pad_settings(int socket, unsigned char *data) {
    pad_sticks(socket, data);
    pad_clash(socket, data);
}

/* What the panel's settings do to a frame (they stand as settings() left them): Square in a clash, 6 quarters a press, and
   the first player's left stick with a round deadzone of nothing; not the second player, nor outside a clash. */
static void pad_rules(void) {
    static const unsigned char down[18] = {0xFF, 0x7F, 0x80, 0x80, 0x80, 0x80, [13] = 0x55};
    unsigned char d[18];
    int i, held = 0;

    memcpy(d, down, 18); pad_settings(0, d);
    assert(memcmp(d, down, 18) == 0);
    sAction = 0x130;
    for (i = 0; i < 8; i++) { /* four presses at 1.5: six directions, never two in a frame, and Square is not seen */
        memcpy(d, down, 18);
        d[1] = i & 1 ? 0xFF : 0x7F;
        d[13] = i & 1 ? 0 : 0x55;
        if (i == 0) { /* held into the clash: no press */
            pad_settings(0, d);
            memcpy(d, down, 18); d[1] = 0xFF; pad_settings(0, d);
            memcpy(d, down, 18);
        }
        pad_settings(0, d);
        assert(d[1] == 0xFF && d[13] == 0);
        held += d[4] != 0x80 || d[5] != 0x80;
    }
    assert(held == 6);
    memcpy(d, down, 18); pad_settings(1, d);
    assert(memcmp(d, down, 18) == 0);
    sAction = 0;
    memcpy(d, down, 18); d[4] = 0xFF; pad_settings(0, d);
    assert(d[4] == 0xFF && d[5] == 0x80);
    memcpy(d, down, 18); d[4] = 0x90; pad_settings(0, d);
    assert(d[4] > 178 && d[4] < 200); /* past the game's own deadzone at once */
    sAct[0].large_motor = 0;
    Port_PadVibrate(0, 0, 127);
    assert(sAct[0].large_motor > 120 && sAct[0].large_motor < 130); /* half of it */
    Port_PadVibrate(0, 0, 0);
}

static void panel(void) {
    int i;

    Panel_Init();
    assert(told(0, 0x40) == 0x40 && told(0, 0) == 0 && gPanelFps60 == 0);
    assert(told(0, 0x0400) == 0x0400 && told(0, 0x0600) == 0x10000);       /* opens */
    assert(told(1, 0x80) == 0x10000 && told(1, 0) == 0x10000);              /* nobody plays */
    assert(told(0, 0) == 0x10000 && told(0, 0x40) == 0x10000 && gPanelFps60 == 1 && sSaved == 1);
    assert(told(0, 0x40) == 0x10000 && gPanelFps60 == 1);                   /* held: once */
    told(0, 0x4000); told(0, 0); told(0, 0x2000);
    assert(gRsx3dHeight == 576 && sSaved == 576);
    told(0, 0); told(0, 0x2000);
    assert(gRsx3dHeight == 720 && gRsx3dWidth == 960 && sSaved == 720 && sSavedWidth == 960);
    told(0, 0); told(0, 0x2000);
    assert(gRsx3dHeight == 720 && gRsx3dWidth == 0 && tall() == TALL_WIDE && sSavedHeight == 720 && sSavedWidth == 0);
    told(0, 0); told(0, 0x2000);
    assert(gRsx3dHeight == 720 && gRsx3dWidth == 1280 && sSaved == 1280);
    told(0, 0); told(0, 0x2000);
    assert(gRsx3dHeight == 1080 && gRsx3dWidth == 1920 && sSavedVideo == 2 && sSavedHeight == 1080 && sSavedWidth == 1920);
    told(0, 0); told(0, 0x8000);
    assert(tall() == TALL_1280 && sSavedVideo == 1 && sSavedHeight == 720 && sSavedWidth == 1280);
    told(0, 0); told(0, 0x2000);
    assert(gRsx3dHeight == 1080 && gRsx3dWidth == 1920 && sSaved == 1080 && sSavedWidth == 1920);
    told(0, 0); told(0, 0x2000);
    assert(gRsx3dHeight == 0 && gRsx3dWidth == 1280 && sSaved == 0);
    told(0, 0); told(0, 0x8000);
    assert(gRsx3dHeight == 1080 && gRsx3dWidth == 1920 && sSaved == 1080);
    told(0, 0); told(0, 0x8000);
    assert(gRsx3dHeight == 720 && gRsx3dWidth == 1280 && sSaved == 720);
    told(0, 0); told(0, 0x2000);
    assert(tall() == TALL_1920 && gRsx3dHeight == 1080);
    told(0, 0); told(0, 0x2000);
    assert(gRsx3dHeight == 0 && sSaved == 0);
    told(0, 0); told(0, 0x8000); told(0, 0); told(0, 0x8000); told(0, 0); told(0, 0x8000); told(0, 0); told(0, 0x8000);
    assert(gRsx3dHeight == 720 && gRsx3dWidth == 960 && sSaved == 960);
    told(0, 0); told(0, 0x8000);
    assert(gRsx3dHeight == 576 && gRsx3dWidth == 1280 && sSaved == 576 && sSavedWidth == 1280);
    told(0, 0); told(0, 0x4000); told(0, 0); told(0, 0x40);
    assert(gRsxOptions == RSX_SMOOTH && sSaved == 1);
    told(0, 0); told(0, 8);                                                 /* R1: the other tab, from its first row */
    assert(sTab == 1 && sRow == 0);
    for (i = 0; i < 5 + ROWS_FX; i++) { /* up, past the first to the last */
        told(0, 0); told(0, 0x1000);
    }
    told(0, 0); told(0, 0x40);
    assert(sRow == 3 && Port_FxOff(8) && !Port_FxOff(16) && sSaved == 8);
    told(0, 0); told(0, 8);
    assert(sTab == TAB_VIEW && sRow == ROW_HUD && Port_HudLayout() == 0 && Panel_MenuLayout() == 2);
    told(0, 0); told(0, 0x2000);
    assert(Port_HudLayout() == 1 && sSavedHud == 1);
    told(0, 0); told(0, 0x2000);
    assert(Port_HudLayout() == 2 && sSavedHud == 2);
    told(0, 0); told(0, 0x2000);
    assert(Port_HudLayout() == 0 && sSavedHud == 0);
    told(0, 0x4000); told(0, 0x2000);
    assert(sRow == ROW_MENUS && Panel_MenuLayout() == 0 && !sSavedMenus43 && !sSavedMenusWide);
    told(0, 0); told(0, 0x2000);
    assert(Panel_MenuLayout() == 1 && sSavedMenus43 && !sSavedMenusWide);
    told(0, 0); told(0, 0x2000);
    assert(Panel_MenuLayout() == 2 && !sSavedMenus43 && sSavedMenusWide);
    settings();
    told(0, 0); told(0, 8); /* the last tab wraps to the first */
    assert(sTab == TAB_VIDEO);
    told(0, 0); told(0, 4); /* L1 wraps back */
    assert(sTab == TAB_PADS);
    while (sTab != TAB_FX) {
        told(0, 0); told(0, 4);
    }
    told(0, 0); told(0, 4); told(0, 0); told(0, 0x4000); told(0, 0); told(0, 0x8000); /* L1, and back to 448 */
    assert(sTab == 0 && gRsx3dHeight == 448 && sWritten == 0);
    told(0, 0);
    assert(told(0, 0x20) == 0x10000 && sWritten == 1 && sShownRow == -1);     /* closes; the circle is not for the game */
    assert(told(0, 0x20) == 0x10000 && told(0, 0) == 0 && told(0, 0x20) == 0x20 && told(1, 0x80) == 0x10000 && told(1, 0) == 0);
}

static void panel_failed_1080(void) {
    gRsx3dHeight = sSavedHeight = 720;
    gRsx3dWidth = sSavedWidth = 1280;
    sSavedVideo = 1;
    Panel_Init();
    row_turn(ROW_TALL, 1);
    assert(tall() == TALL_1920 && gRsx3dHeight == 720 && sSavedVideo == 2 && sSavedHeight == 1080);
    row_turn(ROW_TALL, 1); /* passing by 1080: the television keeps its mode */
    assert(Panel_ApplyScene() && gRsx3dHeight == 0);
    row_turn(ROW_TALL, -1);
    assert(!Panel_ApplyScene() && gRsx3dHeight == 0);
    assert(apply_scene() && gRsx3dHeight == 1080 && gRsx3dWidth == 1920);

    gRsx3dHeight = 720;
    gRsx3dWidth = 1280;
    Panel_SceneFailed(1, 1);
    assert(tall() == TALL_1280 && sSceneWarning != NULL && sSavedVideo == 2);
    assert(text(0, 0, sSceneWarning, 0) <= WIDTH - 36);
    row_turn(ROW_TALL, 1);
    assert(apply_scene() && gRsx3dHeight == 1080 && sSceneWarning == NULL);
    row_turn(ROW_TALL, -1);
    assert(apply_scene() && gRsx3dHeight == 720 && sSavedVideo == 1 && sSavedHeight == 720);
}

static void panel_buttons(void) {
    const unsigned combo = PAD_L1 | PAD_R1 | PAD_TRIANGLE;
    const unsigned longCombo = PAD_CIRCLE | PAD_CROSS | PAD_SQUARE | PAD_L2 | PAD_UP;
    int i, writes = sWritten;
    char name[COMBO_TEXT_SIZE];
    static const int invalid[] = {0, PAD_UP, PAD_L3, PAD_UP | PAD_RIGHT, PANEL_DPAD, PAD_LSTICK_LEFT | PAD_L1, -1};

    combo_text(name, sPanelButtons, 0);
    assert(strcmp(name, "L3 + R3") == 0);
    assert(told_buttons(0, PANEL_DEFAULT) == 0x10000 && sOpen);
    told_buttons(0, 0); told_buttons(0, PAD_L1);
    assert(sTab == TAB_PADS);
    press(0, ROW_PANEL_BUTTONS, 0x40, 1);
    assert(sComboStatus == COMBO_LISTEN);
    told_buttons(0, PAD_CROSS); told_buttons(0, 0);
    assert(sComboStatus == COMBO_LISTEN && sCapturePeak == 0);
    told_buttons(0, PAD_L1); told_buttons(1, PAD_SQUARE);
    told_buttons(0, PAD_L1 | PAD_R1); told_buttons(0, combo);
    told_buttons(0, PAD_R1 | PAD_SQUARE);
    assert(Port_Setting("panel_buttons", 0) == 0 && sComboStatus == COMBO_LISTEN);
    told_buttons(0, 0);
    assert(Port_Setting("panel_buttons", 0) == (int)combo && sComboStatus == COMBO_IDLE);
    combo_text(name, sPanelButtons, 0);
    assert(strcmp(name, "L1 + R1 + Triángulo") == 0);
    assert(sTab == TAB_PADS && sRow == ROW_PANEL_BUTTONS && !gPanelPhoto);

    told_buttons(0, PAD_L1); told_buttons(0, PAD_L1 | PAD_R1);
    assert(sOpen && sTab == TAB_PADS && sRow == ROW_PANEL_BUTTONS);
    assert(told_buttons(0, combo | PAD_UP) == 0x10000 && !sOpen && sWritten == writes + 1 && !gPanelPhoto);
    assert(told_buttons(0, PAD_TRIANGLE | PAD_UP) == 0x10000 && told_buttons(0, 0) == 0);
    assert(told_buttons(1, PAD_SQUARE) == 0x10000 && told_buttons(1, 0) == 0);
    Panel_Init();
    assert(told_buttons(1, PAD_L1 | PAD_R1) == (PAD_L1 | PAD_R1) && !sOpen);
    assert(told_buttons(1, combo | PAD_UP) == 0x10000 && sOpen);
    told_buttons(1, 0);
    assert(sTab == TAB_PADS && sRow == ROW_PANEL_BUTTONS && !gPanelPhoto);
    told_buttons(1, PAD_CIRCLE);
    assert(!sOpen && told_buttons(1, 0) == 0);
    told_buttons(0, 0);
    assert(told_buttons(0, PAD_L3) == PAD_L3 && !sOpen);
    assert(told_buttons(0, PANEL_DEFAULT | PAD_SQUARE) == (PANEL_DEFAULT | PAD_SQUARE) && !sOpen); /* the game changes teammate with them */
    sNow += PANEL_RESCUE_US - 1;
    assert(told_buttons(0, PANEL_DEFAULT) == PANEL_DEFAULT && !sOpen);
    assert(told_buttons(1, PANEL_DEFAULT) == PANEL_DEFAULT && !sOpen); /* each pad must hold both buttons itself */
    told_buttons(0, 0);
    sNow++;
    assert(told_buttons(0, PANEL_DEFAULT) == PANEL_DEFAULT && !sOpen); /* releasing a click restarts the timer */
    sNow += PANEL_RESCUE_US - 1;
    assert(told_buttons(0, PANEL_DEFAULT) == PANEL_DEFAULT && !sOpen);
    assert(told_buttons(1, PANEL_DEFAULT) == 0x10000 && sOpen);
    assert(sOpen && sTab == TAB_PADS && sRow == ROW_PANEL_BUTTONS);
    told_buttons(0, 0); told_buttons(1, 0);

    told_buttons(0, PAD_CROSS); told_buttons(0, 0);
    told_buttons(0, PAD_TRIANGLE); told_buttons(0, 0);
    assert(sComboStatus == COMBO_SINGLE && sPanelButtons == combo && !gPanelPhoto);
    sNow += 2500000;
    told_buttons(0, 0);
    assert(sComboStatus == COMBO_IDLE);
    told_buttons(0, PAD_CROSS); told_buttons(0, 0);
    sNow += 4999999;
    told_buttons(0, 0);
    assert(sComboStatus == COMBO_LISTEN);
    sNow++;
    told_buttons(0, 0);
    assert(sComboStatus == COMBO_TIMEOUT && sPanelButtons == combo);
    told_buttons(0, PAD_CROSS); told_buttons(0, 0);
    told_buttons(0, PANEL_DPAD); told_buttons(0, 0);
    assert(sComboStatus == COMBO_DPAD && Port_Setting("panel_buttons", 0) == (int)combo);

    told_buttons(0, PAD_CROSS); told_buttons(0, 0);
    told_buttons(0, PAD_CIRCLE); told_buttons(0, 0);
    assert(sOpen && sComboStatus == COMBO_IDLE && sPanelButtons == combo);

    told_buttons(0, PAD_CROSS); told_buttons(0, 0);
    told_buttons(0, PAD_CIRCLE); told_buttons(0, longCombo); told_buttons(0, 0);
    assert(sComboStatus == COMBO_IDLE && sPanelButtons == longCombo && Port_Setting("panel_buttons", 0) == (int)longCombo);
    Panel_Init();
    assert(sPanelButtons == longCombo);

    told_buttons(0, PAD_CROSS); told_buttons(0, 0);
    told_buttons(0, PAD_CROSS | PAD_CIRCLE); told_buttons(0, 0); told_buttons(0, 0);
    assert(sOpen && sPanelButtons == (PAD_CROSS | PAD_CIRCLE) && sTab == TAB_PADS && sRow == ROW_PANEL_BUTTONS);
    told_buttons(0, PAD_CIRCLE);
    assert(sOpen);
    assert(told_buttons(0, PAD_CIRCLE | PAD_CROSS) == 0x10000 && !sOpen);
    told_buttons(0, 0); told_buttons(0, PAD_CIRCLE | PAD_CROSS); told_buttons(0, 0);
    assert(sOpen && sCapturePad < 0);
    told_buttons(0, PAD_CIRCLE); told_buttons(0, 0);
    assert(!sOpen);

    for (i = 0; i < (int)(sizeof(invalid) / sizeof(invalid[0])); i++) {
        Port_SettingSave("panel_buttons", invalid[i]);
        Panel_Init();
        assert(sPanelButtons == PANEL_DEFAULT);
        told_buttons(0, PANEL_DEFAULT);
        assert(sOpen);
        told_buttons(0, 0); told_buttons(0, PANEL_DEFAULT); told_buttons(0, 0);
        assert(!sOpen);
    }
}

/* So many seconds of a scene that takes the RSX `fixed` us and `pixels` more at the smallest size: the steps over two
   blanks, and the changes of size. jerk: one step in so many is a slow one, at any size. */
static void scene(AutoSize *a, uint64_t *now, int seconds, uint32_t fixed, uint32_t pixels, int jerk, int *late, int *moves) {
    static const uint32_t kPixels[3] = {100, 257, 402}; /* 512 x 448, 1024 x 576, 1280 x 720 */
    uint32_t before = 0;
    int i;

    for (i = *late = *moves = 0; i < seconds * 30; i++, *now += 33367) { /* a step's time is known in the next */
        uint32_t us = fixed + pixels * kPixels[a->size] / 100u * (uint32_t)(95 + i * 7 % 11) / 100u;
        int was = a->size;
        *late += us > 33000;
        us = jerk && i % jerk == 0 ? 60000 : us;
        *moves += Auto_Step(a, *now, before != 0 ? before : us, 1) != was;
        before = us;
    }
}

/* Test 9 logs the resize time and some RSX reports, with gaps. Fill the gaps with representative steps and, just
   before each drop, a second late or doubled report where its cost is missing. The sizes are checked through Auto_Step. */
static void resize_traces(void) {
    static const struct {
        uint64_t grown, shrunk;
        uint32_t ratio, before;
        unsigned steps;
        uint32_t us[9];
    } traces[] = {
        {305593000, 305926000, 157, 15459, 9, {15459, 25600, 25600, 25600, 25600, 25600, 25600, 34942, 34942}},
        {333050000, 333299000, 156, 12725, 6, {12725, 25600, 25600, 36505, 35171, 65808}},
    };
    unsigned i, j;

    for (i = 0; i < sizeof(traces) / sizeof(traces[0]); i++) {
        uint64_t now = traces[i].grown;
        AutoSize a = {.times = {traces[i].ratio, 145}, .wait = AUTO_WAIT, .since = now - 2000000};
        AutoSize old = a;

        assert(Auto_Step(&a, now, traces[i].before, 1) == 1);
        assert(Auto_Step(&old, now, traces[i].before, 0) == 1);
        for (j = 0; j < traces[i].steps; j++) {
            now = traces[i].grown + (traces[i].shrunk - traces[i].grown) * (j + 1) / traces[i].steps;
            assert(Auto_Step(&a, now, traces[i].us[j], 1) == 1);
            assert(Auto_Step(&old, now, traces[i].us[j], 0) == (j + 1 < traces[i].steps));
        }
        assert(a.times[0] == traces[i].ratio);
        for (j = 0; j < 12; j++) {
            assert(Auto_Step(&a, now += 33367, 25600, 1) == 1);
        }
        assert(a.times[0] == (traces[i].ratio + 25600 * 100u / traces[i].before) / 2);
        assert(Auto_Step(&a, now += 33367, 65808, 1) == 1); /* late, alone */
        assert(Auto_Step(&a, now += 33367, 25600, 1) == 1);
        assert(Auto_Step(&a, now += 33367, 25600, 1) == 1);
        assert(Auto_Step(&a, now += 33367, 37466, 1) == 1); /* 206.113 and 206.161 from the heavier stretch */
        assert(Auto_Step(&a, now += 33367, 37930, 1) == 1);
        assert(Auto_Step(&a, now += 33367, 37930, 1) == 0); /* if the load persists */
        printf("size trace %llu ms: old drops, stable holds; sustained load drops in three steps\n",
               (unsigned long long)traces[i].grown / 1000);
    }
}

static void size_resume(void) {
    static const uint32_t burst[] = {37000, 37000, 26000, 37000};
    AutoSize a = {.size = 1, .moved = -1, .slow = 3, .sum = 25000, .steps = 1, .was = 15000,
                  .grown = 500000, .wait = 6000, .times = {155, 145}};
    uint64_t now = 3000000;
    unsigned i;

    Auto_Resume(&a, now, 0, 1);
    assert(a.since == now && a.wait == AUTO_WAIT && a.times[0] == 155);
    assert(a.slow == 0 && a.sum == 0 && a.steps == 0 && a.moved == 0 && a.was == 0 && a.grown == 0);
    for (i = 0; i < AUTO_GROW_REPORTS; i++) {
        assert(Auto_Step(&a, now += 33367, 37000, 1) == 1);
    }
    for (i = 0; i < sizeof(burst) / sizeof(burst[0]); i++) {
        assert(Auto_Step(&a, now += 33367, burst[i], 1) == (i < 3));
    }

    Auto_Resume(&a, now, 1, 1);
    assert(Auto_Step(&a, now += 33367, 37000, 1) == 1 && a.slow == 0); /* pending fixed-size report */
    assert(Auto_Step(&a, now += 33367, 37000, 1) == 1 && a.slow == 1);
    Auto_Resume(&a, now, 2, 1);
    assert(a.skip == AUTO_SHRINK_REPORTS && a.slow == 0);
    puts("size resume: discard reports from fixed size; three late in four cause a drop");
}

static void sizes(void) {
    static AutoSize a;
    uint64_t now = 1000000;
    int late, moves;

    scene(&a, &now, 10, 3000, 3000, 0, &late, &moves);   /* light: the largest, in a few seconds */
    printf("size %d, late %d, moves %d\n", a.size, late, moves);
    assert(a.size == 2 && late == 0 && moves == 2);
    scene(&a, &now, 120, 8000, 8000, 0, &late, &moves);  /* 28 ms at 576, 39 at 720 */
    printf("size %d, late %d, moves %d\n", a.size, late, moves);
    assert(a.size == 1 && late <= 24 && moves <= 12);
    scene(&a, &now, 120, 10000, 14000, 0, &late, &moves); /* fits only at 448 */
    printf("size %d, late %d, moves %d\n", a.size, late, moves);
    assert(a.size == 0 && late <= 12 && moves <= 6);
    scene(&a, &now, 20, 40000, 1000, 0, &late, &moves);  /* at none: it does not go on trying */
    assert(a.size == 0 && moves == 0);
    scene(&a, &now, 60, 3000, 3000, 20, &late, &moves);  /* light again, with a jerk now and then */
    printf("size %d, late %d, moves %d\n", a.size, late, moves);
    assert(a.size == 2);
}

/* A scene whose pair takes `us` at 1280, nearly all of it by the width, for so many steps. The times are known two steps
   later. wave: the load comes and goes. late: the pairs over the two blanks; least and moves: the widths. */
static void across(WideSize *a, int steps, uint32_t us, uint32_t wave, int jerk, int *late, int *moves, uint32_t *least) {
    static uint32_t took[2];
    int i;

    for (i = *late = *moves = 0, *least = WIDE_MOST; i < steps; i++) {
        uint32_t was = a->width != 0 ? a->width : WIDE_MOST, load = us + (i / 45 % 2) * wave, now = load / 10 + load * 9 / 10 * was / WIDE_MOST;
        now = now * (uint32_t)(97 + i * 7 % 7) / 100;
        *late += now > 33367;
        now = jerk && i % jerk == 0 ? 60000 : now;
        *moves += Wide_Step(a, took[0]) != was;
        assert(a->width >= WIDE_LEAST && a->width <= WIDE_MOST && a->width % 16 == 0);
        *least = a->width < *least ? a->width : *least;
        took[0] = took[1];
        took[1] = now;
    }
}

static void widths(void) {
    static const struct { uint32_t us, wave; int jerk, late, moves; uint32_t least, most; } k[] = {
        {27000, 0, 0, 0, 0, 1280, 1280},      /* fits: whole */
        {27000, 0, 40, 0, 0, 1280, 1280},     /* a hitch now and then is not the picture's */
        {31000, 0, 0, 0, 0, 1280, 1280},      /* what is expected of the Slim */
        {38000, 0, 0, 8, 8, 960, 1120},       /* test 12's: narrower, and it stays so */
        {29000, 12000, 0, 60, 50, 960, 1280}, /* blows: a second and a half in two */
        {60000, 0, 0, 900, 1, 960, 960},      /* does not fit in any: it does not go on trying */
        {25000, 0, 0, 0, 1, 960, 1280}};      /* and it comes back */
    WideSize a = {0};
    unsigned i;

    for (i = 0; i < sizeof(k) / sizeof(k[0]); i++) {
        int late, moves;
        uint32_t least;
        across(&a, 900, k[i].us, k[i].wave, k[i].jerk, &late, &moves, &least);
        printf("width: %u +%u us at 1280: late %d of 900, moves %d, least %u, ends at %u\n", k[i].us, k[i].wave, late, moves, least, a.width);
        fflush(stdout);
        assert(late <= k[i].late && moves <= k[i].moves && least >= k[i].least && a.width <= k[i].most);
    }
    assert(a.width == WIDE_MOST);
}

static void size_growth(void) {
    uint64_t now = 3000000;
    AutoSize a = {.since = now - AUTO_WAIT * 1000u, .wait = AUTO_WAIT, .times = {180, 145}};
    unsigned i;

    assert(Auto_Step(&a, now, 37000, 1) == 0);
    assert(Auto_Step(&a, now += 33367, 37000, 1) == 0);
    assert(Auto_Step(&a, now += 33367, 13000, 1) == 1);
    for (i = 0; i < AUTO_GROW_REPORTS; i++) {
        assert(Auto_Step(&a, now += 33367, 26000, 1) == 1);
    }
    assert(Auto_Step(&a, now += 33367, 37000, 1) == 1);
}

static void raw_pad(unsigned char *data, unsigned buttons, int x, int y) {
    pad_idle(data);
    data[0] = (unsigned char)~buttons;
    data[1] = (unsigned char)~(buttons >> 8);
    data[2] = x;
    data[3] = y;
}

static void fight_pad(void) {
    static const unsigned char kRight[4][2] = {{128, 0}, {128, 255}, {0, 128}, {255, 128}};
    unsigned char raw[18], got[18];
    int i;

    Port_SettingSave("deadzone_p1_ls", -1);
    Port_SettingSave("deadzone_p1_rs", -1);
    Port_SettingSave("deadzone_p2_ls", -1);
    Port_SettingSave("deadzone_p2_rs", -1);
    raw_pad(sLast[1], 0, 128, 128);
    Port_PadRead(1, got); /* release what was held when the panel last closed */
    Port_ClashSquareSet(0);
    for (i = 0; i < FIGHT_COUNT; i++) {
        Pad_FightReset(0);
        Pad_FightSwap(0, FIGHT_HIT, i);
        Pad_FightInit();
        assert(Pad_FightButton(0, FIGHT_HIT) == i && Pad_FightButton(0, i) == FIGHT_HIT);
        if (i < FIGHT_RS_UP) {
            raw_pad(got, kFightInput[i].bit, 128, 128);
        } else {
            raw_pad(got, 0, kRight[i - FIGHT_RS_UP][0], kRight[i - FIGHT_RS_UP][1]);
        }
        assert(Pad_FightCapture(got) == i + 1);
        if (kFightInput[i].pressure) {
            got[kFightInput[i].pressure] = 77;
        }
        fight_remap(0, got);
        assert(pad_buttons(got) == PAD_SQUARE && got[2] == 128 && got[3] == 128);
        assert(got[13] == (kFightInput[i].pressure ? 77 : 255));
        raw_pad(got, PAD_SQUARE, 128, 128);
        got[13] = 94;
        fight_remap(0, got);
        assert(pad_buttons(got) == kFightInput[i].bit);
        if (i >= FIGHT_RS_UP) {
            assert(fight_stick(got) == i && got[13] == 0);
        } else if (kFightInput[i].pressure) {
            assert(got[kFightInput[i].pressure] == 94);
        }
    }
    Pad_FightSwap(1, FIGHT_DASH, FIGHT_GUARD);
    Port_SettingSave("fight_p1_1", -1);
    Pad_FightInit();
    assert(Pad_FightButton(0, FIGHT_HIT) == FIGHT_HIT && Pad_FightButton(1, FIGHT_DASH) == FIGHT_GUARD);
    Pad_FightReset(0);
    Port_SettingSave("fight_p1_2", 0); /* repeated indices */
    Pad_FightInit();
    assert(Pad_FightButton(0, FIGHT_RISE) == FIGHT_RISE);
    Pad_FightReset(0);
    Port_SettingSave("fight_p1_3", 0xFFFFF); /* indices out of range */
    Pad_FightInit();
    assert(Pad_FightButton(0, FIGHT_RS_RIGHT) == FIGHT_RS_RIGHT);
    Pad_FightReset(0);
    Pad_FightReset(1);

    Pad_FightSwap(0, FIGHT_HIT, FIGHT_RS_LEFT);
    Pad_FightSwap(0, FIGHT_CHARGE, FIGHT_WAVE);
    Pad_FightSwap(0, FIGHT_BLAST, FIGHT_GUARD);
    raw_pad(raw, PAD_L1 | PAD_CIRCLE | PAD_START | PAD_UP, 128, 128);
    raw[4] = 89; raw[5] = 230; raw[6] = 95; raw[11] = 44; raw[14] = 32;
    memcpy(sLast[0], raw, 18);
    assert(Port_PadRead(0, got) == 18 && memcmp(got, raw, 18) == 0); /* title / character selection */
    sBattle.running = 1;
    gBtlSeq = &sSequence;
    sSequence.state = BTL_SEQ_READY;
    assert(Port_PadRead(0, got) == 18 && memcmp(got, raw, 18) == 0);
    sSequence.state = BTL_SEQ_FIGHT;
    sReplay = 1;
    assert(Port_PadRead(0, got) == 18 && memcmp(got, raw, 18) == 0);
    sReplay = 0;
    sBattle.flags = BATTLE_FLAG_PAUSE | BATTLE_FLAG_PAUSE_MENU;
    assert(Port_PadRead(0, got) == 18 && memcmp(got, raw, 18) == 0);
    sNet = 1; sNetSide = sPausePad = 1;
    sBattle.flags = BATTLE_FLAG_PAUSE_MENU;
    assert(Port_PadRead(0, got) == 18 && memcmp(got, raw, 18) == 0); /* our online pause */
    sNetSide = 0;
    assert(Battle_PadFights()); /* the remote player has a menu, our pad still fights */
    sNet = 0;
    sBattle.flags = 0;
    assert(Port_PadRead(0, got) == 18 && pad_buttons(got) == (PAD_L2 | PAD_TRIANGLE | PAD_START | PAD_UP));
    assert(got[4] == 89 && got[5] == 230 && got[6] == 95 && got[10] == 44 && got[11] == 0 && got[16] == 32);
    memcpy(sLast[1], raw, 18);
    assert(Port_PadRead(1, got) == 18 && memcmp(got, raw, 18) == 0);

    Pad_FightSwap(0, FIGHT_SWITCH, FIGHT_DASH);
    Pad_FightSwap(0, FIGHT_FORM, FIGHT_RISE);
    raw_pad(sLast[0], PAD_CROSS | PAD_R1, 128, 128);
    assert(Port_PadRead(0, got) == 18 && pad_buttons(got) == PANEL_DEFAULT && !sOpen);

    Port_ClashSquareSet(1);
    sAction = 0x130;
    Port_ClashSquareXSet(9);
    raw_pad(sLast[0], 0, 0, 128); /* the new physical input for Square counts in a clash */
    assert(Port_PadRead(0, got) == 18 && pad_buttons(got) == 0 && got[13] == 0);
    assert(got[4] == 0 || got[4] == 255 || got[5] == 0 || got[5] == 255);
    raw_pad(sLast[0], 0, 128, 128); /* a press owes more than itself when the pause opens: nothing of it is left after */
    Port_PadRead(0, got);
    raw_pad(sLast[0], 0, 0, 128);
    Port_PadRead(0, got);
    sBattle.flags = BATTLE_FLAG_PAUSE | BATTLE_FLAG_PAUSE_MENU;
    raw_pad(sLast[0], 0, 128, 128);
    for (int i = 0; i < 4; i++) {
        assert(Port_PadRead(0, got) == 18 && memcmp(got, sLast[0], 18) == 0);
    }
    sBattle.flags = 0;
    assert(Port_PadRead(0, got) == 18 && got[2] == 128 && got[3] == 128 && got[4] == 128 && got[5] == 128);
    raw_pad(sLast[0], PANEL_DEFAULT, 128, 128);
    assert(Port_PadRead(0, got) == 18 && sOpen && pad_buttons(got) == 0);
    raw_pad(sLast[0], 0, 128, 128);
    Port_PadRead(0, got);
    raw_pad(sLast[0], PAD_CIRCLE, 128, 128);
    Port_PadRead(0, got);
    assert(!sOpen);
    raw_pad(sLast[0], 0, 128, 128);
    Port_PadRead(0, got);
    gBtlSeq = NULL; sBattle.running = 0; sAction = 0;
    Pad_FightReset(0);
    Pad_FightReset(1);
}

static void fight_panel(void) {
    unsigned char frame[18];

    told_buttons(0, PANEL_DEFAULT); told_buttons(0, 0);
    sTab = TAB_PADS; sRow = ROW_FIGHT_BUTTONS;
    told_buttons(0, PAD_CROSS); told_buttons(0, 0);
    assert(sFightMenu && sFightPlayer == 0 && sFightRow == FIGHT_GUARD);
    told_buttons(0, PAD_CROSS);
    assert(sFightPad == 0 && sFightWait);
    raw_pad(frame, 0, 128, 128); Panel_Pad(0, frame);
    raw_pad(frame, 0, 128, 255); Panel_Pad(0, frame);
    assert(sFightPad == 0 && sFightPicked == FIGHT_RS_DOWN + 1);
    raw_pad(frame, 0, 128, 128); Panel_Pad(0, frame);
    assert(sFightPad < 0 && Pad_FightButton(0, FIGHT_GUARD) == FIGHT_RS_DOWN &&
           Pad_FightButton(0, FIGHT_RS_DOWN) == FIGHT_GUARD);
    told_buttons(0, PAD_R1); told_buttons(0, 0);
    assert(sFightPlayer == 1 && Pad_FightButton(1, FIGHT_GUARD) == FIGHT_GUARD);
    raw_pad(frame, PAD_CROSS, 128, 128); Panel_Pad(1, frame);
    raw_pad(frame, 0, 128, 128); Panel_Pad(1, frame);
    raw_pad(frame, PAD_SQUARE, 128, 128); Panel_Pad(1, frame);
    raw_pad(frame, 0, 128, 128); Panel_Pad(1, frame);
    assert(Pad_FightButton(1, FIGHT_GUARD) == FIGHT_HIT && Pad_FightButton(1, FIGHT_HIT) == FIGHT_GUARD);
    told_buttons(0, PAD_UP); told_buttons(0, 0);
    assert(sFightRow == FIGHT_COUNT);
    combo_save(PAD_TRIANGLE | PAD_L2);
    told_buttons(0, PAD_CROSS); told_buttons(0, 0);
    assert(Pad_FightButton(1, FIGHT_GUARD) == FIGHT_GUARD && Pad_FightButton(0, FIGHT_GUARD) == FIGHT_RS_DOWN);
    assert(sPanelButtons == PANEL_DEFAULT && Port_Setting("panel_buttons", 0) == PANEL_DEFAULT);
    told_buttons(0, PAD_CIRCLE); told_buttons(0, 0);
    assert(sOpen && !sFightMenu);
    told_buttons(0, PAD_CIRCLE); told_buttons(0, 0);
    assert(!sOpen);
    fight_fits();
}

static int sWidest, sLowest, sQuads;
static void notice_quad(int x, int y, int w, int h, int u, int v, int tw, int th, unsigned rgba) {
    (void)u; (void)v; (void)tw; (void)th; (void)rgba;
    assert(x >= 0 && y >= 0);
    sWidest = x + w > sWidest ? x + w : sWidest;
    sLowest = y + h > sLowest ? y + h : sLowest;
    sQuads++;
}

/* What the online game says over the picture: whole, inside the screen, and gone in its time. */
static void notices(void) {
    s64 now = sNow;

    sQuad = notice_quad;
    Panel_Notice("Las dos partidas dejaron de coincidir: cada uno puede estar viendo un combate distinto.\nIda y vuelta: ~40 ms", 8000);
    notice_draw();
    assert(sQuads > 80 && sWidest <= 1280 && sLowest <= 640);
    Panel_Notice(NULL, 0); /* the end of a wait does not take a notice with it */
    sQuads = 0; notice_draw(); assert(sQuads > 0);
    sNow += 8000001; sQuads = 0; notice_draw(); assert(sQuads == 0);
    Panel_Notice("Conectando con tu rival...", 0);
    sNow += 60000000; notice_draw(); assert(sQuads > 0);
    Panel_Notice(NULL, 2500);
    sNow += 2000000; sQuads = 0; notice_draw(); assert(sQuads > 0);
    sNow += 600000; sQuads = 0; notice_draw(); assert(sQuads == 0);
    Panel_Notice("", 0); notice_draw(); assert(sQuads == 0);
    Panel_Notice(NULL, 0);
    sNow = now;
}

int main(void) {
    static const unsigned char idle[6] = {0xFF, 0xFF, 0x80, 0x80, 0x80, 0x80};
    unsigned char a[18], b[18];

    assert(!Port_PadConnected(0) && !Port_PadConnected(1) && !Port_PadRead(0, a));
    sInfo.port_status[0] = sInfo.port_status[1] = 1;
    assert(Port_PadConnected(0) && Port_PadConnected(1) && !Port_PadConnected(2));
    assert(Port_PadRead(0, a) == 18 && memcmp(a, idle, 6) == 0); /* nothing said yet */

    sPad[0].len = sPad[1].len = 24;
    sPad[0].BTN_CROSS = 1; sPad[0].BTN_UP = 1; sPad[0].ANA_L_H = 0x12; sPad[0].ANA_L_V = 0x34; sPad[0].ANA_R_H = 0x56; sPad[0].ANA_R_V = 0x78;
    sPad[1].BTN_SQUARE = 1; sPad[1].BTN_START = 1; sPad[1].ANA_L_H = 0xFF; sPad[1].PRE_SQUARE = 0x9A;
    assert(Port_PadRead(0, a) == 18 && Port_PadRead(1, b) == 18);
    /* the bits of include/sys/pad.h, 0 = down; right x, y, left x, y; the pressures from right on, square the 8th */
    assert(a[0] == (0xFF & ~0x10) && a[1] == (0xFF & ~0x40) && a[2] == 0x56 && a[3] == 0x78 && a[4] == 0x12 && a[5] == 0x34);
    assert(b[0] == (0xFF & ~0x08) && b[1] == (0xFF & ~0x80) && b[4] == 0xFF && b[6 + 7] == 0x9A);
    assert(Port_PadRead(0, a) == 18 && a[1] == (0xFF & ~0x40)); /* nothing new: still held */

    sInfo.info = 1; /* the console's menu: nothing is held, not after it either */
    assert(Port_PadRead(0, a) == 18 && memcmp(a, idle, 6) == 0);
    sInfo.info = 0;
    assert(Port_PadRead(0, a) == 18 && memcmp(a, idle, 6) == 0);

    Port_PadVibrate(1, 0, 127); Port_PadVibrate(1, 0, 127);
    assert(sActs == 1 && sAct[1].large_motor == 255 && sAct[1].small_motor == 0 && sAct[0].large_motor == 0);
    sInfo.port_status[1] = 0; /* pulled out while it shook, and back: it is told again */
    assert(!Port_PadConnected(1) && Port_PadConnected(0));
    Port_PadVibrate(1, 1, 127);
    assert(sActs == 1);
    sInfo.port_status[1] = 1;
    assert(Port_PadConnected(1) && Port_PadRead(1, b) == 18 && memcmp(b, idle, 6) == 0);
    Port_PadVibrate(1, 1, 127);
    assert(sActs == 2 && sAct[1].large_motor == 255 && sAct[1].small_motor == 1);
    motors_off();
    assert(sActs == 3 && sAct[1].large_motor == 0 && sAct[1].small_motor == 0);
    panel();
    pad_rules();
    notices();
    panel_failed_1080();
    sizes();
    resize_traces();
    size_resume();
    size_growth();
    widths();
    panel_buttons();
    update_window();
    fight_pad();
    fight_panel();
    puts("ps3pad: ok");
    return 0;
}
