#include "ps3tbo_data.h"
#include <string.h>
#include <zlib.h>

/* The BT3D header and BT3T directory are little-endian. The compressed pixels are
   already in the RSX's big-endian byte order. Nothing from the file is cast to a word. */
static uint32_t le32(const uint8_t *p) {
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

int TboArt_ReadDirectory(FILE *fp, TboArtEntry entries[TBO_ART_ENTRIES]) {
    uint8_t header[16], row[12];
    long size;
    uint32_t base, count, end = 8 + TBO_ART_ENTRIES * 12;
    unsigned i;

    if (fseek(fp, 0, SEEK_END) != 0 || (size = ftell(fp)) < (long)sizeof(header) || size > 16 * 1024 * 1024 ||
        fseek(fp, 0, SEEK_SET) != 0 || fread(header, 1, sizeof(header), fp) != sizeof(header) || memcmp(header, "BT3D", 4) != 0) {
        return 0;
    }
    count = le32(header + 4);
    if (count > ((uint32_t)size - sizeof(header)) / 16) {
        return 0;
    }
    base = sizeof(header) + 16 * count;
    if ((uint32_t)size - base < end || fseek(fp, base, SEEK_SET) != 0 || fread(header, 1, 8, fp) != 8 ||
        memcmp(header, "BT3T", 4) != 0 || le32(header + 4) != TBO_ART_ENTRIES) {
        return 0;
    }
    for (i = 0; i < TBO_ART_ENTRIES; i++) {
        TboArtEntry *e = &entries[i];
        uint32_t off, dim;

        if (fread(row, 1, sizeof(row), fp) != sizeof(row)) {
            return 0;
        }
        off = le32(row);
        e->size = le32(row + 4);
        dim = le32(row + 8);
        e->w = (uint16_t)dim;
        e->h = (uint16_t)(dim >> 16);
        e->offset = 0;
        if (i == TBO_CREST || i == TBO_RADAR) {
            if (off != 0 || dim != 0 || e->size != 0) {
                return 0;
            }
            continue;
        }
        if (off != end || e->size == 0 || e->size > (uint32_t)size - base - off ||
            e->w == 0 || e->w > 1920 || e->h == 0 || e->h > 1080 || e->size > compressBound(TboArt_Pitch(e->w) * e->h)) {
            return 0;
        }
        e->offset = base + off;
        end = off + e->size;
    }
    return end == (uint32_t)size - base;
}

int TboArt_ReadPixels(FILE *fp, const TboArtEntry *entry, void *out) {
    uint8_t input[16384], pixels[16384] __attribute__((aligned(16)));
    uint8_t *dst = out;
    uint32_t left = entry->size, expected = TboArt_Pitch(entry->w) * entry->h;
    z_stream stream = {0};
    int status;

    if (left == 0 || fseek(fp, entry->offset, SEEK_SET) != 0 || inflateInit(&stream) != Z_OK) {
        return 0;
    }
    do {
        uint32_t wrote;

        if (stream.avail_in == 0 && left != 0) {
            unsigned size = left < sizeof(input) ? left : sizeof(input);

            if (fread(input, 1, size, fp) != size) {
                status = Z_DATA_ERROR;
                break;
            }
            left -= size;
            stream.next_in = input;
            stream.avail_in = size;
        }
        stream.next_out = pixels;
        stream.avail_out = sizeof(pixels);
        status = inflate(&stream, Z_NO_FLUSH);
        wrote = (uint32_t)(sizeof(pixels) - stream.avail_out);
        if (stream.total_out > expected) {
            status = Z_DATA_ERROR;
            break;
        }
        /* zlib's back references never read from video memory. */
        memcpy(dst, pixels, wrote);
        dst += wrote;
    } while (status == Z_OK);
    inflateEnd(&stream);
    return status == Z_STREAM_END && stream.total_out == expected && stream.avail_in == 0 && left == 0;
}
