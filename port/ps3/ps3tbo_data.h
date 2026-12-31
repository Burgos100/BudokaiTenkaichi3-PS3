#ifndef PS3TBO_DATA_H
#define PS3TBO_DATA_H

#include <stdint.h>
#include <stdio.h>
#include "menu/tbo_art.h"

typedef struct {
    uint32_t offset, size;
    uint16_t w, h;
} TboArtEntry;

#define TBO_ART_FONT (TBO_ART_COUNT + TBO_RADAR_FRAMES) /* the letters (make_tbo_font.py) */
#define TBO_ART_ENTRIES (TBO_ART_FONT + 1)

int TboArt_ReadDirectory(FILE *fp, TboArtEntry entries[TBO_ART_ENTRIES]);
int TboArt_ReadPixels(FILE *fp, const TboArtEntry *entry, void *out);

static inline uint32_t TboArt_Pitch(uint32_t w) { return (w * 4 + 15) & ~15u; }

#endif
