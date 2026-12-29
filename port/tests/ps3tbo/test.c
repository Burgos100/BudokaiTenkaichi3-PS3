#include <assert.h>
#include <stdlib.h>
#include "ps3tbo_data.h"

int main(int argc, char **argv) {
    TboArtEntry art[TBO_ART_ENTRIES];
    uint32_t *pixels;
    FILE *f;
    unsigned i;

    assert(argc == 3);
    f = fopen(argv[1], "rb");
    assert(f != NULL && TboArt_ReadDirectory(f, art));
    for (i = 0; i < TBO_ART_ENTRIES; i++) {
        if (i == TBO_CREST || i == TBO_RADAR) {
            assert(art[i].size == 0);
            continue;
        }
        pixels = malloc(TboArt_Pitch(art[i].w) * art[i].h);
        assert(pixels != NULL && TboArt_ReadPixels(f, &art[i], pixels));
        if (i == TBO_BG) {
            assert(art[i].w == 1280 && art[i].h == 720);
            assert(pixels[0] == 0x802758F3u);
            assert(pixels[511 * (TboArt_Pitch(art[i].w) / 4) + 713] == 0x80647B3Cu);
        }
        if (i == TBO_ART_COUNT || i == TBO_ART_ENTRIES - 1) {
            assert(art[i].w == 110 && art[i].h == 124);
        }
        free(pixels);
    }
    fclose(f);
    f = fopen(argv[2], "rb");
    assert(f != NULL && !TboArt_ReadDirectory(f, art));
    fclose(f);
    puts("TBO art: all textures decoded, big-endian colour verified, no artwork in legacy BT3D");
    return 0;
}
