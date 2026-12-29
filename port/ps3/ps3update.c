/*
 * The update from inside the game: EBOOT.BIN and EBOOT.BIN.dat of the newest release on GitHub, in place of the
 * installed ones. The disc's data stays, so nobody installs the 3 GB again. Only when asked from the panel, and only
 * where the game is installed (a PKG): webMAN shows a folder as a disc, which cannot be written.
 *
 *   1. ps3-update.txt of the newest release: the version, a line of news, and each file's size and SHA-256, with an
 *      Ed25519 signature of all that at its end (port/tools/ps3release.py). A wrong signature: nothing is downloaded.
 *   2. The two files, whole, in memory. Only what has the signed size and SHA-256 is written.
 *   3. Beside the old ones as .new; then the old ones become .old and the new ones take their names. A failure puts
 *      the old ones back. The new version runs from the next start.
 *
 * The signature is what says that the files are ours, not the server's certificate: the console has no up-to-date
 * list of authorities, so the certificate is not checked. It runs on the game's own thread, which stands still
 * meanwhile: the C library's state and the memory are then nobody else's.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <curl/curl.h>
#include <mbedtls/sha256.h>
#include <sys/file.h>
#include <sysmodule/sysmodule.h>
#include "ps3_config.h"
#include "ps3diag.h"
#include "ps3panel.h"
#include "ps3update.h"
#include "ps3update_key.h"
#include "ps3version.h"

int netInitialize(void); /* net/net.h redefines what curl brings */
int UpdCrypto_Check(const uint8_t sig[64], const uint8_t pub[32], const uint8_t *msg, size_t size); /* gs/update_crypto.c */

#ifndef PS3_UPDATE_URL /* (a test build asks a server of its own) */
#define PS3_UPDATE_URL "https://github.com/Burgos100/BudokaiTenkaichi3-PS3/releases"
#endif
#define MANIFEST_MAX 4096
#define FILE_MAX (16u * 1024 * 1024)
enum { IDLE, LOOK, LATEST, FOUND, LOAD, DONE, FAILED };
enum { SHOWN = 6 }; /* pads read before the game stands still: the panel says why by then */

typedef struct { char *data; size_t size, room; } Body;
static const char *const kFile[2] = {"EBOOT.BIN", "EBOOT.BIN.dat"};
static int sState, sWait;
static const char *sWhy = "";
static char sVersion[16], sTag[32], sNews[96], sText[64];
static struct { unsigned size; uint8_t sha[32]; } sWant[2];

static void turn(int state) {
    Port_DiagPanel("update", state);
    __atomic_store_n(&sState, state, __ATOMIC_RELEASE);
}

static size_t receive(char *data, size_t one, size_t count, void *user) {
    Body *b = user;
    size_t size = one * count;

    if (size > b->room - b->size) {
        return 0; /* longer than it can be: curl stops */
    }
    memcpy(b->data + b->size, data, size);
    b->size += size;
    return size;
}

static int net_on(void) {
    static int on = -1;

    if (on < 0) {
        sysModuleLoad(SYSMODULE_NET);
        on = netInitialize() == 0 && curl_global_init(CURL_GLOBAL_DEFAULT) == 0;
    }
    return on;
}

static int get(const char *url, Body *b, long seconds) {
    CURL *c = net_on() ? curl_easy_init() : NULL;
    char error[CURL_ERROR_SIZE] = "no network";
    CURLcode rc = CURLE_FAILED_INIT;
    long status = 0;

    b->size = 0;
    if (c != NULL) {
        curl_easy_setopt(c, CURLOPT_URL, url);
        curl_easy_setopt(c, CURLOPT_USERAGENT, "bt3-ps3");
        curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(c, CURLOPT_MAXREDIRS, 5L);
        curl_easy_setopt(c, CURLOPT_FAILONERROR, 1L);
        curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(c, CURLOPT_SSL_VERIFYPEER, 0L); /* (above: the signature) */
        curl_easy_setopt(c, CURLOPT_SSL_VERIFYHOST, 0L);
        curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 10L);
        curl_easy_setopt(c, CURLOPT_TIMEOUT, seconds);
        curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, receive);
        curl_easy_setopt(c, CURLOPT_WRITEDATA, b);
        curl_easy_setopt(c, CURLOPT_ERRORBUFFER, error);
        rc = curl_easy_perform(c);
        curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &status);
        curl_easy_cleanup(c);
    }
    fprintf(stderr, "bt3: update: %s: %u bytes, http %ld, curl %d%s%s\n", url, (unsigned)b->size, status, (int)rc,
            rc != CURLE_OK ? ": " : "", rc != CURLE_OK ? error : "");
    return rc == CURLE_OK;
}

static int hex(const char *text, uint8_t *out, int count) {
    int i;

    for (i = 0; i < count; i++) {
        unsigned v;
        if (sscanf(text + i * 2, "%2x", &v) != 1) {
            return 0;
        }
        out[i] = (uint8_t)v;
    }
    return 1;
}

static int newer(const char *than, const char *version) {
    int a[3] = {0, 0, 0}, b[3] = {0, 0, 0}, i;

    if (sscanf(than, "%d.%d.%d", &a[0], &a[1], &a[2]) != 3 || sscanf(version, "%d.%d.%d", &b[0], &b[1], &b[2]) != 3) {
        return 0;
    }
    for (i = 0; i < 2 && a[i] == b[i]; i++) {
    }
    return b[i] > a[i];
}

/* What the release says of itself; 0 unless it is signed and whole. */
int Update_Manifest(char *text, size_t size) {
    uint8_t key[32], sig[64];
    char *end, sha[2][65];

    text[size] = '\0';
    end = strstr(text, "\nsig ");
    if (end == NULL || strlen(end) < 5 + 128 || !hex(end + 5, sig, 64) || !hex(PS3_UPDATE_KEY, key, 32) ||
        !UpdCrypto_Check(sig, key, (const uint8_t *)text, (size_t)(end + 1 - text))) {
        return 0;
    }
    return sscanf(text, "bt3-ps3 1\nversion %15s\ntag %31s\nnews %95[^\n]\nEBOOT.BIN %u %64s\nEBOOT.BIN.dat %u %64s\n", sVersion, sTag,
                  sNews, &sWant[0].size, sha[0], &sWant[1].size, sha[1]) == 7 &&
           sWant[0].size <= FILE_MAX && sWant[1].size <= FILE_MAX && hex(sha[0], sWant[0].sha, 32) && hex(sha[1], sWant[1].sha, 32);
}

static void look(void) {
    char text[MANIFEST_MAX + 1];
    Body b = {text, 0, MANIFEST_MAX};

    sWhy = "No se pudo preguntar. Revisa la conexión de la consola.";
    if (!get(PS3_UPDATE_URL "/latest/download/ps3-update.txt", &b, 20)) {
        turn(FAILED);
    } else if (!Update_Manifest(text, b.size)) {
        sWhy = "La respuesta no trae la firma del proyecto. No se bajó nada.";
        turn(FAILED);
    } else {
        turn(newer(PS3_VERSION, sVersion) ? FOUND : LATEST);
    }
}

static int put_file(const char *path, const Body *b) {
    FILE *f = fopen(path, "wb");
    int ok = f != NULL && fwrite(b->data, 1, b->size, f) == b->size && fflush(f) == 0;

    return f != NULL && fclose(f) == 0 && ok;
}

/* The new files beside the old, then the names. */
int Update_Install(const Body *body) {
    char now[2][320], fresh[2][330], old[2][330];
    int i, done = 0;

    for (i = 0; i < 2; i++) {
        snprintf(now[i], sizeof(now[i]), "%s", Port_GamePath(kFile[i]));
        snprintf(fresh[i], sizeof(fresh[i]), "%s.new", now[i]);
        snprintf(old[i], sizeof(old[i]), "%s.old", now[i]);
        if (!put_file(fresh[i], &body[i])) {
            break;
        }
    }
    if (i == 2) {
        for (; done < 2; done++) {
            sysLv2FsUnlink(old[done]);
            if (sysLv2FsRename(now[done], old[done]) != 0) {
                break;
            }
            if (sysLv2FsRename(fresh[done], now[done]) != 0) {
                sysLv2FsRename(old[done], now[done]);
                break;
            }
        }
        if (done == 2) {
            return 1;
        }
        while (done-- > 0) {
            sysLv2FsUnlink(now[done]);
            sysLv2FsRename(old[done], now[done]);
        }
    }
    for (i = 0; i < 2; i++) {
        sysLv2FsUnlink(fresh[i]);
    }
    return 0;
}

static void load(void) {
    Body body[2] = {{NULL, 0, 0}, {NULL, 0, 0}};
    int i, state = FAILED;

    for (i = 0; i < 2; i++) {
        char url[256];
        uint8_t sha[32];

        sWhy = "No se pudo bajar. Todo sigue como estaba.";
        snprintf(url, sizeof(url), PS3_UPDATE_URL "/download/%s/%s", sTag, kFile[i]);
        body[i].room = sWant[i].size;
        if ((body[i].data = malloc(body[i].room + 1)) == NULL || !get(url, &body[i], 180)) {
            break;
        }
        sWhy = "Lo que llegó no es lo publicado. Todo sigue como estaba.";
        if (body[i].size != sWant[i].size || mbedtls_sha256_ret((const uint8_t *)body[i].data, body[i].size, sha, 0) != 0 ||
            memcmp(sha, sWant[i].sha, 32) != 0) {
            break;
        }
    }
    if (i == 2) {
        sWhy = "No se pudo escribir en el disco. Todo sigue como estaba.";
        state = Update_Install(body) ? DONE : FAILED;
    }
    free(body[0].data);
    free(body[1].data);
    turn(state);
}

void Update_Press(void) {
    int state = __atomic_load_n(&sState, __ATOMIC_RELAXED);

    if (state == DONE) {
        return;
    }
    sWait = SHOWN;
    if (!Port_Installed()) {
        sWhy = "Solo con el juego instalado desde el PKG.";
        turn(FAILED);
    } else {
        turn(state == FOUND ? LOAD : LOOK);
    }
}

void Update_Run(void) {
    int state = __atomic_load_n(&sState, __ATOMIC_RELAXED);

    if ((state == LOOK || state == LOAD) && --sWait <= 0) {
        state == LOOK ? look() : load();
    }
}

const char *Update_Text(void) {
    switch (__atomic_load_n(&sState, __ATOMIC_ACQUIRE)) {
    case LOOK: return "Buscando...";
    case LATEST: return "Ya tienes la última";
    case FOUND: snprintf(sText, sizeof(sText), Panel_Say("Bajar la versión %s"), sVersion); return sText;
    case LOAD: return "Bajando, no apagues...";
    case DONE: return "Listo: abre el juego de nuevo";
    case FAILED: return "No se pudo actualizar";
    default: return "Buscar actualización";
    }
}

const char *Update_Tip(void) {
    switch (__atomic_load_n(&sState, __ATOMIC_ACQUIRE)) {
    case LOOK: case LOAD: return "El juego se detiene hasta que termine.";
    case FOUND: return sNews;
    case DONE: return "Los anteriores quedaron guardados como .old.";
    case FAILED: return sWhy;
    default: return "Tienes la versión " PS3_VERSION ". Pregunta a GitHub solo si presionas ✕.";
    }
}
