/* port/ps3/ps3update.c without its network: what a release's text must have to be believed, and that the installed
   files are whole after every way the change of names can fail. Arguments: a good text, a changed bullet, an old manifest. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/file.h>
#include <curl/curl.h>
#undef curl_easy_setopt
#undef curl_easy_getinfo
#include <stdarg.h>
#include <unistd.h>
#define usleep(us) ((void)0)

static int sFailAt; /* the n-th change of name fails */
static int test_rename(const char *from, const char *to) { return --sFailAt == 0 ? -1 : access(to, F_OK) == 0 ? -1 : rename(from, to); }
#define sysLv2FsRename test_rename
#define sysLv2FsUnlink unlink
#ifdef OLD_READER
#include "../../ps3/ps3update-old.c"
#else
#include "../../ps3/ps3update.c"
#endif

const char *Port_GamePath(const char *name) { return name; }
int Port_Updates(void) { return 1; }
int Port_Installed(void) { return 1; } /* (what 0.1.4 asks) */
const char *Panel_Say(const char *es) { return es; }
void Port_DiagPanel(const char *setting, int on) { (void)setting; (void)on; }
s32 sysModuleLoad(sysModuleId id) { (void)id; return 0; }
int netInitialize(void) { return 0; }
CURLcode curl_global_init(long f) { (void)f; return CURLE_OK; }
/* A line that is cut after every sCut bytes of kSent. */
static const char kSent[] = "0123456789";
static int sCut, sTries;
static CURLcode sError;
static curl_off_t sFrom;
static void *sTo;
CURL *curl_easy_init(void) { return (CURL *)kSent; }
CURLcode curl_easy_setopt(CURL *c, CURLoption o, ...) {
    va_list v;
    (void)c;
    va_start(v, o);
    if (o == CURLOPT_RESUME_FROM_LARGE) sFrom = va_arg(v, curl_off_t);
    if (o == CURLOPT_WRITEDATA) sTo = va_arg(v, void *);
    va_end(v);
    return CURLE_OK;
}
CURLcode curl_easy_perform(CURL *c) {
    size_t left = 10 - (size_t)sFrom, n = left < (size_t)sCut ? left : (size_t)sCut;
    (void)c;
    sTries++;
    if (receive((char *)kSent + sFrom, 1, n, sTo) != n) return CURLE_WRITE_ERROR;
    return n == left ? CURLE_OK : sError;
}
CURLcode curl_easy_getinfo(CURL *c, CURLINFO i, ...) { (void)c; (void)i; return CURLE_OK; }
void curl_easy_cleanup(CURL *c) { (void)c; }
int mbedtls_sha256_ret(const unsigned char *in, size_t n, unsigned char out[32], int is224) { (void)in; (void)n; (void)out; (void)is224; return -1; }

static void write_as(const char *name, const char *text) { FILE *f = fopen(name, "wb"); fputs(text, f); fclose(f); }
static int holds(const char *name, const char *text) {
    char got[32] = "";
    FILE *f = fopen(name, "rb");
    if (f == NULL) return 0;
    got[fread(got, 1, sizeof(got) - 1, f)] = '\0';
    fclose(f);
    return strcmp(got, text) == 0;
}
static size_t read_text(const char *path, char *text) {
    FILE *f = fopen(path, "rb");
    size_t n = fread(text, 1, MANIFEST_MAX, f);
    fclose(f);
    return n;
}

int main(int argc, char **argv) {
    char text[MANIFEST_MAX + 1];
    Body b[2] = {{"new boot", 8, 8}, {"new data", 8, 8}};
    size_t n;
    int fail;

    assert(argc == 4);
    n = read_text(argv[1], text);
    assert(Update_Manifest(text, n) && strcmp(sVersion, "0.2.0") == 0 && strcmp(sTag, "ps3-v0.2.0") == 0 && strcmp(sNews, "Una prueba, con tilde: ñandú") == 0);
    assert(sWant[0].size == 8 && sWant[1].size == 8);
#ifndef OLD_READER
    assert(strcmp(Update_News(0), "Una prueba, con tilde: ñandú\nOtro cambio.\n") == 0);
    assert(strcmp(Update_News(1), "A test with two notes.\nAnother change.\n") == 0);
#endif
    n = read_text(argv[3], text);
    assert(Update_Manifest(text, n));
#ifndef OLD_READER
    assert(strcmp(Update_News(0), sNews) == 0 && strcmp(Update_News(1), sNews) == 0);
    sFound = 1; turn(FOUND); Update_Press();
    assert(Update_Window() == UPDATE_FOUND);
    Update_Back(); assert(Update_Window() == UPDATE_CLOSED);
    Update_Press(); Update_Download(); Update_Back();
    assert(Update_Window() == UPDATE_LOADING);
    turn(DONE); assert(Update_Window() == UPDATE_DONE);
    Update_Back(); assert(Update_Window() == UPDATE_CLOSED);
#endif
#ifndef OLD_READER
    {
        char got[11] = "";
        Body whole = {got, 0, 10}, small = {got, 0, 5};
        sCut = 3; sError = CURLE_RECV_ERROR;
        assert(get("", &whole, 1) && sTries == 4 && whole.size == 10 && strcmp(got, kSent) == 0); /* goes on, nothing twice */
        sCut = 10; sTries = 0;
        assert(get("", &whole, 1) && sTries == 1);
        sCut = 0; sTries = 0;
        assert(!get("", &whole, 1) && sTries == 5); /* and gives up */
        sError = CURLE_HTTP_RETURNED_ERROR; sTries = 0;
        assert(!get("", &whole, 1) && sTries == 1);
        sCut = 10; sTries = 0;
        assert(!get("", &small, 1) && sTries == 1); /* longer than what is signed */
    }
#endif
    n = read_text(argv[2], text);
    assert(!Update_Manifest(text, n));
    n = read_text(argv[1], text);
    assert(!Update_Manifest(text, n - 20)); /* cut */
    assert(!Update_Manifest(text, 0));
    assert(newer("0.1.0", "0.2.0") && newer("0.9.9", "0.10.0") && newer("0.1.0", "0.1.1") && newer("0.9.0", "1.0.0"));
    assert(!newer("0.1.0", "0.1.0") && !newer("0.2.0", "0.1.9") && !newer("1.0.0", "0.9.9") && !newer("0.1.0", "nada"));
    for (fail = 0; fail <= 4; fail++) {
        write_as("EBOOT.BIN", "old boot");
        write_as("EBOOT.BIN.dat", "old data");
        sFailAt = fail;
        assert(Update_Install(b) == (fail == 0));
        assert(holds("EBOOT.BIN", fail ? "old boot" : "new boot") && holds("EBOOT.BIN.dat", fail ? "old data" : "new data"));
        assert(access("EBOOT.BIN.new", F_OK) != 0 && access("EBOOT.BIN.dat.new", F_OK) != 0);
        assert(fail || (holds("EBOOT.BIN.old", "old boot") && holds("EBOOT.BIN.dat.old", "old data")));
    }
#ifdef OLD_READER
    puts("ps3update (0.1.4): ok");
#else
    puts("ps3update (new): ok");
#endif
    return 0;
}
