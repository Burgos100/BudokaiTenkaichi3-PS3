/* port/ps3/ps3update.c without its network: what a release's text must have to be believed, and that the installed
   files are whole after every way the change of names can fail. Arguments: a good text, and one with a letter changed. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/file.h>
#include <curl/curl.h>
#undef curl_easy_setopt
#undef curl_easy_getinfo

static int sFailAt; /* the n-th change of name fails */
static int test_rename(const char *from, const char *to) { return --sFailAt == 0 ? -1 : access(to, F_OK) == 0 ? -1 : rename(from, to); }
#define sysLv2FsRename test_rename
#define sysLv2FsUnlink unlink
#include "../../ps3/ps3update.c"

const char *Port_GamePath(const char *name) { return name; }
int Port_Installed(void) { return 1; }
const char *Panel_Say(const char *es) { return es; }
void Port_DiagPanel(const char *setting, int on) { (void)setting; (void)on; }
s32 sysModuleLoad(sysModuleId id) { (void)id; return 0; }
int netInitialize(void) { return -1; }
CURLcode curl_global_init(long f) { (void)f; return CURLE_OK; }
CURL *curl_easy_init(void) { return NULL; }
CURLcode curl_easy_setopt(CURL *c, CURLoption o, ...) { (void)c; (void)o; return CURLE_OK; }
CURLcode curl_easy_perform(CURL *c) { (void)c; return CURLE_OK; }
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

    assert(argc == 3);
    n = read_text(argv[1], text);
    assert(Update_Manifest(text, n) && strcmp(sVersion, "0.2.0") == 0 && strcmp(sTag, "ps3-v0.2.0") == 0 && strcmp(sNews, "Una prueba, con tilde: ñandú") == 0);
    assert(sWant[0].size == 8 && sWant[1].size == 8);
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
    puts("ps3update: ok");
    return 0;
}
