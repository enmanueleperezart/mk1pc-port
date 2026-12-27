// The ROM set this program needs: Mortal Kombat, arcade T-Unit, rev 5.0 ("mk" in MAME). Only names, sizes and CRC32 values here.
// A file is taken by its name or, when the copy uses other names (they changed between MAME versions), by its contents.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

struct RomFile { const char *name; uint32_t size, crc; int kind; };        // kind: 0 program, 1 graphics, 2 sound
static const RomFile ROMSET[17] = {
    {"mkt-ug12.bin", 0x80000, 0xb06aeac1, 0}, {"mkt-uj12.bin", 0x80000, 0xf4990bf2, 0}, {"mkt-ug14.bin", 0x80000, 0x9e00834e, 1},
    {"mkt-ug16.bin", 0x80000, 0x52c9d1e5, 1}, {"mkt-ug17.bin", 0x80000, 0xe34fe253, 1}, {"mkt-ug19.bin", 0x80000, 0x2d8c7ba1, 1},
    {"mkt-ug20.bin", 0x80000, 0x2f7e55d3, 1}, {"mkt-ug22.bin", 0x80000, 0xb537bb4e, 1}, {"mkt-uj14.bin", 0x80000, 0xf4b0aaa7, 1},
    {"mkt-uj16.bin", 0x80000, 0xc94c58cf, 1}, {"mkt-uj17.bin", 0x80000, 0xa56e12f5, 1}, {"mkt-uj19.bin", 0x80000, 0x33b9b7a4, 1},
    {"mkt-uj20.bin", 0x80000, 0xeae96df0, 1}, {"mkt-uj22.bin", 0x80000, 0x5e12523b, 1}, {"mks-u3.rom", 0x40000, 0xc615844c, 2},
    {"mks-u12.rom", 0x40000, 0x258bd7f9, 2}, {"mks-u13.rom", 0x40000, 0x7b7ec3b6, 2}};

inline bool rom_crc(const std::string &path, uint32_t &crc)
{
    static uint32_t t[256]; if (!t[1]) for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1; t[i] = c; }
    FILE *f = fopen(path.c_str(), "rb"); if (!f) return false;
    static uint8_t b[65536]; size_t n; uint32_t c = ~0u;
    while ((n = fread(b, 1, sizeof b, f)) > 0) for (size_t i = 0; i < n; i++) c = t[(c ^ b[i]) & 255] ^ (c >> 8);
    fclose(f); crc = ~c; return true;
}
// Path of a ROM inside the folder ("" = not there).
inline std::string rom_find(const std::string &dir, const std::string &name)
{
    namespace fs = std::filesystem; std::error_code ec;
    const RomFile *r = nullptr; for (const RomFile &q : ROMSET) if (name == q.name) r = &q;
    if (!r) return "";
    const std::string p = dir + "/" + name;
    if (fs::is_regular_file(p, ec) && fs::file_size(p, ec) == r->size) return p;
    static std::map<std::string, std::map<uint32_t, std::string>> seen;        // folder -> contents (only files with the size of a ROM)
    auto it = seen.find(dir);
    if (it == seen.end()) {
        it = seen.emplace(dir, std::map<uint32_t, std::string>()).first;
        for (fs::directory_iterator d(dir, ec), e; !ec && d != e; d.increment(ec)) {
            std::error_code e2; if (!d->is_regular_file(e2)) continue;
            const auto sz = d->file_size(e2); if (e2 || (sz != 0x80000 && sz != 0x40000)) continue;
            uint32_t c; if (rom_crc(d->path().string(), c)) it->second[c] = d->path().string();
        }
    }
    auto f = it->second.find(r->crc); return f == it->second.end() ? "" : f->second;
}
// What is wrong with a folder, in plain words ("" = complete and the right version).
inline std::string rom_report(const std::string &dir)
{
    namespace fs = std::filesystem; std::error_code ec; std::string miss, bad, out;
    for (const RomFile &r : ROMSET) {
        const std::string p = rom_find(dir, r.name); uint32_t c = 0;
        if (p.empty()) miss += std::string(miss.empty() ? "" : " ") + r.name;
        else if (!rom_crc(p, c) || c != r.crc) bad += std::string(bad.empty() ? "" : " ") + r.name;
    }
    if (!miss.empty()) out += "Missing: " + miss + "\n";
    if (!bad.empty()) out += "Damaged or from another version: " + bad + "\n";
    if (!miss.empty() && fs::exists(dir + "/mk.zip", ec)) out += "mk.zip is in that folder, but it must be UNZIPPED.\n";
    return out;
}
