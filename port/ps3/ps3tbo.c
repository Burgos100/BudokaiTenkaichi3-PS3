/* Online menu art and lines of text, kept only while mode 80 is on screen. */
#include "ps3tbo.h"
#include "ps3tbo_data.h"
#include "ps3panel.h"
#include "ps3_config.h"
#include "menu/tbo_es.h"
#include <stdlib.h>
#include <string.h>

#include "ps3tbo_font.h"

enum { TEXT_MAX = 128, LINE_W = 4096 /* the RSX's largest texture */ };

typedef struct {
    char text[TEXT_MAX];
    uint32_t version, frame;
    uint16_t advance;
    uint8_t kind;
} TboLine;

static struct {
    FILE *file;
    uint32_t *sheet; /* the letters (make_tbo_font.py) */
    uint32_t frame, version;
    TboArtEntry art[TBO_ART_ENTRIES];
    TboLine lines[TBO_TEXT_SLOTS];
} *sUi;
static int sSuspended;

extern void Gs_RenderIdle(void);

int Port_TrLine(const char *original, char *out, int size) {
    unsigned lo = 0, hi = sizeof(kTboSpanish) / sizeof(kTboSpanish[0]);

    if (original == NULL || out == NULL || size <= 0 || Panel_English()) {
        return 0;
    }
    while (lo < hi) {
        unsigned mid = lo + (hi - lo) / 2;
        int order = strcmp(original, kTboSpanish[mid][0]);

        if (order < 0) {
            hi = mid;
        } else if (order > 0) {
            lo = mid + 1;
        } else {
            const char *spanish = kTboSpanish[mid][1];
            int n = 0;

            while (n < size - 1 && spanish[n]) {
                out[n] = spanish[n];
                n++;
            }
            /* Never leave half a UTF-8 character at the end of the string. */
            while (n > 0 && ((unsigned char)spanish[n] & 0xC0) == 0x80) {
                n--;
            }
            out[n] = '\0';
            return 1;
        }
    }
    return 0;
}

int Ps3Tbo_Active(void) { return sUi != NULL; }
int Ps3Tbo_Available(void) { return Gs_Rsx3dReady(); }

int Ps3Tbo_Begin(void) {
    if (sUi != NULL) {
        return 1;
    }
    if (!Ps3Tbo_Available()) {
        return 0;
    }
    Gs_RenderIdle();
    sUi = calloc(1, sizeof(*sUi));
    if (sUi == NULL) {
        return 0;
    }
    sUi->file = fopen(Port_GamePath("EBOOT.BIN.dat"), "rb");
    if (sUi->file != NULL) {
        setvbuf(sUi->file, NULL, _IOFBF, 128 * 1024); /* newlib's own asks a USB stick for 1 KB at a time */
        sUi->sheet = malloc(SHEET_W * SHEET_H * 4);
    }
    if (sUi->sheet == NULL || !TboArt_ReadDirectory(sUi->file, sUi->art) || sUi->art[TBO_ART_FONT].w != SHEET_W ||
        sUi->art[TBO_ART_FONT].h != SHEET_H || !TboArt_ReadPixels(sUi->file, &sUi->art[TBO_ART_FONT], sUi->sheet)) {
        if (sUi->file != NULL) {
            fclose(sUi->file);
        }
        free(sUi->sheet);
        free(sUi);
        sUi = NULL;
        fprintf(stderr, "bt3: online menu artwork missing or invalid\n");
        return 0;
    }
    return 1;
}

void Ps3Tbo_End(void) {
    if (sUi != NULL) {
        Gs_RenderIdle();
        Gs_Rsx3dTboEnd();
        fclose(sUi->file);
        free(sUi->sheet);
        free(sUi);
        sUi = NULL;
    }
}

/* The session saves the menu and jumps to the fight's boot state before the menu loop can exit.
   These resources are native and stay outside the saved game state. */
extern void __real_Port_NetSessionBegin(int role, const char *address, int port);
void __wrap_Port_NetSessionBegin(int role, const char *address, int port) {
    sSuspended = Ps3Tbo_Active();
    Ps3Tbo_End();
    __real_Port_NetSessionBegin(role, address, port);
}

int Ps3Tbo_Resume(void) {
    if (!sSuspended) {
        return 0;
    }
    sSuspended = 0;
    return Ps3Tbo_Begin() ? 1 : -1;
}

/* Called before the game fills in a new list. Keep a slot from being recycled while
   the drawing thread could still have the preceding list that asks for it. */
void Ps3Tbo_TextFrame(void) {
    if (sUi != NULL) {
        sUi->frame++;
    }
}

static const char *translate(const char *text, char out[TEXT_MAX]) {
    return Port_TrLine(text, out, TEXT_MAX) ? out : text;
}

/* The next letter of UTF-8, by its place in kGlyph. */
static unsigned glyph(const char **s) {
    unsigned c = (unsigned char)*(*s)++;

    if (c >= 0x80) {
        c &= c < 0xE0 ? 0x1F : c < 0xF0 ? 0x0F : 0x07;
        while ((**s & 0xC0) == 0x80) {
            c = c << 6 | (*(*s)++ & 0x3F);
        }
        return c > 0xA0 && c < 0x100 ? c - 0xA1 + 95 : '?' - 32;
    }
    return (c < 32 || c == 127 ? '?' : c) - 32;
}

/* How far the pen goes for a line, and its letters into `out`, `w` wide, if there is one. */
static int line_letters(const char *text, int kind, uint32_t *out, int w) {
    int font = kind == 1, pen = 0, x, y;

    while (*text) {
        unsigned g = glyph(&text);
        int cell = kGlyph[font][g].w + 2 * PAD;

        if (pen + cell > LINE_W) {
            break;
        }
        for (y = 0; out != NULL && y < LINE_H; y++) {
            const uint32_t *from = sUi->sheet + (kGlyph[font][g].y + y) * SHEET_W + kGlyph[font][g].x;
            uint32_t *to = out + y * w + pen;

            for (x = 0; x < cell; x++) { /* the outlines of neighbours overlap: the most of each */
                uint32_t a = from[x], b = to[x];
                uint32_t r = (a & 0xFF0000) > (b & 0xFF0000) ? a & 0xFF0000 : b & 0xFF0000;
                uint32_t g8 = (a & 0xFF00) > (b & 0xFF00) ? a & 0xFF00 : b & 0xFF00;

                to[x] = r | g8 | ((a & 0xFF) > (b & 0xFF) ? a & 0xFF : b & 0xFF);
            }
        }
        pen += kGlyph[font][g].w;
    }
    return pen;
}

int PortTbo_TextId(const char *text, int kind) {
    char local[TEXT_MAX];
    TboLine *spare = NULL;
    unsigned i;

    if (sUi == NULL || text == NULL || !*text || kind < 0 || kind > 2) {
        return -1;
    }
    text = translate(text, local);
    for (i = 0; i < TBO_TEXT_SLOTS; i++) {
        TboLine *l = &sUi->lines[i];

        if (l->version && l->kind == kind && strncmp(l->text, text, TEXT_MAX - 1) == 0) {
            l->frame = sUi->frame;
            return TBO_TEXT_BASE + i;
        }
        if (l->version == 0 || sUi->frame - l->frame >= 3) {
            if (spare == NULL || (spare->version && (!l->version || sUi->frame - l->frame > sUi->frame - spare->frame))) {
                spare = l;
            }
        }
    }
    if (spare == NULL) {
        return -1;
    }
    snprintf(spare->text, sizeof(spare->text), "%s", text);
    spare->advance = line_letters(spare->text, kind, NULL, 0);
    spare->kind = kind;
    spare->frame = sUi->frame;
    spare->version = ++sUi->version;
    return TBO_TEXT_BASE + (int)(spare - sUi->lines);
}

static const TboLine *line_get(unsigned id) {
    return sUi != NULL && id - TBO_TEXT_BASE < TBO_TEXT_SLOTS ? &sUi->lines[id - TBO_TEXT_BASE] : NULL;
}

static int line_width(const TboLine *l) { return l->advance + 2 * PAD; }

int PortTbo_TextMeasure(const char *text, int kind) {
    char local[TEXT_MAX];

    return text != NULL && kind >= 0 && kind < 2 ? line_letters(translate(text, local), kind, NULL, 0) * 1000 / CAP : 0;
}

int PortTbo_TextInfo(int id, int what) {
    const TboLine *l = line_get(id);
    int v;

    if (l == NULL || !l->version) {
        return 0;
    }
    switch (what) {
    case 0: v = l->advance; break;
    case 1: v = line_width(l); break;
    case 2: v = LINE_H; break;
    case 3: v = BASE; break;
    case 4: v = PAD; break;
    default: return 0;
    }
    return v * 1000 / CAP;
}

static const TboArtEntry *art_get(unsigned id) {
    if (id - TBO_RADAR_FRAME0 < TBO_RADAR_FRAMES) {
        id = TBO_ART_COUNT + id - TBO_RADAR_FRAME0;
    } else if (id >= TBO_ART_COUNT) {
        return NULL;
    }
    return sUi != NULL && sUi->art[id].size ? &sUi->art[id] : NULL;
}

uint32_t Ps3Tbo_Texture(unsigned id, uint32_t *w, uint32_t *h) {
    const TboArtEntry *a = art_get(id);
    const TboLine *l = line_get(id);

    if (a != NULL) {
        *w = a->w;
        *h = a->h;
        return 1;
    }
    if (l != NULL && l->version) {
        *w = line_width(l);
        *h = LINE_H * (l->kind == 2 ? 1 : 2);
        return l->version;
    }
    return 0;
}

static unsigned mix(unsigned a, unsigned b, unsigned t) { return (a * (255 - t) + b * t + 127) / 255; }

static int line_write(const TboLine *l, uint32_t *out) {
    int w = line_width(l), stride = TboArt_Pitch(w) / 4, x, y;
    uint32_t *letters = calloc(w * LINE_H, 4);

    if (letters == NULL) {
        return 0;
    }
    line_letters(l->text, l->kind, letters, w);
    for (y = 0; y < LINE_H; y++) {
        int shade = y - (BASE - CAP);
        unsigned top;

        shade = shade < 0 ? 0 : shade > CAP ? CAP : shade;
        top = 0xBE - 0x9C * shade / CAP;
        for (x = 0; x < w; x++) {
            uint32_t c = letters[y * w + x];
            unsigned fill = c >> 16 & 0xFF, edge = c >> 8 & 0xFF, rim = c & 0xFF;

            if (l->kind == 2) { /* gold to red, a brown outline and a light rim */
                out[y * stride + x] = (rim * 128 + 127) / 255 << 24 | mix(mix(0xFF, 0x7C, edge), 0xFF, fill) << 16 |
                                      mix(mix(0xEE, 0x30, edge), top, fill) << 8 | mix(mix(0xD8, 0x25, edge), 0x2F, fill);
            } else {
                out[y * stride + x] = (fill * 128 + 127) / 255 << 24 | 0xFFFFFF;
            }
        }
    }
    for (y = 0; l->kind != 2 && y < LINE_H; y++) { /* (apart: video memory is written in order) */
        for (x = 0; x < w; x++) {
            out[(y + LINE_H) * stride + x] = ((letters[y * w + x] >> 8 & 0xFF) * 128 + 127) / 255 << 24 | 0xFFFFFF;
        }
    }
    free(letters);
    return 1;
}

int Ps3Tbo_WriteTexture(unsigned id, void *out) {
    const TboArtEntry *a = art_get(id);
    const TboLine *l = line_get(id);

    return a != NULL ? TboArt_ReadPixels(sUi->file, a, out) : l != NULL && l->version && line_write(l, out);
}
