/* PS3: the SDL3 functions the PC port's sound code uses (port/src/gs/snd_adx.c, snd_se.c), on the console's own output
   (port/ps3/ps3mix.c), and those of its online play (net*.c), on LV2 (port/ps3/ps3net.c). After the Vita port's header of the same purpose (Tenkaichi3Decomp-Vita, AGPL-3.0). */
#ifndef BT3_PS3_SDL_H
#define BT3_PS3_SDL_H
#include <stdbool.h>
#include <stdint.h>
#define SDLCALL
#define SDL_INIT_AUDIO 0x10u
#define SDL_AUDIO_S16 0x9010
#define SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK 0xFFFFFFFFu
typedef uint32_t SDL_AudioDeviceID;
typedef struct SDL_AudioSpec { int format, channels, freq; } SDL_AudioSpec;
typedef struct SDL_AudioStream SDL_AudioStream;
typedef void (*SDL_AudioStreamCallback)(void *userdata, SDL_AudioStream *stream, int additional_amount, int total_amount);
bool SDL_InitSubSystem(uint32_t flags);
SDL_AudioDeviceID SDL_OpenAudioDevice(SDL_AudioDeviceID id, const SDL_AudioSpec *spec);
bool SDL_ResumeAudioDevice(SDL_AudioDeviceID dev);
const char *SDL_GetCurrentAudioDriver(void);
const char *SDL_GetError(void);
SDL_AudioStream *SDL_CreateAudioStream(const SDL_AudioSpec *src, const SDL_AudioSpec *dst);
bool SDL_SetAudioStreamGetCallback(SDL_AudioStream *stream, SDL_AudioStreamCallback cb, void *userdata);
bool SDL_BindAudioStream(SDL_AudioDeviceID dev, SDL_AudioStream *stream);
bool SDL_PutAudioStreamData(SDL_AudioStream *stream, const void *buf, int len);
bool SDL_SetAudioStreamGain(SDL_AudioStream *stream, float gain);
bool SDL_LockAudioStream(SDL_AudioStream *stream);
bool SDL_UnlockAudioStream(SDL_AudioStream *stream);
bool SDL_ClearAudioStream(SDL_AudioStream *stream);
void SDL_DestroyAudioStream(SDL_AudioStream *stream);

/* ---- online play ---- */
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
typedef uint8_t Uint8;
typedef uint16_t Uint16;
typedef uint32_t Uint32;
typedef uint64_t Uint64;
typedef int64_t Sint64;
#define SDL_snprintf snprintf
#define SDL_strstr strstr
#define SDL_strchr strchr
#define SDL_strlen strlen
#define SDL_strcmp strcmp
#define SDL_strncmp strncmp
#define SDL_strcasecmp strcasecmp
#define SDL_strtoll strtoll
#define SDL_atoi atoi
#define SDL_memcpy memcpy
#define SDL_memset memset
#define SDL_memcmp memcmp
#define SDL_malloc malloc
#define SDL_calloc calloc
#define SDL_realloc realloc
#define SDL_free free
#define SDL_getenv getenv
#define SDL_fabs fabs
#define SDL_sin sin
#define SDL_strlcpy Port_Ps3Strlcpy
#define SDL_strlcat Port_Ps3Strlcat
size_t Port_Ps3Strlcpy(char *to, const char *from, size_t size);
size_t Port_Ps3Strlcat(char *to, const char *from, size_t size);

typedef struct SDL_AtomicInt { int value; } SDL_AtomicInt;
typedef int SDL_SpinLock;
static inline int SDL_GetAtomicInt(SDL_AtomicInt *a) { return __atomic_load_n(&a->value, __ATOMIC_SEQ_CST); }
static inline int SDL_SetAtomicInt(SDL_AtomicInt *a, int v) { return __atomic_exchange_n(&a->value, v, __ATOMIC_SEQ_CST); }
static inline int SDL_AddAtomicInt(SDL_AtomicInt *a, int v) { return __atomic_fetch_add(&a->value, v, __ATOMIC_SEQ_CST); }
static inline bool SDL_CompareAndSwapAtomicInt(SDL_AtomicInt *a, int was, int v) {
    return __atomic_compare_exchange_n(&a->value, &was, v, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

Uint64 SDL_GetTicksNS(void);
Uint64 SDL_GetTicks(void);
Uint64 SDL_GetPerformanceCounter(void);
void SDL_DelayNS(Uint64 ns);
void SDL_Delay(Uint32 ms);
static inline void SDL_LockSpinlock(SDL_SpinLock *l) {
    while (__atomic_exchange_n(l, 1, __ATOMIC_ACQUIRE) != 0) {
        SDL_DelayNS(50000); /* its owner may be a thread that this one keeps off the processor */
    }
}
static inline void SDL_UnlockSpinlock(SDL_SpinLock *l) { __atomic_store_n(l, 0, __ATOMIC_RELEASE); }

typedef struct SDL_Mutex SDL_Mutex;
SDL_Mutex *SDL_CreateMutex(void);
void SDL_LockMutex(SDL_Mutex *m);
void SDL_UnlockMutex(SDL_Mutex *m);
typedef struct SDL_Thread SDL_Thread;
typedef int (*SDL_ThreadFunction)(void *data);
SDL_Thread *SDL_CreateThread(SDL_ThreadFunction fn, const char *name, void *data);
static inline void SDL_DetachThread(SDL_Thread *t) { (void)t; } /* (they are all made that way) */
typedef int SDL_TLSID; /* one value per thread is all that is asked for */
void *SDL_GetTLS(SDL_TLSID *id);
bool SDL_SetTLS(SDL_TLSID *id, const void *value, void (*destructor)(void *));

void SDL_srand(Uint64 seed);
int SDL_rand(int n);
Uint32 SDL_rand_bits(void);
#endif
