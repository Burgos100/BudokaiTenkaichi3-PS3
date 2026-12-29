// Writes the package a PS3 with custom firmware or HEN installs (ps3pkg.cpp).
#ifndef PORT_SETUP_PS3PKG_H
#define PORT_SETUP_PS3PKG_H
#include <stdint.h>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

// A file of the package is a piece of a file on this computer, so that one can come straight out of a disc image.
struct PkgPart {
    std::string path;
    uint64_t offset, size;
};

struct PkgItem {
    std::string name;       // in the package: USRDIR/EBOOT.BIN. A folder goes before what is in it
    std::string path;       // UTF-8; empty: a folder
    uint64_t offset, size;
    std::vector<PkgPart> parts = {}; // when there are any, the file is these one after the other: `size` bytes in all
};

using PkgProgress = std::function<bool(bool writing, uint64_t done, uint64_t total)>;

// Returns false on cancellation. Errors throw and leave no half package behind.
bool Pkg_Write(const std::string &out, const std::string &contentId, const std::vector<PkgItem> &items,
               const PkgProgress &progress = {});
void Pkg_Publish(const std::filesystem::path &staged, const std::filesystem::path &done);

#endif
