// Motorola 6809 core (used by the Williams ADPCM sound board of MK1).
// Memory goes through two callbacks. Cycle counts are the datasheet values for the common cases.
#pragma once
#include <cstdint>
#include <functional>

struct M6809 {
    uint8_t a = 0, b = 0, dp = 0, cc = 0x50;
    uint16_t x = 0, y = 0, u = 0, s = 0, pc = 0;
    bool nmi_pending = false, irq_line = false, firq_line = false, halted = false, waiting = false;
    bool nmi_armed = true;   // NMI is edge triggered; only after the first write to S (hardware detail)
    std::function<uint8_t(uint16_t)> rd;
    std::function<void(uint16_t, uint8_t)> wr;

    enum { C = 1, V = 2, Z = 4, N = 8, I = 16, H = 32, F = 64, E = 128 };

    void reset();
    int step();                 // executes one instruction (or takes an interrupt); returns cycles used
    void set_irq(bool v) { irq_line = v; }
    void set_firq(bool v) { firq_line = v; }
    void pulse_nmi() { nmi_pending = true; }

private:
    uint16_t d() const { return (uint16_t)(a << 8 | b); }
    void set_d(uint16_t v) { a = v >> 8; b = (uint8_t)v; }
    uint8_t fetch() { return rd(pc++); }
    uint16_t fetch16() { uint16_t h = fetch(); return (uint16_t)(h << 8 | fetch()); }
    uint16_t rd16(uint16_t ad) { return (uint16_t)(rd(ad) << 8 | rd((uint16_t)(ad + 1))); }
    void wr16(uint16_t ad, uint16_t v) { wr(ad, v >> 8); wr((uint16_t)(ad + 1), (uint8_t)v); }
    void push8s(uint8_t v) { wr(--s, v); }
    void push16s(uint16_t v) { wr(--s, (uint8_t)v); wr(--s, v >> 8); }
    uint8_t pop8s() { return rd(s++); }
    uint16_t pop16s() { uint16_t h = rd(s++); return (uint16_t)(h << 8 | rd(s++)); }
    void push8u(uint8_t v) { wr(--u, v); }
    void push16u(uint16_t v) { wr(--u, (uint8_t)v); wr(--u, v >> 8); }
    uint8_t pop8u() { return rd(u++); }
    uint16_t pop16u() { uint16_t h = rd(u++); return (uint16_t)(h << 8 | rd(u++)); }
    uint16_t &idx_reg(int r) { return r == 0 ? x : r == 1 ? y : r == 2 ? u : s; }
    uint16_t ea_indexed(int &cyc);
    uint16_t *regp(int n);            // for TFR/EXG (16-bit regs)
    void flags_nz8(uint8_t v) { cc = (cc & ~(N | Z)) | (v & 0x80 ? N : 0) | (v == 0 ? Z : 0); }
    void flags_nz16(uint16_t v) { cc = (cc & ~(N | Z)) | (v & 0x8000 ? N : 0) | (v == 0 ? Z : 0); }
    uint8_t add8(uint8_t p, uint8_t q, int carry);
    uint8_t sub8(uint8_t p, uint8_t q, int carry);
    uint16_t add16(uint16_t p, uint16_t q);
    uint16_t sub16(uint16_t p, uint16_t q);
    uint8_t alu_unary(int op, uint8_t v);
    void push_all_irq(bool entire);
    void do_irq(uint16_t vec, bool entire, bool setf);
    int exec_page1(int op);
    int exec_page2(int op);
    bool cond(int c);
    void pshs(uint8_t m, bool useU);
    void puls(uint8_t m, bool useU);
    uint8_t get_reg8(int n);
    void set_reg8(int n, uint8_t v);
    uint16_t get_reg16(int n);
    void set_reg16(int n, uint16_t v);
};
