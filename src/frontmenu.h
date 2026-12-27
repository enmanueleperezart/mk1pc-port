// "Front" menu (MvC-style): opens with START in attract mode over the title logo.
// Pages: main (ARCADE / OPTION ...) and OPTION. Later phases add entries (command list, ranking, sound test, practice, color edit).
#pragma once
#include <stdint.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <random>
#include <string>
#include <vector>
#include <functional>
#include "menu.h"
#include "tunit.h"
#include "cmdlist.h"
#include "romdata.h"
#include "colorcfg.h"

// Background of the main menu: the arcade's title screen, captured from the player's own ROM (title_mk1.bin, made at the first start by make_title in romdata.cpp).
// Until it exists the background is dark grey.
struct TitleCache {
    std::vector<uint32_t> img; int w = TUnit::W, h = TUnit::H; bool have = true;
    TitleCache() { img.assign((size_t)w * h, 0xff202020u); }
    bool load(const std::string &path)
    {
        FILE *f = fopen(path.c_str(), "rb"); if (!f) return false;
        std::vector<uint32_t> d(img.size()); const bool ok = fread(d.data(), 4, d.size(), f) == d.size(); fclose(f);
        if (ok) img.swap(d); return ok;
    }
};

struct FrontMenu {
    Menu menu;
    TitleCache title;
    int inject = 0;                     // frames left of the automatic coins + STARTs (ARCADE / VERSUS / PRACTICE): the game was just reset
    bool prev_start = false;
    bool pause_open = false;            // the menu is the pause menu over a frozen fight
    bool practice = false, practice_pending = false;
    bool vs_fight_seen = false;
    bool versus = false, versus_pending = false;   // 2-player game started from the menu: the continue screen waits for the players
    bool full1 = false, full2 = false;  // practice: each health bar has been full in this round
    int mode0_n = 0;
    bool show_inf = false;                  // practice: draw an infinity sign where the timer is
    bool bp_skip = false;               // practice: from the choice of the fighter to the fight, everything runs at full speed and out of sight (main loop)
    bool cover = false;
    bool vs_cover = false; static constexpr bool versus_auto = true;   // always: after a VERSUS match the game goes back to the character select
    bool from_attract = false;          // the menu was opened from the attract mode: leaving it restarts the attract
    void menu_tick()                    // once per arcade frame (54.7 Hz) while a menu is open, whatever the refresh rate of the display is
    {
        if (later && --later_t <= 0) { auto f = later; later = nullptr; menu.locked = false; f(); return; }
        sg_t++;
    }
    // Leaving through a reset of the game (or closing the program) silences the sound chip at once: wait half a second so that the sound is heard.
    std::function<void()> later; int later_t = 0;
    void leave(std::function<void()> f) { later = f; later_t = 26; menu.locked = true; }
    // "Restart game" of the technical menu: back to the attract mode, leaving ARCADE / VERSUS / PRACTICE
    void restart_attract() { practice = practice_pending = versus_pending = false; from_attract = false; fresh_start(); }
    void menu_closed()                  // Menu::on_close: leaving the main menu back to the attract starts the attract again, with sound
    {
        if (!from_attract) return;
        from_attract = false;
        fresh_start();
    }
    // ARCADE / VERSUS / PRACTICE chosen in the menu: always begin from a freshly reset game, so nothing of a previous (lost) arcade run stays in the
    // game's memory (ladder position, opponent, stage, round state) and none of this front-end's per-match flags survive either
    void fresh_start()
    {
        if (reset_game) reset_game();
        inject = 0;
        full1 = full2 = false; bp_skip = false; cover = false; vs_cover = false; show_inf = false;
        versus = false; vs_fight_seen = false; vs_stage = -1; sg_n = 0;
        custom[0] = custom[1] = false; pv_plain[0] = pv_plain[1] = false; force_hp[0] = force_hp[1] = 0; last_mode = 0; prev_sel_mode = false;   // the next character select starts clean
        mode0_n = 0; input_block = false; st_last = -1; st_active = false;
    }
    int st_i = 0;                       // sound test: selected track
    int cl_f = 0, cl_scroll = 0;        // command list: fighter, first visible line
    // Color Edit: fighter grid -> palette strip -> RGB bars. START on a fighter in the character select = custom colors.
    FighterColors fc;
    Options *opt_ = nullptr;
    std::function<void()> autosave;     // platform: write the settings (ini) right after a color was confirmed
    int ce_g = 0, ce_focus = 0, ce_p = 0, ce_ch = 0, ce_blink = 0;   // grid cursor, 0 grid / 1 palette / 2 bars, strip cursor, bar row
    bool ce_dirty = false;
    bool custom[2] = {false, false};    // player 1 / 2 picked their fighter with START
    int force_hp[2] = {0, 0};           // frames left of the HIGH PUNCH we press for a START pick
    int last_mode = 0;
    bool prev_sel_mode = false, prev_st[2] = {false, false};
    std::function<void(int)> sfx;       // 0 move, 1 accept, 2 back
    std::function<void(int)> music;     // sound test: play music id (0 = stop)
    std::function<void()> reset_game;   // platform: reset the arcade (back to attract)

    // During a fight only the options that make sense mid-match are offered (the rest is for the main menu)
    int opt_page_hide[4] = {0, 0, 0, 0};
    void set_ingame(bool g)
    {
        MenuPage &op = menu.pages[P_OPTION];
        for (MenuEntry &e : op.e)      // during a fight only what makes sense there; the rest is in the OPTION of the main menu
            e.hidden = g && e.label != "SCREEN CONFIG" && e.label != "BUTTON CONFIG" && e.label != "AUDIO" && e.label != "VIBRATION" && e.label != "BACK";
    }
    bool use_title() const { return menu.open && !pause_open; }

    // RAM words of the arcade, per player. RAM_ST: 0 not playing (attract mode, demo fights), 1 playing, 2 continue, 3 choosing a fighter, 4 just chosen.
    static constexpr int RAM_ST[2] = {0x5120, 0x514e}, RAM_ID[2] = {0x5129, 0x5157}, RAM_HP[2] = {0x5130, 0x515e};      // health: 161 = full
    static constexpr int RAM_SCENE = 0x5187, RAM_STAGE = 0x5182, TENS = 0x518d, ONES = 0x518e;                              // 1 while a fight is on; stage; digits of the round timer
    enum { M_ATTRACT, M_FIGHT, M_CONTINUE, M_SELECT, M_BETWEEN };                 // BETWEEN: battle plan, versus screen, test your might...
    static int rmode(const uint16_t *r)
    {
        const int a = r[RAM_ST[0]], b = r[RAM_ST[1]];
        if (a > 4 || b > 4 || (!a && !b)) return M_ATTRACT;                        // (> 4: the memory test of the start)
        if (a == 2 || b == 2) return M_CONTINUE;
        if (a >= 3 || b >= 3) return M_SELECT;
        return r[RAM_SCENE] == 1 ? M_FIGHT : M_BETWEEN;
    }
    static bool attract(TUnit &tu) { return rmode(tu.ram_data()) == M_ATTRACT; }
    static bool in_fight(TUnit &tu)
    {
        const uint16_t *r = tu.ram_data(); const int a = r[RAM_HP[0]], b = r[RAM_HP[1]];
        return rmode(r) == M_FIGHT && a > 0 && a <= 161 && b > 0 && b <= 161;
    }

    // Call once per loop iteration after the inputs were read. Returns true when a menu has just been opened
    // (the caller must stop emulating while a menu is open). The START bit is hidden from the game.
    bool poll_start(TUnit &tu)
    {
        bool st = (tu.in1 & 0x0004) == 0;
        bool edge = st && !prev_start; prev_start = st;
        if (!menu.open) pause_open = false;
        if (!menu.open && open_stage(tu)) return true;
        if (menu.open || inject > 0 || !edge) return false;
        // the title screen first, with its tune; a second START opens the menu
        if (attract(tu)) { tu.in1 |= 0x0004; pause_open = false; set_ingame(false); from_attract = true; menu.show_page(P_INTRO); if (music) music(1); return true; }
        if (in_fight(tu)) {
            tu.in1 |= 0x0004; pause_open = true; set_ingame(true);
            int id = tu.ram_data()[RAM_ID[0]]; cl_f = id < 7 ? CMD_FROM_ID[id] : 0; cl_scroll = 0;
            menu.show_page(P_PAUSE); return true;
        }
        return false;
    }
    // Called for every emulated frame while the menu is closed: coin 1 then START 1 after ARCADE / PRACTICE was chosen.
    // After the automatic coin + START the player may still be holding the button that chose ARCADE / PRACTICE: ignore the real
    // controls until everything has been released once, otherwise the character select would pick the first fighter by itself.
    static constexpr int INJECT = 250;
    bool input_block = false;
    void filter_inputs(TUnit &tu)
    {
        if (!input_block) return;
        if (tu.in0 == 0xffff && tu.in1 == 0xffff && tu.in2 == 0xffff) input_block = false;
        else tu.in0 = tu.in1 = tu.in2 = 0xffff;
    }
    void apply_inject(TUnit &tu)
    {
        if (inject <= 0) return;
        if (inject == 1) input_block = true;
        const int t = INJECT - inject;                                             // coin(s), then START of player 1 and, for VERSUS, START of player 2
        if (t >= 100 && t < 104) tu.in1 &= ~(versus_pending ? 0x0003 : 0x0001);
        if (t >= 160 && t < 164) tu.in1 &= ~0x0004;
        if (versus_pending && t >= 200 && t < 204) tu.in1 &= ~0x0020;
        inject--;
    }
    void restart_practice() { versus = versus_pending = false; practice = false; practice_pending = true; fresh_start(); inject = INJECT; vs_cover = true; }
    // back to the character select for two
    void restart_versus() { practice = practice_pending = false; versus = false; versus_pending = true; fresh_start(); inject = INJECT; vs_cover = true; }

    // ---- SELECT STAGE (VERSUS): once both fighters are chosen, before the "BATTLE" screen. For two players the arcade always takes the first one,
    // The Courtyard.
    static constexpr uint16_t STAGE_WORD[STAGES] = {0, 1, 2, 3, 7, 5, 9};
    std::vector<uint16_t> stage_pic;                                     // STAGES x STAGE_W x STAGE_H, see romdata.h (empty = names only)
    int sg_sel = STAGES, vs_stage = -1, sg_last = -1, sg_n = 0, sg_t = 0;      // sg_sel: 0..6 stage, 7 = RANDOM (kept from one match to the next)
    static const char *stage_name(int s)
    {
        static const char *n[STAGES + 1] = {"THE COURTYARD", "PALACE GATES", "WARRIOR SHRINE", "THE PIT", "THRONE ROOM", "GORO'S LAIR", "THE PIT BOTTOM", "RANDOM"};
        return n[s % (STAGES + 1)];
    }
    bool load_stages(const std::string &path)
    {
        FILE *f = fopen(path.c_str(), "rb"); if (!f) return false;
        const size_t n = (size_t)STAGES * STAGE_W * STAGE_H + (size_t)TUnit::W * TUnit::H; std::vector<uint8_t> d(n * 2 + 5); const size_t r = fread(d.data(), 1, d.size(), f); fclose(f);
        if (r != n * 2 + 4 || memcmp(d.data(), "MKS1", 4)) return false;
        stage_pic.resize(n); for (size_t i = 0; i < n; i++) stage_pic[i] = (uint16_t)(d[4 + i * 2] | d[5 + i * 2] << 8);
        return true;
    }
    bool open_stage(TUnit &tu)                                           // true = the page has just been opened
    {
        const uint16_t *r = tu.ram_data(); const int a = r[RAM_ST[0]], b = r[RAM_ST[1]];
        if (!versus || inject > 0 || r[RAM_SCENE] || !(a == 1 || a == 4) || !(b == 1 || b == 4)) { sg_n = 0; return false; }
        // The pictures of the chosen fighters flash first, but never beyond the moment when both are playing (1): from there the "BATTLE" screen takes only 20 frames to
        // read the name of the stage. When the countdown chooses for somebody the arcade goes straight to it.
        if (vs_stage >= 0 || (++sg_n < 24 && !(a == 1 && b == 1))) return false;
        sg_n = 0; pause_open = true; set_ingame(true); menu.show_page(P_STAGE); return true;
    }
    bool key_stage(MenuKey k)
    {
        auto snd = [this](int i) { if (sfx) sfx(i); };
        switch (k) {
        case MenuKey::Left: sg_sel = (sg_sel + STAGES) % (STAGES + 1); snd(0); break;
        case MenuKey::Right: sg_sel = (sg_sel + 1) % (STAGES + 1); snd(0); break;
        case MenuKey::Up: case MenuKey::Down: break;
        case MenuKey::Back: snd(2); leave([this] { menu.hide(); restart_versus(); }); break;   // back to the character select
        case MenuKey::Ok: {
            static std::mt19937 rng(std::random_device{}());
            int s = sg_sel; if (s == STAGES) do s = (int)(rng() % STAGES); while (s == sg_last);         // never the same one twice in a row
            sg_last = vs_stage = s; snd(1); menu.hide(); input_block = true; break; }
        }
        return true;
    }
    void draw_stage(uint32_t *px)
    {
        const int W = Menu::W; auto c32 = [](uint16_t c) { const uint32_t r = c >> 10 & 31, g = c >> 5 & 31, b = c & 31; return 0xff000000u | (b << 3 | b >> 2) << 16 | (g << 3 | g >> 2) << 8 | (r << 3 | r >> 2); };
        auto center = [&](int y, const std::string &s, uint32_t c) { menu_text_big(px, (W - menu_text_width_f(s, 1)) / 2 + 1, y + 1, s, 1, 0, 1); menu_text_big(px, (W - menu_text_width_f(s, 1)) / 2, y, s, 1, c, 1); };
        const int PX = (W - STAGE_W) / 2, PY = 28; const bool rnd = sg_sel == STAGES, pics = !stage_pic.empty(); const int show = rnd ? sg_t / 8 % STAGES : sg_sel;   // RANDOM: they go by
        if (pics) for (int y = 0; y < Menu::H; y++) for (int x = 0; x < W; x++) px[y * W + x] = c32(stage_pic[(size_t)STAGES * STAGE_W * STAGE_H + (size_t)(y * TUnit::H / Menu::H) * TUnit::W + x]);   // stone wall
        auto shade = [&](int x, int y, int num, int add) { uint32_t &d = px[y * W + x]; uint32_t o = 0xff000000u; for (int s = 0; s <= 16; s += 8) o |= (uint32_t)std::min(255, (int)(d >> s & 255) * num / 16 + add) << s; d = o; };
        auto frame = [&](int x0, int y0, int w, int h, int n) {              // sunken frame cut in the stone: dark above, light below, like those of the "BATTLE" screen
            for (int k = 0; k < n; k++) {
                for (int x = x0 - n + k; x < x0 + w + n - k; x++) { shade(x, y0 - n + k, 8, 0); shade(x, y0 + h + n - 1 - k, 16, 45); }
                for (int y = y0 - n + k + 1; y < y0 + h + n - 1 - k; y++) { shade(x0 - n + k, y, 16, 24); shade(x0 + w + n - 1 - k, y, 16, 24); }
            }
        };
        center(4, "SELECT STAGE", MENU_TITLE);
        frame(PX, PY, STAGE_W, STAGE_H, 4); menu_fill(px, PX, PY, STAGE_W, STAGE_H, 0xff000000u);
        const int NW = 210, NX = (W - NW) / 2, NY = 214, NH = 19; frame(NX, NY, NW, NH, 1); for (int y = NY; y < NY + NH; y++) for (int x = NX; x < NX + NW; x++) shade(x, y, 7, 0);   // plate of the name
        if (pics) for (int y = 0; y < STAGE_H; y++) for (int x = 0; x < STAGE_W; x++) px[(PY + y) * W + PX + x] = c32(stage_pic[((size_t)show * STAGE_H + y) * STAGE_W + x]);
        center(216, stage_name(sg_sel), 0xffa860u);                            // blue, like the name of the zone in the "BATTLE" screen
        const int TW = 42, TH = 26, GAP = 4, X0 = (W - (STAGES + 1) * TW - STAGES * GAP) / 2, Y0 = 240;       // all of them in a row
        for (int k = 0; k <= STAGES; k++) {
            const int x0 = X0 + k * (TW + GAP); const bool on = k == sg_sel;
            menu_fill(px, x0 - 1, Y0 - 1, TW + 2, TH + 2, on ? 0xff000000u | MENU_SEL : 0xff303030u); menu_fill(px, x0, Y0, TW, TH, 0xff000000u);
            if (k < STAGES && pics) for (int y = 0; y < TH; y++) for (int x = 0; x < TW; x++) {      // reduced 6:1 (average), from the middle of the picture
                int r = 0, g = 0, b = 0; for (int j = 0; j < 6; j++) for (int i = 0; i < 6; i++) { const uint16_t c = stage_pic[((size_t)k * STAGE_H + 12 + y * 6 + j) * STAGE_W + 34 + x * 6 + i]; r += c >> 10 & 31; g += c >> 5 & 31; b += c & 31; }
                const uint32_t c = 0xff000000u | (uint32_t)(b * 255 / 1116) << 16 | (uint32_t)(g * 255 / 1116) << 8 | (uint32_t)(r * 255 / 1116);
                px[(Y0 + y) * W + x0 + x] = on ? c : 0xff000000u | (c >> 1 & 0x7f7f7f);
            } else if (k == STAGES) menu_text_big(px, x0 + (TW - menu_text_width_f("?", 1)) / 2, Y0 + 5, "?", 1, on ? MENU_SEL : MENU_TEXT, 1);
        }
        hint(px, "ARROWS STAGE   OK FIGHT   B FIGHTERS", 0xe7e7e7u);
    }
    void versus_inputs(TUnit &tu)
    {
        if (!(versus || practice) || inject > 0) return;
        const int mode = rmode(tu.ram_data());
        if (mode == M_FIGHT) vs_fight_seen = true;
        // No continue screen and no one-player ladder in VERSUS nor in PRACTICE: when the match is over the game starts again exactly as the menu does it (reset, so
        // nothing of the last match stays and the sound board plays the music of the character select).
        if (vs_fight_seen && (mode == M_CONTINUE || mode == M_ATTRACT)) { if (versus) restart_versus(); else restart_practice(); }
    }
    // Character select: START (instead of a normal button) chooses the fighter with the custom colors. The arcade ignores START there,
    // so it is turned into HIGH PUNCH for a few frames; a normal button chooses the original colors.
    void select_hook(TUnit &tu)
    {
        const uint16_t *r = tu.ram_data();
        int mode = rmode(r);
        bool sm = mode == M_SELECT;
        // a fresh selection (coming from attract / the continue screen) forgets the previous picks; the screens between ladder fights
        // (which may also report mode 3, arriving from a fight) must not
        if (sm && !prev_sel_mode && last_mode != M_FIGHT && last_mode != M_BETWEEN) { custom[0] = custom[1] = false; pv_plain[0] = pv_plain[1] = false; pv_fresh = true; }
        if (!sm && mode != M_BETWEEN && mode != M_FIGHT) pv_fresh = false;
        prev_sel_mode = sm;
        if (!sm) last_mode = mode;
        for (int p = 0; p < 2; p++) {
            bool st = (tu.in1 & (p ? 0x0020 : 0x0004)) == 0;
            bool edge = st && !prev_st[p]; prev_st[p] = st;
            if (!sm || inject > 0 || r[RAM_ST[p]] != 3) { force_hp[p] = 0; continue; }
            uint16_t hp = p ? 0x1000 : 0x0010, btn0 = p ? 0x7000 : 0x0070, btn2 = p ? 0x0030 : 0x0003;
            bool normal = ((tu.in0 & btn0) != btn0) || ((tu.in2 & btn2) != btn2);
            if (edge) { force_hp[p] = 4; custom[p] = true; pv_plain[p] = false; }
            else if (normal && force_hp[p] == 0) { custom[p] = false; pv_plain[p] = true; }
            if (force_hp[p] > 0) { tu.in1 |= (p ? 0x0020 : 0x0004); tu.in0 &= ~hp; force_hp[p]--; }
        }
    }
    // Color Edit on the screen. The arcade does not keep a fighter in a fixed palette block (it moves with the stage, the round and the kind of match) and the
    // same blocks are reused by the scenery, the portraits, hit effects... So nothing is remembered from one frame to the next: every frame, every block is compared
    // entry by entry with the three palettes that each fighter has in the ROM (the normal one, the one of player 2 when both are the same fighter and the one with blue
    // light of being frozen or electrocuted), and it is coloured only while it holds one of them. The rest stays as in the arcade.
    std::vector<uint16_t> ce_put = std::vector<uint16_t>(128 * 64);   // colours written by us (bit 15 set), to undo exactly those
    struct CePal { uint16_t p[3][64]; int tint[3]; };                  // the three palettes; tint = light that the third one adds to R, G and B
    std::vector<CePal> ce_pal;                                         // one per fighter of fc
    void ce_prepare(TUnit &tu)
    {
        if (!fc.have || ce_pal.size() == fc.f.size()) return;
        std::vector<CePal> v(fc.f.size());
        for (size_t n = 0; n < v.size(); n++) {
            for (int k = 0; k < 3; k++) { const uint16_t *w = tu.rom_pal(k, fc.f[n].id); if (!w) return; v[n].p[k][0] = 0; for (int i = 1; i < 64; i++) v[n].p[k][i] = w[i] & 0x7fff; }
            for (int c = 0; c < 3; c++) { int m = 0; for (int i = 1; i < 64; i++) m = std::max(m, (v[n].p[2][i] >> (10 - 5 * c) & 31) - (v[n].p[0][i] >> (10 - 5 * c) & 31)); v[n].tint[c] = m; }
            memcpy(fc.f[n].base, v[n].p[0], sizeof v[n].p[0]);          // what the editor shows as the original colours
        }
        ce_pal.swap(v);
    }
    // Which fighter (index of fc) and which of its palettes a block holds; -1 = none. Up to a fifth of the entries may differ (effects on part of the palette) and the
    // closest one wins: Scorpion and Sub-Zero share half of theirs, and Sonya's two palettes two thirds.
    int ce_holds(const uint16_t *g, int &kind) const
    {
        int best = -1, lim = 999;
        for (size_t n = 0; n < ce_pal.size(); n++) {
            const auto &list = fc.f[n].list; const int cap = std::min(lim, (int)list.size() / 5);
            if (list.size() < 8) continue;
            for (int k = 0; k < 3; k++) {
                const uint16_t *t = ce_pal[n].p[k]; int bad = 0; for (int i : list) if (g[i] != t[i] && ++bad > cap) break;
                if (bad <= cap && bad < lim) { lim = bad; best = (int)n; kind = k; }
            }
        }
        return best;
    }
    bool pv_plain[2] = {false, false}, pv_fresh = false;
    bool ce_wanted(const uint16_t *r, int mode, int id, int kind) const
    {
        const bool m0 = r[RAM_ID[0]] == id, m1 = r[RAM_ID[1]] == id;
        // character select: the edited colours are shown until a normal button is pressed
        auto shown = [&](int p) { return custom[p] || (mode == M_SELECT && pv_fresh && !pv_plain[p]); };
        if (m0 && m1) return shown(kind == 1 ? 1 : 0);                         // the same fighter on both sides: player 2 wears the other palette
        if (mode == M_SELECT && !m0 && !m1) return shown(0) && shown(1);
        return (m0 && shown(0)) || (m1 && shown(1));
    }
    // CHARACTER RANKING: matches and match wins per fighter, human players only. A match is counted when its scene starts and it is over when the arcade leaves the
    // scene or sends a player to CONTINUE: whoever is still playing then has won. PRACTICE is not counted.
    bool st_active = false; int st_last = -1, st_id[2] = {-1, -1}; bool st_human[2] = {true, false};
    void track_stats(TUnit &tu)
    {
        if (!opt_) return;
        const uint16_t *r = tu.ram_data(); const int mode = rmode(r), was = st_last; st_last = mode;
        if (practice || practice_pending || mode == M_ATTRACT) { st_active = false; return; }
        if (mode == M_FIGHT && was != M_FIGHT && was != -1) {
            st_active = true; bool ch = false;
            for (int p = 0; p < 2; p++) { st_id[p] = r[RAM_ID[p]]; st_human[p] = r[RAM_ST[p]] == 1; if (st_human[p] && st_id[p] < NF) { opt_->rank_f[st_id[p]]++; ch = true; } }
            if (ch && autosave) autosave();
        } else if (mode != M_FIGHT && st_active) {
            st_active = false; bool ch = false;
            const bool lost = r[RAM_ST[0]] == 2 || r[RAM_ST[1]] == 2;       // two people: only the one who does not go to CONTINUE has won
            for (int p = 0; p < 2; p++) if (st_human[p] && r[RAM_ST[p]] == 1 && (lost || !(st_human[0] && st_human[1])) && st_id[p] < NF) { opt_->rank_w[st_id[p]]++; ch = true; }
            if (ch && autosave) autosave();
        }
    }
    static constexpr int NF = Options::NFIGHTERS;
    bool rk_confirm = false;
    void draw_rank(uint32_t *px)
    {
        menu_text_big(px, 24, 8, "CHARACTER RANKING", 1, MENU_TITLE, 1);
        if (!opt_) return;
        std::vector<int> ord(NF); for (int i = 0; i < NF; i++) ord[i] = i;
        std::stable_sort(ord.begin(), ord.end(), [this](int a, int b) { return opt_->rank_f[a] != opt_->rank_f[b] ? opt_->rank_f[a] > opt_->rank_f[b] : opt_->rank_w[a] > opt_->rank_w[b]; });
        int mx = 1; for (int i = 0; i < NF; i++) mx = std::max(mx, opt_->rank_f[i]);
        auto putp = [&](int x, int y, uint32_t c) { if (x >= 0 && x < Menu::W && y >= 0 && y < Menu::H) px[y * Menu::W + x] = c; };
        int totf = 0, totw = 0; for (int i = 0; i < NF; i++) { totf += opt_->rank_f[i]; totw += opt_->rank_w[i]; }
        menu_text(px, 12, 34, "FIGHTER", 0x969696u); menu_text(px, 150, 34, "USAGE", 0x969696u); menu_text(px, 300, 34, "FIGHTS", 0x969696u); menu_text(px, 350, 34, "WINS", 0x969696u);
        for (int n = 0; n < NF; n++) {
            int id = ord[n], y = 50 + n * 30, g = -1;
            if (fc.have) for (int k = 0; k < (int)fc.f.size(); k++) if (fc.f[k].id == id) g = k;
            int f = opt_->rank_f[id], w = opt_->rank_w[id];
            menu_fill(px, 10, y, 380, 18, n % 2 ? 0x30000000u : 0x50000000u);
            char b[8]; snprintf(b, sizeof b, "%d", n + 1); menu_text(px, 13 - (n >= 9 ? 3 : 0), y + 5, b, 0xb4b4b4u);
            if (g >= 0) {   // portrait thumbnail 14x16
                const auto &fg = fc.f[g];
                for (int yy = 0; yy < 16; yy++) for (int xx = 0; xx < 14; xx++) {
                    int sx0 = xx * FighterColors::F::PW / 14, sx1 = std::max(sx0 + 1, (xx + 1) * FighterColors::F::PW / 14);
                    int sy0 = yy * FighterColors::F::PH / 16, sy1 = std::max(sy0 + 1, (yy + 1) * FighterColors::F::PH / 16);
                    int rr = 0, gg = 0, bb = 0, nn = 0;
                    for (int y2 = sy0; y2 < sy1; y2++) for (int x2 = sx0; x2 < sx1; x2++) { uint16_t v = fg.port[(size_t)y2 * FighterColors::F::PW + x2]; rr += (v >> 10) & 31; gg += (v >> 5) & 31; bb += v & 31; nn++; }
                    putp(26 + xx, y + 1 + yy, rgb555_abgr((uint16_t)(((rr / nn) << 10) | ((gg / nn) << 5) | (bb / nn))));
                }
                menu_text_big(px, 46, y + 4, FighterColors::name(g), 1, MENU_TEXT);
            }
            int bx = 150, bw = 140;
            menu_fill(px, bx, y + 5, bw, 8, 0x80000000u);
            int lf = f * bw / mx, lw = f ? w * bw / mx : 0;
            if (f && lf < 1) lf = 1;
            // fights = blue bar; the wins part (yellow) fades into the blue with a gradient around the win mark
            const int GW = 10;
            for (int xx = 0; xx < lf; xx++) {
                double t = lw <= 0 ? 1.0 : lw >= lf ? 0.0 : std::min(1.0, std::max(0.0, (xx - (lw - GW) + 0.5) / (2.0 * GW)));
                int cr = (int)(0xff + (0x40 - 0xff) * t), cg = (int)(0xe0 + (0x90 - 0xe0) * t), cb = (int)(0x60 + (0xc8 - 0x60) * t);
                menu_fill(px, bx + xx, y + 5, 1, 8, 0xff000000u | (uint32_t)cb << 16 | (uint32_t)cg << 8 | (uint32_t)cr);
            }
            snprintf(b, sizeof b, "%d", f); menu_text(px, 300, y + 5, b, f ? 0xffffffu : 0x707070u);
            snprintf(b, sizeof b, "%d", w); menu_text(px, 350, y + 5, b, w ? 0xffffffu : 0x707070u);
        }
        char tb[64]; snprintf(tb, sizeof tb, "TOTAL %d FIGHTS  %d WINS", totf, totw);
        menu_text(px, 12, 276, tb, 0xb4b4b4u);
        hint(px, rk_confirm ? "OK AGAIN: ERASE ALL   OTHER KEY: CANCEL" : "OK RESET   B BACK", rk_confirm ? 0x60e0ffu : 0x969696u);
    }
    bool key_rank(MenuKey k)
    {
        if (!opt_) return false;
        if (k == MenuKey::Ok) {
            if (!rk_confirm) { rk_confirm = true; if (sfx) sfx(0); }
            else { for (int i = 0; i < NF; i++) opt_->rank_f[i] = opt_->rank_w[i] = 0; rk_confirm = false; if (autosave) autosave(); if (sfx) sfx(1); }
            return true;
        }
        if (rk_confirm) { rk_confirm = false; if (k == MenuKey::Back) { if (sfx) sfx(2); } return k == MenuKey::Back; }
        return false;
    }
    // Fades to black: the game takes every palette down in steps, so none is the fighter's any more. A block that was coloured and now holds the same palette evenly
    // darker keeps the edited colours, just as dark.
    struct CeSrc { int f = -1, kind = 0, side = 0, light = 256; uint16_t g[64] = {}; }; CeSrc ce_src[128];
    static int ce_faded(const uint16_t *g, const uint16_t *t, const std::vector<int> &list)      // level of light, 0..256; -1 = it is something else
    {
        long a = 0, b = 0; for (int i : list) for (int sh = 0; sh <= 10; sh += 5) { a += g[i] >> sh & 31; b += t[i] >> sh & 31; }
        if (!b || a >= b) return -1;
        const int k = (int)(a * 256 / b); int bad = 0; const int lim = (int)list.size() / 6;
        for (int i : list) for (int sh = 0; sh <= 10; sh += 5) if (abs((int)(g[i] >> sh & 31) * 256 - (int)(t[i] >> sh & 31) * k) > 640 && ++bad > lim) return -1;
        return k;
    }
    void apply_colors(TUnit &tu)
    {
        ce_prepare(tu);
        const uint16_t *r = tu.ram_data(), *gm = tu.pal_game_data(); uint16_t *pal = tu.pal_data(); const int mode = rmode(r);
        const bool on = opt_ && !ce_pal.empty() && mode != M_ATTRACT;
        for (int b = 0; b < 128; b++) {
            const uint16_t *g = gm + b * 256; uint16_t *o = pal + b * 256, *put = &ce_put[(size_t)b * 64];
            int f = -1, kind = 0, light = 256; bool want = false; CeSrc &src = ce_src[b];
            if (on && (f = ce_holds(g, kind)) >= 0) {
                if (kind < 2) src.side = kind;                                     // frozen: whoever was in this block before
                want = ce_wanted(r, mode, fc.f[f].id, kind == 2 ? src.side : kind);
                src.f = want ? f : -1; src.kind = kind; src.light = 256;
            } else if (on && src.f >= 0) {
                f = src.f; kind = src.kind; light = ce_faded(g, ce_pal[f].p[kind], fc.f[f].list); 
                // the light only goes down, and nothing changes while it stays: otherwise the arcade has put something else in the block (the letters of "FIGHT!")
                want = light >= 0 && (light < src.light - 2 || (light <= src.light + 2 && !memcmp(g + 1, src.g + 1, 126))); src.light = light; memcpy(src.g, g, 128);
                if (!want) { src.f = -1; f = -1; }
            } else src.f = -1;
            const uint16_t *t = f >= 0 ? ce_pal[f].p[kind] : nullptr;
            for (int i = 1; i < 64; i++) {
                uint16_t c = want && fc.f[f].used[i] && (light < 256 || g[i] == t[i]) ? opt_->cedit[fc.f[f].id][i] : 0;
                if (c && (kind == 2 || light < 256)) {
                    int q[3]; for (int k = 0; k < 3; k++) q[k] = std::min(31, (c >> (10 - 5 * k) & 31) + (kind == 2 ? ce_pal[f].tint[k] : 0)) * light >> 8;
                    c = (uint16_t)(0x8000 | q[0] << 10 | q[1] << 5 | q[2]);
                }
                if (c) { o[i] = c & 0x7fff; put[i] = c | 0x8000; }
                else if (put[i]) { if (o[i] == (put[i] & 0x7fff)) o[i] = g[i]; put[i] = 0; }
            }
        }
    }
    // Per emulated frame: colours, ranking, chosen stage, round timer limit / infinite time, and practice mode (infinite health, frozen timer).
    void per_frame(TUnit &tu, const Options &o)
    {
        uint16_t *r = tu.ram_data();
        const int mode = rmode(r);
        // credit line, instead of "FREE PLAY": PRESS START in the character select, nothing in the demo nor under "PRESS START TO CONTINUE"
        tu.set_credit_text(mode == M_SELECT ? 2 : 1);
        apply_colors(tu);
        track_stats(tu);
        if ((versus || practice) && inject <= 0 && vs_fight_seen && mode == M_CONTINUE) vs_cover = true;   // the frame that already holds a piece of the continue screen is never shown
        cover = false; if (vs_cover) { cover = true; vs_cover = false; }
        if (mode == M_ATTRACT) {                                                             // a stretch of it = the game really ended: PRACTICE / VERSUS are over
            tu.hide_timer = show_inf = bp_skip = false;
            if (++mode0_n > 120 && inject <= 0 && !practice_pending && !versus_pending) { practice = false; versus = false; }
            return;
        }
        mode0_n = 0;
        if (versus_pending && inject <= 0) { versus = true; versus_pending = false; }
        if (practice_pending && inject <= 0) { practice = true; practice_pending = false; }
        if (versus && vs_stage >= 0 && !r[RAM_SCENE] && !vs_fight_seen) r[RAM_STAGE] = STAGE_WORD[vs_stage % STAGES];
        tu.set_clock(practice ? 0 : o.time_limit);                                // PRACTICE never has a time limit; ARCADE and VERSUS follow the option
        // PRACTICE: from the choice of the fighter to the fight, the arcade shows the battle plan and the versus screen
        bp_skip = practice && mode == M_BETWEEN;
        const int h1 = r[RAM_HP[0]], h2 = r[RAM_HP[1]];
        tu.hide_timer = show_inf = practice && mode == M_FIGHT && (h1 > 0 || h2 > 0);
        if (mode != M_FIGHT || (h1 == 0 && h2 == 0)) full1 = full2 = false;
        if (mode != M_FIGHT || r[TENS] > 9 || r[ONES] > 9) return;
        // The digits on the screen are only a copy of the time (see TUnit::set_clock): here they are just kept right until the clock starts
        auto set_timer = [&](int v) { r[TENS] = (uint16_t)(v / 10); r[ONES] = (uint16_t)(v % 10); };
        if (practice) {                                                                      // once both bars have been full: they stay full and the timer at 99
            if (h1 >= 161) full1 = true;
            if (h2 >= 161) full2 = true;
            if (full1 && full2) {
                if (h1 > 0) r[RAM_HP[0]] = 161;
                if (h2 > 0) r[RAM_HP[1]] = 161;
                set_timer(99);
            }
            return;
        }
        const int lim = tu.clock_limit ? tu.clock_limit : 99; if (!tu.clock_limit || r[TENS] * 10 + r[ONES] > lim) set_timer(lim);
    }

    // Red infinity sign (same look as the timer digits: red body, dark shadow) over the timer spot of a 400x254 frame.
    void overlay_infinity(uint32_t *px) const
    {
        if (!show_inf) return;
        const int W = TUnit::W, cx = 195, cy = 17;
        auto put = [&](int x, int y, uint32_t c) { if (x >= 0 && x < W && y >= 0 && y < TUnit::H) px[y * W + x] = c; };
        bool pix[2][40][20] = {};   // [0] body, [1] shadow
        for (int k = 0; k < 720; k++) {
            double a = k * 3.14159265358979 / 360.0, d = 1.0 + sin(a) * sin(a);
            double x = 13.0 * cos(a) / d, y = 11.0 * sin(a) * cos(a) / d * 1.5;
            for (int t = -1; t <= 1; t++) for (int u = -1; u <= 1; u++) {
                int X = (int)lround(x) + 20 + t, Y = (int)lround(y) + 9 + u;
                if (X >= 0 && X < 40 && Y >= 0 && Y < 20 && (t * t + u * u) <= 1) pix[0][X][Y] = true;
            }
        }
        for (int X = 0; X < 40; X++) for (int Y = 0; Y < 20; Y++) if (pix[0][X][Y]) pix[1][X < 39 ? X + 1 : X][Y < 19 ? Y + 1 : Y] = true;
        for (int pass = 1; pass >= 0; pass--)
            for (int X = 0; X < 40; X++) for (int Y = 0; Y < 20; Y++) {
                if (!pix[pass][X][Y]) continue;
                if (pass == 0) put(cx - 20 + X, cy - 9 + Y, Y < 8 ? 0xff2828ffu : 0xff0000c8u);
                else if (!pix[0][X][Y]) put(cx - 20 + X, cy - 9 + Y, 0xff000000u);
            }
    }

    // Platform pieces the shared pages need.
    struct Hooks {
        std::function<void(MenuPage &)> screen_extra;         // extra rows for the screen page (PC: window size, fullscreen)
        std::function<void()> keyboard;                       // PC: open the keyboard page from the button page
        std::function<int()> pads_connected;                  // number of game controllers present (VERSUS needs 2); null = do not check
        std::function<bool(int, bool)> rumble_test;           // short pulse on the controller of player 0 / 1 (true) or stop it (false); returns whether it could
        std::function<int(int)> pad_style;                    // 0 = letters (A B X Y), 1 = PlayStation symbols, for the controller of player 0 / 1; null = letters
        std::function<void(MenuPage &)> buttons_extra;        // extra rows for the button page (PC: keyboard)
        std::function<void()> quit;                           // PC: leave the program (EXIT row of the main menu); null = no row
    };
    enum { P_MAIN, P_OPTION, P_SCREEN, P_BUTTONS, P_AUDIO, P_PAUSE, P_CMD, P_SOUND, P_COLOR, P_RANK, P_STAGE, P_INTRO, P_FIRST_EXTRA };

    void build(Options &o, std::function<void()> changed, Hooks hk)
    {
        auto yn = [](bool b) { return std::string(b ? "YES" : "NO"); };
        auto back = [this](MenuPage &pg) { pg.e.push_back({"BACK", nullptr, [this](int) { menu.back(); }, true}); };
        auto go = [this](int pg) { return [this, pg](int) { menu.goto_page(pg); }; };
        MenuPage mp; mp.big = true;
        mp.e.push_back({"ARCADE", nullptr, [this](int) { practice = practice_pending = false; versus = versus_pending = false; from_attract = false; menu.hide(); fresh_start(); inject = INJECT; }, true});
        mp.e.push_back({"VERSUS", nullptr, [this](int) { practice = practice_pending = false; versus = false; versus_pending = true; from_attract = false; menu.hide(); fresh_start(); inject = INJECT; }, true});
        mp.e.push_back({"PRACTICE", nullptr, [this](int) { versus = versus_pending = false; practice = false; practice_pending = true; from_attract = false; menu.hide(); fresh_start(); inject = INJECT; }, true});
        mp.e.push_back({"COLOR EDIT", nullptr, [this](int) { ce_focus = 0; ce_dirty = false; menu.goto_page(P_COLOR); }, true});
        mp.e.push_back({"OPTION", nullptr, go(P_OPTION), true});
        if (hk.quit) mp.e.push_back({"EXIT", nullptr, [this, hk](int) { leave(hk.quit); }, true});
        opt_ = &o;

        MenuPage op; op.title = "OPTION"; op.saturn = true;
        op.e.push_back({"DIFFICULTY", [&o] { return std::string("#") + char('0' + o.difficulty) + '5'; },
                        [&o, changed](int d) { o.difficulty = Options::clampi(o.difficulty + d, 1, 5); changed(); }});
        op.e.push_back({"TIME LIMIT", [&o] { return o.time_limit == 0 ? std::string("INFINITE") : std::to_string(o.time_limit); },
                        [&o, changed](int d) { static const int v[4] = {30, 60, 99, 0}; int i = 2; for (int k = 0; k < 4; k++) if (v[k] == o.time_limit) i = k; o.time_limit = v[(i + d + 4) % 4]; changed(); }});
        op.e.push_back({"GAME SPEED", [&o] { static const char *n[] = {"SLOW", "NORMAL", "FAST", "TURBO"}; return std::string(n[Options::clampi(o.speed, 0, 3)]); },
                        [&o, changed](int d) { o.speed = Options::clampi(o.speed + d, 0, 3); changed(); }});
        op.e.push_back({"SCREEN CONFIG", nullptr, go(P_SCREEN), true});
        op.e.push_back({"BUTTON CONFIG", nullptr, go(P_BUTTONS), true});
        op.e.push_back({"AUDIO", nullptr, go(P_AUDIO), true});
        op.e.push_back({"SOUND TEST", nullptr, go(P_SOUND), true});
        op.e.push_back({"RANKING", nullptr, [this](int) { rk_confirm = false; menu.goto_page(P_RANK); }, true});
        op.e.push_back({"VIBRATION", [&o, yn] { return yn(o.rumble); }, [this, &o, changed, hk](int) {
            o.rumble = !o.rumble; changed();                    // switched on: the controller itself confirms it
            if (hk.rumble_test) menu.footer = hk.rumble_test(menu.player ? 1 : 0, o.rumble) || !o.rumble ? "" : "NO CONTROLLER WITH VIBRATION FOUND"; }});
        back(op);

        MenuPage sc; sc.title = "SCREEN CONFIG";
        sc.e.push_back({"ASPECT", [&o] { return std::string(o.aspect43 ? "4:3" : "ORIGINAL"); }, [&o, changed](int) { o.aspect43 = !o.aspect43; changed(); }});
        sc.e.push_back({"VSYNC", [&o, yn] { return yn(o.vsync); }, [&o, changed](int) { o.vsync = !o.vsync; changed(); }});
        sc.e.push_back({"SMOOTHING", [&o, yn] { return yn(o.smooth); }, [&o, changed](int) { o.smooth = !o.smooth; changed(); }});
        if (hk.screen_extra) hk.screen_extra(sc);
        back(sc);

        MenuPage bt; bt.title = "BUTTON CONFIG";
        bt_kbd = hk.keyboard; bt_pads = hk.pads_connected; bt_style = hk.pad_style; bt_opt = &o; bt_changed = changed;
        bt.custom_draw = [this](uint32_t *px) { draw_buttons(px); };
        bt.custom_key = [this](MenuKey k) { return key_buttons(k); };
        MenuPage au; au.title = "AUDIO";
        au.e.push_back({"VOLUME", [&o] { return std::to_string(o.volume_gain) + " / 16"; }, [&o, changed](int d) { o.volume_gain = Options::clampi(o.volume_gain + d, 1, 16); changed(); }});
        back(au);

        // pause menu (START in a fight): over the frozen picture
        MenuPage pa; pa.title = "PAUSE"; pa.big = true;
        pa.e.push_back({"RESUME", nullptr, [this](int) { menu.hide(); }, true});
        pa.e.push_back({"COMMAND LIST", nullptr, [this](int) { cl_scroll = 0; menu.goto_page(P_CMD); }, true});
        pa.e.push_back({"OPTION", nullptr, go(P_OPTION), true});
        pa.e.push_back({"EXIT TO MENU", nullptr, [this](int) { leave([this] {
            menu.hide(); restart_attract(); pause_open = false; set_ingame(false); from_attract = true; menu.show(); }); }, true});

        // command list (custom page)
        MenuPage cl; cl.title = "COMMAND LIST";
        cl.custom_draw = [this](uint32_t *px) { draw_commands(px); };
        cl.custom_key = [this](MenuKey k) {
            int n = (int)cmd_lines(cl_f).size();
            if (k == MenuKey::Left || k == MenuKey::Right) { cl_f = (cl_f + (k == MenuKey::Left ? NF - 1 : 1)) % NF; cl_scroll = 0; if (sfx) sfx(0); return true; }
            if (k == MenuKey::Up) { cl_scroll = std::max(0, cl_scroll - 2); return true; }
            if (k == MenuKey::Down) { cl_scroll = std::min(std::max(0, n - CL_ROWS), cl_scroll + 2); return true; }
            return false;
        };

        // sound test: any sound command of the sound board (music and effects); the ones without sound stay silent
        MenuPage st; st.title = "SOUND TEST";
        auto play = [this]() { if (music) { music(0); music(0x100 | st_i); } };
        st.e.push_back({"SOUND NO.", [this] { char b[16]; snprintf(b, sizeof b, "< %02X >", st_i); return std::string(b); },
                        [this, play](int d) { st_i = (st_i + d + 31 - 1 + 31) % 31 + 1; play(); }});   // 01..1F
        st.e.push_back({"PLAY", nullptr, [play](int) { play(); }, true});
        st.e.push_back({"STOP", nullptr, [this](int) { if (music) music(0); }, true});
        back(st);
        st.e.back().act = [this](int) { if (music) music(0); menu.back(); };
        st.custom_key = [this](MenuKey k) { if (k == MenuKey::Back && music) music(0); return false; };
        if (st_i == 0) st_i = 1;

        MenuPage ce; ce.title = "COLOR EDIT";
        ce.custom_draw = [this](uint32_t *px) { draw_color(px); };
        ce.custom_key = [this](MenuKey k) { return key_color(k); };

        MenuPage rk; rk.title = "RANKING";
        rk.custom_draw = [this](uint32_t *px) { draw_rank(px); };
        rk.custom_key = [this](MenuKey k) { return key_rank(k); };

        MenuPage in; in.title = ""; in.nodim = true;                   // the title screen of the arcade, with nothing over it
        in.custom_draw = [](uint32_t *) {};
        in.custom_key = [this](MenuKey k) {
            if (k == MenuKey::Ok) { if (music) music(0); if (sfx) sfx(1); menu.show_page(P_MAIN); return true; }
            if (k == MenuKey::Back) { if (music) music(0); return false; }
            return true;
        };
        MenuPage sg; sg.title = "SELECT STAGE"; sg.nodim = false;
        sg.custom_draw = [this](uint32_t *px) { draw_stage(px); };
        sg.custom_key = [this](MenuKey k) { return key_stage(k); };
        menu.pages = {mp, op, sc, bt, au, pa, cl, st, ce, rk, sg, in};
        menu.fancy = true;
        menu.footer = "";
        menu.sfx = [this](int id) { if (sfx) sfx(id); };
        for (auto &pg : menu.pages) for (auto &en : pg.e) en.leaves = en.label == "BACK" || en.label == "EXIT" || en.label == "EXIT TO MENU";
        menu.pages[P_MAIN].custom_key = [this](MenuKey k) {            // back from the main menu to the attract: the game is reset
            if (k != MenuKey::Back || !from_attract) return false;
            if (sfx) sfx(2);
            leave([this] { menu.hide(); }); return true;
        };
    }

    // Help line at the bottom: parts separated by three spaces. With a PlayStation controller the leading "B" / "OK" of a part is drawn as its circle / cross
    // (of the controller that pressed last).
    void hint(uint32_t *px, const std::string &s, uint32_t col = 0x969696u)
    {
        const bool ps = bt_style && bt_style(menu.player ? 1 : 0) == 1; int x = 12; const int y = 286;
        for (size_t p = 0; p < s.size();) {
            size_t e = s.find("   ", p); if (e == std::string::npos) e = s.size();
            std::string t = s.substr(p, e - p); int w = -1;
            if (ps && t.compare(0, 2, "B ") == 0) { w = 1; t.erase(0, 2); } else if (ps && t.compare(0, 3, "OK ") == 0) { w = 0; t.erase(0, 3); }
            if (w >= 0) { menu_ps_button(px, x + 6, y + 5, 6, w, true); x += 15; }
            menu_text(px, x, y, t, col); x += menu_text_width(t) + 15; p = e + 3;
        }
    }
    // ---- BUTTON CONFIG: both players side by side; each controller edits only its own column ----
    std::function<void()> bt_kbd; std::function<int()> bt_pads; std::function<int(int)> bt_style; Options *bt_opt = nullptr; std::function<void()> bt_changed;
    int bt_row[2] = {0, 0};       // cursor of each player: 0..4 actions, 5 = DEFAULT, 6 = KEYBOARD (player 1 only, PC)
    bool key_buttons(MenuKey k)
    {
        if (!bt_opt) return false;
        int p = menu.player ? 1 : 0, rows = (p == 0 && bt_kbd) ? 7 : 6;
        int *pad = p ? bt_opt->pad2 : bt_opt->pad, &r = bt_row[p];
        auto snd = [this](int i) { if (sfx) sfx(i); };
        switch (k) {
        case MenuKey::Up: r = (r + rows - 1) % rows; snd(0); break;
        case MenuKey::Down: r = (r + 1) % rows; snd(0); break;
        case MenuKey::Left: case MenuKey::Right:
            if (r < 5) { pad[r] = (pad[r] + (k == MenuKey::Left ? 5 : 1)) % 6; snd(0); if (bt_changed) bt_changed(); }
            break;
        case MenuKey::Ok:
            if (r < 5) { pad[r] = (pad[r] + 1) % 6; snd(0); }
            else if (r == 5) { static const int def[5] = {3, 5, 2, 0, 1}; for (int i = 0; i < 5; i++) pad[i] = def[i]; snd(1); }
            else if (bt_kbd) { snd(1); bt_kbd(); }
            if (bt_changed) bt_changed();
            break;
        case MenuKey::Back: snd(2); menu.back(); break;
        }
        return true;
    }
    void draw_buttons(uint32_t *px)
    {
        static const char *act[5] = {"HIGH PUNCH", "BLOCK", "LOW PUNCH", "LOW KICK", "HIGH KICK"};
        static const char *pn[6] = {"A", "B", "X", "Y", "L", "R"};
        menu_text_big(px, 24, 8, "BUTTON CONFIG", 1, MENU_TITLE, 1);
        bool have2 = !bt_pads || bt_pads() >= 2;       // an absent controller 2 is shown at half brightness
        auto half = [](uint32_t c) { return (c >> 1) & 0x7f7f7fu; };
        const int CX[2] = {70, 330}, Y0 = 44, PITCH = 26;
        for (int p = 0; p < 2; p++) {
            bool on = p == 0 || have2;
            const uint32_t t = on ? MENU_TEXT : half(MENU_TEXT);
            std::string h = p ? "PLAYER 2" : "PLAYER 1";
            menu_text_big(px, CX[p] - menu_text_width_f(h, 1) / 2, Y0 - 8, h, 1, t, 1);
            const int *pad = p ? bt_opt->pad2 : bt_opt->pad;
            for (int r = 0; r < 6; r++) {
                int y = Y0 + 18 + r * PITCH; bool s = bt_row[p] == r;
                std::string v = r < 5 ? std::string(pn[pad[r] % 6]) : "DEFAULT";
                const bool ps = r < 5 && bt_style && bt_style(p) == 1;     // PlayStation controller: its own symbols; L / R are L1 / R1
                if (ps && pad[r] % 6 >= 4) v += "1";
                int w = menu_text_width_f(v, 1);
                if (s) { menu_fill(px, CX[p] - 52, y - 3, 104, 21, on ? MENU_BAR : 0x38e04010u); }
                if (ps && pad[r] % 6 < 4) menu_ps_button(px, CX[p], y + 7, 10, pad[r] % 6, on);
                else menu_text_big(px, CX[p] - w / 2, y, v, 1, s ? (on ? MENU_SEL : half(MENU_SEL)) : t, 1);
            }
        }
        for (int r = 0; r < 5; r++) {
            int y = Y0 + 18 + r * PITCH; std::string l = act[r];
            menu_text_big(px, 200 - menu_text_width_f(l, 1) / 2, y, l, 1, MENU_TEXT, 1);
        }
        if (bt_kbd) { bool s = bt_row[0] == 6; std::string l = "KEYBOARD"; int y = Y0 + 18 + 6 * PITCH;
            menu_text_big(px, 200 - menu_text_width_f(l, 1) / 2, y, l, 1, s ? MENU_SEL : MENU_TEXT, 1); }
        hint(px, have2 ? "EACH CONTROLLER CHANGES ITS OWN SIDE   B BACK" : "PLAYER 2 NEEDS A SECOND CONTROLLER   B BACK");
    }
    // ---- Color Edit ----
    uint16_t ce_color(int g, int i) const { const auto &q = fc.f[g]; uint16_t c = opt_ ? opt_->cedit[q.id][i] : 0; return c ? (c & 0x7fff) : q.base[i]; }
    static uint32_t rgb555_abgr(uint16_t c) { int r = c >> 10 & 31, g = c >> 5 & 31, b = c & 31; return 0xff000000u | ((b << 3 | b >> 2) << 16) | ((g << 3 | g >> 2) << 8) | (r << 3 | r >> 2); }
    void ce_save() { if (ce_dirty) { ce_dirty = false; if (autosave) autosave(); } }
    bool key_color(MenuKey k)
    {
        if (!fc.have || !opt_) return false;   // no data file: only BACK works
        const auto &q = fc.f[ce_g]; int np = (int)q.list.size();
        auto snd = [this](int i) { if (sfx) sfx(i); };
        if (ce_focus == 0) {
            const int NG = (int)fc.f.size(), NR = (NG + 3) / 4;
            int c = ce_g % 4, r = ce_g / 4;
            switch (k) {
            case MenuKey::Left: case MenuKey::Right: case MenuKey::Up: case MenuKey::Down: {
                if (k == MenuKey::Up || k == MenuKey::Down) {   // vertical: an empty cell of the last row falls back to that row's last fighter
                    r = k == MenuKey::Up ? (r + NR - 1) % NR : (r + 1) % NR;
                    if (r * 4 + c >= NG) c = NG - 1 - r * 4;
                } else
                    for (int tries = 0; tries < 4; tries++) {   // horizontal: skip empty cells
                        c = k == MenuKey::Left ? (c + 3) % 4 : (c + 1) % 4;
                        if (r * 4 + c < NG) break;
                    }
                break; }
            case MenuKey::Ok: ce_focus = 1; ce_p = std::min(ce_p, np - 1); snd(1); return true;
            case MenuKey::Back: ce_save(); snd(2); menu.back(); return true;
            }
            if (r * 4 + c < NG && r * 4 + c != ce_g) { ce_g = r * 4 + c; ce_p = 0; snd(0); }
            return true;
        }
        if (ce_focus == 1) {
            const int COLS = 21;
            switch (k) {
            case MenuKey::Left: ce_p = (ce_p + np - 1) % np; snd(0); break;
            case MenuKey::Right: ce_p = (ce_p + 1) % np; snd(0); break;
            case MenuKey::Up: ce_p = ce_p >= COLS ? ce_p - COLS : std::min(np - 1, ce_p + ((np - 1) / COLS) * COLS); snd(0); break;
            case MenuKey::Down: ce_p = ce_p + COLS < np ? ce_p + COLS : ce_p % COLS; snd(0); break;
            case MenuKey::Ok: ce_focus = 2; ce_ch = 0; snd(1); break;
            case MenuKey::Back: ce_focus = 0; snd(2); break;
            }
            return true;
        }
        // bars: R, G, B, RESET COLOR, RESET ALL
        int idx = q.list[ce_p]; uint16_t &slot = opt_->cedit[q.id][idx];
        uint16_t cur = ce_color(ce_g, idx);
        switch (k) {
        case MenuKey::Up: ce_ch = (ce_ch + 4) % 5; snd(0); break;
        case MenuKey::Down: ce_ch = (ce_ch + 1) % 5; snd(0); break;
        case MenuKey::Left: case MenuKey::Right: {
            if (ce_ch < 3) {
                int sh = ce_ch == 0 ? 10 : ce_ch == 1 ? 5 : 0, v = (cur >> sh) & 31;
                v = Options::clampi(v + (k == MenuKey::Left ? -1 : 1), 0, 31);
                uint16_t n = (uint16_t)((cur & ~(31 << sh)) | (v << sh));
                slot = n == q.base[idx] ? 0 : (uint16_t)(n | 0x8000); ce_dirty = true; snd(0);
            }
            break; }
        case MenuKey::Ok:
            if (ce_ch == 3) { slot = 0; ce_dirty = true; ce_save(); snd(1); }
            else if (ce_ch == 4) { for (int i = 0; i < 256; i++) opt_->cedit[q.id][i] = 0; ce_dirty = true; ce_save(); snd(1); }
            else { ce_save(); ce_focus = 1; snd(1); }   // confirm: autosave
            break;
        case MenuKey::Back: ce_save(); ce_focus = 1; snd(2); break;
        }
        return true;
    }
    void draw_color(uint32_t *px)
    {
        menu_text_big(px, 24, 8, "COLOR EDIT", 1, MENU_TITLE, 1);
        if (!fc.have || !opt_) { menu_text(px, 24, 120, "colors_mk1.bin NOT FOUND", 0xffffffu); hint(px, "B BACK"); return; }
        ce_blink++;
        const auto &q = fc.f[ce_g];
        auto putp = [&](int x, int y, uint32_t c) { if (x >= 0 && x < Menu::W && y >= 0 && y < Menu::H) px[y * Menu::W + x] = c; };
        // character grid: select-screen portraits, 4 + 3 like in the arcade
        for (int g = 0; g < (int)fc.f.size(); g++) {
            int cx = 14 + (g % 4) * 46 + (g / 4) * 23, cy = 66 + (g / 4) * 56;
            bool s = g == ce_g;
            menu_fill(px, cx, cy, 44, 54, s ? 0x70a05000u : 0x50000000u);
            uint32_t bc = s ? (ce_focus == 0 ? 0xff60e0ffu : 0xffc89040u) : 0x60ffffffu;
            menu_fill(px, cx, cy, 44, 1, bc); menu_fill(px, cx, cy + 53, 44, 1, bc); menu_fill(px, cx, cy, 1, 54, bc); menu_fill(px, cx + 43, cy, 1, 54, bc);
            // select-screen portrait (55x70) shrunk to the cell with a box filter
            const auto &f = fc.f[g];
            for (int y = 0; y < 52; y++) for (int x = 0; x < 42; x++) {
                int sx0 = x * FighterColors::F::PW / 42, sx1 = std::max(sx0 + 1, (x + 1) * FighterColors::F::PW / 42);
                int sy0 = y * FighterColors::F::PH / 52, sy1 = std::max(sy0 + 1, (y + 1) * FighterColors::F::PH / 52);
                int r = 0, gg = 0, b = 0, n = 0;
                for (int yy = sy0; yy < sy1; yy++) for (int xx = sx0; xx < sx1; xx++) { uint16_t v = f.port[(size_t)yy * FighterColors::F::PW + xx]; r += (v >> 10) & 31; gg += (v >> 5) & 31; b += v & 31; n++; }
                uint16_t c = (uint16_t)(((r / n) << 10) | ((gg / n) << 5) | (b / n));
                uint32_t col = rgb555_abgr(c);
                if (!s) col = (col & 0xff000000u) | (((col & 255) * 3 / 4) | (((col >> 8) & 255) * 3 / 4) << 8 | (((col >> 16) & 255) * 3 / 4) << 16);   // unselected: slightly dimmed
                putp(cx + 1 + x, cy + 1 + y, col);
            }
        }
        std::string nm = FighterColors::name(ce_g);
        menu_text_big(px, 14 + (184 - menu_text_width_f(nm, 1)) / 2, 208, nm, 1, MENU_TEXT, 1);
        // preview of the selected fighter (1x), recoloured live
        int PX = 244, PY = 36, bw = 144, bh = 158;
        menu_fill(px, PX, PY, bw, bh, 0x50000000u);
        menu_fill(px, PX, PY, bw, 1, 0x60ffffffu); menu_fill(px, PX, PY + bh - 1, bw, 1, 0x60ffffffu); menu_fill(px, PX, PY, 1, bh, 0x60ffffffu); menu_fill(px, PX + bw - 1, PY, 1, bh, 0x60ffffffu);
        int sel_idx = ce_focus >= 1 ? q.list[ce_p] : -1;
        bool flash = ce_focus == 2 && (ce_blink / 12) % 2 == 0;
        // idle animation: frames keep their absolute position so the fighter does not jump around
        int tt = ce_blink % q.total; size_t fi = 0;
        while (fi + 1 < q.anim.size() && tt >= q.anim[fi].dur) { tt -= q.anim[fi].dur; fi++; }
        const auto &fr = q.anim[fi];
        int ox = PX + (bw - q.w) / 2 + (fr.x - q.x), oy = PY + bh - 2 - q.h + (fr.y - q.y);
        for (int y = 0; y < fr.h; y++) for (int x = 0; x < fr.w; x++) {
            uint16_t v = fr.pv[(size_t)y * fr.w + x]; if (!v) continue;
            uint32_t c = rgb555_abgr(ce_color(ce_g, v - 1));
            if (flash && v - 1 == sel_idx) c = 0xffffffffu;
            putp(ox + x, oy + y, c);
        }
        // palette strip
        const int COLS = 21, SW = 9, SH = 9;
        int np = (int)q.list.size(), sx0 = 14, sy0 = 232;
        for (int n = 0; n < np; n++) {
            int x = sx0 + (n % COLS) * (SW + 1), y = sy0 + (n / COLS) * (SH + 1), i = q.list[n];
            menu_fill(px, x, y, SW, SH, 0xff000000u | rgb555_abgr(ce_color(ce_g, i)));
            if (opt_->cedit[q.id][i]) menu_fill(px, x + SW - 3, y, 3, 3, 0xff60e0ffu);   // edited marker
            if (ce_focus >= 1 && n == ce_p) {
                uint32_t bc = 0xffffffffu;
                menu_fill(px, x - 1, y - 1, SW + 2, 1, bc); menu_fill(px, x - 1, y + SH, SW + 2, 1, bc); menu_fill(px, x - 1, y, 1, SH, bc); menu_fill(px, x + SW, y, 1, SH, bc);
            }
        }
        // RGB bars + reset rows (only active while adjusting a color)
        {
            uint16_t c = ce_color(ce_g, q.list[ce_p]);
            static const char *lab[3] = {"R", "G", "B"}; static const int sh[3] = {10, 5, 0}; static const uint32_t col[3] = {0x3030ffu, 0x30c030u, 0xff5030u};
            bool act = ce_focus == 2;
            int bx = 240;
            for (int k = 0; k < 5; k++) {
                int y = 196 + k * 15; bool s = act && ce_ch == k;
                if (k < 3) {
                    int v = (c >> sh[k]) & 31;
                    menu_text_big(px, bx, y, lab[k], 1, s ? MENU_SEL : MENU_TEXT);
                    menu_fill(px, bx + 12, y + 1, 96, 8, 0x80000000u);
                    menu_fill(px, bx + 12, y + 1, v * 96 / 31, 8, 0xff000000u | col[k]);
                    if (s) { menu_fill(px, bx + 12 + v * 96 / 31 - 1, y - 1, 3, 12, 0xffffffffu); }
                    char b[8]; snprintf(b, sizeof b, "%2d", v); menu_text(px, bx + 114, y, b, s ? 0xffffffu : 0xb4b4b4u);
                } else {
                    menu_text_big(px, bx, y, k == 3 ? "RESET COLOR" : "RESET ALL", 1, s ? MENU_SEL : MENU_TEXT);
                }
            }
            if (act) menu_fill(px, bx + 132, 196, 12, 40, 0xff000000u | rgb555_abgr(c));
        }
        const char *help = ce_focus == 0 ? "ARROWS FIGHTER   OK EDIT   B BACK" : ce_focus == 1 ? "ARROWS COLOR   OK ADJUST   B BACK" : "UP/DOWN ROW   LEFT/RIGHT CHANGE   B DONE";
        hint(px, help);
    }

    static constexpr int CL_ROWS = 16;
    struct CLine { int kind; const CmdMove *m; const char *head; };   // kind 0 header, 1 name, 2 input
    static std::vector<CLine> cmd_lines(int f)
    {
        std::vector<CLine> v; const CmdFighter &c = CMD_FIGHTERS[f];
        v.push_back({0, nullptr, "SPECIAL MOVES"});
        for (int i = 0; i < c.nspecial; i++) { v.push_back({1, &c.special[i], nullptr}); v.push_back({2, &c.special[i], nullptr}); }
        v.push_back({0, nullptr, "FINISHERS"});
        for (int i = 0; i < c.nfinish; i++) { v.push_back({1, &c.finish[i], nullptr}); v.push_back({2, &c.finish[i], nullptr}); }
        return v;
    }
    void draw_commands(uint32_t *px)
    {
        menu_text_big(px, 24, 8, "COMMAND LIST", 1, MENU_TITLE, 1);
        std::string nm = std::string("<  ") + CMD_FIGHTERS[cl_f].name + "  >";
        menu_text_big(px, (Menu::W - menu_text_width_f(nm, 1)) / 2, 30, nm, 1, MENU_TEXT, 1);
        auto L = cmd_lines(cl_f);
        int y = 66;
        for (int i = cl_scroll; i < (int)L.size() && i < cl_scroll + CL_ROWS; i++, y += 13) {
            const CLine &l = L[i];
            if (l.kind == 0) { menu_fill(px, 12, y - 1, 376, 12, MENU_BAR); menu_text_big(px, 16, y, l.head, 1, MENU_SEL); }
            else if (l.kind == 1) {
                menu_text(px, 16, y, l.m->name, 0xffffffu);
                std::string d = l.m->dist; if (!d.empty()) menu_draw_note(px, 384, y, d, 0x78b4ffu);
            } else menu_draw_input(px, 30, y, l.m->input);
        }
        if (cl_scroll > 0) menu_text(px, 190, 56, "^", 0xffffffu);
        hint(px, "< > FIGHTER   UP/DOWN SCROLL   B BACK");
    }
};
