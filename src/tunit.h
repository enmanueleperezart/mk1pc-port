// Midway T-Unit board (MK1, rev 5.0): memory map, DMA blitter registers, video timing, protection, sound board.
// Memory map and register semantics follow MAME's midtunit driver (BSD-3-Clause).
#pragma once
#include "wadpcm.h"
#include <stdio.h>
#include <stdint.h>
#include <string>
#include <vector>
#include "tms34010.h"
#include "blitter.h"
#include "gfxstore.h"
#include <memory>
#include <set>

class TUnit {
public:
    uint16_t *ram_data() { return ram.data(); }   // debug/cheat access (16-bit words, base = CPU bit address 0x01000000)
    size_t ram_size() const { return ram.size(); }
    const uint8_t *prog_data() const { return prog.data(); } size_t prog_size() const { return prog.size(); }
    uint16_t *pal_data() { return palette.data(); }
    WilliamsAdpcm adpcm;                  // sound board: 6809 + YM2151 + OKI6295 + DAC
    std::vector<int16_t> &pcm() { return adpcm.pcm(); }      // audio made so far (mono, at the rate given to set_audio_rate)
    void set_audio_rate(double hz) { adpcm.set_output_rate(hz); }
    const uint16_t *pal_game_data() const { return pal_game.data(); }   // last value the GAME wrote per entry (Color Edit overrides `palette`, not this)   // debug access (32768 x555 entries)
    TUnit();
    bool load_roms(const std::string &dir, std::string &err);
    void reset();
    void run_frame();                 // one video frame (289 scanlines)
    // inputs (active low words)
    uint16_t in0 = 0xffff, in1 = 0xffff, in2 = 0xffff, dsw = 0xfc7d;
    // video
    static const int W = 400, H = 254;
    int shadow_alpha = 100;              // % opacity of cast shadows (100 = original, drawn opaque)
    void render_rgba(uint32_t *out);     // 400x254, 0xAABBGGRR, shadows blended
    void render(uint16_t *rgb555_out);   // 400x254, palette applied
    void render_indices(uint16_t *out);  // 15-bit palette indices
    // diagnostics
    tms34010_device cpu;
    // Sound-command tap: every byte the game writes to the DCS latch (bit 8 = run line) is also passed here (used by tools that log the game's sound commands).
    void ui_music(int id);               // menu music: the game's title theme (id != 0) or silence (0)
    void ui_sfx(int id);                 // menu sounds from the character select: 0 cursor move, 1 accept, 2 back
    void ui_sound_test(int id);          // SOUND TEST: stop whatever plays, then send sound command id (1..255); id 0 = silence
    void ui_tick();                      // advance the sound CPU by one display frame while the emulation is paused (menus)
    void (*snd_hook)(void *ctx, uint16_t v) = nullptr; void *snd_ctx = nullptr;
    bool audio_on = false;          // set by load_roms when mks-u3 / mks-u12 / mks-u13 are found
    uint32_t dma_count = 0, frame = 0;
    // Transition-garbage hider: between a global palette wipe (screen change begins) and the next bulk palette load
    // (new screen ready) the arcade shows stale VRAM with wrong palettes. While `junk_active`, output is black.
    bool cmos_trace = false;
    // Computer difficulty (1..5), stored in the CMOS like the arcade's Test Menu does (value + its checksum byte). Applies from the next game started.
    int get_difficulty() const;
    void set_difficulty(int level);
    bool hide_junk = true;
    bool hide_timer = false;             // PRACTICE: the round-timer digits are not drawn (the front menu draws an infinity sign instead)
    uint32_t dma_cnt = 0;
    uint32_t junk_color = 0xff000000u;   // colour shown while hiding (black; white for specific cases)
    bool junk_active = false;
    std::vector<uint16_t> shown_pal, game_pal, hold_pal;
    uint32_t prev_pal_ch = 0, pal_ch = 0; int pal_d = 0; uint64_t pal_bl[2] = {0, 0}; int junk_timer = 0, junk_quiet = 0; bool junk_armed = false; int junk_hold = 0, junk_wait = 0; long last_lum = 0; uint32_t last_fbh = 0, cur_fbh = 0;
    int disp_row0 = 0;                   // first VRAM row (mod 512) of the page being displayed this frame
    int tear_acc = 0, tear_last = 0;     // pixels drawn into the displayed page during a frame / in the last finished frame
    uint32_t last_pc_bad = 0;
    int fighter_block = 2;         // the palette block drawn when fighter_only is set
    bool no_texts = false;        // do not draw the texts ("ROUND 1"): pictures for SELECT STAGE
    bool fighter_only = false;     // draw only palette block 2 (player 1) and page-clear fills: a fighter on an empty background, with nothing in front of it (tools/fighterpals)
    std::set<int> only_pals;   // debug/export: if not empty, draw only DMAs using these palette blocks (pal>>8)
    bool trace_dma = false;
    uint16_t dmareg[18] = {};
    GfxStore *gfx_store() { return gfx_.get(); }
    bool load_cmos(const std::string &path);
    bool save_cmos(const std::string &path) const;
    const std::vector<uint16_t> &cmos_words() const { return cmos; }
    // The palettes that a fighter (arcade id 0..6) has in the program ROM, as words 1..63 (index 0 is not a colour); null if the ROM is not the expected one.
    // Time limit of the rounds: 99 (original), 60, 30 or 0 = the clock does not run. It changes, in memory, the instructions of the clock's own loop: the time is kept
    // in registers of a process whose place in RAM is different in every fight.
    void set_clock(int limit);
    int clock_limit = 99;
    // The credit line of the game ("FREE  PLAY"): style 0 = original, 1 = blank, 2 = "PRESS START" (written in the same 12-byte slot, in memory only)
    void set_credit_text(int style);
    int credit_style = 0;
    enum { PAL_NORMAL, PAL_MIRROR, PAL_LIT };
    const uint16_t *rom_pal(int which, int id) const;
    uint16_t read16(uint32_t bitaddr);
    void write16(uint32_t bitaddr, uint16_t v);
private:
    std::vector<uint8_t> prog;      // 1 MB, mapped at bit address 0xff800000 (and mirror 0x1f800000)
    std::unique_ptr<GfxStore> gfx_;   // 12 MB, ROM_LOAD32_BYTE layout
    std::vector<uint8_t> scratch;     // sprite span buffer
    std::vector<uint8_t> sfb;       // per-pixel shadow flag of the last scanned-out frame
    uint32_t sr_row = ~0u;           // shift register kept lazily: the row it was loaded from (no 2 KB copies per transfer)
    std::vector<uint16_t> vram;     // 0x80000 entries: low byte pixel, high byte palette
    std::vector<uint16_t> ram;      // 0x1000000..0x13fffff (bits) = 512 KB
    std::vector<uint16_t> cmos;     // 16 KB
    std::vector<uint16_t> palette;  // 32768 entries
    std::vector<uint16_t> pal_game; // same, as last written by the game itself
    uint16_t control = 0;
    uint32_t gfxbank[2] = {0, 0x400000};
    uint8_t videobank = 0;
    int mk_prot_idx = 0, fake_snd = 0; bool mk1_held = true, mk1_started = false; double mk1_cyc = 0; void mk1_cmd(uint16_t v);
    long long dma_end_cycle = -1;
    int cycle_frac = 0;
    void dma_write(int offset, uint16_t data);
    void dma_start();
    static uint16_t rd(void *c, uint32_t a) { return ((TUnit *)c)->read16(a); }
    static void wr(void *c, uint32_t a, uint16_t v) { ((TUnit *)c)->write16(a, v); }
    static void to_sr(void *c, uint32_t a, uint16_t *sr);
    static void from_sr(void *c, uint32_t a, uint16_t *sr);
    uint16_t vram_r(uint32_t off);
    void vram_w(uint32_t off, uint16_t data);
    void scanline_out(int vcount);
    std::vector<uint16_t> fb;       // 400 x 254 palette indices of the last frame
    void run_cycles(int n);
};
