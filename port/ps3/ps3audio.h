/* Between the mixer (ps3mix.c, also run on a PC by port/tests/ps3snd) and the console's side of it (ps3audio.c). */
#ifndef PS3AUDIO_H
#define PS3AUDIO_H
#include <stdint.h>

#define PORT_MIX_FRAMES 256 /* one block of the console's audio port */

void Port_MixBlock(float *out); /* the next block: stereo, 48 kHz, -1..1 */

int Port_AudioStart(void); /* opens the port and starts the threads; 0 = no sound */
void Port_AudioLock(void); /* recursive: between the game's thread and the mixer's */
void Port_AudioUnlock(void);

/* A file read in the background, by the one thread that uses the disc while the game plays: buf holds the first got
   bytes of size, more as they arrive; what cannot be read is zero. Nothing of it waits for the disc. Start takes a
   sound's file into memory of its own, Into some bytes of a file into the game's; after Drop, also in the middle of the
   reading, neither is written any more and the first is freed. Game thread only. */
typedef struct PortLoad {
    uint8_t *buf;
    uint32_t size;
    volatile uint32_t got;
    volatile int state; /* ps3audio.c */
    int into, failed;
    uint32_t base;
    char path[256];
    /* A song longer than any of the USA disc's (a translated disc has some of 29 MB) is not kept whole: buf is a ring of
       that many bytes, got and used count what has gone in and out of it since the start, over the song's repeats too. */
    uint32_t ring, at; /* 0 = whole; the loader's place in the file */
    volatile uint32_t used, loopFrom, loopTo; /* the part of the file that repeats; loopTo 0 = none */
} PortLoad;
/* How much of a ring's file to read next (0 = no room for `most`, or its end), and where in buf it goes. */
static inline uint32_t Port_RingPiece(PortLoad *l, uint32_t most, uint32_t *to) {
    uint32_t repeat = __atomic_load_n(&l->loopTo, __ATOMIC_ACQUIRE), n;

    *to = l->got & (l->ring - 1);
    if (l->ring - (l->got - __atomic_load_n(&l->used, __ATOMIC_ACQUIRE)) < most) {
        return 0;
    }
    if (repeat != 0 && l->at == repeat) {
        l->at = l->loopFrom;
    }
    n = (repeat != 0 ? repeat : l->size) - l->at;
    n = n < most ? n : most;
    return n < l->ring - *to ? n : l->ring - *to;
}
PortLoad *Port_LoadStart(const char *path);
PortLoad *Port_LoadInto(const char *host, uint32_t base, uint32_t size, void *buf); /* NULL: read it yourself */
int Port_LoadDone(const PortLoad *load); /* all of it is there */
void Port_LoadNap(void);                 /* a moment for whoever waits for one all the same */
void Port_LoadDrop(PortLoad *load);

#endif
