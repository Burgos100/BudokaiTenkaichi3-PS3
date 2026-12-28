// Writes the package a PS3 with custom firmware or HEN installs (ps3pkg.cpp).
#ifndef PORT_SETUP_PS3PKG_H
#define PORT_SETUP_PS3PKG_H
#include <stdint.h>
#include <string>
#include <vector>

// A file of the package is a piece of a file on this computer, so that one can come straight out of a disc image.
struct PkgItem {
    std::string name;       // in the package: USRDIR/EBOOT.BIN. A folder goes before what is in it
    std::string path;       // UTF-8; empty: a folder
    uint64_t offset, size;
};

// Throws std::runtime_error, and leaves no half package behind.
void Pkg_Write(const std::string &out, const std::string &contentId, const std::vector<PkgItem> &items);

#endif
