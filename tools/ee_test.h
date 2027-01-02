#pragma once
#include "tod2.h"

// Test-only interpreter for the instruction paths exercised in test.c. Inputs
// stay in normal float range. This models neither EE pipeline timing nor the GS.
// Stop on any unfamiliar opcode instead of silently skipping instructions.
enum { V0=2, V1, A0, A1, A2, A3, T0, T1, T2, S0=16, S1, S2, S5=21, S6, SP=29, RA=31 };
static uint8_t ram[0x500000];
static uint64_t r[32];
static union { uint32_t bits; float f; int32_t i; } fp[32];

static void write16(unsigned addr, uint16_t v) { memcpy(ram + addr, &v, 2); }
static void write32(unsigned addr, uint32_t v) { memcpy(ram + addr, &v, 4); }
static void write_float(unsigned addr, float v) { memcpy(ram + addr, &v, 4); }
static float read_float(unsigned addr) {
    float v;
    memcpy(&v, ram + addr, 4);
    return v;
}

static void run_instructions(unsigned pc, unsigned end, int limit) {
    uint32_t next = pc + 4, lo[2] = {0}, hi[2]={0};
    bool cond = false;
    for (int steps = 0; pc != end; steps++) {
        if (steps >= limit || pc > sizeof ram - 4 || pc % 4)
            fail("Execution failed at %08X, expected to reach %08X", pc, end);
        // Model the two bulk-memory library functions used by the retail
        // equipment routines. Neither one's internal vector loop is under test.
        if (pc==0x18F9A8 || pc==0x103780) {
            unsigned dst=r[A0],src=r[A1],n=r[A2];
            if(n>sizeof ram || dst>sizeof ram-n || (pc==0x103780 && src>sizeof ram-n))
                fail("Bad bulk transfer at %08X",pc);
            if(pc==0x18F9A8)memset(ram+dst,src,n);
            else memmove(ram+dst,ram+src,n);
            r[V0]=dst;pc=r[RA];next=pc+4;continue;
        }
        unsigned here = pc, w = u32(ram + here), op = w >> 26;
        unsigned s = w >> 21 & 31, t = w >> 16 & 31, d = w >> 11 & 31;
        unsigned shift = w >> 6 & 31, fn = w & 63;
        int32_t imm = (int16_t)w;
        uint32_t a = r[s], b = r[t], addr = a + imm;
        if (op >= 32 && addr > sizeof ram - 8) fail("Bad EE access %08X at %08X", addr, here);
        pc = next;
        next += 4;
        bool taken = false, likely = false;
        switch (op) {
        case 0: case 28: // SPECIAL and EE's second integer divider
            switch (fn) {
            case 0: r[d] = b << shift; break;
            case 2: r[d] = b >> shift; break;
            case 3: r[d] = (uint32_t)((int32_t)b >> shift); break;
            case 4: r[d] = b << (a&31); break;
            case 7: r[d] = (uint32_t)((int32_t)b >> (a&31)); break;
            case 8: next = a; break;
            case 9: r[d] = here + 8; next = a; break; // JALR: SCED command dispatch
            case 10: if (!b) r[d] = r[s]; break;
            case 11: if (b) r[d] = r[s]; break;
            case 16: r[d] = hi[op == 28]; break;
            case 18: r[d] = lo[op == 28]; break;
            case 24: r[d] = lo[op == 28] = a * b; break; // MULT and MULT1 also write rd
            case 26:
                if (!b) fail("Division by zero at %08X", here);
                lo[op == 28] = (int32_t)a / (int32_t)b;
                hi[op == 28] = (int32_t)a % (int32_t)b;
                break;
            case 27: // DIVU: party AI computes floor(100 * HP / max HP).
                if (!b) fail("Division by zero at %08X", here);
                lo[op == 28] = a / b;
                hi[op == 28] = a % b;
                break;
            case 33: r[d] = a + b; break;
            case 35: r[d] = a - b; break;
            case 36: r[d] = r[s] & r[t]; break;
            case 37: r[d] = r[s] | r[t]; break;
            case 38: r[d] = r[s] ^ r[t]; break;
            case 39: r[d] = ~(r[s] | r[t]); break;
            case 42: r[d] = (int32_t)a < (int32_t)b; break;
            case 43: r[d] = a < b; break;
            case 45: r[d] = r[s] + r[t]; break;
            case 56: r[d] = r[t] << shift; break;
            case 58: r[d] = r[t] >> shift; break;
            default: goto unsupported;
            }
            break;
        case 1:
            if (t > 3) goto unsupported;
            taken = ((int32_t)a >= 0) == (t & 1);
            likely = t & 2;
            break;
        case 2: case 3:
            if (op == 3) r[RA] = here + 8;
            next = (w & 0x03FFFFFF) << 2;
            break;
        case 4: case 20: taken = a == b; likely = op == 20; break;
        case 5: case 21: taken = a != b; likely = op == 21; break;
        case 6: taken = (int32_t)a <= 0; break;
        case 7: taken = (int32_t)a > 0; break;
        case 9: r[t] = addr; break;
        case 10: r[t] = (int32_t)a < imm; break;
        case 11: r[t] = a < (uint32_t)imm; break;
        case 12: r[t] = a & (uint16_t)w; break;
        case 13: r[t] = a | (uint16_t)w; break;
        case 14: r[t] = a ^ (uint16_t)w; break;
        case 15: r[t] = w << 16; break;
        case 17: // COP1
            if (s == 0) r[t] = fp[d].bits;
            else if (s == 4) fp[d].bits = b;
            else if (s == 8) { taken = cond == (t & 1); likely = t & 2; }
            else if (s == 20 && fn == 32) fp[shift].f = (float)fp[d].i;
            else if (s == 16) {
                float x = fp[d].f, y = fp[t].f;
                switch (fn) {
                case 0: fp[shift].f = x + y; break;
                case 1: fp[shift].f = x - y; break;
                case 2: fp[shift].f = x * y; break;
                case 3: fp[shift].f = x / y; break;
                case 6: fp[shift].f = x; break;
                case 7: fp[shift].f = -x; break;
                case 36: fp[shift].i = (int32_t)x; break;
                case 50: cond = x == y; break;
                case 52: cond = x < y; break;
                case 54: cond = x <= y; break;
                default: goto unsupported;
                }
            } else goto unsupported;
            break;
        case 32: r[t] = (int8_t)ram[addr]; break;
        case 33: r[t] = (int16_t)u16(ram+addr); break;
        case 34: // LWL/LWR and SWL/SWR merge opposite ends of a little-endian word.
            memcpy((uint8_t *)&b + 3-(addr&3), ram+(addr&~3u), (addr&3)+1);
            r[t]=b;
            break;
        case 35: r[t] = u32(ram+addr); break;
        case 36: r[t] = ram[addr]; break;
        case 37: r[t] = u16(ram+addr); break;
        case 38:
            memcpy(&b,ram+addr,4-(addr&3));
            r[t]=b;
            break;
        case 40: ram[addr] = b; break;
        case 41: write16(addr, b); break;
        case 42: memcpy(ram+(addr&~3u),(uint8_t *)&b + 3-(addr&3),(addr&3)+1); break;
        case 43: write32(addr, b); break;
        case 46: memcpy(ram+addr,&b,4-(addr&3)); break;
        case 49: fp[t].bits = u32(ram+addr); break;
        case 55: memcpy(&r[t], ram+addr, 8); break;
        case 57: write32(addr, fp[t].bits); break;
        case 63: memcpy(ram+addr, &r[t], 8); break;
        default:
        unsupported:
            fail("Unsupported instruction %08X at %08X", w, here);
        }
        r[0] = 0;
        // A taken branch still executes the delay slot. A false branch-likely
        // annuls it, which matters for the signed Grade calculation.
        if (taken) next = here + 4 + imm*4;
        else if (likely) { pc = next; next += 4; }
    }
}

static void resume_execution(unsigned pc, unsigned end) {
    run_instructions(pc, end, 500);
}

static void execute(unsigned pc, unsigned end) {
    r[RA] = 0x110000;
    resume_execution(pc, end);
}
