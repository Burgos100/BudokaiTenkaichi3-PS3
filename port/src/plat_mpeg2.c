/*
 * The decoder for the game's two movies (DATA/ZS3USOP.PSS, the opening, and ZS3USED.PSS, the ending).
 *
 * They are MPEG-2 program streams with one video stream (the sound is a separate ADX file), 512 x 448, 4:2:0,
 * progressive, frame pictures (ISO/IEC 13818-2). On the original discs every picture is an intra picture. Measured
 * over both files: 2,810 and 4,200 pictures, all of type I, all with intra_dc_precision 0, q_scale_type 1,
 * intra_vlc_format 1, zigzag scan, the default quantiser matrix. The movies of the discs dubbed in Latin America were
 * encoded again, with P and B pictures (one in 15 is of type I) and intra_dc_precision 2: these are decoded too, with
 * the frame prediction that they use. Field prediction, field DCT and dual prime are not (no movie has them): such a
 * slice is left out.
 *
 *   Mpeg2 *Mpeg2_Open(path)          NULL when the file cannot be read
 *   int Mpeg2_Next(m, rgba)          decodes the next picture into width * height * 4 bytes (R, G, B, 255);
 *                                    0 at the end of the stream. rgba NULL: the picture is passed over, undecoded
 *   Mpeg2_Width / Mpeg2_Height       valid after the first Mpeg2_Next
 *   Mpeg2_Close
 *
 * Integer arithmetic only (this file is built with the game's software float like the rest of port/src).
 * Test: gcc -O2 -DMPEG2_TEST port/src/plat_mpeg2.c -o mpeg2test && ./mpeg2test movie.PSS out.yuv [frames]
 *       writes planar 4:2:0 pictures, to be compared with `ffmpeg -i movie.PSS -f rawvideo -pix_fmt yuv420p`.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct Mpeg2 {
    FILE *fp;
    /* the video elementary stream, as far as it has been taken out of the file */
    uint8_t *es;
    size_t esSize, esCap;
    uint8_t pack[65536 + 16];
    int eof;
    /* bit reader over the unit being decoded */
    const uint8_t *p, *end;
    uint64_t bits;
    int nbits;
    /* sequence */
    int width, height, mbw, mbh;
    uint8_t intraMatrix[64]; /* by position in the block (it is transmitted in zigzag order) */
    /* picture */
    int pictureType, dcPrecision, qScaleType, intraVlc, altScan, pictureStructure, framePredFrameDct;
    uint8_t nonIntraMatrix[64];
    int fCode[2][2];            /* [forward, backward][x, y] */
    uint8_t *y, *cb, *cr;       /* the picture being decoded */
    uint8_t *planes;            /* the three pictures, one allocation: */
    uint8_t *past, *next, *b;   /* the two pictures that others are predicted from, and the B pictures' place */
    const uint8_t *show;        /* the picture to be shown now */
    int held;                   /* `next` has not been shown: B pictures go before it */
    int followedBy;             /* the type of the picture after this one, 0 at the end */
    int predicted;              /* the stream has more than I pictures */
    int passOver;               /* the picture will not be seen */
} Mpeg2;

/* ---- tables of the standard ---- */
static const uint8_t kZigzag[64] = {
    0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28,
    35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};
static const uint8_t kAlternate[64] = {
    0, 8, 16, 24, 1, 9, 2, 10, 17, 25, 32, 40, 48, 56, 57, 49, 41, 33, 26, 18, 3, 11, 4, 12, 19, 27, 34, 42, 50, 58, 35, 43,
    51, 59, 20, 28, 5, 13, 6, 14, 21, 29, 36, 44, 52, 60, 37, 45, 53, 61, 22, 30, 7, 15, 23, 31, 38, 46, 54, 62, 39, 47, 55, 63};
static const uint8_t kDefaultIntra[64] = { /* raster order */
    8, 16, 19, 22, 26, 27, 29, 34, 16, 16, 22, 24, 27, 29, 34, 37, 19, 22, 26, 27, 29, 34, 34, 38, 22, 22, 26, 27, 29, 34, 37, 40,
    22, 26, 27, 29, 32, 35, 40, 48, 26, 27, 29, 32, 35, 40, 48, 58, 26, 27, 29, 34, 38, 46, 56, 69, 27, 29, 35, 38, 46, 56, 69, 83};
static const uint8_t kNonLinearScale[32] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 12, 14, 16, 18, 20, 22, 24, 28, 32, 36, 40, 44, 48, 52, 56, 64, 72, 80, 88, 96, 104, 112};

/* DCT coefficients: code (without the sign bit), run, level. Table B-14 and the codes of table B-15 that differ;
   run 64 = end of block, run 65 = escape. */
typedef struct Code { const char *bits; uint8_t run, level; } Code;
static const Code kB14[] = {
    {"10", 64, 0}, {"11", 0, 1}, {"011", 1, 1}, {"0100", 0, 2}, {"0101", 2, 1}, {"00101", 0, 3}, {"00111", 3, 1}, {"00110", 4, 1},
    {"000110", 1, 2}, {"000111", 5, 1}, {"000101", 6, 1}, {"000100", 7, 1}, {"0000110", 0, 4}, {"0000100", 2, 2}, {"0000111", 8, 1},
    {"0000101", 9, 1}, {"000001", 65, 0}, {"00100110", 0, 5}, {"00100001", 0, 6}, {"00100101", 1, 3}, {"00100100", 3, 2},
    {"00100111", 10, 1}, {"00100011", 11, 1}, {"00100010", 12, 1}, {"00100000", 13, 1}, {"0000001010", 0, 7}, {"0000001100", 1, 4},
    {"0000001011", 2, 3}, {"0000001111", 4, 2}, {"0000001001", 5, 2}, {"0000001110", 14, 1}, {"0000001101", 15, 1}, {"0000001000", 16, 1},
    {"000000011101", 0, 8}, {"000000011000", 0, 9}, {"000000010011", 0, 10}, {"000000010000", 0, 11}, {"000000011011", 1, 5},
    {"000000010100", 2, 4}, {"000000011100", 3, 3}, {"000000010010", 4, 3}, {"000000011110", 6, 2}, {"000000010101", 7, 2},
    {"000000010001", 8, 2}, {"000000011111", 17, 1}, {"000000011010", 18, 1}, {"000000011001", 19, 1}, {"000000010111", 20, 1},
    {"000000010110", 21, 1}, {"0000000011010", 0, 12}, {"0000000011001", 0, 13}, {"0000000011000", 0, 14}, {"0000000010111", 0, 15},
    {"0000000010110", 1, 6}, {"0000000010101", 1, 7}, {"0000000010100", 2, 5}, {"0000000010011", 3, 4}, {"0000000010010", 5, 3},
    {"0000000010001", 9, 2}, {"0000000010000", 10, 2}, {"0000000011111", 22, 1}, {"0000000011110", 23, 1}, {"0000000011101", 24, 1},
    {"0000000011100", 25, 1}, {"0000000011011", 26, 1}, {"00000000011111", 0, 16}, {"00000000011110", 0, 17}, {"00000000011101", 0, 18},
    {"00000000011100", 0, 19}, {"00000000011011", 0, 20}, {"00000000011010", 0, 21}, {"00000000011001", 0, 22}, {"00000000011000", 0, 23},
    {"00000000010111", 0, 24}, {"00000000010110", 0, 25}, {"00000000010101", 0, 26}, {"00000000010100", 0, 27}, {"00000000010011", 0, 28},
    {"00000000010010", 0, 29}, {"00000000010001", 0, 30}, {"00000000010000", 0, 31}, {"000000000011000", 0, 32}, {"000000000010111", 0, 33},
    {"000000000010110", 0, 34}, {"000000000010101", 0, 35}, {"000000000010100", 0, 36}, {"000000000010011", 0, 37}, {"000000000010010", 0, 38},
    {"000000000010001", 0, 39}, {"000000000010000", 0, 40}, {"000000000011111", 1, 8}, {"000000000011110", 1, 9}, {"000000000011101", 1, 10},
    {"000000000011100", 1, 11}, {"000000000011011", 1, 12}, {"000000000011010", 1, 13}, {"000000000011001", 1, 14}, {"0000000000010011", 1, 15},
    {"0000000000010010", 1, 16}, {"0000000000010001", 1, 17}, {"0000000000010000", 1, 18}, {"0000000000010100", 6, 3}, {"0000000000011010", 11, 2},
    {"0000000000011001", 12, 2}, {"0000000000011000", 13, 2}, {"0000000000010111", 14, 2}, {"0000000000010110", 15, 2}, {"0000000000010101", 16, 2},
    {"0000000000011111", 27, 1}, {"0000000000011110", 28, 1}, {"0000000000011101", 29, 1}, {"0000000000011100", 30, 1}, {"0000000000011011", 31, 1},
};
/* Table B-15 (intra_vlc_format = 1): these codes; every (run, level) not listed here keeps its B-14 code. */
static const Code kB15[] = {
    {"0110", 64, 0}, {"10", 0, 1}, {"010", 1, 1}, {"110", 0, 2}, {"00101", 2, 1}, {"0111", 0, 3}, {"00111", 3, 1}, {"000110", 4, 1},
    {"00110", 1, 2}, {"000111", 5, 1}, {"0000110", 6, 1}, {"0000100", 7, 1}, {"11100", 0, 4}, {"0000111", 2, 2}, {"0000101", 8, 1},
    {"1111000", 9, 1}, {"000001", 65, 0}, {"11101", 0, 5}, {"000101", 0, 6}, {"1111001", 1, 3}, {"00100110", 3, 2}, {"1111010", 10, 1},
    {"00100001", 11, 1}, {"00100101", 12, 1}, {"00100100", 13, 1}, {"000100", 0, 7}, {"00100111", 1, 4}, {"11111100", 2, 3},
    {"11111101", 4, 2}, {"000000100", 5, 2}, {"000000101", 14, 1}, {"000000111", 15, 1}, {"0000001101", 16, 1}, {"1111011", 0, 8},
    {"1111100", 0, 9}, {"00100011", 0, 10}, {"00100010", 0, 11}, {"00100000", 1, 5}, {"0000001100", 2, 4}, {"11111010", 0, 12},
    {"11111011", 0, 13}, {"11111110", 0, 14}, {"11111111", 0, 15},
};

typedef struct Vlc { uint8_t run, level, len; } Vlc;
static Vlc sVlc[2][65536];
static Vlc sMotion[1024], sPattern[512]; /* the codes of tables B-10 (without the sign) and B-9; run: the value */
static int sVlcReady;

/* Table B-10, the sizes of a motion vector's code, 0..16; table B-9, coded_block_pattern by its codes. */
static const char *const kMotion[17] = {"1", "01", "001", "0001", "000011", "0000101", "0000100", "0000011", "000001011", "000001010",
    "000001001", "0000010001", "0000010000", "0000001111", "0000001110", "0000001101", "0000001100"};
static const char *const kPattern[64] = {"000000001", "01011", "01001", "001101", "1101", "0010111", "0010011", "00011111",
    "1100", "0010110", "0010010", "00011110", "10011", "00011011", "00010111", "00010011",
    "1011", "0010101", "0010001", "00011101", "10001", "00011001", "00010101", "00010001",
    "001111", "00001111", "00001101", "000000011", "01111", "00001011", "00000111", "000000111",
    "1010", "0010100", "0010000", "00011100", "001110", "00001110", "00001100", "000000010",
    "10000", "00011000", "00010100", "00010000", "01110", "00001010", "00000110", "000000110",
    "10010", "00011010", "00010110", "00010010", "01101", "00001001", "00000101", "000000101",
    "01100", "00001000", "00000100", "000000100", "111", "01010", "01000", "001100"};

/* A code into a table looked up with `width` bits. */
static void vlc_put(Vlc *t, int width, const char *bits, int run, int level) {
    int len = (int)strlen(bits), v = 0, i;
    for (i = 0; i < len; i++) {
        v = v << 1 | (bits[i] - '0');
    }
    for (i = 0; i < 1 << (width - len); i++) {
        Vlc *e = &t[(v << (width - len)) + i];
        e->run = (uint8_t)run;
        e->level = (uint8_t)level;
        e->len = (uint8_t)len;
    }
}

static void vlc_add(Vlc *t, const Code *c) { vlc_put(t, 16, c->bits, c->run, c->level); }

static void vlc_init(void) {
    size_t i, k;
    for (i = 0; i < sizeof(kB14) / sizeof(kB14[0]); i++) {
        vlc_add(sVlc[0], &kB14[i]);
    }
    /* B-15: its own codes, and the B-14 code of every pair it does not list */
    for (i = 0; i < sizeof(kB14) / sizeof(kB14[0]); i++) {
        for (k = 0; k < sizeof(kB15) / sizeof(kB15[0]); k++) {
            if (kB15[k].run == kB14[i].run && kB15[k].level == kB14[i].level) {
                break;
            }
        }
        if (k == sizeof(kB15) / sizeof(kB15[0])) {
            vlc_add(sVlc[1], &kB14[i]);
        }
    }
    for (k = 0; k < sizeof(kB15) / sizeof(kB15[0]); k++) {
        vlc_add(sVlc[1], &kB15[k]);
    }
    for (i = 0; i < 17; i++) {
        vlc_put(sMotion, 10, kMotion[i], (int)i, 0);
    }
    for (i = 0; i < 64; i++) {
        vlc_put(sPattern, 9, kPattern[i], (int)i, 0);
    }
    sVlcReady = 1;
}

/* ---- bits ---- */
static void refill(Mpeg2 *m) {
    while (m->nbits <= 56) {
        m->bits |= (uint64_t)(m->p < m->end ? *m->p : 0) << (56 - m->nbits);
        m->p++;
        m->nbits += 8;
    }
}

static uint32_t peek(Mpeg2 *m, int n) {
    if (m->nbits < n) {
        refill(m);
    }
    return (uint32_t)(m->bits >> (64 - n));
}

static void skip(Mpeg2 *m, int n) {
    if (m->nbits < n) {
        refill(m);
    }
    m->bits <<= n;
    m->nbits -= n;
}

static uint32_t get(Mpeg2 *m, int n) {
    uint32_t v = peek(m, n);
    skip(m, n);
    return v;
}

static void start_bits(Mpeg2 *m, const uint8_t *p, const uint8_t *end) {
    m->p = p;
    m->end = end;
    m->bits = 0;
    m->nbits = 0;
}

/* ---- inverse DCT: the fixed-point Chen-Wang transform of the MPEG reference decoder ---- */
#define W1 2841
#define W2 2676
#define W3 2408
#define W5 1609
#define W6 1108
#define W7 565

static void idct_row(int32_t *b) {
    int32_t x0, x1 = b[4] << 11, x2 = b[6], x3 = b[2], x4 = b[1], x5 = b[7], x6 = b[5], x7 = b[3], x8;

    if (!(x1 | x2 | x3 | x4 | x5 | x6 | x7)) {
        b[0] = b[1] = b[2] = b[3] = b[4] = b[5] = b[6] = b[7] = b[0] << 3;
        return;
    }
    x0 = (b[0] << 11) + 128;
    x8 = W7 * (x4 + x5); x4 = x8 + (W1 - W7) * x4; x5 = x8 - (W1 + W7) * x5;
    x8 = W3 * (x6 + x7); x6 = x8 - (W3 - W5) * x6; x7 = x8 - (W3 + W5) * x7;
    x8 = x0 + x1; x0 -= x1;
    x1 = W6 * (x3 + x2); x2 = x1 - (W2 + W6) * x2; x3 = x1 + (W2 - W6) * x3;
    x1 = x4 + x6; x4 -= x6; x6 = x5 + x7; x5 -= x7;
    x7 = x8 + x3; x8 -= x3; x3 = x0 + x2; x0 -= x2;
    x2 = (181 * (x4 + x5) + 128) >> 8; x4 = (181 * (x4 - x5) + 128) >> 8;
    b[0] = (x7 + x1) >> 8; b[1] = (x3 + x2) >> 8; b[2] = (x0 + x4) >> 8; b[3] = (x8 + x6) >> 8;
    b[4] = (x8 - x6) >> 8; b[5] = (x0 - x4) >> 8; b[6] = (x3 - x2) >> 8; b[7] = (x7 - x1) >> 8;
}

static void idct_col(int32_t *b) {
    int32_t x0, x1 = b[8 * 4] << 8, x2 = b[8 * 6], x3 = b[8 * 2], x4 = b[8 * 1], x5 = b[8 * 7], x6 = b[8 * 5], x7 = b[8 * 3], x8;

    if (!(x1 | x2 | x3 | x4 | x5 | x6 | x7)) {
        b[0] = b[8] = b[16] = b[24] = b[32] = b[40] = b[48] = b[56] = (b[0] + 32) >> 6;
        return;
    }
    x0 = (b[0] << 8) + 8192;
    x8 = W7 * (x4 + x5) + 4; x4 = (x8 + (W1 - W7) * x4) >> 3; x5 = (x8 - (W1 + W7) * x5) >> 3;
    x8 = W3 * (x6 + x7) + 4; x6 = (x8 - (W3 - W5) * x6) >> 3; x7 = (x8 - (W3 + W5) * x7) >> 3;
    x8 = x0 + x1; x0 -= x1;
    x1 = W6 * (x3 + x2) + 4; x2 = (x1 - (W2 + W6) * x2) >> 3; x3 = (x1 + (W2 - W6) * x3) >> 3;
    x1 = x4 + x6; x4 -= x6; x6 = x5 + x7; x5 -= x7;
    x7 = x8 + x3; x8 -= x3; x3 = x0 + x2; x0 -= x2;
    x2 = (181 * (x4 + x5) + 128) >> 8; x4 = (181 * (x4 - x5) + 128) >> 8;
    b[8 * 0] = (x7 + x1) >> 14; b[8 * 1] = (x3 + x2) >> 14; b[8 * 2] = (x0 + x4) >> 14; b[8 * 3] = (x8 + x6) >> 14;
    b[8 * 4] = (x8 - x6) >> 14; b[8 * 5] = (x0 - x4) >> 14; b[8 * 6] = (x3 - x2) >> 14; b[8 * 7] = (x7 - x1) >> 14;
}

/* ---- one block: DC difference (intra), coefficients, inverse quantisation, inverse DCT, into the plane ---- */
static int dc_size(Mpeg2 *m, int chroma) {
    uint32_t v = peek(m, 10);
    int size, len;

    if (!chroma) { /* table B-12 */
        if (v < 0x200) { size = v < 0x100 ? 1 : 2; len = 2; }                 /* 00, 01 */
        else if (v < 0x280) { size = 0; len = 3; }                             /* 100 */
        else if (v < 0x300) { size = 3; len = 3; }                             /* 101 */
        else if (v < 0x380) { size = 4; len = 3; }                             /* 110 */
        else { /* 1110, 11110, ...: the number of ones after "111" */
            int ones = 0;
            while (ones < 6 && (v & (0x40 >> ones))) { ones++; }
            if (ones == 6) { /* 111111111 */
                skip(m, 9);
                return 11;
            }
            size = 5 + ones; len = 4 + ones;
        }
    } else { /* table B-13 */
        if (v < 0x300) { size = (int)(v >> 8); len = 2; }                      /* 00, 01, 10 */
        else {
            int ones = 0;
            while (ones < 7 && (v & (0x80 >> ones))) { ones++; }
            if (ones == 7) { /* 1111111110, 1111111111 */
                skip(m, 10);
                return (v & 1) ? 11 : 10;
            }
            size = 3 + ones; len = 3 + ones;
        }
    }
    skip(m, len);
    return size;
}

/* dcPred NULL: not an intra block, added to the prediction that the plane has. */
static int block(Mpeg2 *m, int chroma, int *dcPred, int qscale, uint8_t *dst, int stride) {
    int32_t c[64];
    const uint8_t *scan = m->altScan ? kAlternate : kZigzag, *matrix = dcPred != NULL ? m->intraMatrix : m->nonIntraMatrix;
    const Vlc *table = sVlc[dcPred != NULL ? m->intraVlc : 0];
    int i = -1, sum = 0, half = dcPred == NULL, x, y;

    memset(c, 0, sizeof(c));
    if (dcPred != NULL) {
        int size = dc_size(m, chroma), diff = 0;

        if (size != 0) {
            diff = (int)get(m, size);
            if (diff < 1 << (size - 1)) {
                diff -= (1 << size) - 1;
            }
        }
        *dcPred += diff;
        sum = c[0] = *dcPred * (8 >> m->dcPrecision);
        i = 0;
    }
    for (;;) {
        static const Vlc kFirst = {0, 1, 1}; /* "1": there is no end of block before the first coefficient */
        uint32_t code = peek(m, 16);
        const Vlc *e = i < 0 && code >= 0x8000 ? &kFirst : &table[code];
        int run, level, sign, pos, v;

        if (e->len == 0) {
            return 0; /* not a code: damaged data */
        }
        skip(m, e->len);
        if (e->run == 64) {
            break;
        }
        if (e->run == 65) { /* escape: 6 bits of run, 12 bits of level in two's complement */
            run = (int)get(m, 6);
            level = (int)get(m, 12);
            sign = level >= 2048;
            if (sign) {
                level = 4096 - level;
            }
            if (level == 0) {
                return 0;
            }
        } else {
            run = e->run;
            level = e->level;
            sign = (int)get(m, 1);
        }
        i += run + 1;
        if (i > 63) {
            return 0;
        }
        pos = scan[i];
        v = ((2 * level + half) * matrix[pos] * qscale) / 32;
        if (v > 2047) {
            v = 2047 + sign; /* -2048 is allowed */
        }
        c[pos] = sign ? -v : v;
        sum += c[pos];
    }
    if (c[0] > 2047) { c[0] = 2047; } /* (cannot happen for valid data) */
    if (!(sum & 1)) { /* mismatch control */
        c[63] ^= 1;
    }
    for (y = 0; y < 8; y++) {
        idct_row(&c[y * 8]);
    }
    for (x = 0; x < 8; x++) {
        idct_col(&c[x]);
    }
    for (y = 0; y < 8; y++) {
        for (x = 0; x < 8; x++) {
            int v = c[y * 8 + x] + (half ? dst[y * stride + x] : 0);
            dst[y * stride + x] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
        }
    }
    return 1;
}

/* ---- prediction from another picture ---- */
#define EVERY UINT64_C(0x0101010101010101)

static uint64_t load8(const uint8_t *p) {
    uint64_t v;
    memcpy(&v, p, 8);
    return v;
}

/* (a + b + 1) / 2 of eight bytes at once */
static uint64_t mean(uint64_t a, uint64_t b) { return (a | b) - (((a ^ b) & (EVERY * 0xFE)) >> 1); }

/* Eight columns of a block, from half a sample to the right (hx) and down (hy); `both`: the mean with what is there. */
static void predict8(uint8_t *dst, const uint8_t *src, int stride, int rows, int hx, int hy, int both) {
    uint64_t low = 0, high = 0;
    int y;

    if (hx && hy) {
        uint64_t a = load8(src), b = load8(src + 1);
        low = (a & (EVERY * 3)) + (b & (EVERY * 3));
        high = ((a >> 2) & (EVERY * 63)) + ((b >> 2) & (EVERY * 63));
    }
    for (y = 0; y < rows; y++, src += stride, dst += stride) {
        uint64_t v;
        if (hx && hy) { /* (a + b + c + d + 2) / 4, the two low bits of each byte apart */
            uint64_t a = load8(src + stride), b = load8(src + stride + 1);
            uint64_t low2 = (a & (EVERY * 3)) + (b & (EVERY * 3)), high2 = ((a >> 2) & (EVERY * 63)) + ((b >> 2) & (EVERY * 63));
            v = high + high2 + (((low + low2 + EVERY * 2) >> 2) & (EVERY * 15));
            low = low2;
            high = high2;
        } else {
            v = load8(src);
            if (hx || hy) {
                v = mean(v, load8(src + (hx ? 1 : stride)));
            }
        }
        if (both) {
            v = mean(load8(dst), v);
        }
        memcpy(dst, &v, 8);
    }
}

/* A macroblock at (mbx, row) from the picture `from`, moved by (vx, vy) half samples. */
static void predict(Mpeg2 *m, const uint8_t *from, int mbx, int row, int vx, int vy, int both) {
    int stride = m->mbw * 16, plane, x, y;
    size_t at;

    /* never outside of the picture, which a good stream does not ask for */
    x = mbx * 32 + vx; y = row * 32 + vy;
    vx = (x < 0 ? 0 : x > (m->mbw - 1) * 32 ? (m->mbw - 1) * 32 : x) - mbx * 32;
    vy = (y < 0 ? 0 : y > (m->mbh - 1) * 32 ? (m->mbh - 1) * 32 : y) - row * 32;
    x = mbx * 16 + (vx >> 1); y = row * 16 + (vy >> 1);
    at = (size_t)(row * 16 * stride + mbx * 16);
    predict8(m->y + at, from + y * stride + x, stride, 16, vx & 1, vy & 1, both);
    predict8(m->y + at + 8, from + y * stride + x + 8, stride, 16, vx & 1, vy & 1, both);
    vx /= 2; vy /= 2; /* the colours have half the samples */
    x = mbx * 8 + (vx >> 1); y = row * 8 + (vy >> 1);
    at = (size_t)(row * 8 * (stride >> 1) + mbx * 8);
    from += (size_t)m->mbw * m->mbh * 256;
    for (plane = 0; plane < 2; plane++, from += (size_t)m->mbw * m->mbh * 64) {
        predict8((plane ? m->cr : m->cb) + at, from + y * (stride >> 1) + x, stride >> 1, 8, vx & 1, vy & 1, both);
    }
}

/* One component of a motion vector: its difference with the one before. 0 when it is not a code. */
static int motion(Mpeg2 *m, int fCode, int *v) {
    const Vlc *e = &sMotion[peek(m, 10)];
    int d = e->run, bits = fCode - 1, range;

    if (e->len == 0 || bits < 0 || bits > 8) {
        return 0;
    }
    skip(m, e->len);
    range = 16 << bits;
    if (d != 0) {
        int sign = (int)get(m, 1);
        d = bits != 0 ? ((d - 1) << bits) + (int)get(m, bits) + 1 : d;
        *v += sign ? -d : d;
        *v += *v < -range ? 2 * range : *v >= range ? -2 * range : 0;
    }
    return 1;
}

enum { QUANT = 1, FORWARD = 2, BACKWARD = 4, PATTERN = 8, INTRA = 16 };

/* macroblock_type (tables B-2, B-3 and B-4), 0 when it is not a code. */
static int macroblock_type(Mpeg2 *m) {
    static const uint8_t kP[7] = {0, INTRA | QUANT, PATTERN | QUANT, FORWARD | PATTERN | QUANT, INTRA, 0, 0};
    static const uint8_t kB[8] = {0, INTRA | QUANT, BACKWARD | PATTERN | QUANT, FORWARD | PATTERN | QUANT, 0, 0, 0, 0};
    uint32_t v = peek(m, 6);
    int type, len;

    if (m->pictureType == 1) {
        type = v >= 32 ? INTRA : v >= 16 ? INTRA | QUANT : 0; len = v >= 32 ? 1 : 2;
    } else if (m->pictureType == 2) {
        if (v >= 32) { type = FORWARD | PATTERN; len = 1; }
        else if (v >= 16) { type = PATTERN; len = 2; }
        else if (v >= 8) { type = FORWARD; len = 3; }
        else if (v >= 2) { type = kP[(v >> 1) + 1]; len = 5; }
        else { type = kP[v]; len = 6; }
    } else {
        if (v >= 32) { type = FORWARD | BACKWARD | (v >= 48 ? PATTERN : 0); len = 2; }
        else if (v >= 16) { type = BACKWARD | (v >= 24 ? PATTERN : 0); len = 3; }
        else if (v >= 8) { type = FORWARD | (v >= 12 ? PATTERN : 0); len = 4; }
        else if (v >= 6) { type = INTRA; len = 5; }
        else if (v >= 4) { type = FORWARD | BACKWARD | PATTERN | QUANT; len = 5; }
        else { type = kB[v]; len = 6; }
    }
    skip(m, len);
    return type;
}

/* The prediction of a macroblock with the vectors in v ([forward, backward][x, y]). */
static void predict_macroblock(Mpeg2 *m, int type, int v[2][2], int mbx, int row) {
    /* a P picture's forward is the last picture, a B picture's the one before that */
    if (type & FORWARD) {
        predict(m, m->past, mbx, row, v[0][0], v[0][1], 0);
    }
    if (type & BACKWARD) {
        predict(m, m->next, mbx, row, v[1][0], v[1][1], type & FORWARD);
    }
}

/* ---- a slice: one or more macroblocks of a row ---- */
static void slice(Mpeg2 *m, int row) {
    int code = (int)get(m, 5), qscale, dc[3], v[2][2] = {{0, 0}, {0, 0}}, mbx = -1, type = 0, k;

    if (row >= m->mbh) {
        return;
    }
    if (get(m, 1)) { /* intra_slice_flag: intra_slice and seven reserved bits, then extra information bytes */
        skip(m, 8);
        while (get(m, 1)) {
            skip(m, 8);
        }
    }
    qscale = m->qScaleType ? kNonLinearScale[code] : code * 2;
    dc[0] = dc[1] = dc[2] = 1 << (7 + m->dcPrecision);
    for (;;) {
        int inc = 0, pattern;
        /* macroblock_address_increment: "1" = 1; the first one of a slice gives the column it starts at, more than 1
           after that are macroblocks skipped (never in an intra picture) */
        for (;;) {
            uint32_t v = peek(m, 11);
            if (v == 0x008 && inc < m->mbw) { skip(m, 11); inc += 33; continue; }   /* escape */
            if (v == 0x00F) { skip(m, 11); continue; }              /* stuffing (MPEG-1) */
            if (v >= 0x400) { skip(m, 1); inc += 1; break; }
            if (v >= 0x300) { skip(m, 3); inc += 2; break; }
            if (v >= 0x200) { skip(m, 3); inc += 3; break; }
            if (v >= 0x180) { skip(m, 4); inc += 4; break; }
            if (v >= 0x100) { skip(m, 4); inc += 5; break; }
            if (v >= 0x0C0) { skip(m, 5); inc += 6; break; }
            if (v >= 0x080) { skip(m, 5); inc += 7; break; }
            if (v >= 0x070) { skip(m, 7); inc += 8; break; }
            if (v >= 0x060) { skip(m, 7); inc += 9; break; }
            if (v >= 0x030) { skip(m, 8); inc += 15 - (int)((v >> 3) - 6); break; }       /* 10..15 */
            if (v >= 0x024) { skip(m, 10); inc += 21 - (int)((v >> 1) - 18); break; }     /* 16..21 */
            if (v >= 0x018) { skip(m, 11); inc += 33 - (int)(v - 24); break; }            /* 22..33 */
            return; /* not a code: the end of the slice's data */
        }
        if (mbx + inc >= m->mbw) {
            return;
        }
        if (mbx >= 0 && inc > 1) { /* skipped: the picture before as it is (P), or predicted like the last one (B) */
            dc[0] = dc[1] = dc[2] = 1 << (7 + m->dcPrecision);
            if (m->pictureType == 2) {
                memset(v, 0, sizeof(v));
                type = FORWARD;
            }
            for (k = 1; k < inc; k++) {
                predict_macroblock(m, type, v, mbx + k, row);
            }
        }
        mbx += inc;
        type = macroblock_type(m);
        if (type == 0) {
            return;
        }
        if (!m->framePredFrameDct) {
            if (type & (FORWARD | BACKWARD) && get(m, 2) != 2) {
                return; /* not frame prediction */
            }
            if (type & (INTRA | PATTERN) && get(m, 1)) {
                return; /* field DCT */
            }
        }
        if (type & QUANT) {
            code = (int)get(m, 5);
            qscale = m->qScaleType ? kNonLinearScale[code] : code * 2;
        }
        if (type & INTRA) {
            memset(v, 0, sizeof(v));
            pattern = 63;
        } else {
            dc[0] = dc[1] = dc[2] = 1 << (7 + m->dcPrecision);
            for (k = 0; k < 2; k++) {
                if (type & (k ? BACKWARD : FORWARD) && !(motion(m, m->fCode[k][0], &v[k][0]) && motion(m, m->fCode[k][1], &v[k][1]))) {
                    return;
                }
            }
            if (m->pictureType == 2 && !(type & FORWARD)) {
                memset(v, 0, sizeof(v));
                type |= FORWARD; /* from the same place */
            }
            predict_macroblock(m, type, v, mbx, row);
            pattern = 0;
            if (type & PATTERN) {
                const Vlc *e = &sPattern[peek(m, 9)];
                if (e->len == 0) {
                    return;
                }
                skip(m, e->len);
                pattern = e->run;
            }
        }
        for (k = 0; k < 6; k++) {
            int stride = k < 4 ? m->mbw * 16 : m->mbw * 8;
            uint8_t *dst = k < 4 ? m->y + (row * 16 + (k >> 1) * 8) * stride + mbx * 16 + (k & 1) * 8
                                 : (k == 4 ? m->cb : m->cr) + row * 8 * stride + mbx * 8;
            if (pattern & (32 >> k) && !block(m, k >= 4, type & INTRA ? &dc[k < 4 ? 0 : k - 3] : NULL, qscale, dst, stride)) {
                return;
            }
        }
        if (peek(m, 23) == 0) {
            return; /* a start code (or the end of the data) follows: the slice is over */
        }
    }
}

/* ---- headers ---- */
static void sequence_header(Mpeg2 *m) {
    int i, w = (int)get(m, 12), h = (int)get(m, 12);

    skip(m, 4 + 4 + 18 + 1 + 10 + 1); /* aspect, frame rate, bit rate, marker, buffer size, constrained flag */
    if (get(m, 1)) {
        for (i = 0; i < 64; i++) {
            m->intraMatrix[kZigzag[i]] = (uint8_t)get(m, 8);
        }
    } else {
        memcpy(m->intraMatrix, kDefaultIntra, 64);
    }
    if (get(m, 1)) {
        for (i = 0; i < 64; i++) {
            m->nonIntraMatrix[kZigzag[i]] = (uint8_t)get(m, 8);
        }
    } else {
        memset(m->nonIntraMatrix, 16, 64);
    }
    /* one size for the whole file, and no larger than the picture the player has room for (plat_movie.c) */
    if (m->planes == NULL && w <= 512 && h <= 448) {
        m->width = w;
        m->height = h;
        m->mbw = (w + 15) / 16;
        m->mbh = (h + 15) / 16;
        m->planes = calloc(3 * (size_t)m->mbw * m->mbh * 384 + 15, 1);
        if (m->planes != NULL) {
            uint8_t *at[3], *on16 = m->planes + (-(uintptr_t)m->planes & 15);
            for (i = 0; i < 3; i++) {
                at[i] = on16 + (size_t)i * m->mbw * m->mbh * 384;
                memset(at[i] + (size_t)m->mbw * m->mbh * 256, 128, (size_t)m->mbw * m->mbh * 128);
            }
            m->past = at[0]; m->next = at[1]; m->b = at[2];
        }
    }
    /* MPEG-1 values, until a picture coding extension says otherwise */
    m->dcPrecision = 0;
    m->qScaleType = 0;
    m->intraVlc = 0;
    m->altScan = 0;
    m->framePredFrameDct = 1;
    m->pictureStructure = 3;
}

static void extension(Mpeg2 *m) {
    int id = (int)get(m, 4), i;

    if (id == 8) { /* picture coding extension */
        for (i = 0; i < 4; i++) {
            m->fCode[i >> 1][i & 1] = (int)get(m, 4);
        }
        m->dcPrecision = (int)get(m, 2);
        m->pictureStructure = (int)get(m, 2);
        skip(m, 1); /* top_field_first */
        m->framePredFrameDct = (int)get(m, 1);
        skip(m, 1); /* concealment_motion_vectors */
        m->qScaleType = (int)get(m, 1);
        m->intraVlc = (int)get(m, 1);
        m->altScan = (int)get(m, 1);
    } else if (id == 3) { /* quant matrix extension */
        if (get(m, 1)) {
            for (i = 0; i < 64; i++) {
                m->intraMatrix[kZigzag[i]] = (uint8_t)get(m, 8);
            }
        }
        if (get(m, 1)) {
            for (i = 0; i < 64; i++) {
                m->nonIntraMatrix[kZigzag[i]] = (uint8_t)get(m, 8);
            }
        }
    }
}

/* Where the picture that begins goes, and which one is shown: a B picture itself; of the others, which the B pictures
   that follow them go before, the last one that has not been shown (none for the first that B pictures follow). */
static void picture(Mpeg2 *m) {
    m->y = NULL;
    m->show = NULL;
    m->predicted |= m->pictureType != 1 || m->followedBy > 1;
    if (m->planes == NULL || m->pictureType < 1 || m->pictureType > 3) {
        return;
    }
    if (m->pictureType == 3) {
        m->show = m->y = m->b;
    } else {
        m->y = m->past;
        m->past = m->next;
        m->next = m->y;
        if (m->held) {
            m->show = m->past;
        } else if (m->followedBy != 3) {
            m->show = m->next;
        } else {
            m->held = 1;
        }
    }
    m->cb = m->y + (size_t)m->mbw * m->mbh * 256;
    m->cr = m->cb + (size_t)m->mbw * m->mbh * 64;
    if (m->passOver && (m->pictureType == 3 || !m->predicted)) { /* no other picture needs it */
        m->y = NULL;
    }
}

/* Decodes the unit [p, end): everything from one picture start code up to the next. */
static void decode_unit(Mpeg2 *m, const uint8_t *p, const uint8_t *end) {
    while (p + 4 <= end) {
        const uint8_t *next;
        int code;

        if (!(p[0] == 0 && p[1] == 0 && p[2] == 1)) {
            p++;
            continue;
        }
        code = p[3];
        for (next = p + 4; next + 3 <= end && !(next[0] == 0 && next[1] == 0 && next[2] == 1); next++) {
        }
        if (next + 3 > end) {
            next = end;
        }
        start_bits(m, p + 4, next);
        if (code == 0xB3) {
            sequence_header(m);
        } else if (code == 0xB5) {
            extension(m);
        } else if (code == 0x00) {
            skip(m, 10); /* temporal_reference */
            m->pictureType = (int)get(m, 3);
            picture(m);
        } else if (code >= 0x01 && code <= 0xAF && m->y != NULL && m->pictureStructure == 3) {
            slice(m, code - 1);
        }
        p = next;
    }
}

/* ---- the program stream: pack headers, and packets of which the video ones carry the elementary stream ---- */
static int more(Mpeg2 *m) {
    uint8_t h[14];

    while (!m->eof) {
        if (fread(h, 1, 4, m->fp) != 4) {
            break;
        }
        while (!(h[0] == 0 && h[1] == 0 && h[2] == 1)) { /* resynchronise */
            int c = fgetc(m->fp);
            if (c == EOF) {
                m->eof = 1;
                return 0;
            }
            h[0] = h[1]; h[1] = h[2]; h[2] = h[3]; h[3] = (uint8_t)c;
        }
        if (h[3] == 0xB9) { /* program end */
            break;
        }
        if (h[3] == 0xBA) { /* pack header: 10 more bytes, the last one counts stuffing bytes */
            if (fread(h + 4, 1, 10, m->fp) != 10) {
                break;
            }
            for (h[13] &= 7; h[13] != 0; h[13]--) { /* (not fseek: the console's drops what it has read ahead) */
                fgetc(m->fp);
            }
            continue;
        }
        if (fread(h + 4, 1, 2, m->fp) != 2) {
            break;
        }
        {
            size_t len = (size_t)h[4] << 8 | h[5], skipBytes;
            uint8_t *grown;
            if (fread(m->pack, 1, len, m->fp) != len) {
                break;
            }
            if (h[3] < 0xE0 || h[3] > 0xEF || len < 3) {
                continue; /* system header, padding, other streams */
            }
            skipBytes = 3 + (size_t)m->pack[2]; /* two flag bytes, the header length, the header */
            if (skipBytes > len) {
                continue;
            }
            if (m->esSize + len > m->esCap) {
                m->esCap = (m->esSize + len) * 2 + 65536;
                grown = realloc(m->es, m->esCap);
                if (grown == NULL) {
                    break;
                }
                m->es = grown;
            }
            memcpy(m->es + m->esSize, m->pack + skipBytes, len - skipBytes);
            m->esSize += len - skipBytes;
            return 1;
        }
    }
    m->eof = 1;
    return 0;
}

/* The offset of the first picture start code at or after `from`, or -1. */
static long find_picture(const Mpeg2 *m, size_t from) {
    size_t i;
    for (i = from; i + 4 <= m->esSize; i++) {
        if (m->es[i] == 0 && m->es[i + 1] == 0 && m->es[i + 2] == 1 && m->es[i + 3] == 0) {
            return (long)i;
        }
    }
    return -1;
}

Mpeg2 *Mpeg2_Open(const char *path) {
    Mpeg2 *m;
    FILE *fp = fopen(path, "rb");

    if (fp == NULL) {
        return NULL;
    }
    setvbuf(fp, NULL, _IOFBF, 128 * 1024); /* (the console's own 1 KB a read is slow from a USB drive) */
    if (!sVlcReady) {
        vlc_init();
    }
    m = calloc(1, sizeof(Mpeg2));
    if (m == NULL) {
        fclose(fp);
        return NULL;
    }
    m->fp = fp;
    return m;
}

void Mpeg2_Close(Mpeg2 *m) {
    if (m != NULL) {
        fclose(m->fp);
        free(m->es);
        free(m->planes);
        free(m);
    }
}

int Mpeg2_Width(const Mpeg2 *m) { return m->width; }
int Mpeg2_Height(const Mpeg2 *m) { return m->height; }

/* Decodes the next picture of the file. 0 at the end. */
static int next_coded(Mpeg2 *m) {
    long first, second;
    size_t searched = 0;

    /* the stream from here to the second picture start code is one picture with the headers in front of it
       (and the headers of the next picture behind it, which only set state) */
    for (;;) {
        first = find_picture(m, 0);
        if (first >= 0) {
            break;
        }
        if (!more(m)) { /* the last one, if it waited for B pictures */
            m->show = m->next;
            first = m->held;
            m->held = 0;
            return (int)first;
        }
    }
    searched = (size_t)first + 4;
    for (;;) {
        second = find_picture(m, searched);
        if (second >= 0) {
            break;
        }
        searched = m->esSize >= 3 ? m->esSize - 3 : 0;
        if (searched < (size_t)first + 4) {
            searched = (size_t)first + 4;
        }
        if (!more(m)) {
            second = (long)m->esSize;
            break;
        }
    }
    while (second + 6 > (long)m->esSize && more(m)) {
    }
    m->followedBy = second + 6 <= (long)m->esSize ? m->es[second + 5] >> 3 & 7 : 0;
    decode_unit(m, m->es, m->es + second);
    memmove(m->es, m->es + second, m->esSize - (size_t)second);
    m->esSize -= (size_t)second;
    return m->planes != NULL;
}

/* Decodes what the next picture to be shown (`show`) needs. 0 at the end. */
static int next_planes(Mpeg2 *m) {
    do {
        if (!next_coded(m)) {
            return 0;
        }
    } while (m->show == NULL);
    return 1;
}

#if defined(PORT_PS3)
typedef uint8_t v16u8 __attribute__((vector_size(16)));
typedef int16_t v8s __attribute__((vector_size(16)));
typedef int32_t v4s __attribute__((vector_size(16)));
#define ALL8(v) {v, v, v, v, v, v, v, v}
#define PAIRS(a, b) {a, b, a, b, a, b, a, b}
#define FIRST16(a, b) __builtin_shufflevector(a, b, 0, 16, 1, 17, 2, 18, 3, 19, 4, 20, 5, 21, 6, 22, 7, 23)
#define LAST16(a, b) __builtin_shufflevector(a, b, 8, 24, 9, 25, 10, 26, 11, 27, 12, 28, 13, 29, 14, 30, 15, 31)
#define FIRST8(a, b) __builtin_shufflevector(a, b, 0, 8, 1, 9, 2, 10, 3, 11)
#define LAST8(a, b) __builtin_shufflevector(a, b, 4, 12, 5, 13, 6, 14, 7, 15)
#define HIGH(a, b) __builtin_shufflevector((v8s)(a), (v8s)(b), 0, 2, 4, 6, 8, 10, 12, 14)
#define SUM(a, factors, more) __builtin_altivec_vmsumshm(a, factors, more)

/* Sixteen pixels of the loop in Mpeg2_Next, with the same results: 16-bit products of what each factor has over a
   multiple of 65536, which is added after the shift. Everything on 16 bytes; `right`: the last eight colours. */
static void colours16(const uint8_t *py, const uint8_t *pb, const uint8_t *pr, int right, uint8_t *o) {
    static const v16u8 kZero = {0}, kFull = {255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255};
    static const v8s kBlack = ALL8(16), kGrey = ALL8(128);
    static const v8s kR = PAIRS(10773, -26475), kG = PAIRS(10773, -25675), kGe = PAIRS(12257, 0), kB = PAIRS(10773, 1129);
    static const v4s kHalf = {32768, 32768, 32768, 32768};
    v16u8 y = *(const v16u8 *)py, u = *(const v16u8 *)pb, v = *(const v16u8 *)pr, r, g, b, rb, ga;
    v8s rgb[2][3];
    int i;

    u = right ? LAST16(u, u) : FIRST16(u, u);
    v = right ? LAST16(v, v) : FIRST16(v, v);
    for (i = 0; i < 2; i++) {
        v8s c = (v8s)(i ? LAST16(kZero, y) : FIRST16(kZero, y)) - kBlack;
        v8s d = (v8s)(i ? LAST16(kZero, u) : FIRST16(kZero, u)) - kGrey;
        v8s e = (v8s)(i ? LAST16(kZero, v) : FIRST16(kZero, v)) - kGrey;

        rgb[i][0] = HIGH(SUM(FIRST8(c, e), kR, kHalf), SUM(LAST8(c, e), kR, kHalf)) + c + e + e;
        rgb[i][1] = HIGH(SUM(FIRST8(e, e), kGe, SUM(FIRST8(c, d), kG, kHalf)), SUM(LAST8(e, e), kGe, SUM(LAST8(c, d), kG, kHalf))) + c - e;
        rgb[i][2] = HIGH(SUM(FIRST8(c, d), kB, kHalf), SUM(LAST8(c, d), kB, kHalf)) + c + d + d;
    }
    r = (v16u8)__builtin_altivec_vpkshus(rgb[0][0], rgb[1][0]);
    g = (v16u8)__builtin_altivec_vpkshus(rgb[0][1], rgb[1][1]);
    b = (v16u8)__builtin_altivec_vpkshus(rgb[0][2], rgb[1][2]);
    rb = FIRST16(r, b);
    ga = FIRST16(g, kFull);
    ((v16u8 *)o)[0] = FIRST16(rb, ga);
    ((v16u8 *)o)[1] = LAST16(rb, ga);
    rb = LAST16(r, b);
    ga = LAST16(g, kFull);
    ((v16u8 *)o)[2] = FIRST16(rb, ga);
    ((v16u8 *)o)[3] = LAST16(rb, ga);
}
#endif

int Mpeg2_Next(Mpeg2 *m, uint8_t *rgba) {
    int x, y, w, h, stride;
    const uint8_t *cb;

    m->passOver = rgba == NULL;
    if (!next_planes(m)) {
        return 0;
    }
    if (rgba == NULL) {
        return 1;
    }
    w = m->width;
    h = m->height;
    stride = m->mbw * 16;
    cb = m->show + (size_t)m->mbw * m->mbh * 256;
    /* ITU-R BT.601, 16..235 to 0..255, chroma samples repeated (16.16 fixed point) */
    for (y = 0; y < h; y++) {
        const uint8_t *py = m->show + y * stride, *pb = cb + (y >> 1) * (stride >> 1), *pr = pb + (size_t)m->mbw * m->mbh * 64;
        uint8_t *o = rgba + (size_t)y * w * 4;
        x = 0;
#if defined(PORT_PS3)
        for (; (((uintptr_t)py | (uintptr_t)pb | (uintptr_t)pr | (uintptr_t)o) & 15) == 0 && x + 16 <= w; x += 16) {
            colours16(py + x, pb + (x >> 5 << 4), pr + (x >> 5 << 4), x & 16, o + x * 4);
        }
#endif
        for (; x < w; x++) {
            int c = 76309 * (py[x] - 16) + 32768, d = pb[x >> 1] - 128, e = pr[x >> 1] - 128;
            int r = (c + 104597 * e) >> 16, g = (c - 25675 * d - 53279 * e) >> 16, b = (c + 132201 * d) >> 16;
            o[x * 4 + 0] = (uint8_t)(r < 0 ? 0 : r > 255 ? 255 : r);
            o[x * 4 + 1] = (uint8_t)(g < 0 ? 0 : g > 255 ? 255 : g);
            o[x * 4 + 2] = (uint8_t)(b < 0 ? 0 : b > 255 ? 255 : b);
            o[x * 4 + 3] = 255;
        }
    }
    return 1;
}

#ifdef MPEG2_TEST
int main(int argc, char **argv) {
    Mpeg2 *m = argc > 2 ? Mpeg2_Open(argv[1]) : NULL;
    FILE *out = argc > 2 ? fopen(argv[2], "wb") : NULL;
    int limit = argc > 3 ? atoi(argv[3]) : 1 << 30, n = 0, y;

    if (m == NULL || out == NULL) {
        fprintf(stderr, "usage: mpeg2test movie.PSS out.yuv [frames]\n");
        return 1;
    }
    while (n < limit && next_planes(m)) {
        const uint8_t *cb = m->show + (size_t)m->mbw * m->mbh * 256, *cr = cb + (size_t)m->mbw * m->mbh * 64;
        for (y = 0; y < m->height; y++) { fwrite(m->show + y * m->mbw * 16, 1, (size_t)m->width, out); }
        for (y = 0; y < m->height / 2; y++) { fwrite(cb + y * m->mbw * 8, 1, (size_t)m->width / 2, out); }
        for (y = 0; y < m->height / 2; y++) { fwrite(cr + y * m->mbw * 8, 1, (size_t)m->width / 2, out); }
        n++;
    }
    fclose(out);
    printf("%d pictures of %d x %d\n", n, m->width, m->height);
    Mpeg2_Close(m);
    return 0;
}
#endif
