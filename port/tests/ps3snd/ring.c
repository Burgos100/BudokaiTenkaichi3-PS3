/*
 * A song that is read as it plays (ps3audio.h: a ring) against the same song kept whole: what the player decodes is the
 * same, over its repeats, and for one that does not repeat up to its end. On a PC, with the PS3's code:
 *   gcc -w -DPORT_PS3 -Iinclude -Iport/include -Iport/src -Iport/ps3 -Iport/ps3/sdl port/tests/ps3snd/ring.c \
 *       port/ps3/ps3mix.c -Wl,--unresolved-symbols=ignore-all -lm -o /tmp/ring && /tmp/ring
 */
#include "../../src/gs/snd_adx.c"
#include <assert.h>

enum { HEADER = 2048, FRAMES = 20000, SIZE = HEADER + FRAMES * 2 * FRAME + 777, RING = 0x10000, PIECE = 0x4000 };
static uint8_t sFile[SIZE];

unsigned gGsFrame = 100;
int gPortResim, sSpeed = 1000;
const char *Port_GetEnv(const char *name) { (void)name; return NULL; }
int Port_SpeedMilli(void) { return sSpeed; }
int Port_Setting(const char *name, int def) { (void)name; return def; }
int PortSongs_IsFile(const char *path) { (void)path; return 0; }
int gPortAdxCount;
PortAdxView gPortAdxView[MAX_PLAYERS];
int Port_AudioStart(void) { return 1; }
void Port_AudioLock(void) {}
void Port_AudioUnlock(void) {}

static void be(int at, uint32_t v) { sFile[at] = v >> 24; sFile[at + 1] = v >> 16; sFile[at + 2] = v >> 8; sFile[at + 3] = v; }

static void begin(Player *p, PortLoad *l, int ring, int first) {
    memset(l, 0, sizeof(*l));
    l->size = SIZE;
    l->ring = ring ? RING : 0;
    l->buf = malloc(SIZE);
    if (ring) {
        memcpy(l->buf, sFile, first);
        l->got = l->at = first;
    } else {
        memcpy(l->buf, sFile, SIZE);
        l->got = SIZE;
    }
    memset(p, 0, sizeof(*p));
    p->pan[0] = p->pan[1] = PAN_AUTO;
    p->load = l;
    p->file = l->buf;
    start_file(p, "x", SIZE);
    assert(p->stream != NULL);
}

static void run(int loops, int start, int end) {
    PortLoad a, b;
    int16_t x[32 * 16 * 2], y[32 * 16 * 2];
    long total = 0;
    int i, n, m;

    be(0x18, loops); be(0x1C, start); be(0x24, end);
    begin(&sPlayers[0], &a, 0, 0);
    begin(&sPlayers[1], &b, 1, PIECE);
    assert(sPlayers[0].loop == loops && sPlayers[1].loop == loops);
    for (i = 0; i < 4000; i++) {
        uint32_t to, piece;
        while ((loops || b.at < b.size) && (piece = Port_RingPiece(&b, PIECE, &to)) != 0) {
            assert(b.at + piece <= SIZE && to + piece <= RING);
            piece = piece > 100 && i % 3 ? piece / 3 : piece; /* a read may give less */
            memcpy(b.buf + to, sFile + b.at, piece);
            b.at += piece;
            b.got += piece;
        }
        n = decode(&sPlayers[0], x, 16);
        m = decode(&sPlayers[1], y, 16);
        assert(n == m && memcmp(x, y, n * 4) == 0 && b.used <= b.got && b.got - b.used <= RING);
        total += n;
        if (n == 0) {
            break;
        }
    }
    printf("repeats %d, from %d to %d: %ld samples the same\n", loops, start, end, total);
    assert(loops ? total > 3L * end : total == FRAMES * 32 - 5);
}

int main(void) {
    int i;
    srand(3);
    for (i = HEADER; i < SIZE; i++) { sFile[i] = rand() & ((i - HEADER) % FRAME < 1 ? 1 : 255); }
    sFile[0] = 0x80; sFile[2] = (HEADER - 4) >> 8; sFile[3] = (HEADER - 4) & 255;
    sFile[4] = 3; sFile[5] = FRAME; sFile[6] = 4; sFile[7] = 2; be(8, 24000); be(12, FRAMES * 32 - 5); be(16, 500 << 16 | 0x300);
    sDevice = 1; sTried = 1;
    run(1, 0, FRAMES * 32 - 55);
    run(1, 7008, 480001);
    run(0, 0, 0);
    puts("OK");
    return 0;
}
