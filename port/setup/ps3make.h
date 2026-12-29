#ifndef PORT_SETUP_PS3MAKE_H
#define PORT_SETUP_PS3MAKE_H

#include <cstdint>
#include <filesystem>
#include <functional>

constexpr uint64_t kPkgMinSpace = 3100000000;
enum class PkgStep { Check, Letters, Share, Read, Write };
using MakeProgress = std::function<bool(PkgStep, uint64_t, uint64_t)>;

std::filesystem::path FindPkgIso(const std::filesystem::path &beside);
uint64_t CheckPkgIso(const std::filesystem::path &image); // the free space its package takes
bool MakePkg(const std::filesystem::path &beside, const std::filesystem::path &image,
             const std::filesystem::path &output, const MakeProgress &progress);
int RunPkgWindow(const std::filesystem::path &beside);

#endif
