// bt3-make-pkg: the player's own USA disc image and the release's game/ folder in, the package a PS3 installs out.
// No Docker, Python or 7-Zip. Built by ps3make.sh for Windows and Linux. ISO 9660 and the USA disc check follow native.cpp.
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <stdexcept>
#include <utility>
#include "ps3make.h"
#include "ps3pkg.h"
#include "sha1.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#endif

namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;

extern "C" int Make_Menu_Font(int argc, char **argv);
extern "C" int Port_FpPackage(FILE *out, const char *archive); // src/plat_fprint.c

extern "C" FILE *ps3make_fopen(const char *path, const char *mode) {
#ifdef _WIN32
    try {
        return _wfopen(fs::u8path(path).c_str(), fs::u8path(mode).c_str());
    } catch (...) {
        return nullptr;
    }
#else
    return fopen(path, mode);
#endif
}

namespace {

const char *kIsoBad = "Invalid or truncated ISO. / ISO inválida o incompleta.";
// (the window shows the half in its language of what starts with "This ISO")
const char *kUsaNeeded = " A USA one is needed (SLUS-21678): original, translated or modified. / ";
const char *kNeedsUsa = " Hace falta la de USA (SLUS-21678), original, traducida o modificada.";
const char *kMenuBad = "Damaged menu data. / Datos del menú dañados.";
const char *kOutputBad = "Cannot write PKG (check permissions and free space). / No se puede escribir el PKG.";
const char *kData = "USRDIR/bt3-usa/";
const size_t kSector = 2048;

uint16_t le16(const uint8_t *p) { return p[0] | (uint16_t)p[1] << 8; }
uint32_t le32(const uint8_t *p) { return le16(p) | (uint32_t)le16(p + 2) << 16; }

std::string upper(std::string s) {
    for (char &c : s) {
        if (c >= 'a' && c <= 'z') {
            c -= 'a' - 'A';
        }
    }
    return s;
}

struct Iso {
    std::ifstream in;
    uint64_t size;
    std::vector<PkgItem> files;
    std::string path;

    void read(uint64_t at, void *buf, size_t n) {
        if (at > size || n > size - at || !in.seekg(at) || !in.read((char *)buf, n)) {
            throw std::runtime_error(kIsoBad);
        }
    }

    Bytes read(uint64_t at, size_t n) {
        Bytes data(n);
        read(at, data.data(), data.size());
        return data;
    }

    // Only what goes into the package has to be sound (get, below): a bad record of anything else is passed over.
    void walk(uint64_t at, uint32_t n, const std::string &dir, int depth) {
        const bool ours = depth == 0 || dir == "DATA/" || dir == "BIN/";
        if (depth > 8 || n == 0 || at > size || n > size - at) {
            if (ours) {
                throw std::runtime_error(kIsoBad);
            }
            return;
        }
        uint8_t d[kSector];
        bool more = false;
        for (uint64_t sector = 0; sector < n; sector += kSector) {
            size_t len = (size_t)std::min<uint64_t>(kSector, n - sector);
            read(at + sector, d, len);
            for (size_t pos = 0; pos < len && d[pos]; pos += d[pos]) {
                const uint8_t *p = d + pos;
                if (p[0] < 34 || p[0] > len - pos || p[32] == 0 || p[32] > p[0] - 33) {
                    if (ours) {
                        throw std::runtime_error(kIsoBad);
                    }
                    break;
                }
                if (p[32] == 1 && p[33] <= 1) {
                    continue;
                }
                std::string name((const char *)p + 33, p[32]);
                name = upper(name.substr(0, name.find(';')));
                if (!name.empty() && name.back() == '.') {
                    name.pop_back();
                }
                if (name.empty() || name == "." || name == ".." || name.find_first_of("/\\") != std::string::npos ||
                    name.find('\0') != std::string::npos || p[26] != 0 || p[27] != 0) {
                    continue;
                }
                uint64_t offset = ((uint64_t)le32(p + 2) + p[1]) * kSector;
                uint32_t bytes = le32(p + 10);
                if (p[25] & 2) {
                    walk(offset, bytes, dir + name + "/", depth + 1);
                } else if (more) { // the next piece of the same file
                    if (files.back().name != dir + name || files.back().offset + files.back().size != offset) {
                        throw std::runtime_error(kIsoBad);
                    }
                    files.back().size += bytes;
                } else {
                    files.push_back({dir + name, path, offset, bytes});
                }
                more = p[25] & 0x80;
            }
        }
    }

    explicit Iso(const fs::path &file) : in(file, std::ios::binary), path(file.u8string()) {
        if (!in) {
            throw std::runtime_error("Could not open ISO. / No se pudo abrir la ISO: " + path);
        }
        size = fs::file_size(file);
        uint8_t pvd[kSector] = {}; // (its size of the volume is not asked: images without the last padding are whole)
        if (size >= 32) {
            read(0, pvd, 32);
        }
        for (const char *magic : {"CISO", "ZISO", "MComprHD", "\x1F\x8B", "PK\3\4", "7z\xBC\xAF", "Rar!"}) {
            if (memcmp(pvd, magic, strlen(magic)) == 0) {
                throw std::runtime_error("This ISO is compressed: unpack it or convert it to a plain .iso. / "
                                         "Esta ISO está comprimida: descomprímela o conviértela a .iso normal.");
            }
        }
        if (memcmp(pvd + 24, "\x5D\x1C\x9E\xA3", 4) == 0) {
            throw std::runtime_error(std::string("This ISO is a Wii one.") + kUsaNeeded + "Esta ISO es de Wii." + kNeedsUsa);
        }
        read(16 * kSector, pvd, sizeof(pvd));
        if (pvd[0] != 1 || memcmp(pvd + 1, "CD001", 5) != 0 || le16(pvd + 128) != kSector || pvd[156] < 34) {
            throw std::runtime_error(kIsoBad);
        }
        walk((uint64_t)le32(pvd + 158) * kSector, le32(pvd + 166), "", 0);
    }

    const PkgItem &get(const std::string &name) const {
        const auto f = std::find_if(files.begin(), files.end(), [&](const PkgItem &i) { return i.name == name; });
        if (f == files.end()) {
            throw std::runtime_error("This ISO is incomplete: it has no " + name + ". / Esta ISO está incompleta: le falta " + name + ".");
        }
        if (f->offset > size || f->size > size - f->offset) {
            throw std::runtime_error("This ISO is cut short: part of " + name + " is missing. / Esta ISO está cortada: a " +
                                     name + " le falta una parte.");
        }
        return *f;
    }

    // Any disc with the USA program, whatever its archives hold. True: that program is the original one. False: a modified
    // one whose tables are still where the game looks for them (plat_mem.c, Port_LoadGameData).
    bool check_program() {
        const std::string usa = "SLUS_216.78";
        if (std::none_of(files.begin(), files.end(), [&](const PkgItem &i) { return i.name == usa; })) {
            for (const PkgItem &i : files) {
                std::string id = i.name.substr(0, 4);
                if (i.name.size() == usa.size() && i.name[4] == '_' && i.name[8] == '.') {
                    bool pal = id == "SLES" || id == "SCES", japan = id == "SLPS" || id == "SLPM";
                    throw std::runtime_error("This ISO is " + std::string(pal ? "a European one" : japan ? "a Japanese one" : "another game's or mod's") + " (" +
                                             i.name + ")." + kUsaNeeded + "Esta ISO es " +
                                             (pal ? "europea" : japan ? "japonesa" : "de otro juego o mod") + " (" + i.name + ")." + kNeedsUsa);
                }
            }
            throw std::runtime_error(std::string("This ISO is not a Budokai Tenkaichi 3 one.") + kUsaNeeded +
                                     "Esta ISO no es de Budokai Tenkaichi 3." + kNeedsUsa);
        }
        const std::string changed = "This ISO's program is too different for the game to use. / "
                                    "Esta ISO tiene un programa muy cambiado y el juego no lo puede usar.";
        const auto &slus = get(usa), &dbzp = get("BIN/DBZP.BIN");
        if (slus.size > 4 * 1024 * 1024 || dbzp.size != 563996) {
            throw std::runtime_error(changed);
        }
        Bytes elf = read(slus.offset, slus.size), menu = read(dbzp.offset, dbzp.size);
        const uint32_t base = 0x100000, end = 0x2FF180;
        Bytes rom(end - base);
        if (elf.size() < 0x34 || memcmp(elf.data(), "\177ELF", 4) != 0) {
            throw std::runtime_error(changed);
        }
        uint64_t off = le32(&elf[0x20]);
        uint16_t stride = le16(&elf[0x2E]), count = le16(&elf[0x30]);
        if (stride < 24 || off + (uint64_t)stride * count > elf.size()) {
            throw std::runtime_error(changed);
        }
        Sha1 a, b, layout; // (the type, flags, address and size of each loaded section)
        for (unsigned i = 0; i < count; ++i) {
            const uint8_t *sh = &elf[off + i * stride];
            uint32_t addr = le32(sh + 12), src = le32(sh + 16), n = le32(sh + 20);
            if (le32(sh + 8) & 2) {
                layout.add(sh + 4, 12);
                layout.add(sh + 20, 4);
            }
            if ((le32(sh + 8) & 2) && le32(sh + 4) != 8 && n && addr >= base &&
                (uint64_t)addr + n <= end && (uint64_t)src + n <= elf.size()) {
                memcpy(&rom[addr - base], &elf[src], n);
            }
        }
        a.add(rom.data(), rom.size());
        b.add(menu.data(), menu.size());
        if (layout.hex() != "90544e381fa6247497d009a8e42153c24962ea40") {
            throw std::runtime_error(changed);
        }
        return a.hex() == "caee6c2269bba89fc51eea9e7beac3adbec9dc52" && b.hex() == "4f910969e05d9b25c83af7642b60da9949a4348b";
    }

    // The files of the game's folder: the three archives have to be there; the films may not.
    std::vector<PkgItem> data() const {
        for (const char *archive : {"DATA/PZS3US0.AFS", "DATA/PZS3US1.AFS", "DATA/PZS3US2.AFS"}) {
            get(archive); // it throws
        }
        std::vector<PkgItem> found;
        for (const PkgItem &file : files) {
            if (file.name.rfind("DATA/", 0) == 0) {
                found.push_back(get(file.name));
            }
        }
        return found;
    }

    Bytes menu_member(unsigned index) {
        const auto &afs = get("DATA/PZS3US1.AFS");
        uint8_t head[8], entry[8];
        if (afs.size < sizeof(head)) {
            throw std::runtime_error(kMenuBad);
        }
        read(afs.offset, head, sizeof(head));
        uint64_t count = le32(head + 4);
        if (memcmp(head, "AFS\0", 4) || index >= count || 8 + count * 8 > afs.size) {
            throw std::runtime_error(kMenuBad);
        }
        read(afs.offset + 8 + index * 8, entry, sizeof(entry));
        uint64_t offset = le32(entry), n = le32(entry + 4);
        if (offset + n > afs.size || n > 64 * 1024 * 1024) {
            throw std::runtime_error(kMenuBad);
        }
        return read(afs.offset + offset, n);
    }
};

struct View {
    const uint8_t *data;
    size_t size;

    const uint8_t *at(uint64_t offset, size_t n) const {
        if (offset > size || n > size - offset) {
            throw std::runtime_error(kMenuBad);
        }
        return data + offset;
    }

    uint32_t word(uint64_t offset) const { return le32(at(offset, 4)); }

    View section(unsigned index) const {
        size_t offset = word(index * 4) & ~3u;
        return {at(offset, 0), size - offset};
    }
};

Bytes unpack(View src) {
    uint32_t size = src.word(0), packed = src.word(4);
    if (size > 64 * 1024 * 1024) {
        throw std::runtime_error(kMenuBad);
    }
    View data{src.at(8, packed), packed};
    Bytes out;
    out.reserve(size);
    size_t pos = 0;
    auto next = [&]() { return *data.at(pos++, 1); };
    while (pos < data.size) {
        uint8_t left[256], right[256] = {};
        for (unsigned i = 0; i < 256; ++i) {
            left[i] = (uint8_t)i;
        }
        for (unsigned c = 0; c < 256;) {
            unsigned count = next();
            if (count > 127) {
                c += count - 127;
                count = 0;
            }
            if (c == 256) {
                break;
            }
            if (c + count >= 256) {
                throw std::runtime_error(kMenuBad);
            }
            for (unsigned i = 0; i <= count; ++i, ++c) {
                left[c] = next();
                if (left[c] != c) {
                    right[c] = next();
                }
            }
        }
        unsigned block = (unsigned)next() << 8;
        block |= next();
        for (unsigned i = 0; i < block; ++i) {
            uint8_t stack[256] = {next()};
            unsigned used = 1;
            while (used) {
                uint8_t value = stack[--used];
                if (left[value] == value && out.size() < size) {
                    out.push_back(value);
                } else if (left[value] != value && used + 2 <= 256) {
                    stack[used++] = right[value];
                    stack[used++] = left[value];
                } else {
                    throw std::runtime_error(kMenuBad);
                }
            }
        }
    }
    if (out.size() != size) {
        throw std::runtime_error(kMenuBad);
    }
    return out;
}

const unsigned kBlock[4][8] = {
    {0,1,4,5,16,17,20,21}, {2,3,6,7,18,19,22,23}, {8,9,12,13,24,25,28,29}, {10,11,14,15,26,27,30,31}
};
const unsigned kBlock16[8][4] = {
    {0,2,8,10}, {1,3,9,11}, {4,6,12,14}, {5,7,13,15},
    {16,18,24,26}, {17,19,25,27}, {20,22,28,30}, {21,23,29,31}
};
const unsigned kCol8[4][16] = {
    {0,4,16,20,32,36,48,52,2,6,18,22,34,38,50,54},
    {8,12,24,28,40,44,56,60,10,14,26,30,42,46,58,62},
    {33,37,49,53,1,5,17,21,35,39,51,55,3,7,19,23},
    {41,45,57,61,9,13,25,29,43,47,59,63,11,15,27,31}
};
const unsigned kCol4[4][32] = {
    {0,8,32,40,64,72,96,104,2,10,34,42,66,74,98,106,4,12,36,44,68,76,100,108,6,14,38,46,70,78,102,110},
    {16,24,48,56,80,88,112,120,18,26,50,58,82,90,114,122,20,28,52,60,84,92,116,124,22,30,54,62,86,94,118,126},
    {65,73,97,105,1,9,33,41,67,75,99,107,3,11,35,43,69,77,101,109,5,13,37,45,71,79,103,111,7,15,39,47},
    {81,89,113,121,17,25,49,57,83,91,115,123,19,27,51,59,85,93,117,125,21,29,53,61,87,95,119,127,23,31,55,63}
};

const unsigned kSheetW = 512, kSheetH = 256;

void texture(View data, unsigned index, Bytes &sheet, unsigned row = 0) {
    const uint8_t *e = data.at((uint64_t)data.word(4) * 4 + index * 64, 64);
    uint32_t tex0 = le32(e + 48), high = le32(e + 52);
    unsigned w = 1u << ((tex0 >> 26) & 15), h = 1u << ((tex0 >> 30) | ((high & 3) << 2));
    unsigned psm = (tex0 >> 20) & 63, dbw = e[24] & 63, tbw = (tex0 >> 14) & 63;
    if (w > 512 || h > 512 || (psm != 19 && psm != 20) || le32(e + 24) >> 8) {
        throw std::runtime_error(kMenuBad);
    }
    uint64_t pixels = (uint64_t)le32(e) * 4 + 96, palette = (uint64_t)le32(e + 4) * 4 + 96;
    unsigned uw = data.word(pixels - 48) & 4095, uh = data.word(pixels - 44) & 4095;
    const uint8_t *upload = data.at(pixels, uw * uh * 4);
    const uint8_t *colors = data.at(palette, psm == 19 ? 1024 : 64);

    std::vector<int> map(512 * 512 * 4, -1);
    for (unsigned y = 0; y < uh; ++y) {
        for (unsigned x = 0; x < uw; ++x) {
            unsigned block = (y & ~31u) * dbw + ((x >> 1) & ~31u) + kBlock[(y >> 3) & 3][(x >> 3) & 7];
            unsigned col = (y & 6) * 8 + (y & 1) * 2 + (x & 6) * 2 + (x & 1);
            unsigned at = (block * 64 + col) * 4;
            if (at + 4 > map.size()) {
                throw std::runtime_error(kMenuBad);
            }
            for (unsigned i = 0; i < 4; ++i) {
                map[at + i] = (int)((y * uw + x) * 4 + i);
            }
        }
    }
    h = std::min(h, row ? 64u : kSheetH);
    for (unsigned y = 0; y < h; ++y) {
        unsigned col = (y & 15) >> 2;
        for (unsigned x = 0; x < w; ++x) {
            unsigned sx = x ^ (col & 1 ? 4 : 0), addr, shift = 0;
            if (psm == 19) {
                unsigned block = ((y >> 1) & ~31u) * (tbw >> 1) + ((x >> 2) & ~31u) + kBlock[(y >> 4) & 3][(x >> 4) & 7];
                addr = block * 256 + kCol8[y & 3][sx & 15] + col * 64;
            } else {
                unsigned block = ((y >> 2) & ~31u) * (tbw >> 1) + ((x >> 2) & ~31u) + kBlock16[(y >> 4) & 7][(x >> 5) & 3];
                unsigned a = block * 512 + kCol4[y & 3][sx & 31] + col * 128;
                addr = a >> 1;
                shift = (a & 1) * 4;
            }
            if (addr >= map.size() || map[addr] < 0) {
                throw std::runtime_error(kMenuBad);
            }
            unsigned color = upload[map[addr]];
            color = psm == 19 ? (color & 0xE7) | ((color & 8) << 1) | ((color & 16) >> 1) : (color >> shift) & 15;
            memcpy(&sheet[((row + y) * kSheetW + x) * 4], colors + color * 4, 4);
        }
    }
}

void save(const fs::path &file, const void *data, size_t size) {
    std::ofstream out(file, std::ios::binary);
    out.write((const char *)data, size);
    out.close();
    if (!out) {
        throw std::runtime_error(kOutputBad);
    }
}

const char *kFont = "bt3_menu_font.bin", *kLabels = "bt3_menu_labels.bin";

void make_font(Iso &iso, const fs::path &work) {
    struct Group {
        unsigned member, packed, part, first, count;
        const char *name;
    };
    const Group groups[] = {
        {448, 2, 6, 0, 9, "stage"}, {449, 2, 5, 0, 2, "main"}, {449, 2, 6, 0, 2, "main_sel"},
        {453, 1, 16, 0, 2, "option"}, {453, 1, 16, 2, 2, "option_sel"},
        {453, 1, 14, 0, 2, "value"}, {453, 1, 14, 2, 2, "value_sel"}
    };
    Bytes pack;
    unsigned loaded = 0;
    for (const Group &g : groups) {
        if (loaded != g.member) {
            Bytes raw = iso.menu_member(g.member);
            pack = unpack(View{raw.data(), raw.size()}.section(g.packed));
            loaded = g.member;
        }
        View view{pack.data(), pack.size()};
        for (unsigned i = 0; i < g.count; ++i) {
            Bytes sheet(kSheetW * kSheetH * 4);
            texture(view.section(g.part), g.first + i, sheet);
            if (g.part == 14 && i == 1) {
                texture(view.section(27), g.first / 2, sheet, 5 * 32);
            }
            save(work / (g.name + std::to_string(i) + ".rgba"), sheet.data(), sheet.size());
        }
    }
    const char labels[] =
#include "ps3make_labels.inc"
    ;
    save(work / "labels.txt", labels, sizeof(labels) - 1);
    std::string args[] = {"make_menu_font", work.u8string(), (work / kFont).u8string(),
                          (work / "labels.txt").u8string(), (work / kLabels).u8string()};
    char *argv[] = {args[0].data(), args[1].data(), args[2].data(), args[3].data(), args[4].data(), nullptr};
    if (Make_Menu_Font(5, argv) != 0) {
        throw std::runtime_error("Could not generate menu lettering. / No se pudieron generar las letras.");
    }
}

struct Work {
    fs::path path;

    explicit Work(const fs::path &parent) {
        std::random_device random;
        for (int i = 0; i < 8; ++i) {
            auto candidate = parent / (".bt3-pkg-" + std::to_string(random()));
            std::error_code error;
            if (fs::create_directory(candidate, error)) {
                path = candidate;
                return;
            }
            if (error) {
                break;
            }
        }
        throw std::runtime_error(kOutputBad);
    }

    ~Work() {
        std::error_code ignored;
        fs::remove_all(path, ignored);
    }
};

void add_local(std::vector<PkgItem> &items, const fs::path &file, const std::string &name) {
    if (!fs::is_regular_file(file) || (name == "USRDIR/EBOOT.BIN" && fs::file_size(file) < 0x30)) {
        throw std::runtime_error("Missing or invalid game file. / Falta un archivo de game/ o es inválido: " + file.u8string());
    }
    items.push_back({name, file.u8string(), 0, fs::file_size(file)});
}

void add_folder(std::vector<PkgItem> &items, const std::string &name) {
    auto it = std::find_if(items.begin(), items.end(), [&](const PkgItem &item) { return item.name == name; });
    if (it == items.end()) {
        items.push_back({name, "", 0, 0});
    }
}

void add_disc(std::vector<PkgItem> &items, PkgItem file) {
    std::string name = kData + file.name;
    for (size_t i = name.find('/', strlen(kData)); i != std::string::npos; i = name.find('/', i + 1)) {
        add_folder(items, name.substr(0, i));
    }
    file.name = name;
    items.push_back(std::move(file));
}

// Keeps an archive's repeated entries once. The game finds each entry by the archive's table, so several can be in one place.
// An archive of another shape stays as it is. False: cancelled.
bool share_copies(Iso &iso, PkgItem &afs, const fs::path &index, const std::function<bool()> &go) {
    if (afs.size < 8) {
        return true;
    }
    Bytes head = iso.read(afs.offset, 8);
    const uint64_t count = le32(&head[4]), entries = count + 1; // (the last one is the table of names)
    if (memcmp(head.data(), "AFS", 4) != 0 || count > 1000000 || 8 + entries * 8 > afs.size) {
        return true;
    }
    head = iso.read(afs.offset, 8 + entries * 8);
    uint64_t first = afs.size;
    for (uint64_t i = 0; i < entries; ++i) {
        uint64_t at = le32(&head[8 + i * 8]), n = le32(&head[12 + i * 8]);
        if (at % kSector || (at + n + kSector - 1) / kSector * kSector > afs.size) {
            return true;
        }
        first = n ? std::min(first, at) : first;
    }
    if (first < head.size() || first == afs.size) {
        return true;
    }
    head = iso.read(afs.offset, first);
    std::vector<PkgPart> parts = {{index.u8string(), 0, first}};
    std::map<std::string, uint64_t> placed;
    uint64_t end = first;
    for (uint64_t i = 0; i < entries; ++i) {
        if (!go()) {
            return false;
        }
        uint8_t *entry = &head[8 + i * 8];
        uint64_t from = afs.offset + le32(entry), n = le32(entry + 4), whole = (n + kSector - 1) / kSector * kSector;
        uint64_t at = first;
        if (n) {
            Bytes data = iso.read(from, n);
            Sha1 sha;
            sha.add(data.data(), data.size());
            auto put = placed.emplace(sha.hex() + std::to_string(n), end);
            at = put.first->second;
            if (put.second) {
                if (parts.back().path == afs.path && parts.back().offset + parts.back().size == from) {
                    parts.back().size += whole;
                } else {
                    parts.push_back({afs.path, from, whole});
                }
                end += whole;
            }
        }
        for (int b = 0; b < 4; ++b) {
            entry[b] = (uint8_t)(at >> (b * 8));
        }
    }
    save(index, head.data(), head.size());
    afs.parts = std::move(parts);
    afs.size = end;
    return true;
}

// What Port_FpPackage reads: an entry's bytes come from the disc's archive, its place is that in the package's.
struct FpSource {
    Iso *iso;
    uint64_t archive, size;
    Bytes disc, package; // the two tables
    std::function<bool()> go;
} *fp_source;

Bytes afs_table(const std::function<void(uint64_t, void *, size_t)> &read, uint64_t size) {
    uint8_t head[8];
    read(0, head, sizeof(head));
    uint64_t count = le32(head + 4);
    if (memcmp(head, "AFS", 4) != 0 || count > 1000000 || 8 + count * 8 > size) {
        throw std::runtime_error(kMenuBad);
    }
    Bytes table(count * 8);
    read(8, table.data(), table.size());
    return table;
}

// The check of the fight's data that a console does before its first online match, done here. False: cancelled.
bool check_data(Iso &iso, const PkgItem &afs, const fs::path &index, const fs::path &out, const std::function<bool()> &go) {
    bool cancelled = false;
    const PkgItem &disc = iso.get("DATA/PZS3US1.AFS");
    FpSource source{&iso, disc.offset, disc.size, {}, {}, [&] { return !(cancelled = !go()); }};
    try {
        source.disc = source.package = afs_table([&](uint64_t at, void *to, size_t n) { iso.read(source.archive + at, to, n); }, disc.size);
        if (!afs.parts.empty()) { // share_copies has moved the entries
            std::ifstream f(index, std::ios::binary);
            source.package = afs_table([&](uint64_t at, void *to, size_t n) {
                if (!f.seekg(at) || !f.read((char *)to, n)) {
                    throw std::runtime_error(kMenuBad);
                }
            }, afs.size);
        }
    } catch (const std::runtime_error &) { // an archive of another shape: the console looks at it
        return true;
    }
    fp_source = &source;
    FILE *f = ps3make_fopen(out.u8string().c_str(), "wb");
    bool made = f && Port_FpPackage(f, "/dev_hdd0/game/BT3P00001/USRDIR/bt3-usa/DATA/PZS3US1.AFS");
    if (f) {
        made = !ferror(f) && made;
        made = fclose(f) == 0 && made;
    }
    fp_source = nullptr;
    if (!made) {
        std::error_code ignored;
        fs::remove(out, ignored); // the console does it by itself
    }
    return !cancelled;
}

bool exists_at(const fs::path &file) {
    return fs::exists(fs::symlink_status(file));
}

#ifdef _WIN32
void connect_output(FILE *stream, HANDLE redirected) {
    if (!redirected) {
        DWORD mode;
        HANDLE handle = GetStdHandle(stream == stdout ? STD_OUTPUT_HANDLE : STD_ERROR_HANDLE);
        if (GetConsoleMode(handle, &mode)) {
            freopen("CONOUT$", "w", stream);
        }
        return;
    }
    if (_fileno(stream) < 0) {
        freopen("NUL", "w", stream);
    }
    int fd = _open_osfhandle((intptr_t)redirected, _O_WRONLY | _O_TEXT);
    if (fd >= 0) {
        _dup2(fd, _fileno(stream));
        _close(fd);
    } else {
        CloseHandle(redirected);
    }
}

HANDLE redirected_output(DWORD id) {
    HANDLE handle = GetStdHandle(id), copy = nullptr;
    DWORD type = GetFileType(handle);
    if (type == FILE_TYPE_PIPE || type == FILE_TYPE_DISK) {
        DuplicateHandle(GetCurrentProcess(), handle, GetCurrentProcess(), &copy, 0, FALSE, DUPLICATE_SAME_ACCESS);
    }
    return copy;
}
#endif

int run_cli(int argc, const fs::path &beside, const fs::path &input, const fs::path &output) {
    if (argc > 3 || input == "--help" || input == "-h") {
        std::cout << "Usage / Uso: bt3-make-pkg [image.iso] [output.pkg]\n";
        return argc > 3 ? 2 : 0;
    }
    if (input.empty()) {
        throw std::runtime_error("No ISO path supplied. / Falta la ruta de la ISO.");
    }
    fs::path done = fs::absolute(argc > 2 ? output : beside / "BT3P00001.pkg");
    MakePkg(beside, input, done, [last = PkgStep::Check](PkgStep step, uint64_t, uint64_t total) mutable {
        if (step == PkgStep::Check) {
            std::cout << "[1/3] Checking the ISO / Revisando la ISO" << std::endl;
        } else if (step == PkgStep::Letters) {
            std::cout << "[2/3] Generating menu lettering / Generando las letras" << std::endl;
        } else if (step == PkgStep::Share && last != step) {
            std::cout << "      Keeping repeated files once / Guardando una sola vez lo repetido" << std::endl;
        } else if (step == PkgStep::Data && last != step) {
            std::cout << "      Checking the data for online play / Revisando los datos para el online" << std::endl;
        } else if (step == PkgStep::Read && !total) {
            std::cout << "[3/3] Writing PKG / Escribiendo el PKG" << std::endl;
        }
        last = step;
        return true;
    });
    std::cout << "PKG ready / PKG listo: " << done.u8string() << '\n';
    if (fs::file_size(done) > kPkgFat32) {
        std::cout << "Over 4 GB: too big for FAT32, copy it over the network to /dev_hdd0/packages. / "
                     "Pesa más de 4 GB: no cabe en FAT32, cópialo por red a /dev_hdd0/packages.\n";
    }
    return 0;
}

} // namespace

extern "C" int Pkg_FpEntry(int index, uint32_t *base, uint32_t *size) {
    if ((size_t)index >= fp_source->disc.size() / 8 || fp_source->package.size() != fp_source->disc.size() || !fp_source->go() ||
        (uint64_t)le32(&fp_source->disc[index * 8]) + le32(&fp_source->disc[index * 8 + 4]) > fp_source->size) {
        return 0;
    }
    *base = le32(&fp_source->package[index * 8]);
    *size = le32(&fp_source->package[index * 8 + 4]);
    return 1;
}

extern "C" int Pkg_FpRead(int index, uint32_t at, uint8_t *to, size_t n) {
    try {
        fp_source->iso->read(fp_source->archive + le32(&fp_source->disc[index * 8]) + at, to, n);
        return 1;
    } catch (const std::exception &) { // (it is C that has called)
        return 0;
    }
}

fs::path FindPkgIso(const fs::path &beside) {
    fs::path image;
    for (const auto &entry : fs::directory_iterator(beside)) {
        if (entry.is_regular_file() && upper(entry.path().extension().u8string()) == ".ISO") {
            if (!image.empty()) {
                return {};
            }
            image = entry.path();
        }
    }
    return image;
}

PkgDisc CheckPkgIso(const fs::path &image) {
    Iso iso(image);
    bool original = iso.check_program();
    uint64_t bytes = 24 * 1024 * 1024;
    for (const PkgItem &file : iso.data()) {
        bytes += file.size;
    }
    return {std::max(kPkgMinSpace, bytes), original};
}

bool MakePkg(const fs::path &beside, const fs::path &image, const fs::path &done, const MakeProgress &progress) {
    fs::path parent = done.parent_path(), game = beside / "game";

    if (!progress(PkgStep::Check, 0, 0)) {
        return false;
    }
    Iso iso(image);
    if (!iso.check_program()) {
        std::cerr << "Modified ISO: something may fail in the game. / ISO modificada: puede que algo falle en el juego.\n";
    }

    std::vector<PkgItem> items;
    add_local(items, game / "PARAM.SFO", "PARAM.SFO");
    add_local(items, game / "ICON0.PNG", "ICON0.PNG");
    add_folder(items, "USRDIR");
    add_local(items, game / "USRDIR/EBOOT.BIN", "USRDIR/EBOOT.BIN");
    add_local(items, game / "USRDIR/EBOOT.BIN.dat", "USRDIR/EBOOT.BIN.dat");
    add_local(items, game / "USRDIR/ICON0.PNG", "USRDIR/ICON0.PNG");
    add_local(items, game / "USRDIR/bt3_settings.txt", "USRDIR/bt3_settings.txt");
    add_folder(items, "USRDIR/bt3-usa");
    add_disc(items, iso.get("SLUS_216.78"));
    add_disc(items, iso.get("BIN/DBZP.BIN"));
    for (const PkgItem &file : iso.data()) {
        add_disc(items, file);
    }

    uint64_t needed = 16 * 1024 * 1024; // Cutter scratch space, generated assets and package alignment.
    for (const PkgItem &item : items) {
        needed += item.size + item.name.size() + 64;
    }
    if (exists_at(done)) {
        throw std::runtime_error("Output already exists. / La salida ya existe: " + done.u8string());
    }
    std::error_code error;
    auto space = fs::space(parent, error);
    if (error) {
        throw std::runtime_error(kOutputBad);
    }
    if (space.available < std::max(kPkgMinSpace, needed)) {
        throw std::runtime_error("Not enough disk space (at least 3.1 GB). / Espacio insuficiente para el PKG (mínimo 3,1 GB).");
    }
    if (!progress(PkgStep::Letters, 0, 0)) {
        return false;
    }
    Work work(parent);
    try {
        make_font(iso, work.path);
        std::string assets = std::string(kData) + "game-text/assets";
        add_folder(items, std::string(kData) + "game-text");
        add_folder(items, assets);
        add_local(items, work.path / kFont, assets + "/" + kFont);
        add_local(items, work.path / kLabels, assets + "/" + kLabels);
    } catch (const std::runtime_error &) { // a translated disc draws other words: the game keeps its own Options menu
        std::cerr << "Translated ISO: use your panel shortcut for port settings. / ISO traducida: usa el atajo del panel para abrir los ajustes del port.\n";
    }
    for (const char *archive : {"PZS3US2.AFS", "PZS3US1.AFS"}) {
        auto item = std::find_if(items.begin(), items.end(), [&](const PkgItem &i) { return i.name == std::string(kData) + "DATA/" + archive; });
        if (needed > kPkgFat32) {
            needed -= item->size;
            if (!share_copies(iso, *item, work.path / archive, [&] { return progress(PkgStep::Share, 0, 0); })) {
                return false;
            }
            needed += item->size;
        }
    }

    const auto afs = std::find_if(items.begin(), items.end(), [&](const PkgItem &i) { return i.name == std::string(kData) + "DATA/PZS3US1.AFS"; });
    if (!check_data(iso, *afs, work.path / "PZS3US1.AFS", work.path / "fingerprint.bin", [&] { return progress(PkgStep::Data, 0, 0); })) {
        return false;
    }
    if (fs::exists(work.path / "fingerprint.bin")) {
        add_local(items, work.path / "fingerprint.bin", "USRDIR/fingerprint.bin");
    }

    if (!progress(PkgStep::Read, 0, 0)) {
        return false;
    }
    auto staged = work.path / "output.pkg";
    try {
        uint64_t total = 0;
        if (!Pkg_Write(staged.u8string(), "UP0001-BT3P00001_00-0000000000000000", items,
                       [&](bool writing, uint64_t doneBytes, uint64_t bytes) {
                           total = bytes;
                           return progress(writing ? PkgStep::Write : PkgStep::Read, doneBytes, bytes);
                       }) || !progress(PkgStep::Write, total, total)) {
            return false;
        }
        if (exists_at(done)) {
            throw std::runtime_error("Output already exists. / La salida ya existe.");
        }
        Pkg_Publish(staged, done);
    } catch (const std::exception &e) {
        throw std::runtime_error(std::string(kOutputBad) + " " + e.what());
    }
    return true;
}

#ifdef _WIN32
int wmain(int argc, wchar_t **argv) {
    UINT priorCodePage = 0;
    if (argc > 1) {
        HANDLE out = redirected_output(STD_OUTPUT_HANDLE), err = redirected_output(STD_ERROR_HANDLE);
        AttachConsole(ATTACH_PARENT_PROCESS);
        connect_output(stdout, out);
        connect_output(stderr, err);
        priorCodePage = GetConsoleOutputCP();
        if (priorCodePage) {
            SetConsoleOutputCP(CP_UTF8);
        }
    }
#else
int main(int argc, char **argv) {
#endif
    int result = 1;
    try {
#ifdef _WIN32
        std::wstring exe(32768, L'\0');
        DWORD len = GetModuleFileNameW(nullptr, exe.data(), (DWORD)exe.size());
        if (!len || len >= exe.size()) {
            throw std::runtime_error("Cannot locate executable. / No se encontró el ejecutable.");
        }
        exe.resize(len);
        fs::path beside = fs::path(exe).parent_path();
#else
        fs::path beside = fs::read_symlink("/proc/self/exe").parent_path();
#endif
        result = argc == 1 ? RunPkgWindow(beside) : run_cli(argc, beside, fs::path(argv[1]), argc > 2 ? fs::path(argv[2]) : fs::path());
    } catch (const std::exception &e) {
        std::cerr << "Error: " << e.what() << '\n';
    }
#ifdef _WIN32
    if (priorCodePage) {
        std::cout.flush();
        std::cerr.flush();
        SetConsoleOutputCP(priorCodePage);
    }
#endif
    return result;
}
