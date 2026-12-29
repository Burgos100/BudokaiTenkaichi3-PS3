/*
 * What the game and the port call of the parts this version leaves out: each function answers what the PC's own
 * answers with that part off, and does nothing else. Classified one by one, by their callers. A function that is
 * missing everywhere gets a placeholder from port/tools/ps3link.py, which says its name in the log when called:
 * once it is understood it is written, or its answer comes here.
 */
#include <stddef.h>
#include <stdint.h>

/* ---- online play's window and spectators (ui.cpp, headless.c; the rest of it is in the build) ---- */
int Port_NetMenuListed(void) { return 0; } /* Dragon Net Battle, the PC window's own entry: Tenkaichi Budokai Online does it all */
void Port_NetMenuOpen(void) {}
int Port_SpecLineShown(void) { return 1; }
volatile int gPortSpecMenuAsk; /* Esc on the PC's keyboard: here START opens the spectator's menu */

/* ---- the PC's window (gs/ui.cpp, quit_dialog.c, headless.c) ---- */
int gPortOverlayOpen;
int Ui_QuitAsk(void) { return 0; } /* 0: there is no window to ask in. The console's own menu closes the game. */
void Ui_LanguageChosen(const char *locale) { (void)locale; }
void PortQuit_Draw(int vsyncs) { (void)vsyncs; }
void Port_UiSaving(int state) { (void)state; } /* the save icon */

/* ---- the script mods (mods_game.c): the game's own camera ---- */
void PortMods_GameTick(void) {}
void Port_ModsCamera(int side, int objId, int pos, int rot) { (void)side; (void)objId; (void)pos; (void)rot; }
int Port_ModsCamZoom(int side) { (void)side; return 1000; } /* thousandths */
int Port_ModsCamCollide(int side) { (void)side; return 0; }

/* ---- the screen reader (a11y_game.c) ---- */
void PortA11y_GameTick(void) {}
void PortA11y_Say(const char *text, int flags) { (void)text; (void)flags; }
void PortA11y_FontText(int kind, int arg, int flags) { (void)kind; (void)arg; (void)flags; }

/* ---- the PC's settings of the picture and the pad, each at its default (gs/gs_draw.c, gs/gs_input.c) ---- */
void Port_WallMesh(void) {} /* only for in-between pictures */
/* The names of stages and songs added from outside the disc: Ready stays 0, so the menus write them with the game's
   font instead of asking the renderer. */
volatile int gUiNameX, gUiNameY, gUiNameW, gUiNameH, gUiNameIdx = -1, gUiNameReady;
volatile int gUiSongX, gUiSongY, gUiSongW, gUiSongH, gUiSongIdx = -1, gUiSongReady, gUiSongLit;
int gPortStageReplaceCount, gPortReplaceOld[16], gPortReplaceNew[16]; /* BT3_STAGE's replacements */

/* ---- the PC's tests, asked for with environment variables ---- */
int Port_RumbleTest(void) { return 0; }
void Port_ClashLog(int player, const char *what, int fromInput, int total, int frame) {
    (void)player; (void)what; (void)fromInput; (void)total; (void)frame;
}
void Port_SongDebug(int state, int idx, int px, int py, int cx, int cy) {
    (void)state; (void)idx; (void)px; (void)py; (void)cx; (void)cy;
}
uint64_t gDrawVuNs; /* gs_core.c adds its time here for the PC's log */

/* ---- the system ---- */
/* No other disc can be put in: Disc Fusion never finds one of the earlier games' (the port has its modes open). */
int sceCdSearchFile(void *file, const char *name) { (void)file; (void)name; return 0; }
/* PC: where the program's own file is. No such thing here, and its callers then use their other folders. */
long readlink(const char *path, char *out, size_t size) { (void)path; (void)out; (void)size; return -1; }
