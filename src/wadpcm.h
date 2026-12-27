// Williams ADPCM sound board (MK1): 6809 @ 2 MHz + YM2151 + OKI MSM6295 + 8-bit DAC.
#pragma once
#include "m6809.h"
#include <cstdint>
#include <string>
#include <vector>

// ---- YM2151: ymfm (BSD-3-Clause, Aaron Giles) behind a small driver ----
#include "ymfm/ymfm_opm.h"
class YmDev : public ymfm::ymfm_interface {
public:
    static constexpr double CLOCK = 3579545.0;
    static constexpr double RATE = CLOCK / 64.0;
    YmDev() : chip_(*this) {}
    void reset() { clk_ = 0; exp_[0] = exp_[1] = -1; busy_end_ = 0; irq_ = false; chip_.reset(); }
    void write(int off, uint8_t v) { chip_.write(off, v); }
    uint8_t read(int off) { return chip_.read(off); }
    bool irq() const { return irq_; }
    void generate(int32_t &l, int32_t &r);     // one chip sample (3579545/64 Hz)
    void ymfm_set_timer(uint32_t n, int32_t clocks) override { exp_[n] = clocks < 0 ? -1 : (int64_t)clk_ + clocks; }
    void ymfm_set_busy_end(uint32_t clocks) override { busy_end_ = clk_ + clocks; }
    bool ymfm_is_busy() override { return clk_ < busy_end_; }
    void ymfm_update_irq(bool a) override { irq_ = a; }
private:
    ymfm::ym2151 chip_;
    uint64_t clk_ = 0, busy_end_ = 0; int64_t exp_[2] = {-1, -1}; bool irq_ = false;
};

// ---- OKI MSM6295: 4 voices of 4-bit ADPCM, phrase table in the ROM ----
class Oki6295 {
public:
    static constexpr double RATE = 1000000.0 / 132.0;   // MSM6295 at 1 MHz, pin 7 high
    void set_rom(const uint8_t *u12, const uint8_t *u13) { u12_ = u12; u13_ = u13; }   // two 256K images
    void set_bank(uint8_t v) { bank_ = v & 7; }
    void reset();
    void write(uint8_t v);
    uint8_t status() const;
    int sample();               // one sample at RATE
private:
    struct V { bool on = false; uint32_t base = 0, pos = 0, count = 0; int step_idx = 0, sig = 0, vol = 0; };
    V v_[4];
    const uint8_t *u12_ = nullptr, *u13_ = nullptr; uint32_t bank_ = 0;
    int pending_ = -1;
    uint8_t rd(uint32_t a) const {   // bank layout of the Williams ADPCM board (from TriUnit Recomp, WilliamsSamples::Read)
        static const uint32_t off[8] = {0, 0, 0x20000, 0, 0x20000, 0, 0x20000, 0};
        a &= 0x3ffff;
        if (!u12_) return 0;
        if (a >= 0x20000) return u12_[a];
        return (bank_ < 4 ? u12_ : u13_)[off[bank_] + a];
    }
};

class WilliamsAdpcm {
public:
    bool load(const std::string &dir, std::string &err);
    bool loaded() const { return loaded_; }
    void reset_line(bool run);                 // run=false: hold the CPU in reset
    void command(uint8_t v);                   // main CPU -> sound latch (+IRQ)
    void advance(int cpu_cycles);              // run the board for this many 2 MHz cycles
    void set_output_rate(double hz) { out_rate_ = hz; }
    std::vector<int16_t> &pcm() { return pcm_; }
    void flush();                              // convert samples made so far to the output rate (call once per frame)
    uint32_t last_talkback = 0;
    // debug
    long ym_writes = 0, oki_writes = 0, dac_writes = 0;
    int dbg_bank = 0;
    bool trace = false;
    int mute_mask = 0;
    void (*bank_log)(uint8_t) = nullptr;
    void (*unk_log)(uint16_t, uint8_t) = nullptr;
    void (*oki_log)(uint8_t) = nullptr;
    uint16_t dbg_y() const { return cpu_.y; }
    uint8_t dbg_ram(int a) const { return ram_[a]; }
    int dbg_cpubank() const { return cpubank_; }
    uint32_t *pc_hist = nullptr;               // optional 64K histogram of executed PCs
    void (*ym_log)(uint8_t, uint8_t) = nullptr;
    void (*dac_log)(uint8_t, uint32_t) = nullptr;
private:
    M6809 cpu_;
    YmDev ym_;
    Oki6295 oki_;
    std::vector<uint8_t> rom_, u12_, u13_;
    uint8_t ram_[0x2000] = {};
    uint8_t hram_[64] = {};                    // 42 bytes of hidden RAM mapped over the ROM at 0xfb9c-0xfbc6
    int cpubank_ = 0; uint8_t ym_addr_ = 0;
    uint8_t latch_ = 0; bool running_ = false, loaded_ = false;
    int dac_ = 0; double dac_sum_ = 0; int dac_cyc_ = 0;
    double ym_acc_ = 0, oki_acc_ = 0, out_rate_ = 44100.0, out_frac_ = 0;
    int oki_last_ = 0, oki_prev_ = 0; float dac_lp_ = 0, oki_lp_ = 0, lp0_ = 0, lp1_ = 0; std::vector<float> rs_; double rs_pos_ = 0;
    std::vector<float> mix_;                   // samples at YmDev::RATE
    std::vector<int16_t> pcm_;
    double last_in_ = 0; float hp_x_ = 0, hp_y_ = 0;
    uint8_t rd(uint16_t a);
    void wr(uint16_t a, uint8_t v);
    void update_irq();
    void gen_sample();
};
