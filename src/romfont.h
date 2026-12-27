// Menu fonts taken from the game's own graphics ROM (the text fonts of the arcade), built when the program starts.
// Nothing of the fonts is stored in this project: only the ROM addresses of the glyphs (see romfont.cpp). Characters the ROM fonts do not have
// ('.', '[', '{', ...) are derived from other glyphs of the same font; lowercase letters use the capitals.
#pragma once
#include <stdint.h>
#include "gfxstore.h"

struct RomFont {
    static const int MAXH = 18;
    int H = 0;                          // rows per glyph cell
    uint8_t adv[95] = {};               // advance in pixels, ASCII 32..126
    uint32_t rows[95][MAXH] = {};       // 1 bit per pixel, bit 31 = leftmost
};
extern RomFont g_font_body;              // 8 px caps (the font of the fighters' stories): small texts of the menus
extern RomFont g_font_title;             // 16 px caps ("CHOOSE YOUR FIGHTER"): titles and big options
extern bool g_font_ok;
uint64_t romfont_signature(GfxStore &gfx);
bool romfont_build(GfxStore &gfx);       // false if the graphics ROM is not the expected one (the fonts stay blank)
