// See romfont.h. The glyphs are sprites of 6 bits per pixel in the graphics ROM; the tables below only hold where each one is, its size and how many rows below the
// top of the capitals the game draws it.
#include "romfont.h"
#include <string.h>
#include <algorithm>
#include <vector>
#include "blitter.h"

RomFont g_font_body, g_font_title;
bool g_font_ok = false;

namespace {
struct Glyph { char ch; uint32_t off; int w, h, yo; };
// The small font of the fighters' stories: 8 px capitals.
const Glyph BODY[] = {
    {'!', 0x04604A82u, 3, 8, 0}, {'"', 0x04604B12u, 6, 4, 0}, {'#', 0x04604BA2u, 10, 8, 0}, {'$', 0x04604D82u, 6, 9, -1},
    {'%', 0x04604EC6u, 11, 8, 0}, {'&', 0x046050D6u, 7, 8, 0}, {'\'', 0x04605226u, 3, 4, 0}, {'(', 0x0460526Eu, 3, 10, 0},
    {')', 0x04605322u, 3, 10, 0}, {'*', 0x046053D6u, 7, 8, 1}, {'+', 0x04605526u, 6, 6, 2}, {',', 0x046055FEu, 3, 4, 6},
    {'-', 0x04605646u, 5, 2, 4}, {'.', 0x04605682u, 3, 2, 6}, {'/', 0x046056A6u, 5, 8, 0}, {'0', 0x04605796u, 6, 8, 0},
    {'1', 0x046058B6u, 4, 8, 0}, {'2', 0x04605976u, 6, 8, 0}, {'3', 0x04605A96u, 6, 8, 0}, {'4', 0x04605BB6u, 6, 8, 0},
    {'5', 0x04605CD6u, 6, 8, 0}, {'6', 0x04605DF6u, 6, 8, 0}, {'7', 0x04605F16u, 6, 8, 0}, {'8', 0x04606036u, 6, 8, 0},
    {'9', 0x04606156u, 6, 8, 0}, {':', 0x04606276u, 3, 6, 0}, {';', 0x046062E2u, 3, 8, 0}, {'<', 0x04606372u, 4, 7, 0},
    {'=', 0x0460641Au, 5, 5, 3}, {'>', 0x046064B0u, 4, 7, 0}, {'?', 0x04606558u, 6, 8, 0}, {'_', 0x04606678u, 6, 2, 6},
    {'A', 0x046066C0u, 6, 8, 0}, {'B', 0x046067E0u, 6, 8, 0}, {'C', 0x04606900u, 6, 8, 0}, {'D', 0x04606A20u, 6, 8, 0},
    {'E', 0x04606B40u, 6, 8, 0}, {'F', 0x04606C60u, 6, 8, 0}, {'G', 0x04606D80u, 6, 8, 0}, {'H', 0x04606EA0u, 6, 8, 0},
    {'I', 0x04606FC0u, 3, 8, 0}, {'J', 0x04607050u, 6, 8, 0}, {'K', 0x04607170u, 6, 8, 0}, {'L', 0x04607290u, 5, 8, 0},
    {'M', 0x04607380u, 10, 8, 0}, {'N', 0x04607560u, 7, 8, 0}, {'O', 0x046076B0u, 7, 8, 0}, {'P', 0x04607800u, 6, 8, 0},
    {'Q', 0x04607920u, 7, 10, 0}, {'R', 0x04607AC4u, 6, 8, 0}, {'S', 0x04607BE4u, 6, 8, 0}, {'T', 0x04607D04u, 6, 8, 0},
    {'U', 0x04607E24u, 6, 8, 0}, {'V', 0x04607F44u, 7, 8, 0}, {'W', 0x04608094u, 11, 8, 0}, {'X', 0x046082A4u, 7, 8, 0},
    {'Y', 0x046083F4u, 6, 8, 0}, {'Z', 0x04608514u, 6, 8, 0},
};
// The font of "CHOOSE YOUR FIGHTER": 16 px capitals.
const Glyph TITLE[] = {
    {'1', 0x04608634u, 8, 16, 0}, {'2', 0x04608934u, 10, 16, 0}, {'3', 0x04608CF4u, 10, 16, 0}, {'4', 0x046090B4u, 10, 16, 0},
    {'5', 0x04609474u, 10, 16, 0}, {'6', 0x04609834u, 9, 16, 0}, {'7', 0x04609B94u, 9, 16, 0}, {'8', 0x04609EF4u, 10, 16, 0},
    {'9', 0x0460A2B4u, 9, 16, 0}, {'0', 0x0460A614u, 9, 16, 0}, {'!', 0x0460A974u, 3, 16, 0}, {'@', 0x0460AA94u, 12, 15, 0},
    {'#', 0x0460AECCu, 14, 14, 0}, {'$', 0x0460B364u, 11, 16, 0}, {'%', 0x0460B784u, 15, 15, 0}, {'*', 0x0460BCCAu, 13, 13, 3},
    {';', 0x0460C0C0u, 3, 12, 0}, {':', 0x0460C198u, 3, 9, 5}, {'\'', 0x0460C23Au, 4, 6, 0}, {'"', 0x0460C2CAu, 9, 6, 0},
    {'?', 0x0460C40Eu, 12, 16, 0}, {'.', 0x0460C88Eu, 3, 3, 14}, {'>', 0x0460C8C4u, 9, 16, 0}, {',', 0x0460CC24u, 4, 6, 12},
    {'<', 0x0460CCB4u, 9, 16, 0}, {'(', 0x0460D014u, 5, 16, 0}, {')', 0x0460D1F4u, 5, 16, 0}, {'-', 0x0460D3D4u, 9, 2, 7},
    {'=', 0x0460D440u, 9, 6, 5}, {'+', 0x0460D584u, 11, 11, 3}, {'A', 0x0460D85Au, 9, 16, 0}, {'B', 0x0460DBBAu, 10, 16, 0},
    {'C', 0x0460DF7Au, 11, 16, 0}, {'D', 0x0460E39Au, 10, 16, 0}, {'E', 0x0460E75Au, 9, 16, 0}, {'F', 0x0460EABAu, 9, 16, 0},
    {'G', 0x0460EE1Au, 11, 16, 0}, {'H', 0x0460F23Au, 10, 16, 0}, {'I', 0x0460F5FAu, 3, 16, 0}, {'J', 0x0460F71Au, 9, 16, 0},
    {'K', 0x0460FA7Au, 11, 16, 0}, {'L', 0x0460FE9Au, 9, 16, 0}, {'M', 0x046101FAu, 12, 16, 0}, {'N', 0x0461067Au, 11, 16, 0},
    {'O', 0x04610A9Au, 10, 16, 0}, {'P', 0x04610E5Au, 9, 16, 0}, {'Q', 0x046111BAu, 11, 16, 0}, {'R', 0x046115DAu, 9, 16, 0},
    {'S', 0x0461193Au, 11, 16, 0}, {'T', 0x04611D5Au, 12, 16, 0}, {'U', 0x046121DAu, 9, 16, 0}, {'V', 0x0461253Au, 10, 16, 0},
    {'W', 0x046128FAu, 15, 16, 0}, {'X', 0x04612E9Au, 11, 16, 0}, {'Y', 0x046132BAu, 9, 16, 0}, {'Z', 0x0461361Au, 12, 16, 0},
    {'&', 0x04613A9Au, 16, 16, 0}, {'/', 0x0461409Au, 10, 16, 0},
};

// Draws one glyph with the same blitter code the game uses and returns which pixels were written.
bool decode(GfxStore &gfx, const Glyph &g, std::vector<uint8_t> &mask)
{
    std::vector<uint8_t> scratch(((size_t)g.h * (g.w * 6 + 8) + 32) / 8 + 80);
    const uint32_t start = g.off >> 3;
    if (start >= gfx.size()) return false;
    gfx.read(start, scratch.data(), (uint32_t)scratch.size() - 64);
    memset(scratch.data() + scratch.size() - 64, 0, 64);
    DmaState s{};
    s.gfxrom = scratch.data() - start; s.offset = g.off;
    s.xpos = 8; s.ypos = 8; s.width = g.w; s.height = g.h; s.palette = 0; s.color = 1;
    s.xstep = s.ystep = 0x100; s.botclip = 511; s.rightclip = 1023;
    static std::vector<uint16_t> vram; vram.assign(512 * 512, 0);
    dma_draw(s, vram.data(), 6, false, false, false, PIXEL_SKIP, PIXEL_COLOR);
    mask.assign((size_t)g.w * g.h, 0);
    for (int y = 0; y < g.h; y++) for (int x = 0; x < g.w; x++) mask[(size_t)y * g.w + x] = (vram[(8 + y) * 512 + 8 + x] & 0xff) != 0;
    return true;
}
struct Bmp { int w = 0, h = 0, top = 0; std::vector<uint8_t> m; };
void mirror(Bmp &l) { for (int y = 0; y < l.h; y++) for (int x = 0; x < l.w / 2; x++) std::swap(l.m[(size_t)y * l.w + x], l.m[(size_t)y * l.w + l.w - 1 - x]); }

// first = row of the cell where the capitals start; gap = empty columns after each letter
bool build_one(GfxStore &gfx, const Glyph *tab, size_t n, int cap, int first, int cellH, int gap, RomFont &out)
{
    out = RomFont(); out.H = cellH;
    Bmp bm[128]; bool have[128] = {};
    for (size_t i = 0; i < n; i++) {
        const Glyph &g = tab[i]; Bmp b; if (!decode(gfx, g, b.m)) return false;
        b.w = g.w; b.h = g.h; b.top = std::max(0, std::min(first + g.yo, cellH - g.h));
        if (g.ch == ':' && !g.yo) b.top = first + (cap - g.h) / 2;
        bm[(int)g.ch] = b; have[(int)g.ch] = true;
    }
    auto copy = [&](char to, char from) { bm[(int)to] = bm[(int)from]; have[(int)to] = true; };
    if (have[(int)'/']) { Bmp l = bm[(int)'/']; mirror(l); bm[(int)'\\'] = l; have[(int)'\\'] = true; }
    if (!have[(int)'_']) { Bmp u = bm[(int)'-']; u.top = std::min(cellH - u.h, first + cap - u.h); bm[(int)'_'] = u; have[(int)'_'] = true; }
    copy('[', '('); copy('{', '('); copy(']', ')'); copy('}', ')');
    for (int c = 32; c < 127; c++) {
        const int src = c >= 'a' && c <= 'z' ? c - 32 : c;
        if (c == ' ') { out.adv[0] = (uint8_t)(cap / 2 + 1); continue; }
        if (!have[src]) continue;                       // not in the ROM font: draws nothing and takes no room
        const Bmp &b = bm[src];
        for (int y = 0; y < b.h; y++) for (int x = 0; x < b.w && x < 32; x++) if (b.m[(size_t)y * b.w + x]) out.rows[c - 32][b.top + y] |= 0x80000000u >> x;
        out.adv[c - 32] = (uint8_t)(b.w + gap);
    }
    return true;
}
}

uint64_t romfont_signature(GfxStore &gfx)
{
    uint64_t sig = 1469598103934665603ull;   // hash of the pixels of 'A', 'B', 'C' and '1' of both fonts
    for (int k = 0; k < 2; k++) {
        const Glyph *tab = k ? TITLE : BODY; const size_t n = k ? sizeof TITLE / sizeof *TITLE : sizeof BODY / sizeof *BODY;
        for (size_t i = 0; i < n; i++) {
            const char c = tab[i].ch; if (c != 'A' && c != 'B' && c != 'C' && c != '1') continue;
            std::vector<uint8_t> mask; if (!decode(gfx, tab[i], mask)) return 0;
            for (uint8_t v : mask) sig = (sig ^ v) * 1099511628211ull;
        }
    }
    return sig;
}

bool romfont_build(GfxStore &gfx)
{
    g_font_ok = false; g_font_body = RomFont(); g_font_title = RomFont();
    if (romfont_signature(gfx) != 0x2E9FAF7723D0E8CFULL) return false;      // not the expected graphics ROM
    if (!build_one(gfx, BODY, sizeof BODY / sizeof *BODY, 8, 2, 13, 1, g_font_body)) return false;       // capitals on rows 2..9 of the cell
    if (!build_one(gfx, TITLE, sizeof TITLE / sizeof *TITLE, 16, 0, 18, 2, g_font_title)) return false;
    g_font_ok = true;
    return true;
}
