#include "tunit.h"
#include "romset.h"
#include "options.h"
#include <stdio.h>
#include <string.h>
#include <algorithm>
#define ENVON(n) ([]{ static const bool v_ = getenv(n) != nullptr; return v_; }())   // environment debug switches: looked up once per call site (not every frame / DMA)

TUnit::TUnit() : vram(0x80000, 0), ram(0x40000, 0), cmos(0x2000, 0), palette(0x8000, 0), pal_game(0x8000, 0), fb(W * H, 0), sfb(W * H, 0), scratch(0x100000 + 64, 0)
{
    tms_bus b; b.read16 = rd; b.write16 = wr; b.ioreg_write = nullptr; b.ctx = this;
    cpu.set_bus(b);
    cpu.to_shiftreg = to_sr; cpu.from_shiftreg = from_sr;
}

static bool slurp(const std::string &path, std::vector<uint8_t> &out)
{
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    out.resize(n);
    size_t r = fread(out.data(), 1, n, f); fclose(f);
    return r == (size_t)n;
}

bool TUnit::load_roms(const std::string &dir, std::string &err)
{
    std::vector<uint8_t> a, b;
    prog.assign(0x100000, 0);
    if (!slurp(rom_find(dir, "mkt-uj12.bin"), a) || !slurp(rom_find(dir, "mkt-ug12.bin"), b)) { err = rom_report(dir); return false; }
    if (a.size() != 0x80000 || b.size() != 0x80000) { err = rom_report(dir); return false; }
    for (size_t i = 0; i < 0x80000; i++) { prog[2 * i] = a[i]; prog[2 * i + 1] = b[i]; }   // uj12 = even, ug12 = odd
    // The Pit Bottom (stage 9) has no name of its own on the "BATTLE" screen, because the arcade never shows it there: the pointer of the table is sent to a text of ours,
    // written in the unused end of the program (in memory only).
    if (memcmp(&prog[0xb98b5], "WARRIOR SHRINE", 15) == 0 && prog[0xb9896] == 0xa8 && prog[0xf8000] == 0xff) {
        memcpy(&prog[0xf8000], "THE PIT BOTTOM", 15);
        const uint32_t p = 0xff800000u + 0xf8000u * 8; for (int i = 0; i < 4; i++) prog[0xb9896 + i] = (uint8_t)(p >> (8 * i));
    }
    // prog holds little-endian 16-bit words (even byte = uj12, odd = ug12): the CPU core reads it directly as words (no second copy)
    cpu.rom16 = reinterpret_cast<const uint16_t *>(prog.data()); cpu.rom_words = (uint32_t)(prog.size() / 2);
    { std::string e2; audio_on = adpcm.load(dir, e2); }   // Williams ADPCM board: mks-u3 / mks-u12 / mks-u13 (6809 + YM2151 + OKI6295 + DAC); silent if missing
    auto ram = std::make_unique<RamGfx>();
    ram->data.assign(0xc00000, 0);
    std::vector<uint8_t> &gfxrom = ram->data;
    // ROM_LOAD32_BYTE: the 512K chips sit in three consecutive 2 MB blocks from 0x400000: ug = +0, uj = +1, ug (next) = +2, uj (next) = +3
    static const char *names[3][4] = {
        {"mkt-ug14.bin", "mkt-uj14.bin", "mkt-ug19.bin", "mkt-uj19.bin"},
        {"mkt-ug16.bin", "mkt-uj16.bin", "mkt-ug20.bin", "mkt-uj20.bin"},
        {"mkt-ug17.bin", "mkt-uj17.bin", "mkt-ug22.bin", "mkt-uj22.bin"},
    };
    const size_t fsz = 0x80000;
    for (int g = 0; g < 3; g++)
        for (int k = 0; k < 4; k++) {
            std::vector<uint8_t> d;
            if (!slurp(rom_find(dir, names[g][k]), d) || d.size() != fsz) { err = rom_report(dir); return false; }
            for (size_t i = 0; i < fsz; i++) gfxrom[(size_t)0x400000 + (size_t)g * 0x200000 + i * 4 + k] = d[i];
        }
    gfx_ = std::move(ram);
    return true;
}

void TUnit::reset()
{
    std::fill(vram.begin(), vram.end(), 0);
    std::fill(ram.begin(), ram.end(), 0);
    std::fill(palette.begin(), palette.end(), 0); std::fill(pal_game.begin(), pal_game.end(), 0);
    junk_active = junk_armed = false; junk_hold = junk_wait = junk_quiet = 0; last_lum = 0; prev_pal_ch = pal_ch = 0; pal_d = 0; pal_bl[0] = pal_bl[1] = 0;
    memset(dmareg, 0, sizeof(dmareg));
    control = 0; gfxbank[0] = 0; videobank = 0; mk_prot_idx = 0; fake_snd = 0; dma_end_cycle = -1; cycle_frac = 0; frame = 0; dma_count = 0;
    cpu.reset(); sr_row = ~0u;
    if (audio_on) {
        // The sound board needs about a second to start before it listens. Done here, and what it plays meanwhile (silence) thrown away: when it was left for the
        // first sound of a menu, that second of silence stayed in the queue and every sound after it came late.
        adpcm.reset_line(false); mk1_held = true;
        const size_t have = pcm().size();
        mk1_cmd(0xfe00); mk1_cmd(0xffff); for (int i = 0; i < 60; i++) ui_tick();
        mk1_cmd(0xff00); mk1_cmd(0xff00);                                      // silence: a board that gets no command plays its power-up "pong" about 1.5 s later
        pcm().resize(std::min(have, pcm().size())); mk1_started = true;
    }
}

// ---------------- VRAM ----------------
uint16_t TUnit::vram_r(uint32_t offset)
{
    offset *= 2;
    if (videobank) return (vram[offset] & 0x00ff) | ((vram[offset + 1] & 0x7fff) << 8);
    return ((vram[offset] & 0x7fff) >> 8) | (vram[offset + 1] & 0x7f00);
}
void TUnit::vram_w(uint32_t offset, uint16_t data)
{
    offset *= 2;
    if (videobank) {
        vram[offset]     = (data & 0xff) | ((dmareg[8] & 0xff) << 8);
        vram[offset + 1] = ((data >> 8) & 0xff) | (dmareg[8] & 0xff00);
    } else {
        vram[offset]     = (vram[offset] & 0xff) | ((data & 0xff) << 8);
        vram[offset + 1] = (vram[offset + 1] & 0xff) | (data & 0xff00);
    }
}
#ifdef SRCHECK
long sr_bad = 0, sr_n = 0;
#endif
void TUnit::to_sr(void *c, uint32_t a, uint16_t *sr)
{
    TUnit *t = (TUnit *)c;
    t->sr_row = a >> 3;
    sr[0] = t->vram[a >> 3];
#ifdef SRCHECK
    memcpy(sr, &t->vram[a >> 3], 2 * 512 * sizeof(uint16_t));
#endif
}
void TUnit::from_sr(void *c, uint32_t a, uint16_t *sr)
{
    TUnit *t = (TUnit *)c;
    uint32_t d = a >> 3;
    if (t->sr_row == ~0u) { memcpy(&t->vram[d], sr, 2 * 512 * sizeof(uint16_t)); return; }
#ifdef SRCHECK
    sr_n++; if (memcmp(&t->vram[t->sr_row], sr, 2 * 512 * sizeof(uint16_t))) sr_bad++;
    memcpy(&t->vram[d], sr, 2 * 512 * sizeof(uint16_t));
#else
    if (d != t->sr_row) memmove(&t->vram[d], &t->vram[t->sr_row], 2 * 512 * sizeof(uint16_t));
#endif
}

// ---------------- bus ----------------
uint16_t TUnit::read16(uint32_t a)
{
    a &= ~15u;
    if (a < 0x00400000) return vram_r(a >> 4);
    if (a >= 0xff800000) return prog[(a - 0xff800000) >> 3] | (prog[((a - 0xff800000) >> 3) + 1] << 8);
    if (a >= 0xc0000000 && a < 0xc0000200) return cpu.io_register_r((a - 0xc0000000) >> 4);
    if (a >= 0x01000000 && a < 0x01400000) return ram[(a - 0x01000000) >> 4];
    if (a >= 0x01400000 && a < 0x01420000) { if (cmos_trace && (((a - 0x01400000) >> 4) >= 0xC00 || getenv("CMOSALL"))) fprintf(stderr, "CR %u %05x pc=%08x\n", frame, (unsigned)((a - 0x01400000) >> 3), cpu.ppc()); return cmos[(a - 0x01400000) >> 4]; }
    {   // MK1 protection chip and sound board
        static const uint8_t mkp[] = {0x13,0x27,0x0f,0x1f,0x3e,0x3d,0x3b,0x37,0x2e,0x1c,0x38,0x31,0x22,0x05,0x0a,0x15,0x2b,0x16,0x2d,0x1a,0x34,0x28,0x10,0x21,0x03,0x06,0x0c,0x19,0x32,0x24,0x09,
                                      0x13,0x27,0x0f,0x1f,0x3e,0x3d,0x3b,0x37,0x2e,0x1c,0x38,0x31,0x22,0x05,0x0a,0x15,0x2b,0x16,0x2d,0x1a,0x34,0x28,0x10,0x21,0x03,0xff};
        if (a >= 0x01b00000 && a < 0x01b70000) { int r = mkp[mk_prot_idx++] << 9; if (mkp[mk_prot_idx] == 0xff) mk_prot_idx = 0; return (uint16_t)r; }
        if (a >= 0x01d00000 && a < 0x01d00020) { if (fake_snd > 0) { fake_snd--; return 0; } return 0xffff; }
        if (a >= 0x01d01020 && a < 0x01d01040) return adpcm.last_talkback;   // sound board status: "busy" for a moment after each command
    }
    if (a >= 0x01600000 && a < 0x01600010) return in0;
    if (a >= 0x01600010 && a < 0x01600020) return in1;
    if (a >= 0x01600020 && a < 0x01600030) return in2;
    if (a >= 0x01600030 && a < 0x01600040) return dsw;
    if (a >= 0x01800000 && a < 0x01880000) return palette[(a - 0x01800000) >> 4];
    if (a >= 0x01a80000 && a < 0x01a80100) { int o = (a - 0x01a80000) >> 4; if (cpu.pc_log && getenv("DMAR")) fprintf(stderr, "DMAR reg=%d v=%04x pc=%08x\n", o, dmareg[o == 0 ? 1 : o], cpu.ppc()); return dmareg[o == 0 ? 1 : o]; }
    if (a >= 0x02000000 && a < 0x08000000) {
        uint32_t off = (a - 0x02000000) >> 4;
        uint32_t base = gfxbank[(off >> 21) & 1];
        off = (off & 0x1fffff) * 2;
        uint8_t b[2];
        gfx_->read(base + off, b, 2);
        return b[0] | (b[1] << 8);
    }
    if (a >= 0x1f800000 && a < 0x20000000) return prog[(a - 0x1f800000) >> 3] | (prog[((a - 0x1f800000) >> 3) + 1] << 8);
    return 0xffff;
}

void TUnit::write16(uint32_t a, uint16_t v)
{
    a &= ~15u;
    if (a < 0x00400000) { vram_w(a >> 4, v); return; }
    if (a >= 0xc0000000 && a < 0xc0000200) { if (cpu.pc_log && getenv("IOW")) fprintf(stderr, "IOW reg=%x v=%04x pc=%08x\n", (a - 0xc0000000) >> 4, v, cpu.ppc()); cpu.io_register_w((a - 0xc0000000) >> 4, v); return; }
    if (a >= 0x01000000 && a < 0x01400000) { if (cpu.pc_log && getenv("RAMW")) fprintf(stderr, "W %05x %04x pc=%08x\n", (a - 0x01000000) >> 4, v, cpu.ppc()); ram[(a - 0x01000000) >> 4] = v; return; }
    if (a >= 0x01400000 && a < 0x01420000) { cmos[(a - 0x01400000) >> 4] = v; return; }
    if (a >= 0x01800000 && a < 0x01880000) { uint32_t pi = (a - 0x01800000) >> 4; if (palette[pi] != v) { pal_ch++; { uint16_t o = palette[pi]; pal_d += (v >> 10 & 31) + (v >> 5 & 31) + (v & 31) - (o >> 10 & 31) - (o >> 5 & 31) - (o & 31); } pal_bl[(pi >> 14) & 1] |= 1ull << ((pi >> 8) & 63); } palette[pi] = v; pal_game[pi] = v; return; }
    if (a >= 0x01a80000 && a < 0x01a80100) { dma_write((a - 0x01a80000) >> 4, v); return; }
    {
        static const uint8_t mkv[] = {0x13,0x27,0x0f,0x1f,0x3e,0x3d,0x3b,0x37,0x2e,0x1c,0x38,0x31,0x22,0x05,0x0a,0x15,0x2b,0x16,0x2d,0x1a,0x34,0x28,0x10,0x21,0x03,0x06,0x0c,0x19,0x32,0x24,0x09,
                                      0x13,0x27,0x0f,0x1f,0x3e,0x3d,0x3b,0x37,0x2e,0x1c,0x38,0x31,0x22,0x05,0x0a,0x15,0x2b,0x16,0x2d,0x1a,0x34,0x28,0x10,0x21,0x03,0xff};
        if (a >= 0x01b00000 && a < 0x01b70000) { int fv = (v >> 9) & 0x3f, i = 0; for (; mkv[i] != 0xff; i++) if (mkv[i] == fv) break; mk_prot_idx = mkv[i] == 0xff ? 0 : i; return; }
        if (a >= 0x01d01020 && a < 0x01d01040) {
            fake_snd = 128; if (snd_hook) snd_hook(snd_ctx, v);
            mk1_cmd(v);     // bit 8 low: sound CPU held in reset
            mk1_started = true;
            return;
        }
    }
    if ((a >= 0x01b00000 && a < 0x01b00020) || (a >= 0x01f00000 && a < 0x01f00020)) {
        control = v;
        gfxbank[0] = (control & 0x0080) ? 0x800000 : 0x000000;
        videobank = (control >> 5) & 1;
        return;
    }
    // watchdog, cmos enable: ignored
}

// ---------------- DMA ----------------
void TUnit::dma_write(int offset, uint16_t data)
{
    static const uint8_t register_map[2][16] = {
        { 0,1,2,3,4,5,6,7,8,9,10,11,16,17,14,15 },
        { 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15 } };
    int regbank = (dmareg[15] >> 5) & 1;
    int regnum = register_map[regbank][offset & 15];
    dmareg[regnum] = data;
    if (regnum == 1 && ENVON("DMAW") && frame >= 6853 && frame <= 6858) fprintf(stderr, "DMAW f=%u cmd=%04x x=%d y=%d w=%d h=%d off=%x\n", frame, data, dmareg[4], dmareg[5], dmareg[6], dmareg[7], dmareg[2] | (dmareg[3] << 16));
    if (regnum != 1) return;
    cpu.set_irq(0, 0);                 // clear INT1
    if (!(data & 0x8000)) return;
    dma_start();
}

void TUnit::dma_start()
{
    dma_cnt++;
    if (cpu.pc_log) cpu.pc_log->push_back(0xD0000000u);
    if (ENVON("DMATR")) fprintf(stderr, "DMA f=%u cmd=%04x x=%d y=%d w=%d h=%d off=%x pal=%04x\n", frame, dmareg[1], dmareg[4]&0x3ff, dmareg[5]&0x1ff, dmareg[6]&0x3ff, dmareg[7]&0x3ff, dmareg[2]|(dmareg[3]<<16), dmareg[8]&0x7f00);
    int command = dmareg[1];
    int bpp = (command >> 12) & 7;
    DmaState s;
    s.xpos = dmareg[4] & 0x3ff;
    s.ypos = dmareg[5] & 0x1ff;
    s.width = dmareg[6] & 0x3ff;
    s.height = dmareg[7] & 0x3ff;
    s.palette = dmareg[8] & 0x7f00;
    s.color = dmareg[9] & 0xff;
    s.yflip = (command & 0x20) >> 5;
    s.preskip = (command >> 8) & 3;
    s.postskip = (command >> 10) & 3;
    s.xstep = dmareg[10] ? dmareg[10] : 0x100;
    s.ystep = dmareg[11] ? dmareg[11] : 0x100;
    s.topclip = dmareg[12] & 0x1ff;
    s.botclip = dmareg[13] & 0x1ff;
    s.leftclip = dmareg[16] & 0x3ff;
    s.rightclip = dmareg[17] & 0x3ff;
    uint32_t off = dmareg[2] | ((uint32_t)dmareg[3] << 16);
    if ((command & 0x0f) == 0x0c) off = 0;
    if (off >= 0xf8000000u) off -= 0xf8000000u;
    int pixels = 0;
    if (off < 0x10000000u && (off >> 3) < gfx_->size()) {
        s.offset = off;
        // fetch the source bytes this sprite can touch into a contiguous buffer
        {
            int bpe = bpp ? bpp : 8;
            uint32_t rows = (dmareg[10] == 0 && dmareg[11] == 0) ? (uint32_t)s.height : (((uint32_t)s.height * (uint32_t)s.ystep) >> 8) + 2;
            uint64_t bits = (uint64_t)rows * ((uint64_t)s.width * bpe + 8) + 32;
            uint32_t start = off >> 3;
            uint64_t len = bits / 8 + 8;
            if (len > scratch.size() - 64) len = scratch.size() - 64;
            gfx_->read(start, scratch.data(), (uint32_t)len);
            memset(scratch.data() + len, 0, 64);
            s.gfxrom = scratch.data() - start;
        }
        if (command & 0x40) { s.startskip = dmareg[0] & 0xff; s.endskip = dmareg[0] >> 8; }
        else                { s.startskip = 0; s.endskip = dmareg[0]; }
        int zero = (command & 4) ? PIXEL_COLOR : ((command & 1) ? PIXEL_COPY : PIXEL_SKIP);
        int nonz = (command & 8) ? PIXEL_COLOR : ((command & 2) ? PIXEL_COPY : PIXEL_SKIP);
        // the two round-timer digits: 14x17 sprites of palette block 1 at the top centre (x 237 / 251 in VRAM = 189 / 203 on screen)
        if (hide_timer && s.width == 14 && s.height == 17 && (s.palette >> 8) == 1 && (s.ypos & 0xff) >= 4 && (s.ypos & 0xff) <= 14 && s.xpos >= 225 && s.xpos <= 270) goto done_dma;
        if (!only_pals.empty() && !only_pals.count(s.palette >> 8)) goto done_dma;
        if (no_texts && s.offset >= 0x04608634u && s.offset < 0x04619b00u) goto done_dma;      // the letters of the two big fonts (see romfont.cpp)
        if (fighter_only && (int)(s.palette >> 8) != fighter_block && !(zero == PIXEL_COLOR && nonz == PIXEL_COLOR)) goto done_dma;
        s.shadow = shadow_alpha < 100 && (command & 0xf) == 8 && s.palette == 0 && s.color == 0x0f;
        bool scale = !(s.xstep == 0x100 && s.ystep == 0x100);
        dma_draw(s, vram.data(), bpp, (command & 0x10) != 0, (command & 0x80) != 0, scale, zero, nonz);
        {   // pixels this DMA put into the page that is on screen right now ("drawing on the visible page" = transition garbage)
            int y0 = (s.ypos - disp_row0) & 0x1ff, h = s.height;
            if (y0 < H + 0) { int vis = (y0 + h > H) ? H - y0 : h; if (vis > 0) tear_acc += vis * (s.width < 400 ? s.width : 400); }
            else if (y0 + h > 512) tear_acc += (y0 + h - 512) * (s.width < 400 ? s.width : 400);
        }
        if (!scale) pixels = s.width * s.height;
        else pixels = ((s.width << 8) / s.xstep) * ((s.height << 8) / s.ystep);
        if (trace_dma)
            fprintf(stderr, "DMA cmd=%04X off=%08X pos=(%d,%d) wh=(%d,%d) pal=%04X col=%02X bpp=%d\n", command, off, s.xpos, s.ypos, s.width, s.height, s.palette, s.color, bpp);
    }
    done_dma:
    dma_count++;
    // completion: 41 ns per pixel at 6.25 MHz (160 ns / cycle)
    dma_end_cycle = cpu.now_cycles() + (long long)pixels * 41 / 160 + 1;
    cpu.yield();   // let run_cycles() re-slice so completion is seen at the right cycle
}

// ---------------- timing / video ----------------
void TUnit::mk1_cmd(uint16_t v)
{
    if (!audio_on) return;
    if (!(v & 0x100)) { adpcm.reset_line(false); mk1_held = true; }
    else if (mk1_held) { adpcm.reset_line(true); mk1_held = false; }
    adpcm.command(v & 0xff);
}

void TUnit::ui_music(int id)
{
    // menu / title music: the game's own "title theme" command pair (00, 13); id 0 = silence
    if (!audio_on) return;
    mk1_cmd(0xff00); mk1_cmd(0xff00 | (id ? 0x13 : 0));
}
void TUnit::ui_sfx(int id)
{
    // captured from the character select screen: cursor move = 0xa3, fighter chosen = 0xa5; back / exit / not available = fighter chosen by player 2 (0xa6)
    if (!audio_on) return;
    mk1_cmd(0xff00 | (id == 1 ? 0xa5 : id == 2 ? 0xa6 : 0xa3));
}
void TUnit::ui_sound_test(int id)
{
    if (!audio_on) return;
    mk1_cmd(0xff00); mk1_cmd(0xff00 | (id & 0xff));
}
void TUnit::ui_tick()
{
    if (!audio_on) return;
    for (int i = 0; i < 289; i++) { mk1_cyc += 2000000.0 / 54.706 / 289; int k = (int)mk1_cyc; mk1_cyc -= k; adpcm.advance(k); }
    adpcm.flush();
}

void TUnit::run_cycles(int n)
{
    // run in small slices so that DMA completion lands at the right time
    while (n > 0) {
        int slice = n;
        if (dma_end_cycle >= 0) {
            long long left = dma_end_cycle - cpu.total_cycles();
            if (left <= 0) {
                dmareg[1] &= ~0x8000;
                if (cpu.pc_log) cpu.pc_log->push_back(0xC2000000u);
                cpu.set_irq(0, 1);
                dma_end_cycle = -1;
                continue;
            }
            if (left < slice) slice = (int)left;
        }
        long long before = cpu.total_cycles();
        cpu.run(slice);
        long long used = cpu.total_cycles() - before;   // may be shorter (DMA yield) or slightly longer than requested
        n -= (int)(used > 0 ? used : 1);
    }
}

void TUnit::scanline_out(int vcount)
{
    int veblnk = cpu.ioreg(REG_VEBLNK), vsblnk = cpu.ioreg(REG_VSBLNK);
    if (vcount < veblnk || vcount >= vsblnk) return;
    uint16_t dpyadr = cpu.ioreg(REG_DPYADR);
    if (!(cpu.ioreg(REG_DPYCTL) & 0x0400)) dpyadr ^= 0xfffc;
    uint32_t rowaddr = dpyadr >> 4;
    uint32_t coladdr = ((dpyadr & 0x007c) << 4) | (cpu.ioreg(REG_DPYTAP) & 0x3fff);
    const uint16_t *src = &vram[(rowaddr << 9) & 0x3fe00];
    int y = vcount - 20;
    if (y < 0 || y >= H) return;
    if (y == 0) disp_row0 = rowaddr & 0x1ff;
    int heblnk = cpu.ioreg(REG_HEBLNK) * 2, hsblnk = cpu.ioreg(REG_HSBLNK) * 2;
    coladdr <<= 1;
    int n = hsblnk - heblnk; if (n > W) n = W;
    uint16_t *fo = &fb[y * W]; auto *so = &sfb[y * W];
    uint32_t c0 = coladdr;
    for (int px = 0; px < n; px++) { uint16_t raw = src[(c0 + px) & 0x1ff]; fo[px] = raw & 0x7fff; so[px] = raw >> 15; }
}

void TUnit::run_frame()
{
    shown_pal = palette; game_pal = pal_game;       // colours of the picture that is on screen now (with Color Edit), and as the game wrote them
    const int VTOTAL = 289;
    const int cycles_per_frame = 114243;
    for (int line = 0; line < VTOTAL; line++) {
        cpu.set_vcount(line);
        if ((cpu.ioreg(REG_DPYCTL) & 0x8000) && line == cpu.ioreg(REG_DPYINT)) cpu.raise_internal(TMS34010_DI);
        // DPYADR update at start of vblank / increment in visible area (as MAME's scanline_callback)
        int vsblnk = cpu.ioreg(REG_VSBLNK), veblnk = cpu.ioreg(REG_VEBLNK);
        if (line == vsblnk) cpu.load_dpyadr();
        scanline_out(line);
        if (line >= veblnk && line < vsblnk) cpu.step_dpyadr();
        cycle_frac += cycles_per_frame;
        int n = cycle_frac / VTOTAL; cycle_frac -= n * VTOTAL;
        run_cycles(n);
        if (audio_on) { mk1_cyc += 2000000.0 / 54.706 / VTOTAL; int k = (int)mk1_cyc; mk1_cyc -= k; adpcm.advance(k); }
    }
    if (audio_on) adpcm.flush();
    tear_last = tear_acc; tear_acc = 0;
    {   // screen-change detection (see junk_active)
        auto pop64 = [](unsigned long long v) { int c = 0; while (v) { v &= v - 1; c++; } return c; };
        int nb = pop64(pal_bl[0]) + pop64(pal_bl[1]);
        { uint32_t h = 2166136261u; for (int k = 0; k < W * H; k += 5) { h ^= fb[k]; h *= 16777619u; } cur_fbh = h; }
        dma_cnt = 0;
        if (junk_hold > 0) junk_hold--;
        if (junk_wait > 0) junk_wait = (cur_fbh != last_fbh) ? 0 : junk_wait - 1;   // keep hiding until the picture itself changes (max 3 frames)
        // One fighter down and the other standing: the scene does not change, so a big palette load (the light coming back after a fatality, Raiden's win pose) is not a
        // new screen and must not be covered.
        const bool beaten = ram[0x5187] == 1 && ((int16_t)ram[0x5130] > 0) != ((int16_t)ram[0x515e] > 0);
        // Only what reaches the picture counts: the game also loads palettes behind the scenes, for things that are not on screen yet.
        long seen = 0;
        if (pal_ch >= 150) for (int k = 0; k < W * H; k++) { const int c = fb[k] & 0x7fff; seen += pal_game[c] != game_pal[c]; }
        // a mid-size palette swap with a big colour jump while the picture itself has not changed = old picture shown with the new palette
        if (seen > 0 && !beaten && pal_ch >= 150 && pal_ch < 1000 && nb <= 6 && ((pal_d > 0 && (long)pal_d / (long)pal_ch >= 15) || prev_pal_ch < 50) && last_lum >= 8 * 600 && cur_fbh == last_fbh && !junk_active) {
            junk_wait = 3; hold_pal = shown_pal;
            if (ENVON("JUNK_DEBUG")) fprintf(stderr, "JHOLD2 %u n=%u nb=%d d=%d lum=%ld\n", frame, pal_ch, nb, pal_d, last_lum / 600);
        }
        // palette of the next scene loaded while the screen is dark and VRAM still holds the previous (stale) picture
        if (pal_ch >= 300 && pal_ch < 1000 && nb >= 6 && pal_d > 0 && last_lum < 3 * 600 && !junk_active) {
            if (junk_hold < 4) junk_hold = 4;
            if (ENVON("JUNK_DEBUG")) fprintf(stderr, "JHOLD4 %u n=%u nb=%d d=%d lum=%ld\n", frame, pal_ch, nb, pal_d, last_lum / 600);
        }
        if (!beaten && pal_ch >= 150 && pal_ch < 1000 && nb > 6 && nb <= 12 && pal_d > 0 && prev_pal_ch < 50 && last_lum >= 8 * 600 && !junk_active) {   // wider palette load while the old picture is still up (dragon logo)
            junk_hold = 3;
            if (ENVON("JUNK_DEBUG")) fprintf(stderr, "JHOLD3 %u n=%u nb=%d d=%d lum=%ld\n", frame, pal_ch, nb, pal_d, last_lum / 600);
        }
        if (pal_ch >= 1000 && nb >= 15 && pal_d > 0 && last_lum >= 600 * 3 && !junk_active) {   // whole palette reloaded while the old picture is still up
            junk_hold = 3;
            if (ENVON("JUNK_DEBUG")) fprintf(stderr, "JHOLD %u n=%u lum=%ld\n", frame, pal_ch, last_lum / 600);
        }
        if (!junk_active) {
            if (pal_ch >= 300 && nb >= 8 && pal_d < 0) { junk_armed = true; junk_quiet = 0; }      // global fade-out running
            else if (junk_armed) {
                junk_quiet = pal_ch < 50 ? junk_quiet + 1 : 0;
                bool dark = false;
                if (junk_quiet >= 2) {   // only once the picture really is black (fade finished)
                    long sum = 0; for (int k = 0; k < 600; k++) { uint16_t c = palette[fb[(k * 167) % (W * H)] & 0x7fff]; sum += (c >> 10 & 31) + (c >> 5 & 31) + (c & 31); }
                    dark = sum < 600 * 3;
                }
                if (junk_quiet >= 2 && dark) { junk_active = true; junk_armed = false; junk_timer = 0; }      // screen is black now: hide until the new one is loaded
            }
        } else {
            junk_timer++;
            if ((pal_ch >= 8 && pal_d > 0) || junk_timer > 120) {   // bulk palette load of the new screen
                junk_active = false;
                // a big load (e.g. battle plan -> fight) arrives before the new picture is drawn: keep hiding while it is built (3 frames)
                if (pal_ch >= 300 && pal_d > 0 && junk_hold < 3) junk_hold = 3;
            }
        }
        if (ENVON("JUNK_DEBUG") && pal_ch >= 50) fprintf(stderr, "PALD %u n=%u nb=%d d=%d\n", frame, pal_ch, nb, pal_d);
        { long sum = 0; for (int k = 0; k < 600; k++) { uint16_t c = palette[fb[(k * 167) % (W * H)] & 0x7fff]; sum += (c >> 10 & 31) + (c >> 5 & 31) + (c & 31); } last_lum = sum; }
        last_fbh = cur_fbh;
        prev_pal_ch = pal_ch; pal_ch = 0; pal_d = 0; pal_bl[0] = pal_bl[1] = 0;
    }
    frame++;
}

void TUnit::render_indices(uint16_t *out) { memcpy(out, fb.data(), W * H * sizeof(uint16_t)); }
void TUnit::render(uint16_t *out)
{
    const int a = shadow_alpha < 0 ? 0 : shadow_alpha;
    const uint16_t sc = palette[0x0f];
    for (int i = 0; i < W * H; i++) {
        uint16_t c = palette[fb[i] & 0x7fff];
        if (sfb[i] && a < 100) {
            int r = (c >> 10 & 31) + (((sc >> 10 & 31) - (c >> 10 & 31)) * a) / 100;
            int g = (c >> 5 & 31) + (((sc >> 5 & 31) - (c >> 5 & 31)) * a) / 100;
            int b = (c & 31) + (((sc & 31) - (c & 31)) * a) / 100;
            c = (uint16_t)(r << 10 | g << 5 | b);
        }
        out[i] = c;
    }
}

// CMOS layout (same T-Unit adjustments block as MK2; checked on MK1 by playing with the value): word 2107 low byte = Computer Difficulty (1..5),
// word 2217 low byte = checksum of the adjustments block (the sum stays constant)
int TUnit::get_difficulty() const { return cmos.size() > 2217 ? std::min(5, std::max(1, (int)(cmos[2107] & 0xff))) : 3; }
void TUnit::set_difficulty(int level)
{
    if (cmos.size() <= 2217) return;
    level = std::min(5, std::max(1, level));
    int old = cmos[2107] & 0xff; if (old == level) return;
    cmos[2107] = (cmos[2107] & 0xff00) | level;
    cmos[2217] = (cmos[2217] & 0xff00) | ((cmos[2217] + old - level) & 0xff);
}

bool TUnit::load_cmos(const std::string &path)
{
    std::vector<uint8_t> d;
    if (!slurp(path, d) || d.size() != cmos.size() * 2) return false;
    for (size_t i = 0; i < cmos.size(); i++) cmos[i] = d[2 * i] | (d[2 * i + 1] << 8);
    return true;
}
bool TUnit::save_cmos(const std::string &path) const
{
    std::vector<uint8_t> d(cmos.size() * 2);
    for (size_t i = 0; i < cmos.size(); i++) { d[2 * i] = cmos[i] & 0xff; d[2 * i + 1] = cmos[i] >> 8; }
    return Options::write_safe(path, d.data(), d.size());
}

void TUnit::render_rgba(uint32_t *out)
{
    if (hide_junk && junk_wait > 0 && !junk_active && junk_hold <= 0 && hold_pal.size() == palette.size()) {   // hard cut: the old picture stays, with its own colours,
        junk_wait = -junk_wait; palette.swap(hold_pal);                                                         // until the new one is drawn (no black blink)
        render_rgba(out);
        palette.swap(hold_pal); junk_wait = -junk_wait; return;
    }
    if (hide_junk && (junk_active || junk_hold > 0 || junk_wait > 0)) { for (size_t i = 0; i < (size_t)W * H; i++) out[i] = junk_color; return; }
    const int a = shadow_alpha < 0 ? 0 : shadow_alpha;
    const uint16_t sc = palette[0x0f];
    static uint32_t tab[32768]; static bool tab_ok = false;   // RGB555 -> RGBA table (never changes)
    if (!tab_ok) {
        for (uint32_t c = 0; c < 32768; c++) { uint32_t r = c >> 10 & 31, g = c >> 5 & 31, b = c & 31; tab[c] = 0xff000000u | ((b << 3 | b >> 2) << 16) | ((g << 3 | g >> 2) << 8) | (r << 3 | r >> 2); }
        tab_ok = true;
    }
    const uint16_t *pal = palette.data(); const uint16_t *src = fb.data();
    if (a >= 100) {
        for (int i = 0; i < W * H; i++) out[i] = tab[pal[src[i] & 0x7fff] & 0x7fff];
        return;
    }
    for (int i = 0; i < W * H; i++) {
        uint16_t c = pal[src[i] & 0x7fff];
        if (sfb[i]) {
            int r = c >> 10 & 31, g = c >> 5 & 31, b = c & 31;
            r += ((sc >> 10 & 31) - r) * a / 100; g += ((sc >> 5 & 31) - g) * a / 100; b += ((sc & 31) - b) * a / 100;
            out[i] = 0xff000000u | ((b << 3 | b >> 2) << 16) | ((g << 3 | g >> 2) << 8) | (r << 3 | r >> 2);
        } else out[i] = tab[c & 0x7fff];
    }
}

// normal; the one of player 2 when both have chosen the same fighter; and the one of being frozen or electrocuted (the normal one with blue light added)
const uint16_t *TUnit::rom_pal(int which, int id) const
{
    static const uint32_t T[2][7] = {{0xd3364, 0xd3468, 0xd356c, 0xd3670, 0xd3774, 0xd37f6, 0xd3e0e}, {0x9ac56, 0x9ad5a, 0x9addc, 0x9acd8, 0x9ae5e, 0x9aee0, 0x9af62}};
    if (id < 0 || id > 6 || prog.size() < 0x100000) return nullptr;
    const uint32_t o = which == PAL_MIRROR ? 0x90852u + (uint32_t)id * 0x82u : T[which == PAL_LIT ? 1 : 0][id];
    if (prog[o - 4] != 0x40 || prog[o - 3]) return nullptr;                        // each palette starts with its size, 64
    return reinterpret_cast<const uint16_t *>(&prog[o]) - 1;
}

void TUnit::set_credit_text(int style)
{
    static const size_t OFF = 0xc30c2; static const char *T[3] = {"FREE  PLAY", "          ", "PRESS START"};
    if (style == credit_style || prog.size() < OFF + 12 || memcmp(&prog[OFF], T[credit_style], strlen(T[credit_style]) + 1)) return;   // not the expected ROM: left alone
    memset(&prog[OFF], 0, 12); memcpy(&prog[OFF], T[style], strlen(T[style])); credit_style = style;
}

void TUnit::set_clock(int limit)
{
    if (limit == clock_limit || prog.size() < 0x100000) return;
    auto w = [&](uint32_t a) -> uint16_t & { return reinterpret_cast<uint16_t *>(prog.data())[a / 2]; };
    const bool ok = clock_limit != 99 || (w(0x93ed6) == 0x192b && w(0x93ed8) == 0x192a && w(0x93f12) == 0x142a && w(0x93f14) == 0xcfe2);      // MOVK 9,A11; MOVK 9,A10 ... SUBK 1,A10; JRNN loop
    if (!ok) return;
    const int t = limit ? limit / 10 : 9, u = limit ? limit % 10 : 9;                      // A11 = tens, A10 = ones
    w(0x93ed6) = (uint16_t)(0x180b | t << 5); w(0x93ed8) = u ? (uint16_t)(0x180a | u << 5) : 0x574a;       // MOVK n,A11; MOVK n,A10 or CLR A10
    w(0x93f12) = limit ? 0x142a : 0x0300; w(0x93f14) = limit ? 0xcfe2 : 0xc0e2;               // stopped: NOP; JRUC loop
    clock_limit = limit;
}
