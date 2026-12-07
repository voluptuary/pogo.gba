/* Host differential tester: dynarec translator blocks (Thumb emulator)
 * vs exec_slow_op reference, over all ROM PCs. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

typedef unsigned char BYTE;
typedef unsigned short ADDRESS;
typedef unsigned int CLOCK;
typedef unsigned long u32;

BYTE theRom[4096];
BYTE theRam[128];

struct CpuState {
    ADDRESS program_counter;
    BYTE accumulator, x_register, y_register, stack_pointer, status_register;
    CLOCK clock, instruction_clocks;
    unsigned int zero_result, sign_result;
    int carry_flag, overflow_flag, decimal_flag, break_flag, interrupt_flag;
};
struct CpuState a26_cpu_state;

struct { int bank; int sc; } app_data;
int beamadj;
#define toBCD(a) ((((a % 100) / 10) << 4) | (a % 10))
#define fromBCD(a) (((a >> 4) & 0xf) * 10 + (a & 0xf))
#define BEAMNINE 5
#define BEAMTWELVE 9
int io_flag;

void dyn_exit(void) { io_flag = 99; }

BYTE decRead(ADDRESS a)
{
    if (a & 0x1000) return theRom[a & 0xfff];
    if ((a & 0x280) == 0x80) return theRam[a & 0x7f];
    io_flag = 1;
    return 0;
}
void decWrite(ADDRESS a, BYTE b)
{
    if ((a & 0x280) == 0x80) { theRam[a & 0x7f] = b; return; }
    io_flag = 1;
    (void)b;
}

#define AC a26_cpu_state.accumulator
#define XR a26_cpu_state.x_register
#define YR a26_cpu_state.y_register
#define SP a26_cpu_state.stack_pointer
#define PC a26_cpu_state.program_counter
#define PCH ((PC>>8)&0xff)
#define PCL (PC&0xff)
#define OF a26_cpu_state.overflow_flag
#define BF a26_cpu_state.break_flag
#define DF a26_cpu_state.decimal_flag
#define IF a26_cpu_state.interrupt_flag
#define CF a26_cpu_state.carry_flag
#define clkcount a26_cpu_state.instruction_clocks

#define S_SIGN 0x80
#define S_OVERFLOW 0x40
#define S_NOTUSED 0x20
#define S_BREAK 0x10
#define S_DECIMAL 0x08
#define S_INTERRUPT 0x04
#define S_ZERO 0x02
#define S_CARRY 0x01

#define IMPLIED 0
#define ACCUMULATOR 1
#define IMMEDIATE 2
#define ZERO_PAGE 3
#define ZERO_PAGE_X 4
#define ZERO_PAGE_Y 5
#define ABSOLUTE 6
#define ABSOLUTE_X 7
#define ABSOLUTE_Y 8
#define ABS_INDIRECT 9
#define INDIRECT_X 10
#define INDIRECT_Y 11
#define RELATIVE 12
#define ASS_CODE 13

#define UPPER(ad) (((ad)>>8)&0xff)
#define LOWER(ad) ((ad)&0xff)
#define LOHI(lo,hi) ((lo)|((hi)<<8))
static inline BYTE fast_exec_read(ADDRESS a) {
    return (a & 0x1000) ? theRom[a & 0xfff] : theRam[a & 0x7f];
}
#define LOADEXEC(a) fast_exec_read(a)
#define LOAD(a) decRead(a)
#define LOAD_ZERO(a) ((((unsigned)(a)) & 0x280u) == 0x80u ? (BYTE)theRam[((unsigned)(a)) & 0x7fu] : decRead((ADDRESS)(a)))
#define LOAD_ADDR(a) ((LOADEXEC(a+1)<<8)+LOADEXEC(a))
#define LOAD_ZERO_ADDR(a) LOAD_ADDR(a)
#define STORE(a,b) decWrite((a),(b))
#define STORE_ZERO(a,b) decWrite((a),(b))
#define PUSH(b) decWrite(SP+0x100,(b)); SP--
#define PULL() decRead((++SP)+0x100)
#define pagetest(a,b) (LOWER(a) + b > 0xff)
#define brtest(a) (UPPER(PC)==(a))
#define load_abs_addr load_exec_operand(PC+1)
#define REL_ADDR(pc,src) (pc+((signed char)src))

#define SET_SIGN(a) (a26_cpu_state.sign_result=(a))
#define SET_ZERO(a) (a26_cpu_state.zero_result=(a))
#define SET_CARRY(a) (CF=(a))
#define SET_INTERRUPT(a) (IF=(a))
#define SET_DECIMAL(a) (DF=(a))
#define SET_OVERFLOW(a) (OF=(a))
#define SET_BREAK(a) (BF=(a))
#define SET_SR(a) (SET_SIGN((a) & S_SIGN), SET_ZERO(!((a) & S_ZERO)), CF=(a) & S_CARRY, IF=(a) & S_INTERRUPT, DF=(a) & S_DECIMAL, OF=(a) & S_OVERFLOW, BF=(a) & S_BREAK)
#define GET_SR() (IF_SIGN() | (IF_ZERO() ? S_ZERO : 0) | (CF ? S_CARRY : 0) | (IF ? S_INTERRUPT : 0) | (DF ? S_DECIMAL : 0) | (OF ? S_OVERFLOW : 0) | (BF ? S_BREAK : 0) | S_NOTUSED)
#define IF_SIGN() (a26_cpu_state.sign_result & S_SIGN)
#define IF_ZERO() (!a26_cpu_state.zero_result)
#define IF_CARRY() CF
#define IF_INTERRUPT() IF
#define IF_DECIMAL() DF
#define IF_OVERFLOW() OF
#define IF_BREAK() BF

static void undoc_stub(void) { io_flag = 2; }
static void (*const undocumented_opcode[256])(void) = {
    undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,
    undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,
    undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,
    undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,
    undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,
    undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,
    undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,
    undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,
    undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,
    undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,
    undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,
    undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,
    undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,
    undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,
    undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,
    undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,
    undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,
    undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,
    undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,
    undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,
    undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,
    undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,undoc_stub,
};

#include "lookup.inc"
#define DYN_NOCHAIN 1
#include "translator.inc"
#include "slowop.inc"

/* ---------------- Thumb-1 emulator (emitted subset) ---------------- */
static unsigned char stackbuf[4096] __attribute__((aligned(8)));
static unsigned char blk[512] __attribute__((aligned(4)));
static uint32_t oreg[16];
static int fN, fZ, fC, fV;
static int emu_wild; /* 0 ok(tramp), 1 wild pc, 2 bad mem, 3 step cap, 4 unimpl */
static uint32_t emu_bad_addr;

static void set_nz(uint32_t v) { fN = (v >> 31) & 1; fZ = (v == 0); }
static void set_nzc(uint32_t v, int c) { set_nz(v); fC = c; }
static void flags_add(uint32_t a, uint32_t b, uint32_t carryin, uint32_t res)
{
    set_nz(res);
    fC = ((uint64_t)a + b + carryin) >> 32;
    fV = (((a ^ res) & (b ^ res)) >> 31) & 1;
    if (carryin && (((a ^ b) & 0x80000000) == 0) && (((a ^ res) & 0x80000000) != 0)) fV = 1;
    if (carryin && (((a ^ b) & 0x80000000) != 0) && (((a ^ res) & 0x80000000) == 0)) fV = 0;
}
static void flags_sub(uint32_t a, uint32_t b, uint32_t borrowin, uint32_t res)
{
    set_nz(res);
    fC = ((uint64_t)a >= (uint64_t)b + borrowin);
    fV = (((a ^ b) & (a ^ res)) >> 31) & 1;
}
static int cond_true(int c)
{
    switch (c) {
    case 0: return fZ; case 1: return !fZ;
    case 2: return fC; case 3: return !fC;
    case 4: return fN; case 5: return !fN;
    case 6: return fV; case 7: return !fV;
    case 8: return fC && !fZ; case 9: return !fC || fZ;
    case 10: return fN == fV; case 11: return fN != fV;
    case 12: return !fZ && fN == fV; case 13: return fZ || fN != fV;
    }
    return 0;
}
/* Block pool values hold 32-bit truncated host pointers; translate a
 * 32-bit guest address back to the real host region it came from. */
static uintptr_t xlate(uint32_t a)
{
    static const struct { uintptr_t base; size_t sz; } regs[] = {
        { (uintptr_t)&a26_cpu_state, sizeof(struct CpuState) },
        { (uintptr_t)theRam, sizeof(theRam) },
        { (uintptr_t)theRom, sizeof(theRom) },
        { (uintptr_t)stackbuf, sizeof(stackbuf) },
    };
    for (size_t i = 0; i < sizeof(regs)/sizeof(regs[0]); i++) {
        uint32_t tb = (uint32_t)regs[i].base;
        if (a >= tb && (size_t)(a - tb) < regs[i].sz)
            return regs[i].base + (a - tb);
    }
    return 0;
}
static uint32_t ld_mem(uint32_t a, int size, int sign)
{
    uintptr_t p = xlate(a);
    if (!p) { emu_wild = 2; emu_bad_addr = a; return 0; }
    if (size == 1) { uint8_t v = *(uint8_t*)p; return sign ? (uint32_t)(int8_t)v : v; }
    if (size == 2) { uint16_t v = *(uint16_t*)p; return sign ? (uint32_t)(int16_t)v : v; }
    return *(uint32_t*)p;
}
static void st_mem(uint32_t a, int size, uint32_t v)
{
    uintptr_t p = xlate(a);
    if (!p) { emu_wild = 2; emu_bad_addr = a; return; }
    if (size == 1) *(uint8_t*)p = (uint8_t)v;
    else if (size == 2) *(uint16_t*)p = (uint16_t)v;
    else *(uint32_t*)p = v;
}
static void wr_reg(int rd, uint32_t v, uintptr_t *pcp)
{
    if (rd == 15) *pcp = v;
    else oreg[rd] = v;
}

static int run_block(int blen)
{
    uintptr_t pc = (uintptr_t)blk;
    uintptr_t base = pc, top = pc + blen;
    uint32_t exitaddr = (uint32_t)(uintptr_t)dyn_exit;
    int steps = 0;
    emu_wild = 0;
    while (steps++ < 8192) {
        if ((uint32_t)pc == exitaddr) return 0; /* trampoline */
        if (pc < base || pc >= top) { emu_wild = 1; return -1; }
        uint16_t hw = *(uint16_t*)pc;
        uintptr_t npc = pc + 2;
        if ((hw & 0xFE00) == 0xB400) { /* PUSH */
            int i;
            if (hw & 0x100) { oreg[13] -= 4; st_mem(oreg[13], 4, oreg[14]); if (emu_wild) return -1; }
            for (i = 7; i >= 0; i--) if (hw & (1u << i)) {
                oreg[13] -= 4; st_mem(oreg[13], 4, oreg[i]); if (emu_wild) return -1;
            }
        } else if ((hw & 0xFE00) == 0xBC00) { /* POP */
            int i;
            for (i = 0; i <= 7; i++) if (hw & (1u << i)) {
                oreg[i] = ld_mem(oreg[13], 4, 0); oreg[13] += 4; if (emu_wild) return -1;
            }
            if (hw & 0x100) {
                npc = ld_mem(oreg[13], 4, 0); oreg[13] += 4; if (emu_wild) return -1;
            }
        } else if ((hw & 0xFC00) == 0x4400) { /* hi-reg */
            int op = (hw >> 8) & 3;
            int rd = (((hw >> 7) & 1) << 3) | (hw & 7);
            int rm = (hw >> 3) & 0xF;
            uint32_t rmv = (rm == 15) ? (uint32_t)(pc + 4) : oreg[rm];
            uint32_t rdv = (rd == 15) ? (uint32_t)(pc + 4) : oreg[rd];
            if (op == 2) { /* MOV */
                wr_reg(rd, rmv, &npc);
            } else if (op == 0) { /* ADD */
                uint32_t res = rdv + rmv; flags_add(rdv, rmv, 0, res); wr_reg(rd, res, &npc);
            } else if (op == 1) { /* CMP */
                flags_sub(rdv, rmv, 0, rdv - rmv);
            } else { /* BX */
                npc = rmv;
            }
        } else if ((hw & 0xF800) == 0x4000) { /* DP reg */
            int op = (hw >> 6) & 0xF;
            int rm = (hw >> 3) & 7, rd = hw & 7;
            uint32_t a = oreg[rd], b = oreg[rm], res = 0;
            switch (op) {
            case 0: res = a & b; set_nz(res); oreg[rd] = res; break;
            case 1: res = a ^ b; set_nz(res); oreg[rd] = res; break;
            case 2: { uint32_t n = b & 0xFF; if (n == 0) { res = a; } else if (n < 32) { fC = (a >> (32 - n)) & 1; res = a << n; set_nz(res); oreg[rd] = res; } else if (n == 32) { fC = a & 1; res = 0; set_nz(res); oreg[rd] = res; } else { res = 0; fC = 0; set_nz(res); oreg[rd] = res; } break; }
            case 3: { uint32_t n = b & 0xFF; if (n == 0) { res = a; } else if (n < 32) { fC = (a >> (n - 1)) & 1; res = a >> n; set_nz(res); oreg[rd] = res; } else if (n == 32) { fC = (a >> 31) & 1; res = 0; set_nz(res); oreg[rd] = res; } else { res = 0; fC = 0; set_nz(res); oreg[rd] = res; } break; }
            case 4: { uint32_t n = b & 0xFF; if (n == 0) { res = a; } else if (n < 32) { fC = (a >> (n - 1)) & 1; res = (uint32_t)((int32_t)a >> n); set_nz(res); oreg[rd] = res; } else { fC = (a >> 31) & 1; res = fC ? 0xFFFFFFFFu : 0; set_nz(res); oreg[rd] = res; } break; }
            case 5: res = a + b + fC; flags_add(a, b, fC, res); oreg[rd] = res; break;
            case 6: res = a - b - (1 - fC); flags_sub(a, b, 1 - fC, res); oreg[rd] = res; break;
            case 7: { uint32_t n = b & 0x1F; if (n == 0) { res = a; if (b & 0xFF) fC = (a >> 31) & 1; } else { fC = (a >> (n - 1)) & 1; res = (a >> n) | (a << (32 - n)); } set_nz(res); oreg[rd] = res; break; }
            case 8: set_nz(a & b); break; /* TST */
            case 9: emu_wild = 4; emu_bad_addr = hw; return -1; /* RSB: unused by emitter */
            case 10: flags_sub(a, b, 0, a - b); break; /* CMP */
            case 11: flags_add(a, b, 0, a + b); break; /* CMN */
            case 12: res = a | b; set_nz(res); oreg[rd] = res; break;
            case 13: res = a * b; set_nz(res); oreg[rd] = res; break;
            case 14: res = a & ~b; set_nz(res); oreg[rd] = res; break;
            case 15: res = ~b; set_nz(res); oreg[rd] = res; break;
            }
        } else if ((hw & 0xF800) == 0x4800) { /* LDR literal */
            int rd = (hw >> 8) & 7;
            uintptr_t addr = ((pc + 4) & ~(uintptr_t)3) + (hw & 0xFF) * 4;
            if (addr < base || addr + 4 > top) { emu_wild = 2; return -1; }
            oreg[rd] = *(uint32_t*)addr;
        } else if ((hw & 0xF000) == 0x5000) { /* load/store reg */
            int opc = (hw >> 9) & 7;
            int rm = (hw >> 6) & 7, rn = (hw >> 3) & 7, rd = hw & 7;
            uint32_t addr = oreg[rn] + oreg[rm];
            switch (opc) {
            case 0: st_mem(addr, 4, oreg[rd]); break;
            case 1: st_mem(addr, 2, oreg[rd]); break;
            case 2: st_mem(addr, 1, oreg[rd]); break;
            case 3: oreg[rd] = ld_mem(addr, 1, 1); break;
            case 4: oreg[rd] = ld_mem(addr, 4, 0); break;
            case 5: oreg[rd] = ld_mem(addr, 2, 0); break;
            case 6: oreg[rd] = ld_mem(addr, 1, 0); break;
            case 7: oreg[rd] = ld_mem(addr, 2, 1); break;
            }
            if (emu_wild) return -1;
        } else if ((hw & 0xF000) == 0x6000) { /* load/store imm5 */
            int opc = (hw >> 11) & 3;
            int imm5 = (hw >> 6) & 0x1F;
            int rn = (hw >> 3) & 7, rd = hw & 7;
            uint32_t addr = oreg[rn] + (opc < 2 ? imm5 * 4 : imm5);
            if (opc == 0) st_mem(addr, 4, oreg[rd]);
            else if (opc == 1) oreg[rd] = ld_mem(addr, 4, 0);
            else if (opc == 2) st_mem(addr, 1, oreg[rd]);
            else oreg[rd] = ld_mem(addr, 1, 0);
            if (emu_wild) return -1;
        } else if ((hw & 0xE000) == 0x2000) { /* imm8 */
            int op = (hw >> 11) & 3;
            int rd = (hw >> 8) & 7;
            uint32_t imm = hw & 0xFF, res;
            if (op == 0) { oreg[rd] = imm; set_nz(imm); }
            else if (op == 1) { flags_sub(oreg[rd], imm, 0, oreg[rd] - imm); }
            else if (op == 2) { res = oreg[rd] + imm; flags_add(oreg[rd], imm, 0, res); oreg[rd] = res; }
            else { res = oreg[rd] - imm; flags_sub(oreg[rd], imm, 0, res); oreg[rd] = res; }
        } else if ((hw & 0xE000) == 0x0000) { /* shift imm / addsub */
            int op = (hw >> 11) & 3;
            if (op != 3) {
                int imm5 = (hw >> 6) & 0x1F;
                int rm = (hw >> 3) & 7, rd = hw & 7;
                uint32_t a = oreg[rm], res;
                if (op == 0) { /* LSL */
                    if (imm5 == 0) { res = a; }
                    else { fC = (a >> (32 - imm5)) & 1; res = a << imm5; }
                    set_nz(res); oreg[rd] = res;
                } else if (op == 1) { /* LSR */
                    if (imm5 == 0) { fC = (a >> 31) & 1; res = 0; }
                    else { fC = (a >> (imm5 - 1)) & 1; res = a >> imm5; }
                    set_nz(res); oreg[rd] = res;
                } else { /* ASR */
                    if (imm5 == 0) { fC = (a >> 31) & 1; res = fC ? 0xFFFFFFFFu : 0; }
                    else { fC = (a >> (imm5 - 1)) & 1; res = (uint32_t)((int32_t)a >> imm5); }
                    set_nz(res); oreg[rd] = res;
                }
            } else {
                int sub = (hw >> 9) & 1;
                int isimm = (hw >> 10) & 1;
                int rn = (hw >> 3) & 7, rd = hw & 7;
                uint32_t b = isimm ? ((hw >> 6) & 7) : oreg[(hw >> 6) & 7];
                uint32_t a = oreg[rn], res;
                if (sub) { res = a - b; flags_sub(a, b, 0, res); }
                else { res = a + b; flags_add(a, b, 0, res); }
                oreg[rd] = res;
            }
        } else if ((hw & 0xF000) == 0xD000) { /* BCOND */
            int cond = (hw >> 8) & 0xF;
            if (cond == 15) { emu_wild = 4; emu_bad_addr = hw; return -1; }
            if (cond == 14) { emu_wild = 4; emu_bad_addr = hw; return -1; }
            if (cond_true(cond)) {
                int8_t off = (int8_t)(hw & 0xFF);
                npc = pc + 4 + off * 2;
            }
        } else if ((hw & 0xF800) == 0xE000) { /* B */
            int32_t off = (hw & 0x7FF);
            if (off & 0x400) off -= 0x800;
            npc = pc + 4 + off * 2;
        } else if (hw == 0xBF00) {
            /* NOP */
        } else {
            emu_wild = 4; emu_bad_addr = hw;
            return -1;
        }
        pc = npc;
    }
    emu_wild = 3;
    return -1;
}

/* ---------------- differential harness ---------------- */
static uint32_t rng_state;
static uint32_t rnd(void)
{
    rng_state = rng_state * 1664525u + 1013904223u;
    return rng_state >> 8;
}

static int cmp_state(const struct CpuState *a, const struct CpuState *b, const char **what)
{
    if (a->program_counter != b->program_counter) { *what = "pc"; return 1; }
    if (a->accumulator != b->accumulator) { *what = "A"; return 1; }
    if (a->x_register != b->x_register) { *what = "X"; return 1; }
    if (a->y_register != b->y_register) { *what = "Y"; return 1; }
    if (a->stack_pointer != b->stack_pointer) { *what = "SP"; return 1; }
    if (a->clock != b->clock) { *what = "clk"; return 1; }
    if (a->instruction_clocks != b->instruction_clocks) { *what = "clkcount"; return 1; }
    if (a->zero_result != b->zero_result) { *what = "Zraw"; return 1; }
    if (a->sign_result != b->sign_result) { *what = "Nraw"; return 1; }
    if (a->carry_flag != b->carry_flag) { *what = "C"; return 1; }
    if (a->overflow_flag != b->overflow_flag) { *what = "V"; return 1; }
    if (a->decimal_flag != b->decimal_flag) { *what = "D"; return 1; }
    if (a->break_flag != b->break_flag) { *what = "B"; return 1; }
    if (a->interrupt_flag != b->interrupt_flag) { *what = "I"; return 1; }
    return 0;
}

int main(int argc, char** argv)
{
    if (argc > 1 && strcmp(argv[1], "dump") == 0) {
        FILE *f = fopen(argv[2], "rb");
        size_t n = fread(theRom, 1, 4096, f);
        fclose(f);
        if (n < 4096) memset(theRom + n, 0xEA, 4096 - n);
        int pc = (int)strtol(argv[3], NULL, 0);
        app_data.bank = 0; app_data.sc = 0;
        int len = dyn_translate(pc, blk);
        fprintf(stderr, "len=%d\n", len);
        if (len > 0) fwrite(blk, 1, len, stdout);
        return 0;
    }
    FILE *f = fopen(argc > 1 ? argv[1] : "test-roms/flappy.a26", "rb");
    if (!f) { perror("rom"); return 1; }
    size_t n = fread(theRom, 1, 4096, f);
    fclose(f);
    (void)n;
    if (n < 4096) memset(theRom + n, 0xEA, 4096 - n);

    static unsigned char boundary[65536];
    for (int p = 0xF000; p < 0x10000; ) {
        boundary[p] = 1;
        int len = clength[lookup[theRom[p & 0xFFF]].addr_mode];
        if (len <= 0) len = 1;
        p += len;
    }
    int ntest = 0, nskip = 0, nio = 0, nbad = 0, nnoreach = 0, nunimpl = 0;
    int pc_from = argc > 2 ? (int)strtol(argv[2], NULL, 0) : 0xF000;
    int pc_to = argc > 3 ? (int)strtol(argv[3], NULL, 0) : 0x10000;
    int nseeds = argc > 4 ? atoi(argv[4]) : 3;

    for (int pc = pc_from; pc < pc_to; pc++) {
        if (!boundary[pc]) continue;
        app_data.bank = 0; app_data.sc = 0;
        int blen = dyn_translate(pc, blk);
        if (!blen) { nskip++; continue; }
        for (int seed = 0; seed < nseeds; seed++) {
            rng_state = 0x1234567u ^ (pc * 2654435761u) ^ (seed * 40503u);
            struct CpuState snap; unsigned char snapram[128];
            memset(&snap, 0, sizeof(snap));
            for (int i = 0; i < 128; i++) snapram[i] = (unsigned char)rnd();
            snap.program_counter = (ADDRESS)pc;
            snap.accumulator = (BYTE)rnd();
            snap.x_register = (BYTE)rnd();
            snap.y_register = (BYTE)rnd();
            if (seed == 0) snap.stack_pointer = (BYTE)(0x80 + rnd() % 0x80);
            else if (seed == 1) snap.stack_pointer = (BYTE)rnd();
            else {
                static const unsigned char edges[] = {0x00,0x01,0x02,0x7D,0x7E,0x7F,0x80,0x81,0x82,0xFC,0xFD,0xFE,0xFF};
                snap.stack_pointer = edges[rnd() % 13];
            }
            {
                static const unsigned zvals[] = {0,1,2,0x80,0xFF,0x100,0x1FF};
                static const unsigned nvals[] = {0,1,0x40,0x7F,0x80,0xFF,0x1FF,0xFFFFFF80u};
                snap.zero_result = zvals[rnd() % 7];
                snap.sign_result = nvals[rnd() % 8];
            }
            snap.carry_flag = rnd() & 1;
            snap.overflow_flag = (rnd() & 1) ? (int)(rnd() & 1 ? 1 : 0x40) : 0;
            snap.decimal_flag = (seed == 2) ? (int)(rnd() & 1) : 0;
            snap.break_flag = rnd() & 1;
            snap.interrupt_flag = rnd() & 1;
            snap.status_register = 0x20;
            snap.clock = 0;
            snap.instruction_clocks = 0;

            const int beam0 = -100000;
            /* --- block run via emulator --- */
            a26_cpu_state = snap;
            memcpy(theRam, snapram, 128);
            memset(oreg, 0, sizeof(oreg));
            oreg[4] = (uint32_t)(uintptr_t)&a26_cpu_state;
            oreg[5] = pc;
            oreg[6] = snap.accumulator;
            oreg[7] = snap.x_register;
            oreg[8] = snap.y_register;
            oreg[9] = snap.stack_pointer;
            oreg[10] = (uint32_t)(uintptr_t)theRom;
            oreg[11] = 0;
            oreg[12] = (uint32_t)(int32_t)beam0;
            oreg[13] = (uint32_t)(uintptr_t)(stackbuf + sizeof(stackbuf));
            oreg[14] = 0xFFFFFFFFu;
            fN = fZ = fC = fV = 0;
            io_flag = 0;
            int rc = run_block(blen);
            if (rc != 0) {
                if (emu_wild == 4) { nunimpl++; printf("UNIMPL pc=%04X seed=%d hw=%04X\n", pc, seed, emu_bad_addr); if (nseeds > 1 && seed > 0) break; }
                else { printf("BADBLOCK pc=%04X seed=%d wild=%d addr=%08X r0=%08X r1=%08X r2=%08X r3=%08X r4=%08X r10=%08X\n", pc, seed, emu_wild, emu_bad_addr, oreg[0],oreg[1],oreg[2],oreg[3],oreg[4],oreg[10]); nbad++; }
                break;
            }
            struct CpuState emu_state = a26_cpu_state;
            emu_state.program_counter = (ADDRESS)(oreg[5] & 0xFFFF);
            emu_state.accumulator = (BYTE)oreg[6];
            emu_state.x_register = (BYTE)oreg[7];
            emu_state.y_register = (BYTE)oreg[8];
            emu_state.stack_pointer = (BYTE)oreg[9];
            emu_state.clock = oreg[11];
            int emu_beam = (int32_t)oreg[12];
            unsigned char emu_ram[128];
            memcpy(emu_ram, theRam, 128);

            /* --- slow-path run --- */
            a26_cpu_state = snap;
            memcpy(theRam, snapram, 128);
            io_flag = 0;
            int beam_slow = beam0;
            int steps = 0;
            while (steps < 64 && !io_flag) {
                if (a26_cpu_state.program_counter == emu_state.program_counter &&
                    a26_cpu_state.clock == emu_state.clock) break;
                if (steps > 0 && a26_cpu_state.clock > emu_state.clock) break;
                BYTE b = fast_exec_read(a26_cpu_state.program_counter);
                exec_slow_op(b);
                a26_cpu_state.clock += a26_cpu_state.instruction_clocks;
                beam_slow += (int)a26_cpu_state.instruction_clocks * 3;
                steps++;
            }
            if (io_flag) { nio++; continue; }
            ntest++;
            const char *what = "?";
            int bad = cmp_state(&emu_state, &a26_cpu_state, &what);
            if (!bad && emu_beam != beam_slow) { what = "beam"; bad = 1; }
            int ram_idx = -1;
            if (!bad) for (int i = 0; i < 128; i++) if (emu_ram[i] != theRam[i]) { ram_idx = i; break; }
            if (!bad && ram_idx >= 0) { what = "theRam"; bad = 1; }
            if (bad) {
                if (strcmp(what, "pc") == 0 && steps >= 24) {
                    nnoreach++;
                    printf("NOREACH pc=%04X seed=%d emu_exit=%04X slow_pc=%04X steps=%d\n",
                           pc, seed, emu_state.program_counter, a26_cpu_state.program_counter, steps);
                } else {
                    nbad++;
                    printf("MISMATCH pc=%04X op=%02X seed=%d field=%s\n",
                           pc, theRom[pc & 0xFFF], seed, what);
                    printf("  emu: pc=%04X A=%02X X=%02X Y=%02X SP=%02X clk=%u clkc=%u Z=%u N=%u C=%d V=%d D=%d B=%d I=%d beam=%d\n",
                           emu_state.program_counter, emu_state.accumulator, emu_state.x_register,
                           emu_state.y_register, emu_state.stack_pointer, emu_state.clock,
                           emu_state.instruction_clocks, emu_state.zero_result, emu_state.sign_result,
                           emu_state.carry_flag, emu_state.overflow_flag, emu_state.decimal_flag,
                           emu_state.break_flag, emu_state.interrupt_flag, emu_beam);
                    if (ram_idx >= 0) printf("  theRam[%d] emu=%02X slo=%02X\n", ram_idx, emu_ram[ram_idx], theRam[ram_idx]);
                    if (strcmp(what, "Zraw") == 0) {
                        int sp0 = snap.stack_pointer;
                        printf("  SRbyte emu_src=%02X (idx %02X) snapSP=%02X PC=%04X\n",
                               emu_ram[((sp0 + 1) & 0xFF) & 0x7F], ((sp0 + 1) & 0xFF) & 0x7F, sp0, pc);
                    }
                    printf("  slo: pc=%04X A=%02X X=%02X Y=%02X SP=%02X clk=%u clkc=%u Z=%u N=%u C=%d V=%d D=%d B=%d I=%d beam=%d\n",
                           a26_cpu_state.program_counter, a26_cpu_state.accumulator, a26_cpu_state.x_register,
                           a26_cpu_state.y_register, a26_cpu_state.stack_pointer, a26_cpu_state.clock,
                           a26_cpu_state.instruction_clocks, a26_cpu_state.zero_result, a26_cpu_state.sign_result,
                           a26_cpu_state.carry_flag, a26_cpu_state.overflow_flag, a26_cpu_state.decimal_flag,
                           a26_cpu_state.break_flag, a26_cpu_state.interrupt_flag, beam_slow);
                    break; /* one report per pc */
                }
            }
        }
    }
    printf("tested=%d skipped_translate=%d io_skips=%d bad=%d noreach=%d unimpl=%d\n",
           ntest, nskip, nio, nbad, nnoreach, nunimpl);
    return 0;
}
