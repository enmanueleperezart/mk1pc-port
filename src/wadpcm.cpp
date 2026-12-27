#include "romset.h"
#include "wadpcm.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <algorithm>

// =====================================================================================
//  YM2151 driver around ymfm
// =====================================================================================
void YmDev::generate(int32_t &l, int32_t &r)
{
    for (int n = 0; n < 2; n++)
        if (exp_[n] >= 0 && (int64_t)clk_ >= exp_[n]) { exp_[n] = -1; m_engine->engine_timer_expired(n); }
    ymfm::ym2151::output_data d;
    chip_.generate(&d);
    clk_ += 64;
    l = d.data[0]; r = d.data[1];
}

// =====================================================================================
//  OKI MSM6295
// =====================================================================================
static const int oki_step[49] = { 16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552 };
static const int oki_adj[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };
static const int oki_vol[16] = { 32, 22, 16, 11, 8, 6, 4, 3, 2, 0, 0, 0, 0, 0, 0, 0 };

void Oki6295::reset() { for (auto &v : v_) v = V(); pending_ = -1; }

uint8_t Oki6295::status() const { uint8_t s = 0xf0; for (int i = 0; i < 4; i++) if (v_[i].on) s |= 1 << i; return s; }

void Oki6295::write(uint8_t d)
{
    if (pending_ >= 0) {
        uint32_t o = (uint32_t)pending_ * 8; pending_ = -1;
        uint32_t st = (rd(o) << 16 | rd(o + 1) << 8 | rd(o + 2)) & 0x3ffff;
        uint32_t en = (rd(o + 3) << 16 | rd(o + 4) << 8 | rd(o + 5)) & 0x3ffff;
        for (int i = 0; i < 4; i++)
            if ((d & (0x10 << i)) && !v_[i].on && st < en) {
                V &v = v_[i]; v.on = true; v.base = st; v.pos = 0; v.count = 2 * (en - st + 1); v.step_idx = 0; v.sig = 0; v.vol = oki_vol[d & 15];
            }
        return;
    }
    if (d & 0x80) { pending_ = d & 0x7f; return; }
    for (int i = 0; i < 4; i++) if (d & (0x08 << i)) v_[i].on = false;
}

int Oki6295::sample()
{
    int sum = 0;
    for (auto &v : v_) {
        if (!v.on) continue;
        uint8_t byte = rd(v.base + v.pos / 2);
        int nib = (v.pos & 1) ? (byte & 15) : (byte >> 4);
        int step = oki_step[v.step_idx];
        int delta = step / 8;
        if (nib & 4) delta += step;
        if (nib & 2) delta += step / 2;
        if (nib & 1) delta += step / 4;
        v.sig = std::max(-2048, std::min(2047, v.sig + ((nib & 8) ? -delta : delta)));
        v.step_idx = std::max(0, std::min(48, v.step_idx + oki_adj[nib & 7]));
        sum += (v.sig * v.vol / 32) * 32;
        if (++v.pos >= v.count) v.on = false;
    }
    return sum;
}

// =====================================================================================
//  Board
// =====================================================================================
static bool slurp(const std::string &p, std::vector<uint8_t> &d)
{
    FILE *f = fopen(p.c_str(), "rb"); if (!f) return false;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    d.resize(n); size_t r = fread(d.data(), 1, n, f); fclose(f); return r == (size_t)n;
}

bool WilliamsAdpcm::load(const std::string &dir, std::string &err)
{
    std::vector<uint8_t> u12, u13;
    if (!slurp(rom_find(dir, "mks-u3.rom"), rom_) || rom_.size() != 0x40000) { err = "falta mks-u3.rom"; return false; }
    if (!slurp(rom_find(dir, "mks-u12.rom"), u12) || !slurp(rom_find(dir, "mks-u13.rom"), u13)) { err = "falta mks-u12.rom / mks-u13.rom"; return false; }
    if (u12.size() != 0x40000 || u13.size() != 0x40000) { err = "mks-u12.rom / mks-u13.rom: tamano incorrecto"; return false; }
    u12_ = u12; u13_ = u13;
    oki_.set_rom(u12_.data(), u13_.data());
    cpu_.rd = [this](uint16_t a) { return rd(a); };
    cpu_.wr = [this](uint16_t a, uint8_t v) { wr(a, v); };
    loaded_ = true;
    return true;
}

void WilliamsAdpcm::reset_line(bool run)
{
    if (!loaded_) return;
    if (!run) { running_ = false; cpubank_ = 0; return; }
    memset(ram_, 0, sizeof ram_);
    ym_.reset(); oki_.reset(); oki_.set_bank(0); cpubank_ = 0; latch_ = 0; dac_ = 0; oki_last_ = 0; ym_acc_ = oki_acc_ = 0;
    cpu_.irq_line = cpu_.firq_line = false;
    cpu_.reset();
    running_ = true;
}

void WilliamsAdpcm::command(uint8_t v)
{
    latch_ = v; cpu_.irq_line = true;
}

void WilliamsAdpcm::update_irq() { cpu_.firq_line = ym_.irq(); }

uint8_t WilliamsAdpcm::rd(uint16_t a)
{
    if (a < 0x2000) return ram_[a];
    if (a >= 0xfb9c && a <= 0xfbc6) return hram_[a - 0xfb9c];     // 42 bytes of hidden RAM over the ROM
    if (a >= 0xc000) return rom_[0x3c000 + (a - 0xc000)];
    if (a >= 0x4000) return rom_[(size_t)(cpubank_ & 7) * 0x8000 + (a - 0x4000)];
    switch ((a >> 10) & 15) {
    case 9: return ym_.read(a & 1);
    case 11: return oki_.status();
    case 12: cpu_.irq_line = false; return latch_;
    }
    return 0xff;
}

void WilliamsAdpcm::wr(uint16_t a, uint8_t v)
{
    if (a < 0x2000) { ram_[a] = v; return; }
    if (a >= 0xfb9c && a <= 0xfbc6) { hram_[a - 0xfb9c] = v; return; }
    if (a >= 0x4000) return;
    switch ((a >> 10) & 15) {
    case 8: cpubank_ = v & 7; dbg_bank = v; break;
    case 9: if (a & 1) { if (ym_log) ym_log(ym_addr_, v); ym_writes++; } else ym_addr_ = v; ym_.write(a & 1, v); update_irq(); break;
    case 10: dac_ = v; dac_writes++; if (dac_log) dac_log(v, (uint32_t)(cpu_.pc)); break;
    case 11: if (oki_log) oki_log(v); oki_.write(v); oki_writes++; break;
    case 13: oki_.set_bank(v); break;            // 0x3400: OKI ROM bank (WilliamsSamples::SelectBank in TriUnit)
    case 15: last_talkback = v; break;           // 0x3c00: talkback to the main CPU
    default: if (unk_log) unk_log(a, v); break;
    }
}

void WilliamsAdpcm::gen_sample()
{
    int32_t l, r; ym_.generate(l, r);
    float s = (mute_mask & 1) ? 0.f : (float)(l + r) * 0.10f;
    oki_acc_ += Oki6295::RATE / YmDev::RATE;
    if (oki_acc_ >= 1.0) { oki_acc_ -= 1.0; oki_prev_ = oki_last_; oki_last_ = oki_.sample(); }
    float oki_i = oki_prev_ + (oki_last_ - oki_prev_) * (float)oki_acc_;           // linear interpolation between OKI samples
    double dacv = dac_cyc_ ? dac_sum_ / dac_cyc_ : (double)dac_; dac_sum_ = 0; dac_cyc_ = 0;   // DAC averaged over the sample period
    if (!(mute_mask & 4)) s += (float)(dacv * 256.0 - 32768.0) * 0.10f;
    if (!(mute_mask & 2)) s += oki_i * 0.5f * 0.15f;
    hp_y_ = s - hp_x_ + 0.9995f * hp_y_; hp_x_ = s;      // gentle DC blocker (the DAC is unsigned)
    mix_.push_back(hp_y_);
    update_irq();
}

void WilliamsAdpcm::advance(int cycles)
{
    if (!running_) return;
    int left = cycles;
    while (left > 0) {
        if (pc_hist) pc_hist[cpu_.pc]++;
        int c = cpu_.step();
        left -= c;
        ym_acc_ += c * (YmDev::RATE / 2000000.0);
        while (ym_acc_ >= 1.0) { ym_acc_ -= 1.0; gen_sample(); }
    }
}

void WilliamsAdpcm::flush()
{
    // linear-interpolation resampler from the chip rate to the output rate (after a light 3-tap low-pass)
    for (float s : mix_) { float y = 0.25f * lp1_ + 0.5f * lp0_ + 0.25f * s; lp1_ = lp0_; lp0_ = s; rs_.push_back(y); }
    mix_.clear();
    double step = YmDev::RATE / out_rate_;
    while (rs_pos_ + 1.0 < (double)rs_.size()) {
        size_t i = (size_t)rs_pos_; double f = rs_pos_ - (double)i;
        double v = rs_[i] * (1.0 - f) + rs_[i + 1] * f;
        pcm_.push_back((int16_t)std::max(-32768.0, std::min(32767.0, v)));
        rs_pos_ += step;
    }
    size_t drop = (size_t)rs_pos_;
    if (drop > 0 && drop <= rs_.size()) { rs_.erase(rs_.begin(), rs_.begin() + drop); rs_pos_ -= (double)drop; }
}
