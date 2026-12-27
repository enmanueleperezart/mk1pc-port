#include "m6809.h"

void M6809::reset()
{
    a = b = dp = 0; cc = I | F; x = y = u = s = 0;
    nmi_pending = false; halted = false; waiting = false;
    pc = rd16(0xfffe);
}

uint8_t M6809::add8(uint8_t p, uint8_t q, int carry)
{
    unsigned r = p + q + carry;
    cc &= ~(H | N | Z | V | C);
    if ((p ^ q ^ r) & 0x10) cc |= H;
    if (r & 0x80) cc |= N;
    if ((r & 0xff) == 0) cc |= Z;
    if ((p ^ r) & (q ^ r) & 0x80) cc |= V;
    if (r & 0x100) cc |= C;
    return (uint8_t)r;
}

uint8_t M6809::sub8(uint8_t p, uint8_t q, int carry)
{
    unsigned r = p - q - carry;
    cc &= ~(N | Z | V | C);
    if (r & 0x80) cc |= N;
    if ((r & 0xff) == 0) cc |= Z;
    if ((p ^ q) & (p ^ r) & 0x80) cc |= V;
    if (r & 0x100) cc |= C;
    return (uint8_t)r;
}

uint16_t M6809::add16(uint16_t p, uint16_t q)
{
    uint32_t r = (uint32_t)p + q;
    cc &= ~(N | Z | V | C);
    if (r & 0x8000) cc |= N;
    if ((r & 0xffff) == 0) cc |= Z;
    if ((p ^ r) & (q ^ r) & 0x8000) cc |= V;
    if (r & 0x10000) cc |= C;
    return (uint16_t)r;
}

uint16_t M6809::sub16(uint16_t p, uint16_t q)
{
    uint32_t r = (uint32_t)p - q;
    cc &= ~(N | Z | V | C);
    if (r & 0x8000) cc |= N;
    if ((r & 0xffff) == 0) cc |= Z;
    if ((p ^ q) & (p ^ r) & 0x8000) cc |= V;
    if (r & 0x10000) cc |= C;
    return (uint16_t)r;
}

uint8_t M6809::alu_unary(int op, uint8_t v)
{
    unsigned r;
    switch (op) {
    case 0x0: r = (uint8_t)(0 - v); cc &= ~(N | Z | V | C); if (v == 0x80) cc |= V; if (v) cc |= C; flags_nz8((uint8_t)r); return (uint8_t)r;   // NEG
    case 0x3: r = (uint8_t)~v; cc &= ~(V); cc |= C; flags_nz8((uint8_t)r); return (uint8_t)r;                                                     // COM
    case 0x4: cc = (cc & ~(C | N | Z)) | (v & 1 ? C : 0); r = v >> 1; flags_nz8((uint8_t)r); return (uint8_t)r;                                    // LSR
    case 0x6: r = (v >> 1) | ((cc & C) ? 0x80 : 0); cc = (cc & ~C) | (v & 1 ? C : 0); flags_nz8((uint8_t)r); return (uint8_t)r;                     // ROR
    case 0x7: r = (v >> 1) | (v & 0x80); cc = (cc & ~C) | (v & 1 ? C : 0); flags_nz8((uint8_t)r); return (uint8_t)r;                                // ASR
    case 0x8: r = (uint8_t)(v << 1); cc &= ~(N | Z | V | C); if (v & 0x80) cc |= C; flags_nz8((uint8_t)r);                                          // ASL
              if (((cc & C) ? 1 : 0) ^ ((cc & N) ? 1 : 0)) cc |= V; return (uint8_t)r;
    case 0x9: r = (uint8_t)((v << 1) | ((cc & C) ? 1 : 0)); cc &= ~(N | Z | V | C); if (v & 0x80) cc |= C; flags_nz8((uint8_t)r);                    // ROL
              if (((cc & C) ? 1 : 0) ^ ((cc & N) ? 1 : 0)) cc |= V; return (uint8_t)r;
    case 0xA: r = (uint8_t)(v - 1); cc &= ~V; if (v == 0x80) cc |= V; flags_nz8((uint8_t)r); return (uint8_t)r;                                      // DEC
    case 0xC: r = (uint8_t)(v + 1); cc &= ~V; if (v == 0x7f) cc |= V; flags_nz8((uint8_t)r); return (uint8_t)r;                                      // INC
    case 0xD: cc &= ~V; flags_nz8(v); return v;                                                                                                     // TST
    case 0xF: cc &= ~(N | V | C); cc |= Z; return 0;                                                                                                // CLR
    }
    return v;
}

bool M6809::cond(int c)
{
    bool cf = cc & C, zf = cc & Z, nf = cc & N, vf = cc & V;
    switch (c) {
    case 0: return true;  case 1: return false;
    case 2: return !(cf || zf);  case 3: return cf || zf;
    case 4: return !cf;  case 5: return cf;
    case 6: return !zf;  case 7: return zf;
    case 8: return !vf;  case 9: return vf;
    case 10: return !nf; case 11: return nf;
    case 12: return nf == vf;  case 13: return nf != vf;
    case 14: return !zf && (nf == vf);  case 15: return zf || (nf != vf);
    }
    return false;
}

uint16_t M6809::ea_indexed(int &cyc)
{
    uint8_t pb = fetch();
    if (!(pb & 0x80)) {
        int off = pb & 0x1f; if (off & 0x10) off -= 32;
        cyc += 1;
        return (uint16_t)(idx_reg((pb >> 5) & 3) + off);
    }
    uint16_t &r = idx_reg((pb >> 5) & 3);
    bool ind = pb & 0x10;
    uint16_t ad = 0;
    switch (pb & 0x0f) {
    case 0x0: ad = r; r += 1; cyc += 2; break;
    case 0x1: ad = r; r += 2; cyc += 3; break;
    case 0x2: r -= 1; ad = r; cyc += 2; break;
    case 0x3: r -= 2; ad = r; cyc += 3; break;
    case 0x4: ad = r; break;
    case 0x5: ad = (uint16_t)(r + (int8_t)b); cyc += 1; break;
    case 0x6: ad = (uint16_t)(r + (int8_t)a); cyc += 1; break;
    case 0x8: { int8_t o = (int8_t)fetch(); ad = (uint16_t)(r + o); cyc += 1; break; }
    case 0x9: { int16_t o = (int16_t)fetch16(); ad = (uint16_t)(r + o); cyc += 4; break; }
    case 0xB: ad = (uint16_t)(r + d()); cyc += 4; break;
    case 0xC: { int8_t o = (int8_t)fetch(); ad = (uint16_t)(pc + o); cyc += 1; break; }
    case 0xD: { int16_t o = (int16_t)fetch16(); ad = (uint16_t)(pc + o); cyc += 5; break; }
    case 0xF: ad = fetch16(); cyc += 2; break;
    default: break;
    }
    if (ind) { ad = rd16(ad); cyc += 3; }
    return ad;
}

uint8_t M6809::get_reg8(int n) { switch (n) { case 8: return a; case 9: return b; case 10: return cc; case 11: return dp; } return 0xff; }
void M6809::set_reg8(int n, uint8_t v) { switch (n) { case 8: a = v; break; case 9: b = v; break; case 10: cc = v; break; case 11: dp = v; break; } }
uint16_t M6809::get_reg16(int n) { switch (n) { case 0: return d(); case 1: return x; case 2: return y; case 3: return u; case 4: return s; case 5: return pc; } return 0xffff; }
void M6809::set_reg16(int n, uint16_t v) { switch (n) { case 0: set_d(v); break; case 1: x = v; break; case 2: y = v; break; case 3: u = v; break; case 4: s = v; break; case 5: pc = v; break; } }

void M6809::pshs(uint8_t m, bool useU)
{
    auto p8 = [&](uint8_t v) { if (useU) push8u(v); else push8s(v); };
    auto p16 = [&](uint16_t v) { if (useU) push16u(v); else push16s(v); };
    if (m & 0x80) p16(pc);
    if (m & 0x40) p16(useU ? s : u);
    if (m & 0x20) p16(y);
    if (m & 0x10) p16(x);
    if (m & 0x08) p8(dp);
    if (m & 0x04) p8(b);
    if (m & 0x02) p8(a);
    if (m & 0x01) p8(cc);
}

void M6809::puls(uint8_t m, bool useU)
{
    auto q8 = [&]() { return useU ? pop8u() : pop8s(); };
    auto q16 = [&]() { return useU ? pop16u() : pop16s(); };
    if (m & 0x01) cc = q8();
    if (m & 0x02) a = q8();
    if (m & 0x04) b = q8();
    if (m & 0x08) dp = q8();
    if (m & 0x10) x = q16();
    if (m & 0x20) y = q16();
    if (m & 0x40) { uint16_t v = q16(); if (useU) s = v; else u = v; }
    if (m & 0x80) pc = q16();
}

void M6809::do_irq(uint16_t vec, bool entire, bool setf)
{
    if (entire) { cc |= E; pshs(0xff, false); }
    else { cc &= ~E; pshs(0x81, false); }
    cc |= I; if (setf) cc |= F;
    pc = rd16(vec);
}

int M6809::step()
{
    if (nmi_pending) { nmi_pending = false; waiting = false; do_irq(0xfffc, true, true); return 19; }
    if (firq_line && !(cc & F)) { waiting = false; do_irq(0xfff6, false, true); return 10; }
    if (irq_line && !(cc & I)) { waiting = false; do_irq(0xfff8, true, false); return 19; }
    if (waiting) return 2;
    int op = fetch();
    int cyc = 2;

    if (op == 0x10) return exec_page1(fetch());
    if (op == 0x11) return exec_page2(fetch());

    if (op < 0x10 || (op >= 0x60 && op < 0x80)) {            // unary on memory
        int low = op & 0x0f; uint16_t ea;
        if (op < 0x10) { ea = (uint16_t)(dp << 8 | fetch()); cyc = 6; }
        else if (op < 0x70) { cyc = 6; ea = ea_indexed(cyc); }
        else { ea = fetch16(); cyc = 7; }
        if (low == 0xE) { pc = ea; return cyc - 1; }                          // JMP
        if (low == 0xF) { alu_unary(0xF, 0); wr(ea, 0); return cyc; }          // CLR (reads first on real hw; not needed)
        if (low == 0x1 || low == 0x2 || low == 0x5 || low == 0xB) return cyc;
        wr(ea, alu_unary(low, rd(ea)));
        return cyc;
    }
    if (op >= 0x40 && op < 0x60) {                                          // unary on A / B
        int low = op & 0x0f; uint8_t &r = (op < 0x50) ? a : b;
        if (low == 0x1 || low == 0x2 || low == 0x5 || low == 0xB || low == 0xE) return 2;
        r = alu_unary(low, r); return 2;
    }
    if (op >= 0x20 && op < 0x30) {                                          // short branches
        int8_t off = (int8_t)fetch();
        if (cond(op & 0x0f)) pc = (uint16_t)(pc + off);
        return 3;
    }
    switch (op) {
    case 0x12: return 2;
    case 0x13: waiting = true; return 2;                                    // SYNC
    case 0x16: { int16_t o = (int16_t)fetch16(); pc = (uint16_t)(pc + o); return 5; }
    case 0x17: { int16_t o = (int16_t)fetch16(); push16s(pc); pc = (uint16_t)(pc + o); return 9; }
    case 0x19: {                                                            // DAA
        unsigned cf = 0; int hi = a & 0xf0, lo = a & 0x0f;
        if (lo > 9 || (cc & H)) cf |= 0x06;
        if (hi > 0x90 || (cc & C) || (hi > 0x80 && lo > 9)) cf |= 0x60;
        unsigned r = a + cf;
        cc &= ~(N | Z | V); if (r & 0x100) cc |= C;
        a = (uint8_t)r; flags_nz8(a); return 2; }
    case 0x1A: cc |= fetch(); return 3;
    case 0x1C: cc &= fetch(); return 3;
    case 0x1D: a = (b & 0x80) ? 0xff : 0; cc &= ~(N | Z | V); flags_nz16(d()); return 2;
    case 0x1E: { uint8_t pb = fetch(); int r1 = pb >> 4, r2 = pb & 15;
        if ((r1 & 8) == (r2 & 8)) {
            if (r1 & 8) { uint8_t t1 = get_reg8(r1), t2 = get_reg8(r2); set_reg8(r1, t2); set_reg8(r2, t1); }
            else { uint16_t t1 = get_reg16(r1), t2 = get_reg16(r2); set_reg16(r1, t2); set_reg16(r2, t1); }
        }
        return 8; }
    case 0x1F: { uint8_t pb = fetch(); int r1 = pb >> 4, r2 = pb & 15;
        if ((r1 & 8) == (r2 & 8)) { if (r1 & 8) set_reg8(r2, get_reg8(r1)); else set_reg16(r2, get_reg16(r1)); }
        return 6; }
    case 0x30: case 0x31: case 0x32: case 0x33: {
        int c = 4; uint16_t ea = ea_indexed(c);
        if (op == 0x30) { x = ea; cc = (cc & ~Z) | (ea == 0 ? Z : 0); }
        else if (op == 0x31) { y = ea; cc = (cc & ~Z) | (ea == 0 ? Z : 0); }
        else if (op == 0x32) s = ea; else u = ea;
        return c; }
    case 0x34: pshs(fetch(), false); return 5;
    case 0x35: puls(fetch(), false); return 5;
    case 0x36: pshs(fetch(), true); return 5;
    case 0x37: puls(fetch(), true); return 5;
    case 0x39: pc = pop16s(); return 5;
    case 0x3A: x += b; return 3;
    case 0x3B: cc = pop8s(); if (cc & E) { a = pop8s(); b = pop8s(); dp = pop8s(); x = pop16s(); y = pop16s(); u = pop16s(); } pc = pop16s(); return (cc & E) ? 15 : 6;
    case 0x3C: { cc &= fetch(); waiting = true; return 20; }
    case 0x3D: { uint16_t r = (uint16_t)(a * b); set_d(r); cc &= ~(Z | C); if (r == 0) cc |= Z; if (r & 0x80) cc |= C; return 11; }
    case 0x3F: cc |= E; pshs(0xff, false); cc |= I | F; pc = rd16(0xfffa); return 19;
    }
    if (op >= 0x80) {
        int mode = (op >> 4) & 3, col = op & 0x0f;
        bool bside = op >= 0xc0;
        // BSR / JSR
        if (op == 0x8d) { int8_t o = (int8_t)fetch(); push16s(pc); pc = (uint16_t)(pc + o); return 7; }
        uint16_t ea = 0; int c = 2;
        bool wide = false;
        if (!bside) wide = (col == 0x3 || col == 0xc || col == 0xe || col == 0xf || col == 0xd) ;
        else wide = (col == 0x3 || col == 0xc || col == 0xd || col == 0xe || col == 0xf);
        if (!bside && col == 0xd) wide = true;   // JSR (non-immediate)
        // effective address
        switch (mode) {
        case 0: ea = pc; pc += (wide ? 2 : 1); c = 2; break;
        case 1: ea = (uint16_t)(dp << 8 | fetch()); c = 4; break;
        case 2: c = 4; ea = ea_indexed(c); break;
        case 3: ea = fetch16(); c = 5; break;
        }
        if (wide) c += 1;
        if (!bside) {
            switch (col) {
            case 0x0: a = sub8(a, rd(ea), 0); break;
            case 0x1: sub8(a, rd(ea), 0); break;
            case 0x2: a = sub8(a, rd(ea), (cc & C) ? 1 : 0); break;
            case 0x3: set_d(sub16(d(), rd16(ea))); break;
            case 0x4: a &= rd(ea); cc &= ~V; flags_nz8(a); break;
            case 0x5: { uint8_t t = a & rd(ea); cc &= ~V; flags_nz8(t); break; }
            case 0x6: a = rd(ea); cc &= ~V; flags_nz8(a); break;
            case 0x7: wr(ea, a); cc &= ~V; flags_nz8(a); break;
            case 0x8: a ^= rd(ea); cc &= ~V; flags_nz8(a); break;
            case 0x9: a = add8(a, rd(ea), (cc & C) ? 1 : 0); break;
            case 0xA: a |= rd(ea); cc &= ~V; flags_nz8(a); break;
            case 0xB: a = add8(a, rd(ea), 0); break;
            case 0xC: sub16(x, rd16(ea)); break;
            case 0xD: push16s(pc); pc = ea; c += 2; break;                 // JSR
            case 0xE: x = rd16(ea); cc &= ~V; flags_nz16(x); break;
            case 0xF: wr16(ea, x); cc &= ~V; flags_nz16(x); break;
            }
        } else {
            switch (col) {
            case 0x0: b = sub8(b, rd(ea), 0); break;
            case 0x1: sub8(b, rd(ea), 0); break;
            case 0x2: b = sub8(b, rd(ea), (cc & C) ? 1 : 0); break;
            case 0x3: set_d(add16(d(), rd16(ea))); break;
            case 0x4: b &= rd(ea); cc &= ~V; flags_nz8(b); break;
            case 0x5: { uint8_t t = b & rd(ea); cc &= ~V; flags_nz8(t); break; }
            case 0x6: b = rd(ea); cc &= ~V; flags_nz8(b); break;
            case 0x7: wr(ea, b); cc &= ~V; flags_nz8(b); break;
            case 0x8: b ^= rd(ea); cc &= ~V; flags_nz8(b); break;
            case 0x9: b = add8(b, rd(ea), (cc & C) ? 1 : 0); break;
            case 0xA: b |= rd(ea); cc &= ~V; flags_nz8(b); break;
            case 0xB: b = add8(b, rd(ea), 0); break;
            case 0xC: set_d(rd16(ea)); cc &= ~V; flags_nz16(d()); break;
            case 0xD: wr16(ea, d()); cc &= ~V; flags_nz16(d()); break;
            case 0xE: u = rd16(ea); cc &= ~V; flags_nz16(u); break;
            case 0xF: wr16(ea, u); cc &= ~V; flags_nz16(u); break;
            }
        }
        return c;
    }
    return 2;   // illegal opcode: treated as NOP
}

int M6809::exec_page1(int op)
{
    if (op >= 0x21 && op <= 0x2f) {                                          // long branches
        int16_t o = (int16_t)fetch16();
        if (cond(op & 0x0f)) { pc = (uint16_t)(pc + o); return 6; }
        return 5;
    }
    if (op == 0x3f) { cc |= E; pshs(0xff, false); pc = rd16(0xfff4); return 20; }   // SWI2
    if (op < 0x80) return 2;
    int mode = (op >> 4) & 3, col = op & 0x0f;
    uint16_t ea = 0; int c = 5;
    switch (mode) {
    case 0: ea = pc; pc += 2; c = 5; break;
    case 1: ea = (uint16_t)(dp << 8 | fetch()); c = 7; break;
    case 2: c = 7; ea = ea_indexed(c); break;
    case 3: ea = fetch16(); c = 8; break;
    }
    switch (op & 0xcf) {
    case 0x83: sub16(d(), rd16(ea)); break;                                   // CMPD
    case 0x8c: sub16(y, rd16(ea)); break;                                     // CMPY
    case 0x8e: y = rd16(ea); cc &= ~V; flags_nz16(y); break;                  // LDY
    case 0x8f: wr16(ea, y); cc &= ~V; flags_nz16(y); break;                   // STY
    case 0xce: s = rd16(ea); cc &= ~V; flags_nz16(s); break;                  // LDS
    case 0xcf: wr16(ea, s); cc &= ~V; flags_nz16(s); break;                   // STS
    default: (void)col; break;
    }
    return c;
}

int M6809::exec_page2(int op)
{
    if (op == 0x3f) { cc |= E; pshs(0xff, false); pc = rd16(0xfff2); return 20; }   // SWI3
    if (op < 0x80) return 2;
    int mode = (op >> 4) & 3;
    uint16_t ea = 0; int c = 5;
    switch (mode) {
    case 0: ea = pc; pc += 2; c = 5; break;
    case 1: ea = (uint16_t)(dp << 8 | fetch()); c = 7; break;
    case 2: c = 7; ea = ea_indexed(c); break;
    case 3: ea = fetch16(); c = 8; break;
    }
    switch (op & 0xcf) {
    case 0x83: sub16(u, rd16(ea)); break;                                     // CMPU
    case 0x8c: sub16(s, rd16(ea)); break;                                     // CMPS
    default: break;
    }
    return c;
}
