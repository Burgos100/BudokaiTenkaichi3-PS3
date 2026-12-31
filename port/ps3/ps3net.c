/*
 * The console under the online play (gs/net*.c, the PC's own files): threads, clocks and locks with SDL's names
 * (sdl/SDL3/SDL.h), the few calls of BSD sockets the kit lacks (ps3net.h), and HTTPS to the matchmaking service with
 * the library the updates use (ps3update.c).
 */
#include <curl/curl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ppu-lv2.h>
#include <sys/mutex.h>
#include <sys/systime.h>
#include <sys/thread.h>
#include <SDL3/SDL.h>
#include "ps3panel.h"
#include "ps3net.h"
#undef socket
#undef fcntl

extern int Port_CurlOn(void); /* ps3update.c: the network library and curl, once */

/* ---- text, clocks, chance ---- */
size_t Port_Ps3Strlcpy(char *to, const char *from, size_t size) {
    size_t n = strlen(from);
    if (size != 0) {
        size_t k = n < size ? n : size - 1;
        memmove(to, from, k);
        to[k] = '\0';
    }
    return n;
}

size_t Port_Ps3Strlcat(char *to, const char *from, size_t size) {
    size_t n = strnlen(to, size);
    return n == size ? n + strlen(from) : n + Port_Ps3Strlcpy(to + n, from, size - n);
}

Uint64 SDL_GetTicksNS(void) { return (Uint64)sysGetSystemTime() * 1000ull; }
Uint64 SDL_GetTicks(void) { return (Uint64)sysGetSystemTime() / 1000ull; }
static Uint64 ticks(void) {
    Uint64 t;
    __asm__ volatile("mftb %0" : "=r"(t));
    return t;
}
Uint64 SDL_GetPerformanceCounter(void) { return ticks(); }
void SDL_DelayNS(Uint64 ns) { sysUsleep((u32)(ns / 1000ull)); }
void SDL_Delay(Uint32 ms) { sysUsleep(ms * 1000u); }

static Uint64 sRandom;
void SDL_srand(Uint64 seed) { sRandom = seed; }
Uint32 SDL_rand_bits(void) {
    if (sRandom == 0) {
        sRandom = ticks() ^ (Uint64)sysGetSystemTime() << 20;
    }
    sRandom = sRandom * 0x5851F42D4C957F2Dull + 0x14057B7EF767814Full;
    return (Uint32)(sRandom >> 32);
}
int SDL_rand(int n) { return (int)((Uint64)SDL_rand_bits() * (Uint64)n >> 32); }

/* ---- locks and threads ---- */
struct SDL_Mutex { sys_mutex_t id; };
SDL_Mutex *SDL_CreateMutex(void) {
    SDL_Mutex *m = malloc(sizeof(*m));
    sys_mutex_attr_t attr;
    sysMutexAttrInitialize(attr);
    attr.attr_recursive = SYS_MUTEX_ATTR_RECURSIVE;
    if (m != NULL && sysMutexCreate(&m->id, &attr) != 0) {
        free(m);
        m = NULL;
    }
    return m;
}
void SDL_LockMutex(SDL_Mutex *m) { if (m != NULL) { sysMutexLock(m->id, 0); } }
void SDL_UnlockMutex(SDL_Mutex *m) { if (m != NULL) { sysMutexUnlock(m->id); } }

static uint64_t self(void) {
    uint64_t r13;
    __asm__("mr %0,13" : "=r"(r13));
    return r13;
}

/* The one value a thread of net_match.c keeps, its search's number: by the thread's own pointer. */
static struct { uint64_t who; const void *value; } sOwn[16];
static SDL_SpinLock sOwnLock;
bool SDL_SetTLS(SDL_TLSID *id, const void *value, void (*destructor)(void *)) {
    int i, at = -1;
    (void)id; (void)destructor;
    SDL_LockSpinlock(&sOwnLock);
    for (i = 0; i < 16; i++) {
        if (sOwn[i].who == self() || (at < 0 && sOwn[i].who == 0)) {
            at = i;
        }
    }
    if (at >= 0) {
        sOwn[at].who = value != NULL ? self() : 0;
        sOwn[at].value = value;
    }
    SDL_UnlockSpinlock(&sOwnLock);
    return at >= 0;
}
void *SDL_GetTLS(SDL_TLSID *id) {
    const void *value = NULL;
    int i;
    (void)id;
    SDL_LockSpinlock(&sOwnLock);
    for (i = 0; i < 16; i++) {
        if (sOwn[i].who == self()) {
            value = sOwn[i].value;
        }
    }
    SDL_UnlockSpinlock(&sOwnLock);
    return (void *)value;
}

struct SDL_Thread { SDL_ThreadFunction fn; void *data; };
static void thread_run(void *arg) {
    SDL_Thread t = *(SDL_Thread *)arg;
    free(arg);
    t.fn(t.data);
    SDL_SetTLS(NULL, NULL, NULL);
    sysThreadExit(0);
}
SDL_Thread *SDL_CreateThread(SDL_ThreadFunction fn, const char *name, void *data) {
    SDL_Thread *t = malloc(sizeof(*t));
    sys_ppu_thread_t id;
    if (t == NULL) {
        return NULL;
    }
    t->fn = fn;
    t->data = data;
    /* below the game's and the drawing's (1001, 1002); the stack is what mbedtls needs */
    if (sysThreadCreate(&id, thread_run, t, 1500, 0x40000, 0, (char *)name) != 0) {
        free(t);
        return NULL;
    }
    return t; /* (only compared with NULL) */
}

/* ---- sockets ---- */
int Port_Ps3NetOn(void) { return Port_CurlOn(); }

int Port_Ps3Socket(int domain, int type, int protocol) {
    return Port_Ps3NetOn() ? socket(domain, type, protocol) : -1;
}

int Port_Ps3SockFcntl(int sock, int command, int value) {
    int on = (value & O_NONBLOCK) != 0;
    return command == F_SETFL ? setsockopt(sock, SOL_SOCKET, SO_NBIO, &on, sizeof(on)) : 0;
}

typedef struct { struct addrinfo info; struct sockaddr_in addr; } OneAddress;
int Port_Ps3GetAddrInfo(const char *host, const char *port, const struct addrinfo *hints, struct addrinfo **out) {
    OneAddress *a;
    struct hostent *he = NULL;
    struct in_addr at;

    if (!Port_Ps3NetOn() || (inet_pton(AF_INET, host, &at) != 1 && (he = gethostbyname(host)) == NULL)) {
        return -1;
    }
    if ((a = calloc(1, sizeof(*a))) == NULL) {
        return -1;
    }
    if (he != NULL) {
        memcpy(&at, he->h_addr_list[0], sizeof(at));
    }
    a->addr.sin_family = AF_INET;
    a->addr.sin_port = htons((uint16_t)(port != NULL ? atoi(port) : 0));
    a->addr.sin_addr = at;
    a->info.ai_family = AF_INET;
    a->info.ai_socktype = hints != NULL ? hints->ai_socktype : 0;
    a->info.ai_addrlen = sizeof(a->addr);
    a->info.ai_addr = (struct sockaddr *)&a->addr;
    *out = &a->info;
    return 0;
}
void Port_Ps3FreeAddrInfo(struct addrinfo *list) { free(list); }

/* ---- the matchmaking service ---- */
typedef struct { char *data; size_t size, room; } Answer;
static size_t receive(char *data, size_t one, size_t count, void *user) {
    Answer *a = user;
    size_t size = one * count;
    if (size > a->room - a->size) {
        return 0;
    }
    memcpy(a->data + a->size, data, size);
    a->size += size;
    return size;
}

int Port_Ps3Http(const char *url, const char *json, const char *const *headers, char *out, size_t size) {
    CURL *c = Port_CurlOn() ? curl_easy_init() : NULL;
    struct curl_slist *list = NULL;
    Answer a = {out, 0, size - 1};
    CURLcode rc = CURLE_FAILED_INIT;

    if (c != NULL) {
        list = curl_slist_append(list, "Content-Type: application/json");
        for (; headers != NULL && *headers != NULL; headers++) {
            list = curl_slist_append(list, *headers);
        }
        curl_easy_setopt(c, CURLOPT_URL, url);
        curl_easy_setopt(c, CURLOPT_USERAGENT, "bt3-ps3");
        curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
        /* The console has no list of who may vouch for a site. What travels is a room's code, a nickname and the two
           addresses, and what comes back is only where to send the greeting. */
        curl_easy_setopt(c, CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(c, CURLOPT_SSL_VERIFYHOST, 0L);
        curl_easy_setopt(c, CURLOPT_CAINFO, NULL); /* or it reads its own list, unused, for every question: 200 KB, a menu that stutters */
        curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 8L);
        curl_easy_setopt(c, CURLOPT_TIMEOUT, 15L);
        if (json != NULL) {
            curl_easy_setopt(c, CURLOPT_HTTPHEADER, list);
            curl_easy_setopt(c, CURLOPT_POSTFIELDS, json);
        }
        curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, receive);
        curl_easy_setopt(c, CURLOPT_WRITEDATA, &a);
        rc = curl_easy_perform(c);
        curl_easy_cleanup(c);
        curl_slist_free_all(list);
    }
    out[a.size] = '\0';
    if (rc != CURLE_OK) {
        fprintf(stderr, "bt3: match service: curl %d\n", (int)rc);
    }
    return rc == CURLE_OK && a.size > 0;
}

/* ---- what the player reads while the game waits (the PC's window: gs/ui.cpp) ---- */
extern int Port_TrLine(const char *original, char *out, int size); /* ps3tbo.c */

static void say(const char *text, int ms) {
    char line[320];

    fprintf(stderr, "bt3: said: %s\n", text);
    Panel_Notice(Port_TrLine(text, line, sizeof(line)) ? line : text, ms);
}

void Port_UiNotice(const char *text) { say(text, 8000); }
void Port_UiBanner(const char *text, int ms) {
    if (text != NULL) {
        say(text, ms);
    } else {
        Panel_Notice(NULL, ms);
    }
}

/* The lines of net.c that are filled in after they are translated. */
const char *Port_NetText(const char *id) {
    static const char *const kLine[][2] = {
        {"net/rival_from", "Your rival \"{name}\" from {region} is here! The match begins."},
        {"net/rival_here", "Your rival \"{name}\" is here! The match begins."},
        {"net/round_trip", "Round trip: ~{ms} ms"},
        {"region/NA", "North America"},
        {"region/SA", "South America"},
        {"region/EU", "Europe"},
        {"region/ME", "the Middle East"},
        {"region/AF", "Africa"},
        {"region/OC", "Oceania"}, /* (Asia is the same) */
    };
    static char line[sizeof(kLine) / sizeof(kLine[0])][96]; /* each its own: a region goes into another line */
    unsigned i;

    for (i = 0; i < sizeof(kLine) / sizeof(kLine[0]); i++) {
        if (strcmp(id, kLine[i][0]) == 0) {
            return Port_TrLine(kLine[i][1], line[i], sizeof(line[i])) ? line[i] : NULL;
        }
    }
    return NULL;
}

/* The game's thread waits inside a blank: the last picture again, with the line on it. */
void Gs_HoldFrame(void) {
    extern void Port_Ps3VideoPoll(void); /* ps3video.c: the console's menu is answered meanwhile */
    extern void GsGpu_Hold(void);
    static uint64_t last;
    uint64_t now = SDL_GetTicksNS();

    if (now - last > 100000000u) {
        last = now;
        GsGpu_Hold();
    }
    Port_Ps3VideoPoll();
}

/* A thread of its own for plat_fprint.c. */
static int plain(void *fn) { ((void (*)(void))fn)(); return 0; }
int Port_Thread(void (*fn)(void)) { return SDL_CreateThread(plain, "bt3 data", (void *)fn) != NULL; }

/* No session begins over an update being installed: the panel's own screen covers the game then (ps3update.c). */
int Update_BlocksOnline(void) { return 0; }
const char *Update_OnlineNote(void) { return ""; }
