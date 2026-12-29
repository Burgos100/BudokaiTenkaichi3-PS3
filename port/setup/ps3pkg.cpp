// The same package, byte for byte, as ps3dev's `pkg` and then `package_finalize` (port/tests/ps3pkg), without holding
// it in memory: package_finalize keeps the size in an int and falls over at 2 GB, and the game's data is 3.
// Format and key as in PSL1GHT's tools/ps3py/pkg.py and tools/geohot/package_finalize.c.
//
//   0x000  header (sizes, content id, digest, key)     0x080  the header's SHA-1    0x0C0  what kind of package it is
//   0x140  the files' table, their names, the files, each to 16 bytes: AES-128 in counter mode
//   end    0x40 zeros, SHA-1 of all the above, 12 zeros
//
// As a program:  g++ -std=c++17 -O2 -DPS3PKG_TOOL port/setup/ps3pkg.cpp -o ps3pkg
//                ps3pkg <content id> <out.pkg> <folder> [<folder>=<its place in the package>...]
// shortcut: it takes a make_self_npdrm EBOOT.BIN as it is; an fself would need its content id written in (pkg.py does).
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <stdexcept>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#elif defined(__linux__)
#include <cerrno>
#include <fcntl.h>
#include <stdio.h>
#endif
#include "ps3pkg.h"
#include "sha1.h"

namespace fs = std::filesystem;

namespace {

const uint8_t kRetailKey[16] = {0x2E, 0x7B, 0x71, 0xD7, 0xC9, 0xC9, 0xA1, 0x4E, 0xA3, 0x22, 0x1F, 0x18, 0x88, 0x28, 0xB8, 0xF8};
const uint32_t kNpdrm = 0x80000001, kRaw = 0x80000003, kFolder = 0x80000004; // (0x80000000: may replace an older one)
const uint64_t kDataAt = 0x140, kTail = 0x60;

typedef std::vector<uint8_t> Bytes;
typedef std::function<void(const uint8_t *, size_t)> Sink;

uint64_t pad16(uint64_t n) { return (n + 15) & ~(uint64_t)15; }

void put(Bytes &b, uint64_t v, int bytes) {
    while (bytes-- > 0) {
        b.push_back((uint8_t)(v >> (bytes * 8)));
    }
}

struct Aes { // encryption only
    uint32_t key[44], table[256];
    uint8_t box[256];

    static uint32_t ror(uint32_t v, int n) { return n == 0 ? v : v >> n | v << (32 - n); }
    static uint8_t twice(uint8_t v) { return (uint8_t)(v << 1 ^ (v & 0x80 ? 0x1B : 0)); }
    explicit Aes(const uint8_t *k) {
        uint8_t p = 1, q = 1; // q is p's inverse all along
        do {
            p ^= twice(p);
            q ^= q << 1; q ^= q << 2; q ^= q << 4;
            q ^= q & 0x80 ? 0x09 : 0;
            box[p] = (uint8_t)(0x63 ^ q ^ (q << 1 | q >> 7) ^ (q << 2 | q >> 6) ^ (q << 3 | q >> 5) ^ (q << 4 | q >> 4));
        } while (p != 1);
        box[0] = 0x63;
        for (int i = 0; i < 256; i++) {
            uint32_t s = box[i], s2 = twice(box[i]);
            table[i] = s2 << 24 | s << 16 | s << 8 | (s2 ^ s);
        }
        uint8_t round = 1;
        for (int i = 0; i < 44; i++) {
            if (i < 4) {
                key[i] = word(k + i * 4);
                continue;
            }
            uint32_t t = key[i - 1];
            if (i % 4 == 0) {
                t = ror(t, 24);
                t = ((uint32_t)box[t >> 24] << 24 | box[t >> 16 & 255] << 16 | box[t >> 8 & 255] << 8 | box[t & 255]) ^ (uint32_t)round << 24;
                round = twice(round);
            }
            key[i] = key[i - 4] ^ t;
        }
    }
    static uint32_t word(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
    void block(const uint8_t in[16], uint8_t out[16]) const {
        uint32_t s[4], t[4];
        for (int i = 0; i < 4; i++) {
            s[i] = word(in + i * 4) ^ key[i];
        }
        for (int r = 4; r < 40; r += 4) {
            for (int i = 0; i < 4; i++) {
                t[i] = table[s[i] >> 24] ^ ror(table[s[(i + 1) & 3] >> 16 & 255], 8) ^ ror(table[s[(i + 2) & 3] >> 8 & 255], 16) ^
                       ror(table[s[(i + 3) & 3] & 255], 24) ^ key[r + i];
            }
            memcpy(s, t, sizeof(s));
        }
        for (int i = 0; i < 16; i++) {
            out[i] = box[s[(i / 4 + i % 4) & 3] >> (24 - i % 4 * 8) & 255] ^ (uint8_t)(key[40 + i / 4] >> (24 - i % 4 * 8));
        }
    }
};

// The 16 bytes number `n` of a debug package's cipher, which the header still uses.
void debug_block(const uint8_t key[16], uint64_t n, uint8_t out[16]) {
    uint8_t text[64] = {0}, hash[20];
    for (int i = 0; i < 32; i++) {
        text[i] = key[i % 8 + i / 16 * 8];
    }
    for (int i = 0; i < 8; i++) {
        text[56 + i] = (uint8_t)(n >> (56 - i * 8));
    }
    Sha1 sha;
    sha.add(text, sizeof(text));
    sha.digest(hash);
    memcpy(out, hash, 16);
}

Bytes middle_of_sha1(const Bytes &b) {
    uint8_t hash[20];
    Sha1 sha;
    sha.add(b.data(), b.size());
    sha.digest(hash);
    return Bytes(hash + 3, hash + 19);
}

void read(const PkgItem &item, const Sink &sink) {
    const std::vector<PkgPart> whole = {{item.path, item.offset, item.size}};
    std::ifstream f;
    std::string open;
    Bytes buf(4 << 20);
    for (const PkgPart &part : item.parts.empty() ? whole : item.parts) {
        if (open != part.path) {
            f = std::ifstream(fs::u8path(part.path), std::ios::binary);
            open = part.path;
        }
        f.seekg((std::streamoff)part.offset);
        for (uint64_t left = part.size; left > 0;) {
            size_t n = (size_t)std::min<uint64_t>(left, buf.size());
            if (!f.read((char *)buf.data(), (std::streamsize)n)) {
                throw std::runtime_error("cannot read " + part.path);
            }
            sink(buf.data(), n);
            left -= n;
        }
    }
}

bool is_program(const PkgItem &item) { return item.name == "USRDIR/EBOOT.BIN"; }
uint64_t size_in(const PkgItem &item) { return is_program(item) ? ((item.size - 0x30 + 63) & ~(uint64_t)63) + 0x30 : item.size; }

Bytes make_header(size_t count, uint64_t size, const std::string &id, const Bytes &digest, const Bytes &key) {
    Bytes b;
    for (uint32_t v : {0x7F504B47u, 1u, 0xC0u, 5u, 0x80u, (uint32_t)count}) { // (1 is a debug one: the 0x80 comes last)
        put(b, v, 4);
    }
    put(b, size + kDataAt + kTail, 8);
    put(b, kDataAt, 8);
    put(b, size, 8);
    b.insert(b.end(), id.begin(), id.end());
    b.resize(0x60);
    b.insert(b.end(), digest.begin(), digest.end());
    b.insert(b.end(), key.begin(), key.end());
    return b;
}

struct Cancelled {};

void write(std::ofstream &f, const std::string &id, const std::vector<PkgItem> &items, const PkgProgress &progress) {
    Bytes table, names, digest(16), key(16);
    uint64_t at = 0x20 * items.size();
    uint64_t sourceBytes = 0;
    for (const PkgItem &item : items) {
        at += pad16(item.name.size());
    }
    for (const PkgItem &item : items) {
        put(table, 0x20 * items.size() + names.size(), 4);
        put(table, item.name.size(), 4);
        put(table, at, 8);
        put(table, size_in(item), 8);
        put(table, item.path.empty() ? kFolder : is_program(item) ? kNpdrm : kRaw, 4);
        put(table, 0, 4);
        names.insert(names.end(), item.name.begin(), item.name.end());
        names.resize(pad16(names.size()));
        at += pad16(size_in(item));
        sourceBytes += item.size;
    }
    table.insert(table.end(), names.begin(), names.end());

    uint64_t done = 0, total = sourceBytes + at + kDataAt + kTail;
    auto report = [&](bool writing, size_t n) {
        done += n;
        if (progress && !progress(writing, done, total)) {
            throw Cancelled{};
        }
    };
    report(false, 0);
    Sha1 all;
    for (const PkgItem &item : items) {
        if (!item.path.empty()) {
            read(item, [&](const uint8_t *p, size_t n) {
                all.add(p, n);
                report(false, n);
            });
        }
    }
    Bytes blank = make_header(items.size(), at, "", digest, key);
    uint8_t hash[20];
    all.add(blank.data(), blank.size());
    all.add(table.data(), table.size());
    all.digest(hash);
    digest.assign(hash, hash + 16);
    debug_block(digest.data(), ~(uint64_t)0, key.data());

    Bytes head = make_header(items.size(), at, id, digest, key), headHash = middle_of_sha1(head), kind, inner(0x30), outer(0x30);
    for (uint32_t v : {1u, 4u, 3u, 2u, 4u, 5u /* a game */, 3u, 4u, 14u, 4u, 8u, (uint32_t)(at >> 32), (uint32_t)at, 5u, 4u, 0x10610000u}) {
        put(kind, v, 4);
    }
    Bytes kindHash = middle_of_sha1(kind);
    for (int i = 0; i < 3; i++) {
        debug_block(kindHash.data(), i, &inner[i * 16]);
        debug_block(headHash.data(), i, &outer[i * 16]);
    }
    for (int i = 0; i < 0x30; i++) {
        outer[i] ^= inner[i];
    }
    for (const Bytes &part : {headHash, outer, kind, kindHash, inner}) {
        head.insert(head.end(), part.begin(), part.end());
    }
    head[4] = 0x80; // a retail one

    Sha1 whole;
    auto out = [&](const uint8_t *p, size_t n) {
        whole.add(p, n);
        f.write((const char *)p, (std::streamsize)n);
        report(true, n);
    };
    Aes aes(kRetailKey);
    Bytes buf, counter = key;
    uint8_t mask[16];
    size_t used = 16;
    auto crypt = [&](const uint8_t *p, size_t n) {
        buf.assign(p, p + n);
        for (size_t i = 0; i < n; i++) {
            if (used == 16) {
                aes.block(counter.data(), mask);
                for (int c = 15; c >= 0 && ++counter[c] == 0; c--) {
                }
                used = 0;
            }
            buf[i] ^= mask[used++];
        }
        out(buf.data(), n);
    };
    const uint8_t zeros[64 + 16] = {0}; // (the program's size goes up to 63 over)
    out(head.data(), head.size());
    crypt(table.data(), table.size());
    for (const PkgItem &item : items) {
        if (!item.path.empty()) {
            read(item, crypt);
            crypt(zeros, (size_t)(pad16(size_in(item)) - item.size));
        }
    }
    out(zeros, kTail - 0x20);
    whole.digest(hash);
    f.write((const char *)hash, 20);
    f.write((const char *)zeros, 12);
    report(true, 32);
}

} // namespace

void Pkg_Publish(const fs::path &staged, const fs::path &done) {
#ifdef _WIN32
    if (!MoveFileExW(staged.c_str(), done.c_str(), 0)) {
        throw fs::filesystem_error("cannot publish PKG", staged, done,
                                   std::error_code(GetLastError(), std::system_category()));
    }
#else
#ifdef __linux__
    if (renameat2(AT_FDCWD, staged.c_str(), AT_FDCWD, done.c_str(), RENAME_NOREPLACE) == 0) {
        return;
    }
    if (errno != ENOSYS && errno != EINVAL && errno != EOPNOTSUPP) {
        throw fs::filesystem_error("cannot publish PKG", staged, done, std::error_code(errno, std::generic_category()));
    }
#endif
    fs::rename(staged, done); // a drive that cannot refuse to overwrite: MakePkg has looked just before
#endif
}

bool Pkg_Write(const std::string &out, const std::string &contentId, const std::vector<PkgItem> &items,
               const PkgProgress &progress) {
    fs::path part = fs::u8path(out + ".part"), done = fs::u8path(out);
    if (contentId.size() != 36) {
        throw std::runtime_error("a content id has 36 characters");
    }
    if (!fs::create_directory(part)) {
        throw std::runtime_error("temporary output already exists: " + out + ".part");
    }
    struct Cleanup {
        const fs::path &path;
        ~Cleanup() {
            std::error_code ignored;
            fs::remove_all(path, ignored);
        }
    } cleanup{part};
    try {
        fs::path staged = part / "output.pkg";
        std::ofstream f(staged, std::ios::binary);
        f.exceptions(std::ios::badbit | std::ios::failbit);
        write(f, contentId, items, progress);
        f.close();
        Pkg_Publish(staged, done);
    } catch (const Cancelled &) {
        return false;
    } catch (const std::ios_base::failure &) {
        throw std::runtime_error("cannot write " + out + " (is the disk full?)");
    }
    return true;
}

#ifdef PS3PKG_TOOL
static void add_folder(std::vector<PkgItem> &items, const fs::path &folder, const std::string &place) {
    std::vector<fs::directory_entry> list(fs::directory_iterator(folder), fs::directory_iterator{});
    std::sort(list.begin(), list.end(), [](const fs::directory_entry &a, const fs::directory_entry &b) { // files, then folders
        return a.is_directory() != b.is_directory() ? b.is_directory() : a.path().filename() < b.path().filename();
    });
    for (const fs::directory_entry &e : list) {
        std::string name = place + e.path().filename().u8string();
        items.push_back(e.is_directory() ? PkgItem{name, "", 0, 0} : PkgItem{name, e.path().u8string(), 0, e.file_size()});
        if (e.is_directory()) {
            add_folder(items, e.path(), name + "/");
        }
    }
}

int main(int argc, char **argv) {
    std::vector<PkgItem> items;
    if (argc < 4) {
        fprintf(stderr, "usage: ps3pkg <content id> <out.pkg> <folder> [<folder>=<its place in the package>...]\n");
        return 2;
    }
    try {
        for (int i = 3; i < argc; i++) {
            std::string folder = argv[i], place;
            size_t equals = folder.rfind('=');
            if (equals != std::string::npos) {
                place = folder.substr(equals + 1);
                items.push_back({place, "", 0, 0});
                place += "/";
                folder.resize(equals);
            }
            add_folder(items, folder, place);
        }
        fs::remove(argv[2]); // Pkg_Write keeps what is there, and a build replaces its last one
        Pkg_Write(argv[2], argv[1], items);
    } catch (const std::exception &e) {
        fprintf(stderr, "ps3pkg: %s\n", e.what());
        return 1;
    }
    printf("%s: %zu files and folders, %llu bytes\n", argv[2], items.size(), (unsigned long long)fs::file_size(argv[2]));
    return 0;
}
#endif
