/* Where the time of a display list goes (port/ps3/ps3diag.c writes it into the console test's log): ListPart(p) puts
   the time since the last call down to the part in force, puts p in force and returns the one before. In ticks of the
   processor's timebase, which are read in a few cycles: no division and no system call where there are thousands. */
#ifndef PS3PARTS_H
#define PS3PARTS_H
#include <stdint.h>

enum { PART_VIF, PART_VU, PART_GIF, PART_UPLOAD, PART_HASH, PART_TEXTURE, PART_STATE, PART_CONSTS, PART_VERTS, PART_RSX, PART_BETWEEN,
       PART_WAIT, PART_NONE, PARTS }; /* (RSX: the commands, but for the three before it; BETWEEN: fps60's; NONE: between two lists) */
extern uint64_t gListPart[PARTS], gListPartAt; /* ps3diag.c */
extern int gListPartNow;
/* What there was of it: draws, vertices written for them, words of commands, the GS states worked out; models drawn out of
   video memory, bytes of them read again to see that they are the same, models put there, models that
   changed with no file loaded (mesh_get: there should be none), strips that were not one, and fps60's pictures between */
enum { COUNT_DRAWS, COUNT_VERTS, COUNT_WORDS, COUNT_STATES, COUNT_MESHES, COUNT_SUMMED, COUNT_MADE, COUNT_MOVED, COUNT_STRIPS, COUNT_BETWEEN, COUNT_ROOM,
       COUNT_TEX_BUILT, COUNT_TEX_REPEAT, COUNT_TEX_EVICTED, COUNT_TEX_FAILED, COUNT_EDGE_GLOW, COUNT_GLOW_PAGES, COUNT_BLUR_PAGES,
       COUNT_LOW_LEFT, COUNT_LOW_RIGHT, COUNT_LOW_EXTRA, COUNT_LOW_DIRECT_KPX, COUNT_LOW_SMALL_KPX, COUNT_LOW_MIX_KPX, COUNT_LOW_SHARED,
       COUNT_TEX_BACK, COUNT_TEX_COLOURS, COUNT_TEX_PIXELS, COUNT_TEX_TEXELS, COUNTS }; /* (built again after it was thrown out, for a palette that changed, for its pixels) */
extern uint32_t gListCount[COUNTS]; /* ps3diag.c */
extern void Port_DiagList(int skipped); /* the list has ended: its parts go into the totals */

/* Where the RSX's time for a picture goes: the sections of its commands (gs_rsx3d.c section). IDLE: between the scene, which it
   is given at once, and the rest, which the PPU may not have written yet. */
enum { SEC_STAGE, SEC_FIGHTERS, SEC_PAGES, SEC_COPIES, SEC_FOG, SEC_EDGE, SEC_EFFECTS, SEC_SCALE, SEC_HUD, SEC_IDLE, SEC_LOW, SEC_LAYERS, SEC_BETWEEN, SECS };
extern volatile uint64_t gRsxSecNs[SECS], gRsxSecPixels[SECS]; /* ps3video.c, of */
extern uint32_t gRsxSecDraws[SECS];                            /* ps3diag.c: in all of them */
extern volatile uint32_t gRsxSecPictures;                      /* so many pictures */
extern volatile uint64_t gRsxPairNs; /* matched section samples, only when they had a between */
extern volatile uint32_t gRsxPairs;
extern const char *const gRsxSectionName[SECS];
extern volatile uint64_t gRsxBetweenNs[SECS]; /* the same of the picture between, */
extern volatile uint32_t gRsxBetweenPictures; /* measured in others than those of gRsxSecPictures */

/* What the drawing waited for, in us since the start: the chip to end the last step's pictures, the display to show them;
   and what the chip itself waited for the display, among its commands, and then with none to do. */
struct VideoWaits { uint32_t draw, show, chip, idle; };
extern struct VideoWaits gVideoWaits; /* ps3video.c, the drawing's thread */
/* fps60: the pictures by the blanks of the display that they stayed on it (the last: so many or more), and how often one
   did not stay as long as the one before. The system's flip handler counts them. */
enum { SHOWN = 5 };
extern volatile uint32_t gVideoShown[SHOWN], gVideoUneven;

/* What makes the RSX faster (gs_rsx3d.c options), and with test_rsx_ab=2 three that only say what holds it back. */
enum { RSX_TILE = 1, RSX_SWIZZLE = 2, RSX_CLEAR = 4, RSX_SHORT = 8, RSX_SMOOTH = 16, RSX_NO_TEXTURE = 32, RSX_NO_BLEND = 64, RSX_ONE_PIXEL = 128, RSX_HALVES = 256, RSX_LOW = 512,
       RSX_EDGE_GLOW = 1024, RSX_SHARE_FX = 2048, RSX_FAST_SMOOTH = 4096, RSX_FAST_EDGE = 8192, RSX_SHARE_LOW = 16384, RSX_ONE_SCALE = 32768, RSX_SKIP_Z = 65536, RSX_LOW_MORE = 131072 };
extern int gRsxOptions; /* wanted: from the next picture on */
extern int gRsxRefused; /* of them, what the system did not take */
extern int gRsxUnavailable; /* needs resources that were not reserved at startup */

static inline int ListPart(int p) {
    uint64_t t;
    int was = gListPartNow;

    __asm__ __volatile__("mftb %0" : "=r"(t));
    gListPart[was] += t - gListPartAt;
    gListPartAt = t;
    gListPartNow = p;
    return was;
}
#endif
