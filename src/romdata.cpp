// Captures, for each fighter, what the Color Edit screen needs: the fighter's palette (as the ROM has it), which entries its sprites
// really use, the idle animation of the fighter (palette-index frames, so it can be recoloured live) and the character-select portrait.
// Runs the game headless from the user's own ROM (see romdata.h).
#include <stdio.h>
#include <string.h>
#include <map>
#include <string>
#include <vector>
#include <functional>
#include "tunit.h"
#include "romdata.h"

namespace {
static const int NF = 7;
// MK1 select screen, top row: Cage, Kano, (dragon), Sub-Zero, Sonya; bottom row: Raiden, Liu Kang, Scorpion.  arcade ids: 0 Cage 1 Kano 2 Raiden 3 Liu Kang 4 Scorpion 5 Sub-Zero 6 Sonya
static const int GRID_ID[NF] = {0, 1, 5, 6, 2, 3, 4};
static const char *GRID_NAME[NF] = {"JOHNNY CAGE", "KANO", "SUB-ZERO", "SONYA", "RAIDEN", "LIU KANG", "SCORPION"};
static const char *GRID_NAV[NF] = {"RRR", "", "R", "RR", "D", "DR", "RD"};      // cursor moves from Kano (starting cell): R = right, D = down
static const int PORT_X[NF] = {35, 101, 235, 302, 101, 168, 235}, PORT_Y[NF] = {47, 47, 47, 47, 129, 129, 129};
static const int A_ST0 = 0x5120, A_ST1 = 0x514e, A_SCENE = 0x5187, A_STAGE = 0x5182, A_ID0 = 0x5129, A_ID1 = 0x5157, A_HP0 = 0x5130, A_HP1 = 0x515e;   // see frontmenu.h
static bool fighting(const uint16_t *r) { return r[A_ST0] == 1 && r[A_SCENE] == 1 && r[A_HP0] >= 160 && r[A_HP1] >= 160; }

static void put16(std::vector<uint8_t> &v, uint16_t x) { v.push_back(x & 255); v.push_back(x >> 8); }

// The arcade moves fighters between palette blocks (P1 is block 3 and P2 block 2 in most fights, the other way round in a mirror match): P1 starts on
// the left half of the screen, so its block is the one with most pixels there.
static int find_p1_block(TUnit *t, std::vector<uint16_t> &idx)
{
    t->render_indices(idx.data());
    int c[128] = {};
    for (int y = 60; y < 200; y++) for (int x = 0; x < 200; x++) c[((idx[y * TUnit::W + x] & 0x7fff) >> 8) & 127]++;
    int best = 2, bn = 0;
    for (int b = 1; b < 25; b++) if (c[b] > bn) { bn = c[b]; best = b; }
    return best;
}
// Cursor script shared by all captures: starts (staggered, as the arcade wants) a 2-player game, moves P1 to grid cell g and confirms both fighters.
static void drive(TUnit *t, int f, int g, int &sel)
{
    t->in0 = t->in1 = t->in2 = 0xffff;
    if (f >= 700 && f < 704) t->in0 &= ~0x10;                 // CMOS error screen
    if (f >= 900 && f < 904) t->in1 &= ~0x0003;               // coins
    if (f >= 1000 && f < 1004) t->in1 &= ~0x0004;             // START 1
    if (f >= 1040 && f < 1044) t->in1 &= ~0x0020;             // START 2 (joins the select screen: nobody attacks the captured fighter)
    const char *nav = GRID_NAV[g]; int n = (int)strlen(nav), base = 1150;
    for (int k = 0; k < n; k++) if (f >= base + k * 14 && f < base + k * 14 + 3) t->in0 &= ~(nav[k] == 'R' ? 0x08 : 0x02);
    sel = base + n * 14 + 30;
    if (f >= sel && f < sel + 4) t->in0 &= ~(0x10 | 0x1000);  // both confirm
}

// Which palette entries a fighter's sprites really use: seen while he stands, walks, jumps, crouches, blocks, attacks and is hit for a while.
static void used_entries(const char *romdir, const char *cmos, int g, std::vector<uint16_t> &used)
{
    TUnit *t = new TUnit; std::string err;
    if (!t->load_roms(romdir, err)) { delete t; return; }
    t->reset(); t->load_cmos(cmos); t->dsw = 0xfc8d; t->audio_on = false;
    std::vector<uint16_t> idx(TUnit::W * TUnit::H);
    static const uint16_t P0[16] = {0x08, 0x10, 0x40, 0x01, 0x02, 0x20, 0x08, 0x12, 0x42, 0x09, 0x04, 0x22, 0x08, 0x18, 0x01, 0x00}, P2[16] = {0, 0, 0, 0, 0, 0, 1, 0, 2, 1, 2, 0, 3, 0, 2, 1};
    int fight_f = -1, sel = 0; const uint16_t *pal = t->rom_pal(TUnit::PAL_NORMAL, GRID_ID[g]);
    for (int f = 0; f < 5000 && pal; f++) {
        drive(t, f, g, sel);
        uint16_t *r = t->ram_data();
        if (fight_f >= 0 && f > fight_f + 150) {                       // player 1 goes through his moves; player 2 walks up to him and hits him from time to time
            const int k = f - fight_f, n = k / 24 % 16; r[A_HP0] = r[A_HP1] = 161;
            if (k % 24 < 14) { t->in0 &= ~P0[n]; t->in2 &= ~P2[n]; }
            if (k / 100 % 3 == 2) t->in0 &= ~(k % 30 < 5 ? 0x5000 : 0x0400); else if (k % 60 < 5) t->in0 &= ~0x0200;
        }
        t->run_frame();
        if (fight_f < 0 && fighting(r) && f > sel + 40) fight_f = f;
        if (fight_f >= 0 && f >= fight_f + 30) {
            t->render_indices(idx.data());
            bool mine[128] = {}; const uint16_t *gp = t->pal_game_data();
            for (int b = 0; b < 128; b++) { int same = 0; for (int i = 1; i < 64; i++) same += gp[b * 256 + i] == (pal[i] & 0x7fff); mine[b] = same == 63; }
            for (int i = 0; i < TUnit::W * TUnit::H; i++) if (mine[idx[i] >> 8 & 127]) used[idx[i] & 255] = 1;
        }
        if (fight_f >= 0 && f >= fight_f + 1400) break;
    }
    used[0] = 0;
    delete t;
}

}

bool make_fighter_colors(const std::string &romdir, const std::string &cmos, std::vector<uint8_t> &result, const std::function<void(int, int)> &progress)
{
    std::vector<uint8_t> out = {'M', 'K', '2', 'D'}; put16(out, NF);
    // ---- select-screen portraits (cell 0 is read after moving the cursor off it: the selected cell shows the player marker) ----
    const int PW = 55, PH = 70;
    std::vector<std::vector<uint16_t>> portrait(NF, std::vector<uint16_t>(PW * PH));
    {
        TUnit *t = new TUnit; std::string err;
        if (!t->load_roms(romdir.c_str(), err)) { fprintf(stderr, "%s\n", err.c_str()); return false; }
        t->reset(); t->load_cmos(cmos.c_str()); t->dsw = 0xfc8d; t->audio_on = false;
        std::vector<uint32_t> rgba(TUnit::W * TUnit::H);
        auto grab = [&](int g) {
            t->render_rgba(rgba.data());
            int x0 = PORT_X[g], y0 = PORT_Y[g];
            for (int y = 0; y < PH; y++) for (int x = 0; x < PW; x++) {
                uint32_t v = rgba[(y0 + y) * TUnit::W + x0 + x];
                portrait[g][y * PW + x] = (uint16_t)(((v & 255) >> 3) << 10 | (((v >> 8) & 255) >> 3) << 5 | ((v >> 16) & 255) >> 3);
            }
        };
        for (int f = 0; f <= 1400; f++) {   // 1 player: the cursor starts on Kano (grid cell 1); move it right once, then Kano is free of the marker
            t->in0 = t->in1 = t->in2 = 0xffff;
            if (f >= 700 && f < 704) t->in0 &= ~0x10;
            if (f >= 900 && f < 904) t->in1 &= ~0x0001;
            if (f >= 1000 && f < 1004) t->in1 &= ~0x0004;
            if (f >= 1200 && f < 1203) t->in0 &= ~0x08;
            t->run_frame();
            if (f == 1190) for (int g = 0; g < NF; g++) if (g != 1) grab(g);
            if (f == 1400) grab(1);
        }
        delete t;
    }
    for (int g = 0; g < NF; g++) {
        if (progress) progress(g, NF);
        TUnit *t = new TUnit; std::string err;
        if (!t->load_roms(romdir.c_str(), err)) { fprintf(stderr, "%s\n", err.c_str()); return false; }
        t->reset(); t->load_cmos(cmos.c_str()); t->dsw = 0xfc8d; t->audio_on = false;
        std::vector<uint16_t> idx(TUnit::W * TUnit::H), used(256, 0), pv(TUnit::W * TUnit::H, 0);
        used_entries(romdir.c_str(), cmos.c_str(), g, used);
        int fight_f = -1, sel = 0, blk = 2;
        int x0 = 999, y0 = 999, x1 = -1, y1 = -1;
        std::vector<std::vector<uint16_t>> seq;   // idle animation: one palette-index frame per game frame
        bool seq_open = true;
        for (int f = 0; f < 4000; f++) {
            drive(t, f, g, sel);
            uint16_t *r = t->ram_data();
            t->run_frame();
            if (fight_f < 0 && fighting(r) && f > sel + 40) fight_f = f;
            if (fight_f >= 0 && f == fight_f + 30) { blk = find_p1_block(t, idx); t->fighter_block = blk; }
            if (fight_f >= 0 && f >= fight_f + 30 && f < fight_f + 330) {
                t->render_indices(idx.data());
            }
            if (fight_f >= 0 && f == fight_f + 80) { t->fighter_only = true; t->fighter_block = blk; }   // from here on only the fighter is drawn: nothing of the stage can hide part of it
            if (fight_f >= 0 && f >= fight_f + 90 && seq_open) {   // idle animation, once the life bars have refilled (stops if the fighter gets hit)
                if (r[A_HP0] < 160 || (int)seq.size() >= 600) { seq_open = false; if (r[A_HP0] < 160) seq.resize(seq.size() > 10 ? seq.size() - 10 : 0); }   // the hit reaction starts a few frames before the life bar moves
                else {
                    t->render_indices(idx.data());
                    std::vector<uint16_t> fr(TUnit::W * TUnit::H, 0);
                    for (int i = 0; i < TUnit::W * TUnit::H; i++) if ((idx[i] >> 8) == blk) fr[i] = (idx[i] & 255) + 1;
                    seq.push_back(std::move(fr));
                }
            }
            if (fight_f >= 0 && f >= fight_f + 360 && !seq_open) break;
            if (fight_f >= 0 && f >= fight_f + 700) break;
        }
        const uint16_t *pal = t->pal_data();
                if (0) printf("grid %d (%s): P1 id=%d (expected %d) P2 id=%d fight at %d\n", g, GRID_NAME[g], t->ram_data()[A_ID0], GRID_ID[g], t->ram_data()[A_ID1], fight_f);
        out.push_back((uint8_t)GRID_ID[g]);
        for (int i = 0; i < 256; i++) put16(out, pal[blk * 256 + i]);
        for (int i = 0; i < 256; i++) out.push_back(used[i]);
        // loop length: the first later frame from which the sequence repeats the start for at least 24 frames
        // The idle loop is the smallest period p such that, from some frame on (S0), the whole capture repeats every p frames (the first
        // frames are the round intro, which does not repeat).
        int n = (int)seq.size(), P = 0, S0 = 0;
        std::vector<uint64_t> hs(n);
        for (int k = 0; k < n; k++) { uint64_t h = 1469598103934665603ull; for (uint16_t v : seq[k]) h = (h ^ v) * 1099511628211ull; hs[k] = h; }
        for (int p = 1; p + 24 <= n && !P; p++) {      // everything after S0 must repeat with period p (checked over the whole capture)
            int last = -1; for (int k = 0; k + p < n; k++) if (hs[k] != hs[k + p]) last = k;
            if (n - p - (last + 1) >= 24) { P = p; S0 = last + 1; }
        }
        if (!P) { fprintf(stderr, "WARNING: no idle loop found for grid %d (%d frames)\n", g, n); P = n > 0 ? n : 1; S0 = 0; }
        if (0) printf("   idle: %d captured frames, loop starts at %d, period %d\n", n, S0, P);
        // merge equal consecutive frames -> (duration, frame)
        struct Fr { int dur, x0, y0, x1, y1; const std::vector<uint16_t> *px; int outy = 0; };
        std::vector<Fr> frs;
        for (int k = S0; k < S0 + P && k < n; k++) {
            if (!frs.empty() && *frs.back().px == seq[k]) { frs.back().dur++; continue; }
            Fr q{1, 999, 999, -1, -1, &seq[k], 0};
            for (int y = 0; y < TUnit::H; y++) for (int x = 0; x < TUnit::W; x++) if (seq[k][y * TUnit::W + x]) { q.x0 = std::min(q.x0, x); q.x1 = std::max(q.x1, x); q.y0 = std::min(q.y0, y); q.y1 = std::max(q.y1, y); }
            frs.push_back(q);
        }
        // Some stages slide the whole picture vertically during the loop (the fighter looks like it sinks and rises): the feet of an idle
        // fighter stay on the floor, so every frame is aligned to the most common bottom edge.
        {
            std::map<int, int> hist; for (auto &q : frs) if (q.y1 >= 0) hist[q.y1] += q.dur;
            int mb = -1, mc = -1; for (auto &kv : hist) if (kv.second > mc) { mc = kv.second; mb = kv.first; }
            for (auto &q : frs) q.outy = q.y1 >= 0 ? q.y0 - (q.y1 - mb) : 0;
        }
        int ux0 = 999, uy0 = 999, ux1 = -1, uy1 = -1;
        for (auto &q : frs) if (q.x1 >= 0) { ux0 = std::min(ux0, q.x0); uy0 = std::min(uy0, q.outy); ux1 = std::max(ux1, q.x1); uy1 = std::max(uy1, q.outy + q.y1 - q.y0); }
        if (0) printf("   idle: %d captured frames, loop %d, %zu distinct poses, union %dx%d\n", n, P, frs.size(), ux1 - ux0 + 1, uy1 - uy0 + 1);
        for (int i = 0; i < PW * PH; i++) put16(out, portrait[g][i]);
        put16(out, (uint16_t)frs.size());
        for (auto &q : frs) {
            if (q.x1 < 0) { q.x0 = q.y0 = 0; q.x1 = q.y1 = -1; }
            put16(out, q.dur); put16(out, q.x0); put16(out, q.outy); put16(out, q.x1 - q.x0 + 1); put16(out, q.y1 - q.y0 + 1);
            std::vector<uint16_t> words;   // 0x8000|n = n transparent pixels, otherwise palette index + 1
            for (int y = q.y0; y <= q.y1; y++) for (int x = q.x0; x <= q.x1; x++) {
                uint16_t v = (*q.px)[y * TUnit::W + x];
                if (v == 0 && !words.empty() && (words.back() & 0x8000) && (words.back() & 0x7fff) < 0x7fff) words.back()++;
                else words.push_back(v == 0 ? 0x8001 : v);
            }
            put16(out, (uint16_t)words.size() & 0xffff); put16(out, (uint16_t)(words.size() >> 16));
            for (uint16_t wv : words) put16(out, wv);
        }
        delete t;
    }
    result = std::move(out);
    return true;
}

// Title screen: the frame of the attract mode with the most strongly red pixels (the logo on its red backdrop), raw RGBA 400x254.
bool make_title(const std::string &romdir, const std::string &cmos, std::vector<uint8_t> &result)
{
    TUnit *t = new TUnit; std::string e;
    if (!t->load_roms(romdir, e)) { delete t; return false; }
    t->reset(); t->audio_on = false; t->dsw = 0xfc8d; t->load_cmos(cmos);
    std::vector<uint32_t> px(TUnit::W * TUnit::H), best;
    uint64_t bs = 0;
    for (int f = 0; f < 900; f++) {
        t->in0 = t->in1 = t->in2 = 0xffff;
        if (f >= 700 && f < 704) t->in0 &= ~0x10;          // CMOS error screen of a blank CMOS (harmless otherwise)
        t->run_frame();
        if (f < 200) continue;
        t->render_rgba(px.data());
        uint64_t s = 0;
        for (uint32_t c : px) { int r = c & 255, g = c >> 8 & 255, b = c >> 16 & 255; if (r > 120 && r > 2 * g && r > 2 * b) s++; }
        if (s > bs) { bs = s; best = px; }
    }
    delete t;
    if (best.empty() || bs < 2000) return false;
    result.assign((const uint8_t *)best.data(), (const uint8_t *)best.data() + best.size() * 4);
    return true;
}
// ---------------------------------------------------------------------------------------------------------------------------------------
// A valid CMOS (the arcade's settings memory) made by the game itself: boot from a blank one, acknowledge the "CMOS error" screen and let it write its defaults.
bool make_cmos(const std::string &romdir, const std::string &path)
{
    TUnit *t = new TUnit; std::string e;
    if (!t->load_roms(romdir, e)) { delete t; return false; }
    t->reset(); t->audio_on = false; t->dsw = 0xfc8d;
    for (int f = 0; f < 1500; f++) {
        t->in0 = t->in1 = t->in2 = 0xffff;
        if (f >= 700 && f < 704) t->in0 &= ~0x10;
        t->run_frame();
    }
    bool ok = t->save_cmos(path);
    delete t;
    return ok;
}

// The wall of the "BATTLE" screen, which is a tile of 42 x 45 pixels.
static std::vector<uint16_t> stone_wall(TUnit *t)
{
    const int W = TUnit::W, H = TUnit::H; std::vector<uint16_t> ix((size_t)W * H), out((size_t)W * H); t->render_indices(ix.data());
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) out[(size_t)y * W + x] = t->pal_data()[ix[(size_t)(90 + (y + 45 - 90 % 45) % 45) * W + 4 + x % 42] & 0x7fff];
    return out;
}

bool make_stage_pictures(const std::string &romdir, const std::string &cmos, std::vector<uint8_t> &out, const std::function<void(int, int)> &progress)
{
    static const int WORD[STAGES] = {0, 1, 2, 3, 7, 5, 9};
    const int W = TUnit::W, H = TUnit::H; const size_t N = (size_t)W * H;
    out.assign({'M', 'K', 'S', '1'}); std::vector<uint16_t> wall;
    for (int s = 0; s < STAGES; s++) {
        progress(s, STAGES);
        TUnit *t = new TUnit; std::string e;
        if (!t->load_roms(romdir, e)) { delete t; return false; }
        t->audio_on = false; t->no_texts = true; t->dsw = 0xfc8d; t->reset(); t->load_cmos(cmos);
        std::vector<uint16_t> pic(N); int m1 = -1; const uint16_t *r = t->ram_data(), *pal = t->pal_data();
        for (int f = 0; f < 2000 && (m1 < 0 || f < m1 + 4); f++) {
            t->in0 = t->in1 = t->in2 = 0xffff;
            if (f >= 100 && f < 104) t->in1 &= ~0x0003;
            if (f >= 160 && f < 164) t->in1 &= ~0x0004;
            if (f >= 200 && f < 204) t->in1 &= ~0x0020;
            if (f >= 380 && f < 384) t->in0 &= ~0x1010;                         // both take the fighter under the cursor
            if (f > 390 && r[A_ST0] && !r[A_SCENE]) t->ram_data()[A_STAGE] = (uint16_t)WORD[s];
            t->run_frame();
            if (m1 < 0 && f > 390 && r[A_SCENE] == 1) m1 = f;
            if (s == 0 && f == 500) wall = stone_wall(t);
            if (m1 > 0 && f == m1 + 3) { t->render_indices(pic.data()); for (uint16_t &c : pic) c = pal[c & 0x7fff]; }      // the stage is up and the fighters have not come in yet
        }
        const bool ok = m1 > 0 && r[A_STAGE] == WORD[s];
        delete t; if (!ok || wall.empty()) return false;
        const int X0 = (W - STAGE_W) / 2, Y0 = 50;
        for (int y = 0; y < STAGE_H; y++) for (int x = 0; x < STAGE_W; x++) { const uint16_t c = pic[(size_t)(Y0 + y) * W + X0 + x]; out.push_back((uint8_t)c); out.push_back((uint8_t)(c >> 8)); }
    }
    for (uint16_t c : wall) { out.push_back((uint8_t)c); out.push_back((uint8_t)(c >> 8)); }
    return true;
}
