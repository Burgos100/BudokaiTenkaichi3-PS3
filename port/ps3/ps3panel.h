/* The panel of settings over the game (ps3panel.c). */
#ifndef PS3PANEL_H
#define PS3PANEL_H
#include <stdint.h>
extern int gPanelFps60; /* wanted: gs_rsx3d.c turns it on or off between two pictures, and says here if it cannot be */
extern int gPanelPhoto; /* the next picture goes to a file */
extern int gPanelFxOff; /* the effects that are off, by the bits of the PC version's fx_off (Port_FxOff) */
extern int gPanelGlow[2]; /* percent: the glow of fighters and beams, and the sky's glare */
int Port_HudLayout(void); /* 0 edges, 1 edges with long life bars, 2 centered */
int Panel_MenuLayout(void); /* 0 stretched, 1 4:3, 2 wide */
void Panel_Init(void);
int Panel_English(void);
const char *Panel_Say(const char *es) __attribute__((format_arg(1))); /* a text of the panel in its language */
enum { PANEL_FONT_CAP = 15, PANEL_FONT_BASE = 19, PANEL_FONT_LINE = 25 };
int Panel_FontLine(const char *text, uint8_t *coverage, unsigned pitch);
int Panel_ApplyScene(void);
void Panel_SceneFailed(int full, int room);
void Panel_PadReset(int socket);
void Panel_Pad(int socket, unsigned char *data);
void Panel_Picture(int pictures); /* a step has put so many on the screen */
enum { PANEL_W = 512, PANEL_H = 256 }; /* its texture, white with an alpha */
void Panel_Texture(uint32_t *argb);
/* In pixels of a screen of 1280 x 720, and in texels from u, v on. */
typedef void PanelQuad(int x, int y, int w, int h, int u, int v, int tw, int th, unsigned rgba);
void Panel_Draw(PanelQuad *quad);
void Panel_Notice(const char *line, int ms); /* over the game: so long, 0 until NULL */
#endif
