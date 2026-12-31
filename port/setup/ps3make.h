#ifndef PORT_SETUP_PS3MAKE_H
#define PORT_SETUP_PS3MAKE_H

#include <cstdint>
#include <filesystem>
#include <functional>

constexpr uint64_t kPkgMinSpace = 3100000000, kPkgFat32 = 0xFFFFFFFF; // (the largest file a FAT32 drive takes)
enum class PkgStep { Check, Letters, Share, Data, Read, Write };
using MakeProgress = std::function<bool(PkgStep, uint64_t, uint64_t)>;

std::filesystem::path FindPkgIso(const std::filesystem::path &beside);
struct PkgDisc {
    uint64_t space; // free, for its package
    bool original;  // false: its program is a modified one
};
PkgDisc CheckPkgIso(const std::filesystem::path &image);
bool MakePkg(const std::filesystem::path &beside, const std::filesystem::path &image,
             const std::filesystem::path &output, const MakeProgress &progress);
int RunPkgWindow(const std::filesystem::path &beside);

#endif
